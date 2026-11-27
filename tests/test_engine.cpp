// SPDX-License-Identifier: GPL-3.0-or-later
// Filter: tests for the program's audio engine (without sound devices) and the settings file.
#include "engine.h"
#include "settings.h"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <vector>

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); fails++; } } while (0)

int main() {
    const int R = filt::Engine::kRate;
    // 1. filters off (bypass): the sound comes out unchanged; volume applies
    {
        filt::Engine e;
        dect2::AudioCleanupSettings c; c.master = true; c.nr = true; e.cleanupCfg.set(c);
        e.bypass.store(true); e.volume.store(0.5f);
        std::vector<float> in(4800 * 2), out(in.size());
        for (size_t i = 0; i < in.size(); i++) in[i] = 0.3f * std::sin(0.01f * (float)i);
        e.processBlock(in.data(), out.data(), 4800);
        double err = 0; for (size_t i = 0; i < in.size(); i++) err = std::max(err, (double)std::fabs(out[i] - 0.5f * in[i]));
        std::printf("bypass: largest difference %.2g\n", err);
        CHECK(err < 1e-7, "bypass changes the sound (%.3g)", err);
    }
    // 2. capture and playback with different clocks: the buffer stays near the target, no dropouts once running
    for (double ratio : {0.995, 1.0, 1.005}) {
        filt::Engine e;
        e.setLatencyMs(60);
        std::vector<float> cap(480 * 2, 0.1f), play(441 * 2);
        double capAcc = 0;
        int maxFill = 0, minFill = 1 << 30;
        for (int step = 0; step < 4000; step++) {   // playback pulls 441 frames per step (9.2 ms); capture delivers ratio x as much in 480-frame blocks
            capAcc += 441.0 * ratio;
            while (capAcc >= 480) { e.onCapture(cap.data(), 480); capAcc -= 480; }
            e.onPlayback(play.data(), 441);
            if (step > 500) { maxFill = std::max(maxFill, e.fillMs.load()); minFill = std::min(minFill, e.fillMs.load()); }
        }
        std::printf("clock ratio %.3f: buffer %d..%d ms (target 60), dropouts %u, dropped %u frames\n", ratio, minFill, maxFill, e.underruns.load(), e.dropped.load());
        CHECK(maxFill <= 60 + 60 + 25, "buffer runs away (%d ms)", maxFill);
        if (ratio >= 1.0) CHECK(e.underruns.load() <= 1, "dropouts with a fast or equal capture clock (%u)", e.underruns.load());
    }
    // 3. spectra: a 1 kHz tone shows up at 1 kHz
    {
        filt::Engine e;
        std::vector<float> in(R / 2 * 2), out(in.size());
        for (int i = 0; i < R / 2; i++) in[2 * (size_t)i] = in[2 * (size_t)i + 1] = 0.5f * (float)std::sin(2 * 3.14159265 * 1000.0 * i / R);
        e.processBlock(in.data(), out.data(), R / 2);
        std::vector<float> pre(1024), post(1024);
        e.spectra(pre.data(), post.data(), 1024);
        int best = 0; for (int i = 1; i < 1024; i++) if (pre[(size_t)i] > pre[(size_t)best]) best = i;
        const float hz = (best + 0.5f) * (R / 2.f) / 1024;
        std::printf("spectrum: peak at %.0f Hz, %.1f dB\n", hz, pre[(size_t)best]);
        CHECK(std::fabs(hz - 1000) < 30 && std::fabs(pre[(size_t)best] + 6.0f) < 1.5f, "spectrum peak %.0f Hz %.1f dB", hz, pre[(size_t)best]);
    }
    // 4. the settings file: everything written comes back
    {
        filt::AllSettings a;
        a.app.inDevice = "CABLE Output (VB-Audio Virtual Cable)"; a.app.latencyMs = 120; a.app.volume = 0.7f;
        a.cleanup.master = true; a.cleanup.nr = true; a.cleanup.nrStrength = 0.33f; a.cleanup.notchHz = 1234.f;
        a.control.on = true; a.control.sqKind = dect2::actl::SquelchKind::Ctcss; a.control.ctcssHz = 162.2f; a.control.eqDb[3] = -4.5f; a.control.hpSlope = 24;
        const std::string path = (std::filesystem::temp_directory_path() / "filter_test.ini").string();
        CHECK(filt::saveSettings(a, path), "save failed");
        filt::AllSettings b;
        CHECK(filt::loadSettings(b, path), "load failed");
        CHECK(b.app.inDevice == a.app.inDevice && b.app.latencyMs == 120 && std::fabs(b.app.volume - 0.7f) < 1e-6f, "app settings differ");
        CHECK(b.cleanup.master && b.cleanup.nr && std::fabs(b.cleanup.nrStrength - 0.33f) < 1e-6f && std::fabs(b.cleanup.notchHz - 1234.f) < 1e-3f, "cleanup settings differ");
        CHECK(b.control.on && b.control.sqKind == dect2::actl::SquelchKind::Ctcss && std::fabs(b.control.ctcssHz - 162.2f) < 1e-4f && std::fabs(b.control.eqDb[3] + 4.5f) < 1e-6f && b.control.hpSlope == 24, "control settings differ");
        std::filesystem::remove(path);
        std::printf("settings file: round trip ok\n");
    }
    if (fails) { std::printf("engine: %d FAILED\n", fails); return 1; }
    std::printf("engine: all passed\n");
    return 0;
}
