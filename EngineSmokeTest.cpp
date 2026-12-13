// Runs the engine host without JUCE or any window.
// If this passes in CI, the sound engine part of ZYNNM XT works.
#include "../Source/EngineHost.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static int failures = 0;

static void check (bool ok, const char* what)
{
    std::printf ("[%s] %s\n", ok ? " OK " : "FAIL", what);
    if (! ok) ++failures;
}

static float renderSeconds (EngineHost& host, double seconds, unsigned rate,
                            bool noteOnAtStart, bool noteOffAtHalf)
{
    const uint32_t block = 512;
    const uint32_t total = (uint32_t) (seconds * rate);
    std::vector<float> l (block), r (block);
    float peak = 0.0f;

    for (uint32_t pos = 0; pos < total; pos += block)
    {
        MidiEvent ev[2];
        uint32_t n = 0;
        if (noteOnAtStart && pos == 0)
            ev[n++] = { 3, 0x90, 60, 100 };
        if (noteOffAtHalf && pos <= total / 2 && pos + block > total / 2)
            ev[n++] = { (total / 2) - pos, 0x80, 60, 0 };

        host.render (l.data(), r.data(), block, ev, n);

        for (uint32_t i = 0; i < block; ++i)
            peak = std::fmax (peak, std::fmax (std::fabs (l[i]), std::fabs (r[i])));
    }
    return peak;
}

int main()
{
    EngineHost host;

    check (host.start (44100, 64), "engine starts at 44100 Hz");
    check (host.isRunning(), "isRunning");

    const float silentPeak = renderSeconds (host, 0.2, 44100, false, false);
    check (silentPeak < 0.0001f, "silence without a note");

    const float peak = renderSeconds (host, 1.0, 44100, true, true);
    std::printf("       peak with note = %f\n", peak);
    check (peak > 0.001f && peak < 4.0f, "note produces sound (default instrument)");

    const std::string state = host.saveState();
    std::printf("       state size = %u bytes\n", (unsigned) state.size());
    check (state.size() > 1000, "saveState returns XML");
    check (host.loadState (state.c_str()), "loadState accepts it");

    const float peak2 = renderSeconds (host, 0.5, 44100, true, false);
    check (peak2 > 0.001f, "still makes sound after loadState");

    host.stop();
    check (! host.isRunning(), "stop");

    check (host.start (48000, 64), "restart at 48000 Hz");
    check (renderSeconds (host, 0.5, 48000, true, false) > 0.001f, "sound at 48000 Hz");
    host.stop();

    std::printf (failures == 0 ? "SMOKE TEST OK\n" : "SMOKE TEST FAILED (%d)\n", failures);
    return failures == 0 ? 0 : 1;
}
