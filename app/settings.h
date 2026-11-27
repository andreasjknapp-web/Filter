// SPDX-License-Identifier: GPL-3.0-or-later
// Filter: the program's settings, kept in a small text file (key = value) between runs.
// Windows: %APPDATA%\Filter\filter.ini, elsewhere: ~/.config/filter/filter.ini.
#pragma once
#include "dect2/audio/audio_cleanup.h"
#include "dect2/audio/audio_control.h"
#include <string>

namespace filt {

struct AppSettings {
    std::string inDevice;      // "" = system default
    std::string outDevice;
    int latencyMs = 80;
    float volume = 1.f;
    bool muted = false;
    bool bypass = false;
    bool autoStart = false;    // start the sound when the program opens
    int winW = 1320, winH = 860;
};

struct AllSettings {
    AppSettings app;
    dect2::AudioCleanupSettings cleanup;
    dect2::actl::AudioControlSettings control;
};

std::string settingsPath();
bool loadSettings(AllSettings& s, const std::string& path);
bool saveSettings(const AllSettings& s, const std::string& path);

}  // namespace filt
