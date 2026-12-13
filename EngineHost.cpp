#include "EngineHost.h"

// Engine headers (only this file sees them, so they can never clash with JUCE).
#include "Misc/MiddleWare.h"
#include "Misc/Master.h"
#include "Misc/Part.h"
#include "Misc/Config.h"
#include "Misc/Util.h"
#include "Nio/Nio.h"
#include "globals.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>
#include <thread>

struct EngineHost::Impl
{
    std::unique_ptr<zyn::Config> config;
    zyn::MiddleWare*             mw = nullptr;
    std::atomic<zyn::Master*>    master { nullptr };
    unsigned                     sampleRate = 0;

    // Lock order everywhere: tickMutex first, then renderMutex.
    // The audio thread only ever try_locks renderMutex.
    std::mutex       tickMutex;
    std::mutex       renderMutex;
    std::thread      tickThread;
    std::atomic<bool> quit { false };

    // The engine replaces its Master object when a whole-master file is loaded.
    // It tells us from the audio thread through this callback.
    static void onMasterChanged (void* self, zyn::Master* m)
    {
        auto* i = static_cast<Impl*> (self);
        i->master.store (m);
        m->setMasterChangedCallback (onMasterChanged, i);
    }
};

EngineHost::EngineHost() : impl (new Impl) {}

EngineHost::~EngineHost() { stop(); }

bool EngineHost::isRunning() const        { return impl->mw != nullptr; }
unsigned EngineHost::getSampleRate() const { return impl->sampleRate; }
zyn::MiddleWare* EngineHost::getMiddleWare() const { return impl->mw; }
zyn::Master* EngineHost::getMaster() const { return impl->master.load(); }

bool EngineHost::start (unsigned sampleRate, int engineBuffer)
{
    if (impl->mw != nullptr)
        stop();

    zyn::sprng ((unsigned) std::time (nullptr));

    impl->config.reset (new zyn::Config());

    zyn::SYNTH_T synth;
    synth.samplerate = sampleRate;
    synth.buffersize = engineBuffer;
    synth.oscilsize  = 1024;
    synth.alias();

    impl->mw = new zyn::MiddleWare (std::move (synth), impl->config.get(), -1);
    zyn::Master* m = impl->mw->spawnMaster();

    // Creates the (silent) null input/output managers so that a master swap
    // never touches a null pointer. Nothing is started: no audio/MIDI device
    // is opened by the engine, JUCE does that.
    zyn::Nio::init (m->synth, impl->config->cfg.oss_devs, m);

    impl->sampleRate = sampleRate;
    Impl::onMasterChanged (impl.get(), m);

    impl->quit = false;
    impl->tickThread = std::thread ([this]
    {
        while (! impl->quit.load())
        {
            {
                std::lock_guard<std::mutex> lock (impl->tickMutex);
                try { impl->mw->tick(); } catch (...) {}
            }
            std::this_thread::sleep_for (std::chrono::milliseconds (2));
        }
    });

    return true;
}

void EngineHost::stop()
{
    if (impl->mw == nullptr)
        return;

    impl->quit = true;
    if (impl->tickThread.joinable())
        impl->tickThread.join();

    {
        std::lock_guard<std::mutex> lock (impl->renderMutex);
        impl->master.store (nullptr);
    }

    delete impl->mw;
    impl->mw = nullptr;
    impl->config.reset();
    impl->sampleRate = 0;
}

void EngineHost::render (float* left, float* right, uint32_t frames,
                         const MidiEvent* events, uint32_t numEvents)
{
    std::unique_lock<std::mutex> lock (impl->renderMutex, std::try_to_lock);

    if (! lock.owns_lock() || impl->master.load() == nullptr)
    {
        std::memset (left,  0, sizeof (float) * frames);
        std::memset (right, 0, sizeof (float) * frames);
        return;
    }

    uint32_t offset = 0;

    // GetAudioOutSamples stops early if the master was swapped during the call,
    // so the region is cleared first (worst case: one short glitch).
    auto renderUpTo = [&] (uint32_t count)
    {
        if (count == 0)
            return;
        std::memset (left  + offset, 0, sizeof (float) * count);
        std::memset (right + offset, 0, sizeof (float) * count);
        impl->master.load()->GetAudioOutSamples (count, impl->sampleRate,
                                                 left + offset, right + offset);
        offset += count;
    };

    for (uint32_t i = 0; i < numEvents; ++i)
    {
        const MidiEvent& ev = events[i];

        if (ev.frame >= frames || ev.status < 0x80 || ev.status >= 0xF0)
            continue;

        if (ev.frame > offset)
            renderUpTo (ev.frame - offset);

        zyn::Master* m = impl->master.load();
        const char channel = (char) (ev.status & 0x0F);

        switch (ev.status & 0xF0)
        {
            case 0x80:
                m->noteOff (channel, (char) ev.data1);
                break;

            case 0x90:
                if (ev.data2 == 0) m->noteOff (channel, (char) ev.data1);
                else               m->noteOn  (channel, (char) ev.data1, (char) ev.data2);
                break;

            case 0xA0:
                m->polyphonicAftertouch (channel, (char) ev.data1, (char) ev.data2);
                break;

            case 0xB0:
                m->setController (channel, ev.data1, ev.data2);
                break;

            case 0xC0:
                for (int p = 0; p < NUM_MIDI_PARTS; ++p)
                    if (m->part[p]->Prcvchn == (unsigned char) channel)
                        impl->mw->pendingSetProgram (p, ev.data1);
                break;

            case 0xE0:
                m->setController (channel, zyn::C_pitchwheel,
                                  (((int) ev.data2 << 7) | (int) ev.data1) - 8192);
                break;

            default:
                break;
        }
    }

    renderUpTo (frames - offset);
}

std::string EngineHost::saveState()
{
    if (impl->mw == nullptr)
        return {};

    std::lock_guard<std::mutex> tick (impl->tickMutex);
    std::lock_guard<std::mutex> rend (impl->renderMutex);

    zyn::Master* m = impl->master.load();
    if (m == nullptr)
        return {};

    char* data = nullptr;
    m->getalldata (&data);

    std::string result (data != nullptr ? data : "");
    std::free (data);
    return result;
}

bool EngineHost::loadState (const char* xml)
{
    if (impl->mw == nullptr || xml == nullptr || *xml == 0)
        return false;

    std::lock_guard<std::mutex> tick (impl->tickMutex);
    std::lock_guard<std::mutex> rend (impl->renderMutex);

    zyn::Master* m = impl->master.load();
    if (m == nullptr)
        return false;

    m->defaults();
    m->putalldata (xml);
    m->applyparameters();
    m->initialize_rt();
    impl->mw->updateResources (m);
    return true;
}
