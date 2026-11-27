// SPDX-License-Identifier: GPL-3.0-or-later
// Filter: the audio engine (see engine.h).
#include "engine.h"
#include "dect2/dsp/dsp_compat.h"
#include "miniaudio.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace filt {

namespace {
constexpr double kPi = 3.14159265358979323846;
float toDb(double v) { return v > 1e-12 ? (float)(20.0 * std::log10(v)) : -120.f; }
}  // namespace

struct Engine::Devices {
    ma_context ctx{};
    bool ctxOk = false;
    std::vector<ma_device_id> capIds, playIds;
    ma_device cap{}, play{};
    bool capOk = false, playOk = false;
};

static void capCb(ma_device* d, void*, const void* in, ma_uint32 n) { static_cast<Engine*>(d->pUserData)->onCapture(static_cast<const float*>(in), n); }
static void playCb(ma_device* d, void* out, const void*, ma_uint32 n) { static_cast<Engine*>(d->pUserData)->onPlayback(static_cast<float*>(out), n); }

Engine::Engine() : dev_(std::make_unique<Devices>()) {
    cleanup_.setConfig(&cleanupCfg);
    control_.setConfig(&controlCfg);
    sc1_.assign(dect2::AudioCleanup::kMaxChunk * 2, 0.f);
    sc2_.assign(dect2::AudioControl::kMaxChunk * 2, 0.f);
    work_.assign(8192 * 2, 0.f);
    ring_.assign((size_t)(1u << 17) * 2, 0.f);   // 131072 frames = 2.7 s
    ringMask_ = (1u << 17) - 1;
    preScope_.assign(kScopeLen, 0.f);
    postScope_.assign(kScopeLen, 0.f);
    dev_->ctxOk = ma_context_init(nullptr, 0, nullptr, &dev_->ctx) == MA_SUCCESS;
    prepare();
    refreshDevices();
}

Engine::~Engine() {
    stop();
    if (dev_->ctxOk) ma_context_uninit(&dev_->ctx);
}

void Engine::refreshDevices() {
    capture_.clear(); playback_.clear(); dev_->capIds.clear(); dev_->playIds.clear();
    if (!dev_->ctxOk) return;
    ma_device_info *pi = nullptr, *ci = nullptr;
    ma_uint32 pn = 0, cn = 0;
    if (ma_context_get_devices(&dev_->ctx, &pi, &pn, &ci, &cn) != MA_SUCCESS) return;
    for (ma_uint32 i = 0; i < cn; i++) { capture_.push_back({ci[i].name, ci[i].isDefault != 0}); dev_->capIds.push_back(ci[i].id); }
    for (ma_uint32 i = 0; i < pn; i++) { playback_.push_back({pi[i].name, pi[i].isDefault != 0}); dev_->playIds.push_back(pi[i].id); }
}

void Engine::prepare() {
    cleanup_.prepare(kRate);
    control_.prepare(kRate);
}

void Engine::setLatencyMs(int ms) { targetFrames_.store(std::clamp(ms, 10, 1000) * kRate / 1000, std::memory_order_relaxed); }

bool Engine::start(const std::string& in, const std::string& out, int latencyMs, std::string* error) {
    stop();
    if (!dev_->ctxOk) { if (error) *error = "Audiosystem nicht verfügbar"; return false; }
    setLatencyMs(latencyMs);
    wr_.store(0); rd_.store(0); primed_ = false;
    underruns.store(0); dropped.store(0);
    prepare();
    auto find = [](const std::vector<DeviceInfo>& v, const std::string& n) { for (size_t i = 0; i < v.size(); i++) if (v[i].name == n) return (int)i; return -1; };

    ma_device_config cc = ma_device_config_init(ma_device_type_capture);
    cc.capture.format = ma_format_f32; cc.capture.channels = 2; cc.sampleRate = kRate;
    cc.periodSizeInMilliseconds = 10;
    cc.dataCallback = capCb; cc.pUserData = this;
    const int ci = in.empty() ? -1 : find(capture_, in);
    if (ci >= 0) cc.capture.pDeviceID = &dev_->capIds[(size_t)ci];

    ma_device_config pc = ma_device_config_init(ma_device_type_playback);
    pc.playback.format = ma_format_f32; pc.playback.channels = 2; pc.sampleRate = kRate;
    pc.periodSizeInMilliseconds = 10;
    pc.dataCallback = playCb; pc.pUserData = this;
    const int pi = out.empty() ? -1 : find(playback_, out);
    if (pi >= 0) pc.playback.pDeviceID = &dev_->playIds[(size_t)pi];

    if (ma_device_init(&dev_->ctx, &cc, &dev_->cap) != MA_SUCCESS) { if (error) *error = "Eingang lässt sich nicht öffnen"; return false; }
    dev_->capOk = true;
    if (ma_device_init(&dev_->ctx, &pc, &dev_->play) != MA_SUCCESS) {
        if (error) *error = "Ausgang lässt sich nicht öffnen";
        ma_device_uninit(&dev_->cap); dev_->capOk = false; return false;
    }
    dev_->playOk = true;
    if (ma_device_start(&dev_->cap) != MA_SUCCESS || ma_device_start(&dev_->play) != MA_SUCCESS) {
        if (error) *error = "Audio lässt sich nicht starten";
        stop(); return false;
    }
    running_.store(true, std::memory_order_release);
    return true;
}

void Engine::stop() {
    if (dev_->playOk) { ma_device_uninit(&dev_->play); dev_->playOk = false; }
    if (dev_->capOk) { ma_device_uninit(&dev_->cap); dev_->capOk = false; }
    running_.store(false, std::memory_order_release);
    fillMs.store(0);
}

void Engine::onCapture(const float* in, uint32_t frames) {
    const uint64_t w = wr_.load(std::memory_order_relaxed), r = rd_.load(std::memory_order_acquire);
    const uint64_t cap = ringMask_ + 1;
    if (w - r + frames > cap) { dropped.fetch_add(frames, std::memory_order_relaxed); return; }   // the player stopped reading: drop
    for (uint32_t i = 0; i < frames; i++) {
        const size_t k = (size_t)((w + i) & ringMask_) * 2;
        ring_[k] = in[2 * i]; ring_[k + 1] = in[2 * i + 1];
    }
    wr_.store(w + frames, std::memory_order_release);
}

void Engine::onPlayback(float* out, uint32_t frames) {
    uint64_t r = rd_.load(std::memory_order_relaxed);
    const uint64_t w = wr_.load(std::memory_order_acquire);
    uint64_t avail = w - r;
    const uint64_t target = (uint64_t)targetFrames_.load(std::memory_order_relaxed);
    fillMs.store((int)(avail * 1000 / kRate), std::memory_order_relaxed);
    if (!primed_) {
        if (avail < target) { std::memset(out, 0, (size_t)frames * 2 * sizeof(float)); return; }
        primed_ = true;
    }
    // the capture clock runs fast: drop the surplus so the delay stays where it was set
    const uint64_t slack = std::max<uint64_t>(target, (uint64_t)kRate / 50);
    if (avail > target + slack) {
        const uint64_t drop = avail - target;
        r += drop; avail -= drop;
        dropped.fetch_add((uint32_t)drop, std::memory_order_relaxed);
    }
    uint32_t done = 0;
    while (done < frames) {
        const uint32_t n = std::min<uint32_t>({frames - done, (uint32_t)(work_.size() / 2), (uint32_t)std::min<uint64_t>(avail, UINT32_MAX)});
        if (n == 0) break;
        for (uint32_t i = 0; i < n; i++) {
            const size_t k = (size_t)((r + i) & ringMask_) * 2;
            work_[2 * i] = ring_[k]; work_[2 * i + 1] = ring_[k + 1];
        }
        r += n; avail -= n;
        processBlock(work_.data(), out + 2 * done, (int)n);
        done += n;
    }
    rd_.store(r, std::memory_order_release);
    if (done < frames) {   // ran dry: silence, and wait for the buffer to fill again
        std::memset(out + 2 * done, 0, (size_t)(frames - done) * 2 * sizeof(float));
        underruns.fetch_add(1, std::memory_order_relaxed);
        primed_ = false;
    }
}

void Engine::processBlock(const float* in, float* out, int frames) {
    const bool by = bypass.load(std::memory_order_relaxed);
    const float vol = muted.load(std::memory_order_relaxed) ? 0.f : volume.load(std::memory_order_relaxed);
    double inSq = 0, outSq = 0; float inPk = 0, outPk = 0;
    uint64_t sp = scopePos_.load(std::memory_order_relaxed);
    int off = 0;
    while (off < frames) {
        const int m = std::min(frames - off, dect2::AudioCleanup::kMaxChunk);
        const float* src = in + 2 * off;
        const float* res = src;
        if (!by) {
            res = cleanup_.process(src, m, sc1_.data());
            res = control_.process(res, m, sc2_.data());
        }
        float* dst = out + 2 * off;
        for (int i = 0; i < m; i++) {
            const float a = src[2 * i], b = src[2 * i + 1];
            const float y0 = res[2 * i] * vol, y1 = res[2 * i + 1] * vol;
            dst[2 * i] = y0; dst[2 * i + 1] = y1;
            inPk = std::max({inPk, std::fabs(a), std::fabs(b)});
            outPk = std::max({outPk, std::fabs(y0), std::fabs(y1)});
            inSq += 0.5 * ((double)a * a + (double)b * b);
            outSq += 0.5 * ((double)y0 * y0 + (double)y1 * y1);
            const size_t k = (size_t)(sp & (kScopeLen - 1));
            preScope_[k] = 0.5f * (a + b);
            postScope_[k] = 0.5f * (res[2 * i] + res[2 * i + 1]);   // before the volume: the display shows what the filters did
            sp++;
        }
        off += m;
    }
    scopePos_.store(sp, std::memory_order_release);
    if (frames > 0) {
        // meters: peak with a falling hold, RMS of this block
        inPeakHold_ = std::max(toDb(inPk), inPeakHold_ - 20.f * (float)frames / kRate);
        outPeakHold_ = std::max(toDb(outPk), outPeakHold_ - 20.f * (float)frames / kRate);
        inPeakDb.store(inPeakHold_, std::memory_order_relaxed);
        outPeakDb.store(outPeakHold_, std::memory_order_relaxed);
        inRmsDb.store(toDb(std::sqrt(inSq / frames)), std::memory_order_relaxed);
        outRmsDb.store(toDb(std::sqrt(outSq / frames)), std::memory_order_relaxed);
    }
}

bool Engine::gateOpen() const { return cleanup_.gateOpen(); }
int Engine::cleanupLatencyMs() const { return cleanup_.latencySamples() * 1000 / kRate; }

void Engine::spectra(float* preDb, float* postDb, int bins) {
    constexpr int N = 4096, L = 12;
    static thread_local std::vector<float> re, im, win;
    if (win.empty()) {
        re.resize(N); im.resize(N); win.resize(N);
        for (int i = 0; i < N; i++) win[(size_t)i] = (float)(0.5 - 0.5 * std::cos(2 * kPi * i / (N - 1)));
    }
    const uint64_t end = scopePos_.load(std::memory_order_acquire);
    for (int pass = 0; pass < 2; pass++) {
        const std::vector<float>& src = pass == 0 ? preScope_ : postScope_;
        float* dst = pass == 0 ? preDb : postDb;
        for (int i = 0; i < N; i++) { re[(size_t)i] = src[(size_t)((end - N + (uint64_t)i) & (kScopeLen - 1))] * win[(size_t)i]; im[(size_t)i] = 0.f; }
        dect2::fftSplit(re.data(), im.data(), L, false);
        // N/2 FFT bins folded into `bins` display bins (the strongest of each group), dB re full-scale sine (Hann gain 0.5)
        for (int b = 0; b < bins; b++) {
            const int k0 = 1 + b * (N / 2 - 1) / bins, k1 = std::max(k0 + 1, 1 + (b + 1) * (N / 2 - 1) / bins);
            float best = 0.f;
            for (int k = k0; k < k1; k++) best = std::max(best, re[(size_t)k] * re[(size_t)k] + im[(size_t)k] * im[(size_t)k]);
            dst[b] = toDb(std::sqrt(best) * 4.0 / N);
        }
    }
}

}  // namespace filt
