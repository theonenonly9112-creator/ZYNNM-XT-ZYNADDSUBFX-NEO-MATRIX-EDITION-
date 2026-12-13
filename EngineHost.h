// ZYNNM XT - Piece 1: Engine host
//
// Runs the ZynAddSubFX sound engine (no FLTK, no JUCE types in here).
// Everything the UI/plugin wrapper needs goes through this class.
//
// Threads:
//   audio thread    -> render()                (never blocks)
//   engine thread   -> internal, ticks MiddleWare every 2 ms
//   message thread  -> start() / stop() / saveState() / loadState()
#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace zyn { class MiddleWare; class Master; }

struct MidiEvent
{
    uint32_t frame;   // sample position inside the block
    uint8_t  status;  // 0x80..0xEF (channel in the low nibble)
    uint8_t  data1;
    uint8_t  data2;
};

class EngineHost
{
public:
    EngineHost();
    ~EngineHost();

    EngineHost (const EngineHost&) = delete;
    EngineHost& operator= (const EngineHost&) = delete;

    // engineBuffer = internal block size of the engine. Smaller = tighter note
    // timing, more CPU. 64 is a good balance for a Core 2 Duo.
    bool start (unsigned sampleRate, int engineBuffer = 64);
    void stop();

    bool     isRunning() const;
    unsigned getSampleRate() const;

    // Audio thread. Writes `frames` samples into left/right and applies the
    // MIDI events (sorted by frame) sample-accurately.
    void render (float* left, float* right, uint32_t frames,
                 const MidiEvent* events, uint32_t numEvents);

    // Message thread. State is the engine's own XML (same as a .xmz file body).
    std::string saveState();
    bool        loadState (const char* xml);

    // For later pieces (UI bridge). Do NOT call from the audio thread.
    zyn::MiddleWare* getMiddleWare() const;
    zyn::Master*     getMaster() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
