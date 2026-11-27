// SPDX-License-Identifier: GPL-3.0-or-later
// Filter: reading and writing the settings file (see settings.h).
#include "settings.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <vector>

namespace filt {
namespace {

// One line of the file: a key and how to read / write the value it stands for.
struct Field {
    std::string key;
    std::function<std::string()> get;
    std::function<void(const std::string&)> set;
};

Field fb(const char* k, bool& v) { return {k, [&v] { return std::string(v ? "1" : "0"); }, [&v](const std::string& s) { v = s == "1" || s == "true"; }}; }
Field fi(const char* k, int& v, int lo, int hi) {
    return {k, [&v] { return std::to_string(v); }, [&v, lo, hi](const std::string& s) { try { v = std::clamp(std::stoi(s), lo, hi); } catch (...) {} }};
}
Field ff(const char* k, float& v, float lo, float hi) {
    return {k, [&v] { std::ostringstream o; o << v; return o.str(); }, [&v, lo, hi](const std::string& s) { try { v = std::clamp(std::stof(s), lo, hi); } catch (...) {} }};
}
Field fs(const char* k, std::string& v) { return {k, [&v] { return v; }, [&v](const std::string& s) { v = s; }}; }
template <class E> Field fe(const char* k, E& v, int count) {
    return {k, [&v] { return std::to_string((int)v); }, [&v, count](const std::string& s) { try { const int i = std::stoi(s); if (i >= 0 && i < count) v = (E)i; } catch (...) {} }};
}

std::vector<Field> fields(AllSettings& s) {
    using namespace dect2::actl;
    auto& a = s.app; auto& c = s.cleanup; auto& k = s.control;
    std::vector<Field> f = {
        fs("app.in", a.inDevice), fs("app.out", a.outDevice), fi("app.latency_ms", a.latencyMs, 10, 1000),
        ff("app.volume", a.volume, 0.f, 2.f), fb("app.muted", a.muted), fb("app.bypass", a.bypass), fb("app.autostart", a.autoStart),
        fi("app.win_w", a.winW, 640, 8000), fi("app.win_h", a.winH, 480, 8000),

        fb("cleanup.on", c.master),
        fb("cleanup.nr", c.nr), ff("cleanup.nr_strength", c.nrStrength, 0.f, 1.f),
        fb("cleanup.neural", c.neural), ff("cleanup.neural_strength", c.neuralStrength, 0.f, 1.f),
        fb("cleanup.auto_notch", c.autoNotch),
        fb("cleanup.notch", c.notch), ff("cleanup.notch_hz", c.notchHz, 50.f, 20000.f), ff("cleanup.notch_width", c.notchWidth, 0.f, 1.f),
        fb("cleanup.level", c.level), ff("cleanup.level_target_db", c.levelTargetDb, -40.f, -6.f), ff("cleanup.level_amount", c.levelAmount, 0.f, 1.f),
        fb("cleanup.level_hold", c.levelHold),
        fb("cleanup.gate", c.gate), ff("cleanup.gate_offset_db", c.gateOffsetDb, 0.f, 30.f),
        fb("cleanup.voice", c.voice), ff("cleanup.voice_amount", c.voiceAmount, 0.f, 1.f),
        fb("cleanup.deess", c.deess), ff("cleanup.deess_amount", c.deessAmount, 0.f, 1.f),

        fb("control.on", k.on), fe("control.stereo", k.stereo, 5),
        fb("control.hp", k.hp), ff("control.hp_hz", k.hpHz, 20.f, 5000.f), fi("control.hp_slope", k.hpSlope, 12, 24),
        fb("control.lp", k.lp), ff("control.lp_hz", k.lpHz, 300.f, 20000.f), fi("control.lp_slope", k.lpSlope, 12, 24),
        fb("control.eq", k.eq), fe("control.eq_preset", k.eqPreset, (int)EqPreset::Count),
        fb("control.notch", k.notch), ff("control.notch_hz", k.notchHz, 50.f, 20000.f), ff("control.notch_q", k.notchQ, 1.f, 100.f),
        fb("control.auto_notch", k.autoNotch), fe("control.deemph", k.deemph, 3),
        fe("control.agc", k.agc, 3), ff("control.agc_target_db", k.agcTargetDb, -40.f, -6.f),
        ff("control.shift_hz", k.shiftHz, -1000.f, 1000.f), ff("control.cw_tone_hz", k.cwToneHz, 0.f, 1500.f),
        fe("control.sq_kind", k.sqKind, 5), ff("control.sq_open_db", k.sqOpenDb, -100.f, 40.f), ff("control.sq_hyst_db", k.sqHystDb, 0.f, 20.f),
        ff("control.sq_hang_ms", k.sqHangMs, 0.f, 3000.f), ff("control.sq_tail_ms", k.sqTailMs, 0.f, 400.f),
        ff("control.ctcss_hz", k.ctcssHz, 0.f, 300.f), fi("control.dcs_code", k.dcsCode, 0, 777),
    };
    for (int i = 0; i < dect2::actl::kEqBands; i++) {
        static const char* keys[] = {"control.eq_db0", "control.eq_db1", "control.eq_db2", "control.eq_db3", "control.eq_db4"};
        f.push_back(ff(keys[i], k.eqDb[i], -18.f, 18.f));
    }
    return f;
}

}  // namespace

std::string settingsPath() {
    namespace fsys = std::filesystem;
    fsys::path dir;
#ifdef _WIN32
    if (const char* ad = std::getenv("APPDATA")) dir = fsys::path(ad) / "Filter";
#else
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME")) dir = fsys::path(xdg) / "filter";
    else if (const char* home = std::getenv("HOME")) dir = fsys::path(home) / ".config" / "filter";
#endif
    if (dir.empty()) dir = fsys::current_path();
    return (dir / "filter.ini").string();
}

bool loadSettings(AllSettings& s, const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::map<std::string, std::string> kv;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        auto trim = [](std::string t) { const size_t a = t.find_first_not_of(" \t"), b = t.find_last_not_of(" \t"); return a == std::string::npos ? std::string() : t.substr(a, b - a + 1); };
        kv[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    for (auto& f : fields(s)) { auto it = kv.find(f.key); if (it != kv.end()) f.set(it->second); }
    return true;
}

bool saveSettings(const AllSettings& s, const std::string& path) {
    namespace fsys = std::filesystem;
    std::error_code ec;
    fsys::create_directories(fsys::path(path).parent_path(), ec);
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;
    out << "# Filter - Einstellungen (wird beim Beenden geschrieben)\n";
    AllSettings copy = s;
    for (auto& f : fields(copy)) out << f.key << " = " << f.get() << "\n";
    return (bool)out;
}

}  // namespace filt
