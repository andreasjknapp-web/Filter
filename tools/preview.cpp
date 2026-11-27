// SPDX-License-Identifier: GPL-3.0-or-later
// Filter: draws the user interface into a PNG without a screen (for checking the layout on a build machine).
// A test signal (speech-like sound, noise, a whistle, mains hum) runs through the real filters first, so the spectra are real.
// Usage: filter_preview out.png [width height]
#include "engine.h"
#include "settings.h"
#include "ui.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
#include <random>
#include <vector>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace {

struct Tex { int w = 0, h = 0; std::vector<unsigned char> rgba; };
std::map<ImTextureID, Tex> g_tex;
ImTextureID g_next = 1;

void updateTextures(ImDrawData* dd) {
    if (!dd->Textures) return;
    for (ImTextureData* t : *dd->Textures) {
        if (t->Status == ImTextureStatus_WantCreate || t->Status == ImTextureStatus_WantUpdates) {
            Tex& x = g_tex[t->Status == ImTextureStatus_WantCreate ? g_next : t->GetTexID()];
            if (t->Status == ImTextureStatus_WantCreate) { t->SetTexID(g_next++); }
            x.w = t->Width; x.h = t->Height; x.rgba.resize((size_t)x.w * x.h * 4);
            const unsigned char* src = (const unsigned char*)t->GetPixels();
            for (int i = 0; i < x.w * x.h; i++) {
                if (t->Format == ImTextureFormat_Alpha8) { x.rgba[(size_t)i * 4 + 0] = x.rgba[(size_t)i * 4 + 1] = x.rgba[(size_t)i * 4 + 2] = 255; x.rgba[(size_t)i * 4 + 3] = src[i]; }
                else std::memcpy(&x.rgba[(size_t)i * 4], &src[(size_t)i * 4], 4);
            }
            t->SetStatus(ImTextureStatus_OK);
        } else if (t->Status == ImTextureStatus_WantDestroy) {
            g_tex.erase(t->GetTexID());
            t->SetTexID(ImTextureID_Invalid);
            t->SetStatus(ImTextureStatus_Destroyed);
        }
    }
}

// one triangle, barycentric, with vertex colours and a texture (bilinear), blended over the image
void tri(std::vector<float>& img, int W, int H, const ImDrawVert& a, const ImDrawVert& b, const ImDrawVert& c, const Tex* tx, const ImVec4& clip) {
    const float x0 = std::max({clip.x, 0.f, std::min({a.pos.x, b.pos.x, c.pos.x})}), x1 = std::min({clip.z, (float)W, std::max({a.pos.x, b.pos.x, c.pos.x})});
    const float y0 = std::max({clip.y, 0.f, std::min({a.pos.y, b.pos.y, c.pos.y})}), y1 = std::min({clip.w, (float)H, std::max({a.pos.y, b.pos.y, c.pos.y})});
    if (x1 <= x0 || y1 <= y0) return;
    const float area = (b.pos.x - a.pos.x) * (c.pos.y - a.pos.y) - (b.pos.y - a.pos.y) * (c.pos.x - a.pos.x);
    if (std::fabs(area) < 1e-8f) return;
    auto colf = [](ImU32 u, int k) { return ((u >> (8 * k)) & 0xFF) / 255.f; };
    for (int y = (int)y0; y < (int)std::ceil(y1); y++) {
        for (int x = (int)x0; x < (int)std::ceil(x1); x++) {
            const float px = x + 0.5f, py = y + 0.5f;
            float w0 = ((b.pos.x - px) * (c.pos.y - py) - (b.pos.y - py) * (c.pos.x - px)) / area;
            float w1 = ((c.pos.x - px) * (a.pos.y - py) - (c.pos.y - py) * (a.pos.x - px)) / area;
            float w2 = 1.f - w0 - w1;
            if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;
            float col[4];
            for (int k = 0; k < 4; k++) col[k] = w0 * colf(a.col, k) + w1 * colf(b.col, k) + w2 * colf(c.col, k);
            if (tx && tx->w > 0) {
                const float u = (w0 * a.uv.x + w1 * b.uv.x + w2 * c.uv.x) * tx->w - 0.5f, v = (w0 * a.uv.y + w1 * b.uv.y + w2 * c.uv.y) * tx->h - 0.5f;
                const int iu = (int)std::floor(u), iv = (int)std::floor(v);
                const float fu = u - iu, fv = v - iv;
                float s[4] = {0, 0, 0, 0};
                for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 2; dx++) {
                    const int xx = std::clamp(iu + dx, 0, tx->w - 1), yy = std::clamp(iv + dy, 0, tx->h - 1);
                    const float wgt = (dx ? fu : 1 - fu) * (dy ? fv : 1 - fv);
                    for (int k = 0; k < 4; k++) s[k] += wgt * tx->rgba[((size_t)yy * tx->w + xx) * 4 + k] / 255.f;
                }
                for (int k = 0; k < 4; k++) col[k] *= s[k];
            }
            float* d = &img[((size_t)y * W + x) * 3];
            for (int k = 0; k < 3; k++) d[k] = d[k] * (1 - col[3]) + col[k] * col[3];
        }
    }
}

void render(ImDrawData* dd, std::vector<float>& img, int W, int H) {
    for (int n = 0; n < dd->CmdListsCount; n++) {
        const ImDrawList* cl = dd->CmdLists[n];
        for (const ImDrawCmd& cmd : cl->CmdBuffer) {
            if (cmd.UserCallback) continue;
            auto it = g_tex.find(cmd.GetTexID());
            const Tex* tx = it == g_tex.end() ? nullptr : &it->second;
            for (unsigned i = 0; i + 2 < cmd.ElemCount; i += 3) {
                const ImDrawIdx* idx = &cl->IdxBuffer[(int)(cmd.IdxOffset + i)];
                tri(img, W, H, cl->VtxBuffer[(int)(cmd.VtxOffset + idx[0])], cl->VtxBuffer[(int)(cmd.VtxOffset + idx[1])], cl->VtxBuffer[(int)(cmd.VtxOffset + idx[2])], tx, cmd.ClipRect);
            }
        }
    }
}

// speech-like sound with noise, a whistle at 1234 Hz and 50 Hz hum: what a weak SSB station might sound like
void feedTestSignal(filt::Engine& e, double seconds) {
    const int R = filt::Engine::kRate;
    static std::mt19937 rng(7);
    std::normal_distribution<float> nd(0.f, 1.f);
    std::vector<float> in(960 * 2), out(960 * 2);
    static double ph = 0, pw = 0, t = 0;   // continuous across calls
    for (int blk = 0; blk < (int)(seconds * R / 960); blk++) {
        for (int i = 0; i < 960; i++, t += 1.0 / R) {
            const double f0 = 125 + 25 * std::sin(2 * 3.14159 * 0.6 * t);
            ph += 2 * 3.14159 * f0 / R;
            double v = 0;
            for (int h = 1; h <= 24 && h * f0 < 3400; h++) {
                const double fh = h * f0;
                v += (std::exp(-std::pow((fh - 600) / 250, 2)) + 0.7 * std::exp(-std::pow((fh - 1700) / 350, 2)) + 0.3 * std::exp(-std::pow((fh - 2600) / 300, 2))) * std::sin(h * ph);
            }
            v *= 0.14 * std::max(0.0, std::sin(2 * 3.14159 * 1.6 * t));
            pw += 2 * 3.14159 * 1234.0 / R;
            const double x = v + 0.025 * nd(rng) + 0.03 * std::sin(pw) + 0.01 * std::sin(2 * 3.14159 * 50 * t);
            in[2 * (size_t)i] = in[2 * (size_t)i + 1] = (float)x;
        }
        e.processBlock(in.data(), out.data(), 960);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const char* outPath = argc > 1 ? argv[1] : "preview.png";
    const int W = argc > 3 ? std::atoi(argv[2]) : 1320, H = argc > 3 ? std::atoi(argv[3]) : 860;
    const float dpi = argc > 4 ? (float)std::atof(argv[4]) : 1.f;

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2((float)W, (float)H);
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.DeltaTime = 1.f / 60.f;
    filt::UiFonts fonts = filt::setupUi(dpi);

    filt::AllSettings s;
    s.app.inDevice = "CABLE Output (VB-Audio Virtual Cable)";
    s.app.outDevice = "Lautsprecher (Realtek(R) Audio)";
    s.cleanup.master = true; s.cleanup.nr = true; s.cleanup.nrStrength = 0.6f; if (std::getenv("NO_NR")) s.cleanup.nr = false; s.cleanup.autoNotch = true; s.cleanup.voice = true;
    s.control.on = true; s.control.hp = true; s.control.hpHz = 200.f; s.control.lp = true; s.control.lpHz = 3200.f; s.control.agc = dect2::actl::AgcMode::Slow;

    filt::Engine engine;
    filt::Ui ui(engine, s, fonts);
    ui.applyAll();
    feedTestSignal(engine, 4.0);
    std::printf("notch %.0f Hz, nr %.1f dB\n", engine.cleanupCfg.statNotchHz.load(), engine.cleanupCfg.statNrDb.load());

    for (int f = 0; f < 6; f++) {   // a few frames: auto-sized cards settle, spectra smooth in
        io.MousePos = ImVec2(-1, -1);
        ImGui::NewFrame();
        ui.draw();
        ImGui::Render();
        updateTextures(ImGui::GetDrawData());
        feedTestSignal(engine, 0.05);
        if (std::getenv("DBG")) std::printf("frame %d notch %.0f changed %d\n", f, engine.cleanupCfg.statNotchHz.load(), (int)ui.settingsChanged());
    }
    std::vector<float> img((size_t)W * H * 3, 0.f);
    render(ImGui::GetDrawData(), img, W, H);
    std::vector<unsigned char> px(img.size());
    for (size_t i = 0; i < img.size(); i++) px[i] = (unsigned char)std::clamp(img[i] * 255.f + 0.5f, 0.f, 255.f);
    stbi_write_png(outPath, W, H, 3, px.data(), W * 3);
    std::printf("wrote %s (%dx%d)\n", outPath, W, H);
    ImGui::DestroyContext();
    return 0;
}
