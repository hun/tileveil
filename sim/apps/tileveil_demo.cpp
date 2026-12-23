// tileveil_demo — interactive and headless viewer for the TileVeil showcase
// panels. Uses the same TileVeil golden model and CSR/aperture setup as the RTL
// testbench.
//
// Keys (SDL window):
//   1..4 or Tab/Shift+Tab switch panels; Esc/Q quits
//   Menu: arrows/WASD select/edit, F1 run/hold, F2 edit, F3 quit
//   Measure: arrows adjust frequency/amplitude, F1 hold/run, F2 auto/normal
//   Sprites: arrows/WASD move slot 0, Enter flip, P palette, F1 run, F2 stop
//   Overlay: arrows select, Enter/left-right toggle, WASD move crosshair
//   B toggles upper palette banks (BG bank bits + global sprite bank)
//   [ / ] or - / + scale, F or F5 toggle nearest/AA
// Options: --help, --screen menu|measure|sprites|overlay|all, --scale N,
//          --filter nearest|aa, --frames N, --headless, --dump FILE,
//          --outdir DIR.

#include "frame.hpp"
#include "tileveil_screens.hpp"
#include "sdl_util.hpp"

#ifdef TILEVEIL_RTL_BACKEND
#include "tileveil_hw_adapter.hpp"
using TileVeilBackend = HwTileVeil;
#else
using TileVeilBackend = tileveil::TileVeil;
#endif

#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace tileveil;
using namespace tileveil::demo;

static constexpr int kScreenCount = 4;

struct ScreenInfo {
    TileVeilScreen  screen;
    const char* key;
    const char* title;
    int         w;
    int         h;
};

static const ScreenInfo kScreens[kScreenCount] = {
    {TileVeilScreen::Menu,    "menu",    "TileVeil - Menu",         kScreenW, kScreenH},
    {TileVeilScreen::Measure, "measure", "TileVeil - Measure",      kScreenW, kScreenH},
    {TileVeilScreen::Sprites, "sprites", "TileVeil - Sprites",      kScreenW, kScreenH},
    {TileVeilScreen::Overlay, "overlay", "TileVeil - Sparse Overlay", kOverlayW, kOverlayH},
};

static int find_screen(const char* name) {
    for (int i = 0; i < kScreenCount; ++i)
        if (std::strcmp(name, kScreens[i].key) == 0) return i;
    return -1;
}

static void print_usage(std::FILE* out) {
    std::fprintf(out,
        "Usage: tileveil_demo [OPTIONS]\n"
        "\n"
        "Interactive and headless viewer for the TileVeil showcase panels.\n"
        "\n"
        "Options:\n"
        "  -h, --help        Show this help and exit\n"
        "  --screen NAME     Panel to show: menu, measure, sprites, overlay, or\n"
        "                    all (headless all renders every panel). Default: menu\n"
        "  --scale N         Integer output scale (default: 2 for 320x240 panels,\n"
        "                    1 for 640x480)\n"
        "  --filter MODE     Output scale filter: nearest or aa (default: nearest)\n"
        "  --aa              Alias for --filter aa\n"
        "  --nearest         Alias for --filter nearest\n"
        "  --frames N        Interactive mode: render N frames, then exit\n"
        "  --headless        Render PPM files without opening an SDL window\n"
        "  --dump FILE       Headless single-panel PPM output path\n"
        "  --outdir DIR      Headless --screen all output directory (default: .)\n");
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 ||
            std::strcmp(argv[i], "-h") == 0) {
            print_usage(stdout);
            return 0;
        }
    }
    int scale = 0;
    int max_frames = -1;
    bool headless = false;
    bool all = false;
    int screen_idx = 0;
    ScaleFilter filter = ScaleFilter::Nearest;
    std::string dump;
    std::string outdir = ".";

    for (int i = 1; i < argc; ++i) {
        if (try_parse_filter_arg(argc, argv, i, filter)) continue;
        if (std::strcmp(argv[i], "--screen") == 0 && i + 1 < argc) {
            const char* name = argv[++i];
            if (std::strcmp(name, "all") == 0) {
                all = true;
            } else {
                const int idx = find_screen(name);
                if (idx >= 0) screen_idx = idx;
            }
        } else if (std::strcmp(argv[i], "--scale") == 0 && i + 1 < argc) {
            scale = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            max_frames = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--headless") == 0) {
            headless = true;
        } else if (std::strcmp(argv[i], "--dump") == 0 && i + 1 < argc) {
            dump = argv[++i];
        } else if (std::strcmp(argv[i], "--outdir") == 0 && i + 1 < argc) {
            outdir = argv[++i];
        }
    }

    auto effective_scale = [&](int idx) {
        if (scale > 0) return scale;
        return (kScreens[idx].w > 320) ? 1 : 2;
    };

    TileVeilBackend backend;

    if (headless) {
        if (all) {
            for (int i = 0; i < kScreenCount; ++i) {
                Frame f;
                TileVeilState st;
                st.screen = kScreens[i].screen;
                st.hi_pal = true;
                render_tileveil_screen_with(backend, kScreens[i].screen, f, st);
                const std::string path =
                    outdir + "/" + tileveil_screen_name(kScreens[i].screen) + ".ppm";
                write_ppm_filtered(f, path, effective_scale(i), filter);
                std::printf("rendered %s (%dx%d, filter=%s, scale=%d)\n",
                            path.c_str(), f.width(), f.height(),
                            scale_filter_name(filter), effective_scale(i));
            }
        } else {
            Frame f;
            TileVeilState st;
            st.screen = kScreens[screen_idx].screen;
            st.hi_pal = true;
            render_tileveil_screen_with(backend, kScreens[screen_idx].screen,
                                    f, st);
            write_ppm_filtered(f, dump, effective_scale(screen_idx), filter);
            std::printf("rendered %s (%dx%d, filter=%s, scale=%d)\n",
                        tileveil_screen_name(kScreens[screen_idx].screen),
                        f.width(), f.height(), scale_filter_name(filter),
                        effective_scale(screen_idx));
        }
#ifdef TILEVEIL_RTL_BACKEND
        if (backend.errors() != 0) return 1;
#endif
        return 0;
    }

    SdlDisplay disp;
    int shown_idx = screen_idx;
    TileVeilState state;
    state.screen = kScreens[screen_idx].screen;
    state.hi_pal = true;
    if (!disp.init(kScreens[shown_idx].title, kScreens[shown_idx].w,
                   kScreens[shown_idx].h, effective_scale(shown_idx), filter))
        return 1;
    Frame frame;
    bool dirty = true;
    bool running = true;
    int shown = 0;
    uint32_t last_tick = SDL_GetTicks();

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = false;
                break;
            }
            if (e.type != SDL_KEYDOWN) continue;
            const SDL_Keycode sym = e.key.keysym.sym;
            if (disp.handle_scale_filter_key(sym)) {
                scale = disp.scale();
                filter = disp.filter();
                continue;
            }
            if (sym == SDLK_ESCAPE || sym == SDLK_q) {
                running = false;
                break;
            }
            if (sym >= SDLK_1 && sym <= SDLK_4) {
                const int next = sym - SDLK_1;
                if (next != static_cast<int>(state.screen)) {
                    state.screen = kScreens[next].screen;
                    dirty = true;
                }
                continue;
            }
            if (sym == SDLK_TAB) {
                const int dir = (e.key.keysym.mod & KMOD_SHIFT) ? -1 : 1;
                const int cur = static_cast<int>(state.screen);
                const int next = (cur + dir + kScreenCount) % kScreenCount;
                state.screen = kScreens[next].screen;
                dirty = true;
                continue;
            }

            TileVeilKey key = TileVeilKey::Enter;
            bool have_key = false;
            switch (sym) {
                case SDLK_UP:    case SDLK_KP_8: key = TileVeilKey::Up;    have_key = true; break;
                case SDLK_DOWN:  case SDLK_KP_2: key = TileVeilKey::Down;  have_key = true; break;
                case SDLK_LEFT:  case SDLK_KP_4: key = TileVeilKey::Left;  have_key = true; break;
                case SDLK_RIGHT: case SDLK_KP_6: key = TileVeilKey::Right; have_key = true; break;
                case SDLK_w: key = TileVeilKey::MoveUp;    have_key = true; break;
                case SDLK_s: key = TileVeilKey::MoveDown;  have_key = true; break;
                case SDLK_a: key = TileVeilKey::MoveLeft;  have_key = true; break;
                case SDLK_d: key = TileVeilKey::MoveRight; have_key = true; break;
                case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE:
                    key = TileVeilKey::Enter; have_key = true; break;
                case SDLK_BACKSPACE: key = TileVeilKey::Back; have_key = true; break;
                case SDLK_F1: key = TileVeilKey::F1; have_key = true; break;
                case SDLK_F2: key = TileVeilKey::F2; have_key = true; break;
                case SDLK_F3: key = TileVeilKey::F3; have_key = true; break;
                case SDLK_p: key = TileVeilKey::Palette; have_key = true; break;
                case SDLK_b: key = TileVeilKey::Bank; have_key = true; break;
                default: break;
            }
            if (!have_key) continue;
            if (e.key.repeat &&
                (key == TileVeilKey::Enter || key == TileVeilKey::Back ||
                 key == TileVeilKey::F1 || key == TileVeilKey::F2 ||
                 key == TileVeilKey::F3 || key == TileVeilKey::Palette ||
                 key == TileVeilKey::Bank)) {
                continue;
            }
            const TileVeilKeyResult kr = tileveil_handle_key(state, key);
            if (kr.changed) dirty = true;
            if (kr.quit) running = false;
        }
        if (!running) break;

        const int cur_screen = static_cast<int>(state.screen);
        if (cur_screen != shown_idx) {
            disp.shutdown();
            shown_idx = cur_screen;
            if (!disp.init(kScreens[cur_screen].title,
                           kScreens[cur_screen].w, kScreens[cur_screen].h,
                           effective_scale(cur_screen), filter))
                return 1;
            dirty = true;
        }

        if (max_frames < 0) {
            const uint32_t now = SDL_GetTicks();
            if (now - last_tick >= 66) {
                last_tick = now;
                if (state.screen == TileVeilScreen::Measure &&
                    !state.measure.hold) {
                    state.measure.phase += 0.08f;
                    if (state.measure.phase > 6.2831853f)
                        state.measure.phase -= 6.2831853f;
                    dirty = true;
                } else if (state.screen == TileVeilScreen::Sprites &&
                           state.sprites.running) {
                    state.sprites.anim_phase =
                        (state.sprites.anim_phase + 1) & 15;
                    dirty = true;
                }
            }
        }

        if (dirty) {
            render_tileveil_screen_with(backend, kScreens[cur_screen].screen,
                                    frame, state);
            dirty = false;
        }
        disp.present(frame);
        ++shown;
        if (max_frames > 0 && shown >= max_frames) running = false;
        if (max_frames < 0) SDL_Delay(1);
    }

    const int cur_screen = static_cast<int>(state.screen);
    if (frame.empty())
        render_tileveil_screen_with(backend, kScreens[cur_screen].screen,
                                frame, state);
    write_ppm_filtered(frame, dump, effective_scale(cur_screen), filter);
#ifdef TILEVEIL_RTL_BACKEND
    if (backend.errors() != 0) return 1;
#endif
    return 0;
}
