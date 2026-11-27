// SPDX-License-Identifier: GPL-3.0-or-later
// Filter: the audio engine. Sound comes in from a capture device (line-in, a virtual audio cable from the SDR program, a microphone),
// runs through the cleanup chain and the audio control chain from OnAir, and goes out to a playback device.
//
// Capture and playback may be different devices with clocks of their own, so a ring buffer sits between them: the capture callback
// writes into it, the playback callback reads from it, runs the filters and keeps the fill near the chosen latency (it drops sound
// when the capture side runs fast, and waits for the buffer to refill after it ran dry).
#pragma once
#include "dect2/audio/audio_cleanup.h"
#include "dect2/audio/audio_control.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace filt {

struct DeviceInfo {
    std::string name;
    bool isDefault = false;
};

class Engine {
public:
    static constexpr int kRate = 48000;
    static constexpr int kScopeLen = 8192;   // mono history kept for the spectra (power of two)

    Engine();
    ~Engine();
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    // devices ("" = system default)
    void refreshDevices();
    const std::vector<DeviceInfo>& captureDevices() const { return capture_; }
    const std::vector<DeviceInfo>& playbackDevices() const { return playback_; }

    bool start(const std::string& in, const std::string& out, int latencyMs, std::string* error);
    void stop();
    bool running() const { return running_.load(std::memory_order_acquire); }
    void setLatencyMs(int ms);

    // the filters' settings: the UI writes them, the audio thread reads them (both configs are atomics / lock-protected)
    dect2::AudioCleanupConfig cleanupCfg;
    dect2::AudioControlConfig controlCfg;
    std::atomic<bool> bypass{false};    // A/B: everything off, the sound goes straight through
    std::atomic<float> volume{1.f};
    std::atomic<bool> muted{false};

    // measurements for the display
    std::atomic<float> inPeakDb{-120.f}, inRmsDb{-120.f}, outPeakDb{-120.f}, outRmsDb{-120.f};
    std::atomic<uint32_t> underruns{0}, dropped{0};
    std::atomic<int> fillMs{0};
    bool gateOpen() const;               // the cleanup chain's noise gate
    int cleanupLatencyMs() const;

    // spectra of the sound before and after the filters: `bins` values in dB, linear in frequency from 0 to kRate / 2, from the newest
    // 4096 samples (Hann window). Called from the UI thread.
    void spectra(float* preDb, float* postDb, int bins);

    // The processing itself, also used without devices (tests, the preview): interleaved stereo, any number of frames.
    void prepare();
    void processBlock(const float* in, float* out, int frames);

    // internal, for the device callbacks
    void onCapture(const float* in, uint32_t frames);
    void onPlayback(float* out, uint32_t frames);

private:
    struct Devices;
    std::unique_ptr<Devices> dev_;
    std::vector<DeviceInfo> capture_, playback_;
    std::atomic<bool> running_{false};

    dect2::AudioCleanup cleanup_;
    dect2::AudioControl control_;
    std::vector<float> sc1_, sc2_;

    // ring between capture and playback (frames of interleaved stereo); single producer, single consumer
    std::vector<float> ring_;
    uint32_t ringMask_ = 0;
    std::atomic<uint64_t> wr_{0}, rd_{0};
    std::atomic<int> targetFrames_{2880};
    bool primed_ = false;
    std::vector<float> work_;

    // mono histories for the spectra
    std::vector<float> preScope_, postScope_;
    std::atomic<uint64_t> scopePos_{0};
    float inPeakHold_ = -120.f, outPeakHold_ = -120.f;
};

}  // namespace filt
