// tools/opents4_ui_viewer/main.cpp
//
// Native SDL3 viewer loading REAL Maxis UI assets directly from the user's
// own UI.package (--ui-pkg <path>). Displays decoded Scaleform GFX metadata
// on stdout and renders real DDS/ATI2/RGBA sprite sheets in a resizable window.
// Controls:
//   Left / Right : previous / next UI texture
//   --summary    : headless verify all GFX & DDS entries in UI.package and exit
//   Esc / Q      : quit

#include "assets/dbpf.hpp"
#include "assets/dds.hpp"
#include "assets/gfx.hpp"
#include "gfx/gfx_movie.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    std::string ui_pkg_path;
    bool summary_only = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--ui-pkg" && i + 1 < argc) {
            ui_pkg_path = argv[++i];
        } else if (arg == "--summary") {
            summary_only = true;
        }
    }

    if (ui_pkg_path.empty()) {
        std::cerr << "Usage: " << argv[0] << " --ui-pkg <.../Data/Client/UI.package> [--summary]\n";
        return 1;
    }

    opents4::assets::DbpfPackage pkg;
    std::string err;
    if (!pkg.open(ui_pkg_path, err)) {
        std::cerr << "Failed opening UI.package: " << err << '\n';
        return 2;
    }

    std::vector<const opents4::assets::DbpfEntry*> dds_entries;
    std::vector<const opents4::assets::DbpfEntry*> gfx_entries;
    for (const auto& e : pkg.entries()) {
        if (e.key.type == opents4::assets::kResourceTypeDds) dds_entries.push_back(&e);
        else if (e.key.type == opents4::assets::kResourceTypeGfx) gfx_entries.push_back(&e);
    }

    size_t gfx_ok = 0;
    size_t gfx_fail = 0;
    size_t total_syms = 0, total_ext_imgs = 0, total_sub_imgs = 0, total_abc = 0;
    for (const auto* e : gfx_entries) {
        std::vector<uint8_t> raw;
        opents4::gfx::GfxMovie gm;
        std::string ge;
        if (pkg.read_entry(*e, raw, ge) && opents4::gfx::parse_gfx_movie(raw, gm, ge)) {
            ++gfx_ok;
            total_syms += gm.symbols.size();
            total_ext_imgs += gm.external_images.size();
            total_sub_imgs += gm.sub_images.size();
            total_abc += gm.abc_blocks.size();
        } else {
            ++gfx_fail;
        }
    }

    size_t dds_ok = 0;
    size_t dds_fail = 0;
    for (const auto* e : dds_entries) {
        std::vector<uint8_t> raw;
        std::vector<uint8_t> rgba;
        opents4::assets::DdsHeader dh;
        std::string de;
        if (pkg.read_entry(*e, raw, de) && opents4::assets::decode_dds_rgba(raw, dh, rgba, de)) {
            ++dds_ok;
        } else {
            ++dds_fail;
        }
    }

    std::cout << "UI.package: " << pkg.entries().size() << " total entries\n"
              << "  Scaleform GFX movies:  " << gfx_ok << " ok, " << gfx_fail << " failed\n"
              << "    AS3 SymbolClass:     " << total_syms << "\n"
              << "    DefineExternalImg2:  " << total_ext_imgs << "\n"
              << "    DefineSubImage UV:   " << total_sub_imgs << "\n"
              << "    DoABC2 bytecode:     " << total_abc << "\n"
              << "  DDS textures decoded:  " << dds_ok << " ok, " << dds_fail << " failed\n";

    if (summary_only || dds_entries.empty()) {
        return (gfx_fail == 0 && dds_fail == 0) ? 0 : 3;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 4;
    }

    SDL_Window* window = SDL_CreateWindow("OpenTS4 Real UI.package Viewer (SDL3)", 1024, 768, SDL_WINDOW_RESIZABLE);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!window || !renderer) {
        std::cerr << "SDL window/renderer creation failed: " << SDL_GetError() << '\n';
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 4;
    }

    size_t index = 0;
    SDL_Texture* tex = nullptr;
    opents4::assets::DdsHeader active_hdr{};

    auto load_current = [&]() {
        if (tex) {
            SDL_DestroyTexture(tex);
            tex = nullptr;
        }
        std::vector<uint8_t> raw;
        std::vector<uint8_t> rgba;
        std::string le;
        if (pkg.read_entry(*dds_entries[index], raw, le) &&
            opents4::assets::decode_dds_rgba(raw, active_hdr, rgba, le)) {
            tex = SDL_CreateTexture(
                renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                static_cast<int>(active_hdr.width), static_cast<int>(active_hdr.height)
            );
            if (tex) {
                SDL_UpdateTexture(tex, nullptr, rgba.data(), static_cast<int>(active_hdr.width * 4));
                SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
            }
            std::cout << "[" << (index + 1) << "/" << dds_entries.size() << "] "
                      << active_hdr.width << "x" << active_hdr.height
                      << " fourcc='" << active_hdr.fourcc << "' bpp=" << active_hdr.rgb_bit_count << '\n';
        }
    };

    load_current();
    bool running = true;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.key == SDLK_ESCAPE || ev.key.key == SDLK_Q) {
                    running = false;
                } else if (ev.key.key == SDLK_RIGHT) {
                    index = (index + 1) % dds_entries.size();
                    load_current();
                } else if (ev.key.key == SDLK_LEFT) {
                    index = (index == 0) ? dds_entries.size() - 1 : index - 1;
                    load_current();
                }
            }
        }

        SDL_SetRenderDrawColor(renderer, 26, 30, 38, 255);
        SDL_RenderClear(renderer);
        if (tex) {
            int rw = 1024, rh = 768;
            SDL_GetRenderOutputSize(renderer, &rw, &rh);
            SDL_FRect dst{0.0f, 0.0f, static_cast<float>(rw), static_cast<float>(rh)};
            SDL_RenderTexture(renderer, tex, nullptr, &dst);
        }
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    if (tex) SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
