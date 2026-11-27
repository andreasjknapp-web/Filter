// SPDX-License-Identifier: GPL-3.0-or-later
// Filter: the user interface (see ui.h).
#include "ui.h"
#include "fonts_embedded.h"
#include "dect2/tones/tones_proto.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace filt {
using namespace dect2::actl;

// ---------------------------------------------------------------- colours and style
namespace col {
constexpr ImU32 rgb(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }
const ImU32 bg = rgb(15, 17, 21), panel = rgb(22, 25, 31), card = rgb(27, 31, 38), cardHi = rgb(33, 38, 47), border = rgb(44, 50, 61);
const ImU32 text = rgb(226, 230, 237), dim = rgb(139, 148, 163), faint = rgb(88, 96, 110);
const ImU32 accent = rgb(56, 189, 172), accentDim = rgb(56, 189, 172, 70), pre = rgb(120, 130, 148), good = rgb(76, 201, 120), warn = rgb(240, 180, 60), bad = rgb(235, 87, 87);
ImVec4 v(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
}  // namespace col

UiFonts setupUi(float dpi) {
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.OversampleH = 2; cfg.OversampleV = 1;
    UiFonts f;
    f.body = io.Fonts->AddFontFromMemoryTTF((void*)kFontInterRegular, (int)kFontInterRegularSize, 15.f, &cfg);
    f.bold = io.Fonts->AddFontFromMemoryTTF((void*)kFontInterSemiBold, (int)kFontInterSemiBoldSize, 15.f, &cfg);
    f.mono = io.Fonts->AddFontFromMemoryTTF((void*)kFontJetBrainsMono, (int)kFontJetBrainsMonoSize, 13.f, &cfg);
    io.FontDefault = f.body;

    ImGuiStyle& st = ImGui::GetStyle();
    st = ImGuiStyle();
    st.WindowPadding = ImVec2(14, 12); st.FramePadding = ImVec2(9, 5); st.ItemSpacing = ImVec2(10, 8); st.ItemInnerSpacing = ImVec2(8, 6);
    st.WindowRounding = 0; st.ChildRounding = 8; st.FrameRounding = 6; st.PopupRounding = 6; st.GrabRounding = 6; st.ScrollbarRounding = 6;
    st.WindowBorderSize = 0; st.ChildBorderSize = 1; st.FrameBorderSize = 0; st.PopupBorderSize = 1;
    st.GrabMinSize = 12; st.ScrollbarSize = 12;
    ImVec4* c = st.Colors;
    c[ImGuiCol_Text] = col::v(col::text); c[ImGuiCol_TextDisabled] = col::v(col::faint);
    c[ImGuiCol_WindowBg] = col::v(col::bg); c[ImGuiCol_ChildBg] = col::v(col::card); c[ImGuiCol_PopupBg] = col::v(col::panel);
    c[ImGuiCol_Border] = col::v(col::border); c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = col::v(col::rgb(37, 42, 52)); c[ImGuiCol_FrameBgHovered] = col::v(col::rgb(45, 51, 63)); c[ImGuiCol_FrameBgActive] = col::v(col::rgb(52, 59, 73));
    c[ImGuiCol_TitleBg] = col::v(col::panel); c[ImGuiCol_TitleBgActive] = col::v(col::panel);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0); c[ImGuiCol_ScrollbarGrab] = col::v(col::border); c[ImGuiCol_ScrollbarGrabHovered] = col::v(col::faint);
    c[ImGuiCol_SliderGrab] = col::v(col::accent); c[ImGuiCol_SliderGrabActive] = col::v(col::rgb(90, 215, 198));
    c[ImGuiCol_CheckMark] = col::v(col::accent);
    c[ImGuiCol_Button] = col::v(col::rgb(40, 46, 57)); c[ImGuiCol_ButtonHovered] = col::v(col::rgb(50, 57, 70)); c[ImGuiCol_ButtonActive] = col::v(col::rgb(60, 68, 83));
    c[ImGuiCol_Header] = col::v(col::rgb(40, 46, 57)); c[ImGuiCol_HeaderHovered] = col::v(col::rgb(50, 57, 70)); c[ImGuiCol_HeaderActive] = col::v(col::rgb(60, 68, 83));
    c[ImGuiCol_Separator] = col::v(col::border); c[ImGuiCol_Tab] = col::v(col::panel);
    st.ScaleAllSizes(dpi);
    st.FontScaleDpi = dpi;
    return f;
}

// ---------------------------------------------------------------- small widgets
namespace {

constexpr float kLabelW = 190.f;

bool toggle(const char* id, bool* v) {
    ImGuiStyle& st = ImGui::GetStyle();
    const float h = ImGui::GetFrameHeight() * 0.78f, w = h * 1.8f;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float dy = (ImGui::GetFrameHeight() - h) * 0.5f;
    ImGui::InvisibleButton(id, ImVec2(w, ImGui::GetFrameHeight()));
    bool clicked = ImGui::IsItemClicked();
    if (clicked) *v = !*v;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool hov = ImGui::IsItemHovered();
    const ImU32 track = *v ? col::accent : (hov ? col::rgb(70, 78, 94) : col::rgb(56, 63, 77));
    dl->AddRectFilled(ImVec2(p.x, p.y + dy), ImVec2(p.x + w, p.y + dy + h), track, h * 0.5f);
    const float r = h * 0.5f - 2.5f, cx = *v ? p.x + w - h * 0.5f : p.x + h * 0.5f;
    dl->AddCircleFilled(ImVec2(cx, p.y + dy + h * 0.5f), r, col::rgb(245, 247, 250));
    (void)st;
    return clicked;
}

void help(const char* text) {
    if (!text) return;
    ImGui::SameLine(0, 6);
    ImGui::PushStyleColor(ImGuiCol_Text, col::faint);
    ImGui::TextUnformatted("(?)");
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26.f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

void label(const char* text) {
    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, col::dim);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    ImGui::SameLine(kLabelW * ImGui::GetStyle().FontScaleDpi);
    ImGui::SetNextItemWidth(-1);
}

bool sliderF(const char* text, const char* id, float* v, float lo, float hi, const char* fmt, ImGuiSliderFlags fl = 0) {
    label(text);
    return ImGui::SliderFloat(id, v, lo, hi, fmt, fl | ImGuiSliderFlags_AlwaysClamp);
}

bool percent(const char* text, const char* id, float* v01) {
    float p = *v01 * 100.f;
    label(text);
    const bool ch = ImGui::SliderFloat(id, &p, 0.f, 100.f, "%.0f %%", ImGuiSliderFlags_AlwaysClamp);
    if (ch) *v01 = p / 100.f;
    return ch;
}

template <class E> bool combo(const char* text, const char* id, E* v, const char* const* names, int n) {
    label(text);
    int i = (int)*v;
    const bool ch = ImGui::Combo(id, &i, names, n);
    if (ch) *v = (E)i;
    return ch;
}

// a section inside a card: switch, name, explanation; the controls below it are greyed out while it is off
bool sectionBegin(const char* id, const char* name, bool* on, const char* helpText, ImFont* bold) {
    ImGui::PushID(id);
    const bool ch = toggle("##on", on);
    ImGui::SameLine(0, 10);
    ImGui::AlignTextToFramePadding();
    ImGui::PushFont(bold, 0.f);
    ImGui::TextUnformatted(name);
    ImGui::PopFont();
    help(helpText);
    ImGui::Indent(ImGui::GetFrameHeight() * 1.8f + 10.f);
    ImGui::BeginDisabled(!*on);
    return ch;
}
void sectionEnd() {
    ImGui::EndDisabled();
    ImGui::Unindent(ImGui::GetFrameHeight() * 1.8f + 10.f);
    ImGui::PopID();
    ImGui::Dummy(ImVec2(0, 2));
}

bool cardBegin(const char* id, const char* title, const char* sub, bool* master, ImFont* bold) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, col::card);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 14));
    ImGui::BeginChild(id, ImVec2(-1, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
    bool ch = false;
    if (master) { ch = toggle("##master", master); ImGui::SameLine(0, 12); }
    ImGui::AlignTextToFramePadding();
    ImGui::PushFont(bold, ImGui::GetStyle().FontSizeBase * 1.25f);
    ImGui::TextUnformatted(title);
    ImGui::PopFont();
    if (sub) {
        ImGui::SameLine(0, 12);
        ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, col::dim);
        ImGui::TextUnformatted(sub);
        ImGui::PopStyleColor();
    }
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, 2));
    if (master) ImGui::BeginDisabled(!*master);
    return ch;
}
void cardEnd(bool hadMaster) {
    if (hadMaster) ImGui::EndDisabled();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

void chip(const char* text, ImU32 c, bool filled) {
    const ImVec2 ts = ImGui::CalcTextSize(text);
    const ImVec2 pad(9, 3), p = ImGui::GetCursorScreenPos();
    const ImVec2 sz(ts.x + pad.x * 2, ts.y + pad.y * 2);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec4 cv = ImGui::ColorConvertU32ToFloat4(c);
    if (filled) dl->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + sz.y), ImGui::ColorConvertFloat4ToU32(ImVec4(cv.x, cv.y, cv.z, 0.18f)), sz.y * 0.5f);
    dl->AddRect(p, ImVec2(p.x + sz.x, p.y + sz.y), ImGui::ColorConvertFloat4ToU32(ImVec4(cv.x, cv.y, cv.z, 0.55f)), sz.y * 0.5f);
    dl->AddText(ImVec2(p.x + pad.x, p.y + pad.y), c, text);
    ImGui::Dummy(sz);
}

const char* kStereoNames[] = {"Stereo", "Mono", "Kanäle tauschen", "Nur links", "Nur rechts"};
const char* kEqNames[] = {"Flach", "Sprache", "Musik", "CW", "Eigene"};
const char* kAgcNames[] = {"Aus", "Schnell", "Langsam"};
const char* kDeemphNames[] = {"Aus", "50 µs (Europa)", "75 µs (USA)"};
const char* kSqNames[] = {"Aus", "Pegel", "Signal/Rauschen", "CTCSS-Ton", "DCS-Code"};
const char* kSlopeNames[] = {"12 dB/Oktave", "24 dB/Oktave"};

}  // namespace

// ---------------------------------------------------------------- the window

Ui::Ui(Engine& engine, AllSettings& settings, UiFonts fonts) : eng_(engine), s_(settings), f_(fonts) {}

void Ui::changed() { dirty_ = true; applyAll(); }

void Ui::applyAll() {
    eng_.cleanupCfg.set(s_.cleanup);
    eng_.controlCfg.set(s_.control);
    eng_.volume.store(s_.app.volume);
    eng_.muted.store(s_.app.muted);
    eng_.bypass.store(s_.app.bypass);
    eng_.setLatencyMs(s_.app.latencyMs);
}

void Ui::startAudio() {
    std::string err;
    if (!eng_.start(s_.app.inDevice, s_.app.outDevice, s_.app.latencyMs, &err)) lastError = err;
    else lastError.clear();
}

void Ui::draw() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("Filter", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar();
    header();
    const float pad = 14.f * ImGui::GetStyle().FontScaleDpi;
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float leftW = std::max(380.f * ImGui::GetStyle().FontScaleDpi, avail.x * 0.42f);
    ImGui::SetCursorPos(ImVec2(pad, ImGui::GetCursorPosY() + pad * 0.5f));
    leftPanel(leftW - pad, avail.y - pad * 1.5f);
    ImGui::SameLine(0, pad);
    rightPanel(avail.x - leftW - pad, avail.y - pad * 1.5f);
    ImGui::End();
}

void Ui::header() {
    const float dpi = ImGui::GetStyle().FontScaleDpi;
    const float h = 64.f * dpi;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos(), w = ImGui::GetContentRegionAvail();
    dl->AddRectFilled(p, ImVec2(p.x + w.x, p.y + h), col::panel);
    dl->AddLine(ImVec2(p.x, p.y + h - 1), ImVec2(p.x + w.x, p.y + h - 1), col::border);

    // logo: a small filter curve
    const float lx = p.x + 18 * dpi, ly = p.y + h * 0.5f;
    dl->AddRectFilled(ImVec2(lx, ly - 15 * dpi), ImVec2(lx + 30 * dpi, ly + 15 * dpi), col::accentDim, 7 * dpi);
    ImVec2 pts[16];
    for (int i = 0; i < 16; i++) { const float t = i / 15.f; pts[i] = ImVec2(lx + 5 * dpi + t * 20 * dpi, ly + 7 * dpi - 14 * dpi * std::exp(-std::pow((t - 0.5f) / 0.22f, 2.f))); }
    dl->AddPolyline(pts, 16, col::accent, 0, 2.2f * dpi);

    ImGui::SetCursorScreenPos(ImVec2(lx + 42 * dpi, p.y + 12 * dpi));
    ImGui::BeginGroup();
    ImGui::PushFont(f_.bold, ImGui::GetStyle().FontSizeBase * 1.3f);
    ImGui::TextUnformatted("Filter");
    ImGui::PopFont();
    ImGui::PushStyleColor(ImGuiCol_Text, col::dim);
    ImGui::TextUnformatted("Klang- und Rauschfilter");
    ImGui::PopStyleColor();
    ImGui::EndGroup();

    const float startW = 110 * dpi, abW = 190 * dpi, volW = 160 * dpi;
    const float volLblW = ImGui::CalcTextSize("Lautstärke").x + 8 * dpi;
    const float y = p.y + (h - ImGui::GetFrameHeight()) * 0.5f;

    // right side: volume, A/B, start
    const float right = p.x + w.x - 18 * dpi;
    float rx = right - startW;
    ImGui::SetCursorScreenPos(ImVec2(rx, y));
    const bool run = eng_.running();
    ImGui::PushStyleColor(ImGuiCol_Button, run ? col::rgb(70, 40, 44) : col::accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, run ? col::rgb(95, 50, 55) : col::rgb(80, 205, 188));
    ImGui::PushStyleColor(ImGuiCol_Text, run ? col::text : col::rgb(10, 24, 22));
    ImGui::PushFont(f_.bold, 0.f);
    if (ImGui::Button(run ? "Stopp" : "Start", ImVec2(startW, 0))) { if (run) eng_.stop(); else startAudio(); }
    ImGui::PopFont();
    ImGui::PopStyleColor(3);

    // A/B: filters on, or the sound straight through
    rx -= abW + 14 * dpi;
    ImGui::SetCursorScreenPos(ImVec2(rx, y));
    {
        const float half = abW * 0.5f;
        bool by = s_.app.bypass;
        for (int i = 0; i < 2; i++) {
            const bool sel = (i == 0) != by;
            ImGui::PushStyleColor(ImGuiCol_Button, sel ? (i == 0 ? col::accent : col::warn) : col::rgb(37, 42, 52));
            ImGui::PushStyleColor(ImGuiCol_Text, sel ? col::rgb(10, 24, 22) : col::dim);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, i == 0 ? 6.f : 6.f);
            if (i == 1) ImGui::SameLine(0, 0);
            if (ImGui::Button(i == 0 ? "Gefiltert##ab" : "Original##ab", ImVec2(half, 0))) { s_.app.bypass = i == 1; changed(); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(i == 0 ? "Der Ton läuft durch die Filter" : "Vergleich: der Ton geht ungefiltert durch");
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(2);
        }
    }
    rx -= 24 * dpi + volW + volLblW;
    ImGui::SetCursorScreenPos(ImVec2(rx, y));
    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, col::dim); ImGui::TextUnformatted("Lautstärke"); ImGui::PopStyleColor();
    ImGui::SameLine(0, 8);
    ImGui::SetNextItemWidth(volW);
    float volPct = s_.app.volume * 100.f;
    if (ImGui::SliderFloat("##vol", &volPct, 0.f, 200.f, s_.app.muted ? "stumm" : "%.0f %%", ImGuiSliderFlags_AlwaysClamp)) { s_.app.volume = volPct / 100.f; changed(); }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) { s_.app.muted = !s_.app.muted; changed(); }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rechtsklick: stumm schalten");

    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
    ImGui::Dummy(ImVec2(0, 0));
}

void Ui::leftPanel(float w, float h) {
    ImGui::BeginChild("##left", ImVec2(w, h), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    const float dpi = ImGui::GetStyle().FontScaleDpi;
    // spectrum card
    ImGui::PushStyleColor(ImGuiCol_ChildBg, col::card);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 14));
    const float specH = std::max(200.f * dpi, h - 490.f * dpi);
    ImGui::BeginChild("##spec", ImVec2(-1, specH), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PushFont(f_.bold, ImGui::GetStyle().FontSizeBase * 1.25f); ImGui::TextUnformatted("Spektrum"); ImGui::PopFont();
    ImGui::SameLine();
    {
        const float lx = ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX();
        const char* l1 = "Vorher"; const char* l2 = "Nachher";
        const float tw = ImGui::CalcTextSize(l1).x + ImGui::CalcTextSize(l2).x + 70 * dpi;
        ImGui::SetCursorPosX(lx - tw);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 q = ImGui::GetCursorScreenPos(); q.y += ImGui::GetFontSize() * 0.55f;
        dl->AddLine(q, ImVec2(q.x + 16 * dpi, q.y), col::pre, 2.f * dpi);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 22 * dpi); ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, col::dim); ImGui::TextUnformatted(l1); ImGui::PopStyleColor();
        ImGui::SameLine(0, 14 * dpi);
        q = ImGui::GetCursorScreenPos(); q.y += ImGui::GetFontSize() * 0.55f;
        dl->AddLine(q, ImVec2(q.x + 16 * dpi, q.y), col::accent, 2.f * dpi);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 22 * dpi);
        ImGui::PushStyleColor(ImGuiCol_Text, col::dim); ImGui::TextUnformatted(l2); ImGui::PopStyleColor();
    }
    spectrumPlot(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y);
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    ImGui::Dummy(ImVec2(0, 4 * dpi));
    meters(w);
    ImGui::Dummy(ImVec2(0, 4 * dpi));
    statusBox(w);
    ImGui::EndChild();
}

void Ui::spectrumPlot(float w, float h) {
    constexpr int kBins = 1024;
    if (pre_.size() != kBins) { pre_.assign(kBins, -120.f); post_ = pre_; preSm_ = pre_; postSm_ = pre_; }
    eng_.spectra(pre_.data(), post_.data(), kBins);
    for (int i = 0; i < kBins; i++) {   // fast up, slow down
        auto sm = [](float& s, float v) { s = v > s ? s + 0.6f * (v - s) : s + 0.15f * (v - s); };
        sm(preSm_[(size_t)i], pre_[(size_t)i]); sm(postSm_[(size_t)i], post_[(size_t)i]);
    }
    const float dpi = ImGui::GetStyle().FontScaleDpi;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float axisW = 34 * dpi, axisH = 18 * dpi;
    const ImVec2 a(p0.x + axisW, p0.y + 4 * dpi), b(p0.x + w, p0.y + h - axisH);
    ImGui::Dummy(ImVec2(w, h));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, col::rgb(19, 22, 27), 6 * dpi);
    const float fLo = 50.f, fHi = 16000.f, dbLo = -100.f, dbHi = 0.f;
    auto fx = [&](float f) { return a.x + (b.x - a.x) * std::log(f / fLo) / std::log(fHi / fLo); };
    auto dy = [&](float db) { return b.y - (b.y - a.y) * (std::clamp(db, dbLo, dbHi) - dbLo) / (dbHi - dbLo); };
    ImGui::PushFont(f_.mono, 0.f);
    for (float db = -80.f; db <= 0.f; db += 20.f) {
        dl->AddLine(ImVec2(a.x, dy(db)), ImVec2(b.x, dy(db)), col::rgb(40, 45, 55));
        char t[16]; std::snprintf(t, sizeof t, "%.0f", db);
        dl->AddText(ImVec2(p0.x, dy(db) - ImGui::GetFontSize() * 0.5f), col::faint, t);
    }
    const float marks[] = {100, 200, 500, 1000, 2000, 5000, 10000};
    const char* names[] = {"100", "200", "500", "1k", "2k", "5k", "10k"};
    for (int i = 0; i < 7; i++) {
        const float x = fx(marks[i]);
        dl->AddLine(ImVec2(x, a.y), ImVec2(x, b.y), col::rgb(40, 45, 55));
        dl->AddText(ImVec2(x - ImGui::CalcTextSize(names[i]).x * 0.5f, b.y + 3 * dpi), col::faint, names[i]);
    }
    dl->AddText(ImVec2(b.x - ImGui::CalcTextSize("Hz").x, b.y + 3 * dpi), col::faint, "Hz");
    ImGui::PopFont();
    // curves: one point per pixel column, the strongest display bin in that column
    const int cols = std::max(2, (int)(b.x - a.x));
    std::vector<ImVec2> lp((size_t)cols), lq((size_t)cols);
    const float binHz = (Engine::kRate * 0.5f) / kBins;
    for (int c = 0; c < cols; c++) {
        const float f0 = fLo * std::pow(fHi / fLo, (float)c / cols), f1 = fLo * std::pow(fHi / fLo, (float)(c + 1) / cols);
        int k0 = std::clamp((int)(f0 / binHz), 0, kBins - 1), k1 = std::clamp((int)(f1 / binHz), k0, kBins - 1);
        float mp = -200.f, mq = -200.f;
        for (int k = k0; k <= k1; k++) { mp = std::max(mp, preSm_[(size_t)k]); mq = std::max(mq, postSm_[(size_t)k]); }
        lp[(size_t)c] = ImVec2(a.x + c, dy(mp)); lq[(size_t)c] = ImVec2(a.x + c, dy(mq));
    }
    dl->PushClipRect(a, b, true);
    for (int c = 0; c + 1 < cols; c++) {   // soft fill under the filtered curve
        dl->AddRectFilledMultiColor(ImVec2(lq[(size_t)c].x, lq[(size_t)c].y), ImVec2(lq[(size_t)c].x + 1.f, b.y), col::rgb(56, 189, 172, 60), col::rgb(56, 189, 172, 60), col::rgb(56, 189, 172, 4), col::rgb(56, 189, 172, 4));
    }
    dl->AddPolyline(lp.data(), cols, col::pre, 0, 1.4f * dpi);
    dl->AddPolyline(lq.data(), cols, col::accent, 0, 1.8f * dpi);
    dl->PopClipRect();
    if (!eng_.running() && eng_.inPeakDb.load() < -110.f) {
        const char* t = "Kein Ton – oben auf „Start“ drücken";
        const ImVec2 ts = ImGui::CalcTextSize(t);
        dl->AddText(ImVec2((a.x + b.x - ts.x) * 0.5f, (a.y + b.y - ts.y) * 0.5f), col::dim, t);
    }
}

void Ui::meters(float w) {
    const float dpi = ImGui::GetStyle().FontScaleDpi;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, col::card);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 12));
    ImGui::BeginChild("##meters", ImVec2(w, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
    auto bar = [&](const char* name, float peakDb, float rmsDb) {
        ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, col::dim); ImGui::TextUnformatted(name); ImGui::PopStyleColor();
        ImGui::SameLine(80 * dpi);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float bw = ImGui::GetContentRegionAvail().x - 70 * dpi, bh = 10 * dpi, yo = (ImGui::GetFrameHeight() - bh) * 0.5f;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 a(p.x, p.y + yo), b(p.x + bw, p.y + yo + bh);
        dl->AddRectFilled(a, b, col::rgb(37, 42, 52), bh * 0.5f);
        auto px = [&](float db) { return a.x + bw * (std::clamp(db, -60.f, 0.f) + 60.f) / 60.f; };
        const float r = px(rmsDb);
        if (r > a.x + 1) {
            const ImU32 c = rmsDb > -6 ? col::bad : rmsDb > -18 ? col::warn : col::good;
            dl->AddRectFilled(a, ImVec2(r, b.y), c, bh * 0.5f);
        }
        const float pk = px(peakDb);
        dl->AddRectFilled(ImVec2(pk - 1.5f * dpi, a.y - 2 * dpi), ImVec2(pk + 1.5f * dpi, b.y + 2 * dpi), peakDb > -1 ? col::bad : col::text);
        ImGui::Dummy(ImVec2(bw, ImGui::GetFrameHeight()));
        ImGui::SameLine();
        ImGui::PushFont(f_.mono, 0.f);
        char t[24]; std::snprintf(t, sizeof t, peakDb <= -119 ? "  –" : "%5.1f dB", peakDb);
        ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(t);
        ImGui::PopFont();
    };
    bar("Eingang", eng_.inPeakDb.load(), eng_.inRmsDb.load());
    bar("Ausgang", eng_.outPeakDb.load(), eng_.outRmsDb.load());
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

void Ui::statusBox(float w) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, col::card);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 12));
    ImGui::BeginChild("##status", ImVec2(w, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PushFont(f_.bold, 0.f); ImGui::TextUnformatted("Audio"); ImGui::PopFont();
    char t[96];
    {
        auto devCombo = [&](const char* lbl, const char* id, std::string& sel, const std::vector<DeviceInfo>& list, const char* tip) {
            label(lbl);
            const std::string shown = sel.empty() ? "Systemstandard" : sel;
            bool ch = false;
            if (ImGui::BeginCombo(id, shown.c_str(), ImGuiComboFlags_HeightLarge)) {
                if (ImGui::Selectable("Systemstandard", sel.empty())) { sel.clear(); ch = true; }
                for (const auto& d : list) {
                    const std::string n = d.isDefault ? d.name + "  (Standard)" : d.name;
                    if (ImGui::Selectable(n.c_str(), sel == d.name)) { sel = d.name; ch = true; }
                }
                if (list.empty()) { ImGui::BeginDisabled(); ImGui::Selectable("keine Geräte gefunden"); ImGui::EndDisabled(); }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip);
            return ch;
        };
        bool devCh = devCombo("Eingang", "##in", s_.app.inDevice, eng_.captureDevices(),
                              "Woher der Ton kommt: z. B. das virtuelle Audiokabel, auf das dein SDR-Programm ausgibt, oder Line-In.");
        devCh |= devCombo("Ausgang", "##out", s_.app.outDevice, eng_.playbackDevices(), "Wohin der gefilterte Ton geht: Lautsprecher oder Kopfhörer.");
        if (devCh) { dirty_ = true; if (eng_.running()) startAudio(); }
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + kLabelW * ImGui::GetStyle().FontScaleDpi);
        if (ImGui::Button("Geräte neu suchen")) eng_.refreshDevices();
        ImGui::Dummy(ImVec2(0, 2));
    }
    const bool run = eng_.running();
    chip(run ? "Läuft" : "Gestoppt", run ? col::good : col::dim, run);
    ImGui::SameLine();
    if (s_.app.bypass) { chip("Original (ungefiltert)", col::warn, true); ImGui::SameLine(); }
    if (s_.control.on && s_.control.sqKind != SquelchKind::Off) {
        const bool open = eng_.controlCfg.statSqOpen.load();
        chip(open ? "Squelch offen" : "Squelch zu", open ? col::good : col::dim, open);
        ImGui::SameLine();
    }
    if (s_.cleanup.master && s_.cleanup.gate) {
        const bool open = eng_.gateOpen();
        chip(open ? "Rauschsperre offen" : "Rauschsperre zu", open ? col::good : col::dim, open);
        ImGui::SameLine();
    }
    ImGui::NewLine();
    if (s_.cleanup.master && s_.cleanup.nr) {
        std::snprintf(t, sizeof t, "Rauschminderung %.0f dB", eng_.cleanupCfg.statNrDb.load());
        chip(t, col::accent, false); ImGui::SameLine();
    }
    const float n1 = s_.cleanup.master && s_.cleanup.autoNotch ? eng_.cleanupCfg.statNotchHz.load() : 0.f;
    const float n2 = s_.control.on && s_.control.autoNotch ? eng_.controlCfg.statNotchHz.load() : 0.f;
    if (n1 > 0 || n2 > 0) { std::snprintf(t, sizeof t, "Pfeifton entfernt bei %.0f Hz", n1 > 0 ? n1 : n2); chip(t, col::accent, false); ImGui::SameLine(); }
    if (s_.control.on && s_.control.agc != AgcMode::Off) { std::snprintf(t, sizeof t, "AGC %+.0f dB", eng_.controlCfg.statAgcDb.load()); chip(t, col::accent, false); ImGui::SameLine(); }
    ImGui::NewLine();
    ImGui::PushStyleColor(ImGuiCol_Text, col::dim);
    ImGui::PushFont(f_.mono, 0.f);
    std::snprintf(t, sizeof t, "Puffer %d ms  ·  Aussetzer %u  ·  48 kHz", eng_.fillMs.load(), eng_.underruns.load());
    ImGui::TextUnformatted(t);
    ImGui::PopFont();
    ImGui::PopStyleColor();
    label("Verzögerung");
    int lat = s_.app.latencyMs;
    if (ImGui::SliderInt("##lat", &lat, 20, 300, "%d ms", ImGuiSliderFlags_AlwaysClamp)) { s_.app.latencyMs = lat; changed(); }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Wie viel Ton zwischen Eingang und Ausgang gepuffert wird.\nKleiner = direkter, größer = sicherer gegen Aussetzer.");
    ImGui::Dummy(ImVec2(0, 0));
    if (toggle("##autostart", &s_.app.autoStart)) dirty_ = true;
    ImGui::SameLine(0, 10); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("Beim Programmstart automatisch starten");
    if (!lastError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, col::bad);
        ImGui::TextWrapped("Fehler: %s", lastError.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

void Ui::rightPanel(float w, float h) {
    ImGui::BeginChild("##right", ImVec2(w, h), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    cleanupCard();
    ImGui::Dummy(ImVec2(0, 6));
    controlCard();
    ImGui::Dummy(ImVec2(0, 10));
    ImGui::PushStyleColor(ImGuiCol_Text, col::faint);
    ImGui::TextWrapped("Filter nutzt die Klang- und Rauschfilter aus OnAir (github.com/adswill/OnAir, GPLv3) mit Fehlerbehebungen, "
                       "dazu RNNoise (Xiph.Org, BSD), Dear ImGui (MIT) und miniaudio (MIT-0).");
    ImGui::PopStyleColor();
    ImGui::EndChild();
}

void Ui::cleanupCard() {
    auto& c = s_.cleanup;
    bool ch = cardBegin("##cleanup", "Klangbereinigung", "Rauschen, Pfeiftöne, Pegel", &c.master, f_.bold);
    ch |= sectionBegin("nr", "Rauschminderung", &c.nr, "Lernt das gleichmäßige Grundrauschen und senkt es ab, ohne das typische Blubbern. "
                       "Stärke: 6 bis 28 dB Absenkung.", f_.bold);
    ch |= percent("Stärke", "##nrs", &c.nrStrength);
    sectionEnd();
    ch |= sectionBegin("ki", "KI-Rauschentferner", &c.neural, "RNNoise, ein kleines neuronales Netz: entfernt Rauschen aus Sprache. "
                       "Nur für Sprache – nicht für Musik, CW oder Daten. Verzögert um ca. 20 ms.", f_.bold);
    ch |= percent("Stärke", "##kis", &c.neuralStrength);
    sectionEnd();
    ch |= sectionBegin("an", "Automatische Kerbe", &c.autoNotch, "Findet bis zu 4 gleichmäßige Pfeiftöne und schneidet sie heraus. "
                       "Ein Ton muss ca. 0,25 s stehen, damit Sprache unberührt bleibt.", f_.bold);
    sectionEnd();
    ch |= sectionBegin("mn", "Manuelle Kerbe", &c.notch, "Schneidet eine feste Frequenz heraus, z. B. einen bekannten Störton.", f_.bold);
    ch |= sliderF("Frequenz", "##mnf", &c.notchHz, 100.f, 5000.f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
    ch |= percent("Breite", "##mnw", &c.notchWidth);
    sectionEnd();
    ch |= sectionBegin("vo", "Sprach-EQ", &c.voice, "Hebt den Sprachbereich an und nimmt Dröhnen weg: Sprache wird verständlicher.", f_.bold);
    ch |= percent("Menge", "##voa", &c.voiceAmount);
    sectionEnd();
    ch |= sectionBegin("de", "De-Esser", &c.deess, "Dämpft scharfe Zischlaute (s, sch).", f_.bold);
    ch |= percent("Menge", "##dea", &c.deessAmount);
    sectionEnd();
    ch |= sectionBegin("ga", "Rauschsperre", &c.gate, "Schaltet stumm, solange nur Rauschen kommt: der Pegel muss so viel über dem Rauschboden liegen.", f_.bold);
    ch |= sliderF("Abstand", "##gao", &c.gateOffsetDb, 3.f, 24.f, "%.0f dB");
    sectionEnd();
    ch |= sectionBegin("le", "Pegelausgleich", &c.level, "Hält die Lautstärke gleichmäßig. Ein Begrenzer am Ende verhindert Übersteuern.", f_.bold);
    ch |= sliderF("Zielpegel", "##let", &c.levelTargetDb, -30.f, -10.f, "%.0f dBFS");
    ch |= percent("Menge", "##lea", &c.levelAmount);
    label("Pausen");
    if (toggle("##leh", &c.levelHold)) ch = true;
    ImGui::SameLine(0, 10); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("Rauschen in Sprechpausen nicht hochziehen");
    sectionEnd();
    cardEnd(true);
    if (ch) changed();
}

void Ui::controlCard() {
    auto& k = s_.control;
    bool ch = cardBegin("##control", "Filterkette", "Filter, Squelch, AGC, Klarifier", &k.on, f_.bold);
    ch |= combo("Kanäle", "##st", &k.stereo, kStereoNames, 5);
    ImGui::Dummy(ImVec2(0, 2));

    ch |= sectionBegin("hp", "Hochpass", &k.hp, "Nimmt tiefe Töne weg (Brummen, Rumpeln).", f_.bold);
    ch |= sliderF("Grenze", "##hpf", &k.hpHz, 20.f, 2000.f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
    { int i = k.hpSlope == 24; label("Steilheit"); if (ImGui::Combo("##hps", &i, kSlopeNames, 2)) { k.hpSlope = i ? 24 : 12; ch = true; } }
    sectionEnd();
    ch |= sectionBegin("lp", "Tiefpass", &k.lp, "Nimmt hohe Töne weg (Zischen, Rauschen über dem Sprachband).", f_.bold);
    ch |= sliderF("Grenze", "##lpf", &k.lpHz, 500.f, 15000.f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
    { int i = k.lpSlope == 24; label("Steilheit"); if (ImGui::Combo("##lps", &i, kSlopeNames, 2)) { k.lpSlope = i ? 24 : 12; ch = true; } }
    sectionEnd();
    ch |= sectionBegin("no", "Kerbe", &k.notch, "Schneidet eine feste Frequenz heraus. Güte: je höher, desto schmaler.", f_.bold);
    ch |= sliderF("Frequenz", "##nof", &k.notchHz, 100.f, 5000.f, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
    ch |= sliderF("Güte", "##noq", &k.notchQ, 2.f, 50.f, "%.0f", ImGuiSliderFlags_Logarithmic);
    sectionEnd();
    ch |= sectionBegin("an", "Automatische Kerbe", &k.autoNotch, "Wie in der Klangbereinigung: entfernt gleichmäßige Pfeiftöne, lässt Sprache in Ruhe.", f_.bold);
    sectionEnd();
    ch |= sectionBegin("eq", "Equalizer", &k.eq, "5 Bänder: 120 Hz, 400 Hz, 1 kHz, 2,5 kHz, 6 kHz.", f_.bold);
    if (combo("Vorlage", "##eqp", &k.eqPreset, kEqNames, 5)) { if (k.eqPreset != EqPreset::Custom) eqPresetGains(k.eqPreset, k.eqDb); ch = true; }
    {
        const char* bands[] = {"120 Hz", "400 Hz", "1 kHz", "2,5 kHz", "6 kHz"};
        for (int i = 0; i < kEqBands; i++) {
            char id[16]; std::snprintf(id, sizeof id, "##eq%d", i);
            if (sliderF(bands[i], id, &k.eqDb[i], -12.f, 12.f, "%+.1f dB")) { k.eqPreset = EqPreset::Custom; ch = true; }
        }
    }
    sectionEnd();
    {
        bool on = k.deemph != Deemph::Off;
        ch |= sectionBegin("dm", "De-Emphasis", &on, "Für UKW-Rundfunk: senkt die beim Senden angehobenen Höhen wieder ab.", f_.bold);
        if (on && k.deemph == Deemph::Off) { k.deemph = Deemph::Us50; ch = true; }
        if (!on && k.deemph != Deemph::Off) { k.deemph = Deemph::Off; ch = true; }
        int i = std::max(0, (int)k.deemph - 1);
        const char* n[] = {kDeemphNames[1], kDeemphNames[2]};
        label("Zeitkonstante");
        if (ImGui::Combo("##dmt", &i, n, 2)) { k.deemph = (Deemph)(i + 1); ch = true; }
        sectionEnd();
    }
    {
        bool on = k.agc != AgcMode::Off;
        ch |= sectionBegin("agc", "AGC", &on, "Automatische Lautstärkeregelung. Zieht das Rauschen in Sprechpausen nicht hoch.", f_.bold);
        if (on && k.agc == AgcMode::Off) { k.agc = AgcMode::Slow; ch = true; }
        if (!on && k.agc != AgcMode::Off) { k.agc = AgcMode::Off; ch = true; }
        int i = std::max(0, (int)k.agc - 1);
        const char* n[] = {kAgcNames[1], kAgcNames[2]};
        label("Regelung");
        if (ImGui::Combo("##agm", &i, n, 2)) { k.agc = (AgcMode)(i + 1); ch = true; }
        ch |= sliderF("Zielpegel", "##agt", &k.agcTargetDb, -30.f, -10.f, "%.0f dBFS");
        sectionEnd();
    }
    {
        bool on = k.shiftHz != 0.f || k.cwToneHz != 0.f;
        static float lastShift = 100.f;
        ch |= sectionBegin("cl", "Klarifier / CW-Tonhöhe", &on, "Verschiebt die Tonhöhe: bei SSB, wenn die Stimme zu hoch oder zu tief klingt; "
                           "bei CW stellt die Tonhöhe den Pfeifton auf die gewünschte Höhe (Ausgang des Empfängers: 700 Hz).", f_.bold);
        if (on && k.shiftHz == 0.f && k.cwToneHz == 0.f) { k.shiftHz = lastShift; ch = true; }
        if (!on && (k.shiftHz != 0.f || k.cwToneHz != 0.f)) { if (k.shiftHz != 0.f) lastShift = k.shiftHz; k.shiftHz = 0.f; k.cwToneHz = 0.f; ch = true; }
        ch |= sliderF("Verschiebung", "##sh", &k.shiftHz, -1000.f, 1000.f, "%+.0f Hz");
        label("CW-Tonhöhe");
        if (ImGui::SliderFloat("##cw", &k.cwToneHz, 0.f, 1200.f, k.cwToneHz == 0.f ? "aus" : "%.0f Hz", ImGuiSliderFlags_AlwaysClamp)) ch = true;
        sectionEnd();
    }
    {
        bool on = k.sqKind != SquelchKind::Off;
        static SquelchKind lastKind = SquelchKind::Snr;
        ch |= sectionBegin("sq", "Squelch", &on, "Schaltet stumm, wenn kein Signal da ist. Pegel: nach Lautstärke. Signal/Rauschen: nach Sprachqualität. "
                           "CTCSS/DCS: nur bei Aussendungen mit diesem Unterton bzw. Code.", f_.bold);
        if (on && k.sqKind == SquelchKind::Off) { k.sqKind = lastKind; ch = true; }
        if (!on && k.sqKind != SquelchKind::Off) { lastKind = k.sqKind; k.sqKind = SquelchKind::Off; ch = true; }
        int i = std::max(0, (int)k.sqKind - 1);
        const char* n[] = {kSqNames[1], kSqNames[2], kSqNames[3], kSqNames[4]};
        label("Art");
        if (ImGui::Combo("##sqk", &i, n, 4)) { k.sqKind = (SquelchKind)(i + 1); ch = true; }
        if (k.sqKind == SquelchKind::Level || (k.sqKind == SquelchKind::Off && lastKind == SquelchKind::Level))
            ch |= sliderF("Schwelle", "##sqo", &k.sqOpenDb, -90.f, -10.f, "%.0f dBFS");
        else if (k.sqKind == SquelchKind::Snr || (k.sqKind == SquelchKind::Off && lastKind == SquelchKind::Snr))
            ch |= sliderF("Schwelle", "##sqs", &k.sqOpenDb, 0.f, 30.f, "%.0f dB");
        else if (k.sqKind == SquelchKind::Ctcss) {
            label("CTCSS-Ton");
            char cur[24]; std::snprintf(cur, sizeof cur, k.ctcssHz > 0 ? "%.1f Hz" : "wählen", k.ctcssHz);
            if (ImGui::BeginCombo("##ctc", cur)) {
                for (int t = 0; t < 50; t++) {
                    char nm[24]; std::snprintf(nm, sizeof nm, "%.1f Hz", kCtcssHz[t]);
                    if (ImGui::Selectable(nm, std::fabs(k.ctcssHz - kCtcssHz[t]) < 0.05f)) { k.ctcssHz = kCtcssHz[t]; ch = true; }
                }
                ImGui::EndCombo();
            }
        } else if (k.sqKind == SquelchKind::Dcs) {
            label("DCS-Code");
            char buf[8]; std::snprintf(buf, sizeof buf, "%03d", k.dcsCode);
            if (ImGui::InputText("##dcs", buf, sizeof buf, ImGuiInputTextFlags_CharsDecimal)) {
                int v = std::atoi(buf);
                bool octal = true; for (char* q = buf; *q; q++) if (*q > '7') octal = false;
                if (octal && v >= 0 && v <= 777) { k.dcsCode = v; ch = true; }
            }
            if (!dect2::tones::dcsStandard(k.dcsCode)) { ImGui::SameLine(); ImGui::TextColored(col::v(col::warn), "kein Standardcode"); }
        }
        if (k.sqKind == SquelchKind::Level || k.sqKind == SquelchKind::Snr) ch |= sliderF("Hysterese", "##sqh", &k.sqHystDb, 0.f, 12.f, "%.0f dB");
        ch |= sliderF("Nachlauf", "##sqg", &k.sqHangMs, 0.f, 2000.f, "%.0f ms");
        ch |= sliderF("Ende abschneiden", "##sqt", &k.sqTailMs, 0.f, 400.f, k.sqTailMs == 0.f ? "aus" : "%.0f ms");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Der Ton läuft so viel später, damit das Rauschen am Ende einer Aussendung\nabgeschnitten wird, bevor man es hört.");
        sectionEnd();
    }
    cardEnd(true);
    if (ch) changed();
}

}  // namespace filt
