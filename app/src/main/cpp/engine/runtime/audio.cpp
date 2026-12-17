// SPDX-License-Identifier: MIT
#include "audio.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#if defined(__ANDROID__)
#include <aaudio/AAudio.h>
#endif

namespace nsc {

int Mixer::play(std::shared_ptr<const std::vector<float>> pcm, float gain, bool loop) {
    std::lock_guard<std::mutex> l(m_);
    Voice v; v.pcm = std::move(pcm); v.gain = gain; v.loop = loop;
    voices_.emplace_back(nextId_, std::move(v));
    return nextId_++;
}
void Mixer::stop(int id) {
    std::lock_guard<std::mutex> l(m_);
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [id](auto &p) { return p.first == id; }), voices_.end());
}
size_t Mixer::activeVoices() { std::lock_guard<std::mutex> l(m_); return voices_.size(); }

void Mixer::render(float *out, int frames) {
    std::memset(out, 0, sizeof(float) * size_t(frames) * 2);
    std::unique_lock<std::mutex> l(m_, std::try_to_lock);
    if (!l.owns_lock()) { skipped_ += 1; return; }
    float master = master_.load();
    for (auto &pv : voices_) {
        Voice &v = pv.second;
        size_t total = v.pcm ? v.pcm->size() / 2 : 0;
        if (!total) continue;
        const float *src = v.pcm->data();
        for (int i = 0; i < frames; ++i) {
            if (v.frame >= total) { if (!v.loop) break; v.frame = 0; }
            out[2 * i] += src[2 * v.frame] * v.gain;
            out[2 * i + 1] += src[2 * v.frame + 1] * v.gain;
            ++v.frame;
        }
    }
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](auto &p) {
        return !p.second.loop && (!p.second.pcm || p.second.frame >= p.second.pcm->size() / 2);
    }), voices_.end());
    for (int i = 0; i < frames * 2; ++i) out[i] = std::clamp(out[i] * master, -1.0f, 1.0f);
    rendered_ += uint64_t(frames);
}

std::vector<float> makeTone(int rate, float hz, float seconds, float amp) {
    size_t n = size_t(float(rate) * seconds), fade = size_t(rate / 100);
    std::vector<float> v(n * 2);
    for (size_t i = 0; i < n; ++i) {
        float env = 1;
        if (i < fade) env = float(i) / float(fade);
        else if (i + fade > n) env = float(n - i) / float(fade);
        float s = amp * env * std::sin(2.0f * float(M_PI) * hz * float(i) / float(rate));
        v[2 * i] = v[2 * i + 1] = s;
    }
    return v;
}

#if defined(__ANDROID__)
static aaudio_data_callback_result_t audioCb(AAudioStream *, void *user, void *data, int32_t frames) {
    static_cast<Mixer *>(user)->render(static_cast<float *>(data), frames);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
bool AudioOutput::start(Mixer &m, std::string &err) {
    stop();
    AAudioStreamBuilder *b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) { err = "AAudio_createStreamBuilder gagal"; return false; }
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, m.sampleRate());
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setDataCallback(b, audioCb, &m);
    AAudioStream *s = nullptr;
    aaudio_result_t r = AAudioStreamBuilder_openStream(b, &s);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK) { err = std::string("AAudio openStream: ") + AAudio_convertResultToText(r); return false; }
    rate_ = AAudioStream_getSampleRate(s);
    if (rate_ != m.sampleRate()) { AAudioStream_close(s); err = "AAudio tidak memberi 48 kHz"; return false; }
    burst_ = AAudioStream_getFramesPerBurst(s);
    AAudioStream_setBufferSizeInFrames(s, burst_ * 2);
    if ((r = AAudioStream_requestStart(s)) != AAUDIO_OK) { AAudioStream_close(s); err = std::string("AAudio start: ") + AAudio_convertResultToText(r); return false; }
    stream_ = s;
    return true;
}
void AudioOutput::stop() {
    if (!stream_) return;
    auto *s = static_cast<AAudioStream *>(stream_);
    AAudioStream_requestStop(s);
    AAudioStream_close(s);
    stream_ = nullptr;
}
#else
bool AudioOutput::start(Mixer &, std::string &err) { err = "AAudio hanya di Android"; return false; }
void AudioOutput::stop() {}
#endif
AudioOutput::~AudioOutput() { stop(); }

}  // namespace nsc
