// SPDX-License-Identifier: MIT
// Software mixer (float stereo) and an AAudio output stream (Android). The mixer is driven from the
// audio callback; voices are added/removed from other threads under a lock that the callback only
// try-locks (a missed lock outputs silence for that buffer instead of blocking the audio thread).
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace nsc {

struct Voice {
    std::shared_ptr<const std::vector<float>> pcm;  // interleaved stereo at the mixer rate
    size_t frame = 0;
    float gain = 1;
    bool loop = false;
};

class Mixer {
public:
    explicit Mixer(int sampleRate = 48000) : rate_(sampleRate) {}
    int sampleRate() const { return rate_; }
    int play(std::shared_ptr<const std::vector<float>> pcm, float gain, bool loop);  // returns voice id
    void stop(int id);
    void setMasterGain(float g) { master_.store(g); }
    size_t activeVoices();
    // Mixes `frames` stereo frames into out (overwrites), clamps to [-1, 1].
    void render(float *out, int frames);
    uint64_t framesRendered() const { return rendered_.load(); }
    uint64_t underruns() const { return skipped_.load(); }
private:
    int rate_;
    std::mutex m_;
    std::vector<std::pair<int, Voice>> voices_;
    int nextId_ = 1;
    std::atomic<float> master_{1.0f};
    std::atomic<uint64_t> rendered_{0}, skipped_{0};
};

// Procedural test signal: stereo sine of `hz` for `seconds`, with 10 ms fade in/out.
std::vector<float> makeTone(int sampleRate, float hz, float seconds, float amplitude);

class AudioOutput {
public:
    ~AudioOutput();
    bool start(Mixer &m, std::string &err);   // low-latency shared stream, float stereo
    void stop();
    bool running() const { return stream_ != nullptr; }
    int burstFrames() const { return burst_; }
    int actualRate() const { return rate_; }
private:
    void *stream_ = nullptr;
    int burst_ = 0, rate_ = 0;
};

}  // namespace nsc
