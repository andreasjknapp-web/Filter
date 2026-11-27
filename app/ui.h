// SPDX-License-Identifier: GPL-3.0-or-later
// Filter: the user interface (Dear ImGui). Platform independent: the Windows window (main_win32.cpp) and the preview tool
// (tools/preview.cpp) both call setupUi() once and Ui::draw() every frame.
#pragma once
#include "engine.h"
#include "settings.h"
#include "imgui.h"
#include <string>
#include <vector>

namespace filt {

struct UiFonts {
    ImFont* body = nullptr;
    ImFont* bold = nullptr;
    ImFont* mono = nullptr;
};

// fonts (embedded in the program) and the colour scheme; dpiScale 1.0 = 96 dpi
UiFonts setupUi(float dpiScale);

class Ui {
public:
    Ui(Engine& engine, AllSettings& settings, UiFonts fonts);
    void draw();                      // the whole window, every frame
    void applyAll();                  // pushes every setting to the engine (at start and after loading)
    void startAudio();
    bool settingsChanged() const { return dirty_; }
    void clearChanged() { dirty_ = false; }
    std::string lastError;

private:
    void header();
    void leftPanel(float w, float h);
    void rightPanel(float w, float h);
    void spectrumPlot(float w, float h);
    void meters(float w);
    void statusBox(float w);
    void cleanupCard();
    void controlCard();
    void changed();

    Engine& eng_;
    AllSettings& s_;
    UiFonts f_;
    bool dirty_ = false;
    std::vector<float> pre_, post_, preSm_, postSm_;
};

}  // namespace filt
