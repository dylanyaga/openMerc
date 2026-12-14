/* openMerc Studio: the game's editor. This step: the whole map, loaded and scrollable. */
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "gfx/sprite_store.h"
#include "view/map_view.h"
#include "world/map_flags.h"

namespace {

struct Options {
    std::string content, gfx;
    std::string screenshot; /* --screenshot FILE: draw a few frames, save the window, quit */
    int at_x = -1, at_y = -1;
    double zoom = 1;
    bool overlay = false, zones = false, grid = false;
};

void usage()
{
    fprintf(stderr, "usage: openmerc-studio [--content DIR] [--gfx DIR] [--at X,Y] [--zoom Z]\n"
                    "                       [--screenshot FILE.png]\n"
                    "  --content DIR  the server's content folder (default: Server/content of this checkout)\n"
                    "  --gfx DIR      the converted graphics (default: Resources/Graphics/Converted)\n");
}

bool parse(int argc, char **argv, Options &o)
{
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        const bool more = i + 1 < argc;

        if (a == "--content" && more) {
            o.content = argv[++i];
        } else if (a == "--gfx" && more) {
            o.gfx = argv[++i];
        } else if (a == "--screenshot" && more) {
            o.screenshot = argv[++i];
        } else if (a == "--at" && more) {
            if (sscanf(argv[++i], "%d,%d", &o.at_x, &o.at_y) != 2) {
                return false;
            }
        } else if (a == "--zoom" && more) {
            o.zoom = atof(argv[++i]);
        } else if (a == "--overlay") {
            o.overlay = true;
        } else if (a == "--zones") {
            o.zones = true;
        } else if (a == "--grid") {
            o.grid = true;
        } else {
            return false;
        }
    }
    return true;
}

/* the first of the folders that exists: next to the program (build/linux/ in Source/Studio), or the cwd */
std::string find_folder(const char *relative_to_program, const char *relative_to_cwd)
{
    namespace fs = std::filesystem;
    const char *base = SDL_GetBasePath();
    const std::string candidates[] = {std::string(base ? base : "") + relative_to_program, relative_to_cwd};

    for (const std::string &c : candidates) {
        std::error_code ec;

        if (fs::is_directory(c, ec)) {
            return fs::weakly_canonical(c, ec).string();
        }
    }
    return candidates[0];
}

/* the middle of the town: the zone named Aston if there is one, else the map's middle */
void home_tile(const MapData &map, int &hx, int &hy)
{
    long long sx = 0, sy = 0, n = 0;
    int aston = 0;

    for (const auto &z : map.zones) {
        if (z.second.find("Aston") != std::string::npos) {
            aston = z.first;
        }
    }
    for (int y = 0; aston && y < MAP_SIZE; y++) {
        for (int x = 0; x < MAP_SIZE; x++) {
            if (map.at(x, y).zone == aston) {
                sx += x;
                sy += y;
                n++;
            }
        }
    }
    hx = n ? (int)(sx / n) : MAP_SIZE / 2;
    hy = n ? (int)(sy / n) : MAP_SIZE / 2;
}

void tile_panel(const MapData &map, SpriteStore &store, int x, int y)
{
    if (!MapData::inside(x, y)) {
        ImGui::TextDisabled("Hover or click a tile.");
        return;
    }
    const Tile &t = map.at(x, y);

    ImGui::Text("Tile %d, %d", x, y);
    ImGui::TextDisabled("chunk %02d-%02d", x / CHUNK, y / CHUNK);
    ImGui::Separator();
    ImGui::Text("floor sprite   %d", t.sprite);
    ImGui::Text("object sprite  %d", t.fsprite);
    ImGui::Text("flags          0x%08x", t.flags);
    ImGui::TextWrapped("%s", t.flags ? flag_names(t.flags).c_str() : "(none)");
    auto zone = map.zones.find(t.zone);

    if (t.zone) {
        ImGui::Text("zone           %d %s", t.zone, zone != map.zones.end() ? zone->second.c_str() : "");
    }
    for (int it = map.item_at(x, y); it >= 0; it = map.items[(size_t)it].next) {
        const PlacedItem &p = map.items[(size_t)it];

        ImGui::Separator();
        ImGui::Text("item %d: %s", p.number, p.name.c_str());
        ImGui::Text("sprite %d", p.sprite);
    }
    ImGui::Separator();
    const int shown[2] = {t.sprite, t.fsprite};

    for (int nr : shown) {
        const Sprite *s = store.get(nr);

        if (s) {
            ImGui::Image((ImTextureID)(uintptr_t)s->texture, ImVec2((float)s->w * 2, (float)s->h * 2));
            ImGui::SameLine();
        }
    }
    ImGui::NewLine();
}

} // namespace

int main(int argc, char **argv)
{
    Options opt;

    if (!parse(argc, argv, opt)) {
        usage();
        return 2;
    }
    if (opt.content.empty()) {
        opt.content = find_folder("../../../Server/content", "../Server/content");
    }
    if (opt.gfx.empty()) {
        opt.gfx = find_folder("../../../../Resources/Graphics/Converted", "../../Resources/Graphics/Converted");
    }

    MapData map;
    SpriteFiles files;
    std::string err;

    if (!files.scan(opt.gfx, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    printf("loading %s ...\n", opt.content.c_str());
    if (!map.load(opt.content, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    printf("%d map chunks, %zu placed items, %zu zones in %.2f s; %d sprite files\n", map.chunk_files, map.items.size(),
           map.zones.size(), map.load_seconds, files.count());

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window *window =
            SDL_CreateWindow("openMerc Studio", 1600, 900, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;

    if (!renderer) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_SetAppMetadata("openMerc Studio", "0.1", "openmerc-studio");

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    {
        SpriteStore store(renderer, files);
        Overview overview;
        MapView view(map, store, overview);
        int home_x, home_y;

        overview.start(map, files);
        home_tile(map, home_x, home_y);
        view.options.grid = opt.grid;
        view.options.overlay = opt.overlay;
        view.options.zone_overlay = opt.zones;
        view.camera.zoom = opt.zoom;
        view.centre_on(opt.at_x >= 0 ? opt.at_x : home_x, opt.at_y >= 0 ? opt.at_y : home_y);

        bool running = true;
        int frame = 0;
        Uint64 last = SDL_GetTicksNS();
        double fps = 0;

        while (running) {
            SDL_Event e;

            while (SDL_PollEvent(&e)) {
                ImGui_ImplSDL3_ProcessEvent(&e);
                if (e.type == SDL_EVENT_QUIT) {
                    running = false;
                }
            }
            const Uint64 now = SDL_GetTicksNS();
            const float dt = (float)(now - last) / 1e9f;

            last = now;
            fps = fps * 0.9 + (dt > 0 ? 1.0 / dt : 0) * 0.1;

            ImGui_ImplSDLRenderer3_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            ImGui::NewFrame();

            ImGuiIO &io = ImGui::GetIO();
            const float menu_h = ImGui::GetFrameHeight(), bar_h = ImGui::GetFrameHeight() + 6;

            if (ImGui::BeginMainMenuBar()) {
                if (ImGui::BeginMenu("File")) {
                    if (ImGui::MenuItem("Reload from content")) {
                        MapData fresh;

                        if (fresh.load(opt.content, err)) {
                            map = std::move(fresh);
                            overview.start(map, files);
                        } else {
                            fprintf(stderr, "%s\n", err.c_str());
                        }
                    }
                    if (ImGui::MenuItem("Quit", "Ctrl+Q")) {
                        running = false;
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("View")) {
                    ImGui::MenuItem("Grid (zoom 1 and up)", nullptr, &view.options.grid);
                    ImGui::MenuItem("Overview picture", nullptr, &view.options.force_overview);
                    ImGui::MenuItem("Zones", nullptr, &view.options.zone_overlay);
                    ImGui::MenuItem("Flag overlay", nullptr, &view.options.overlay);
                    if (ImGui::BeginMenu("Flag shown")) {
                        for (const FlagInfo &f : map_flag_table()) {
                            if (ImGui::MenuItem(f.name, f.meaning, view.options.overlay_bit == f.bit)) {
                                view.options.overlay_bit = f.bit;
                                view.options.overlay = true;
                            }
                        }
                        ImGui::EndMenu();
                    }
                    if (ImGui::MenuItem("Go to the town", "Home")) {
                        view.centre_on(home_x, home_y);
                    }
                    ImGui::EndMenu();
                }
                ImGui::EndMainMenuBar();
            }
            if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Q, false)) {
                running = false;
            }
            if (!io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Home, false)) {
                view.centre_on(home_x, home_y);
            }

            const SDL_FRect area = {0, menu_h, io.DisplaySize.x, io.DisplaySize.y - menu_h - bar_h};

            ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 280, menu_h + 8), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(270, 360), ImGuiCond_FirstUseEver);
            if (ImGui::Begin("Tile")) {
                const bool hovering = view.hover_x >= 0;

                tile_panel(map, store, hovering ? view.hover_x : view.selected_x,
                           hovering ? view.hover_y : view.selected_y);
            }
            ImGui::End();

            ImGui::SetNextWindowPos(ImVec2(0, io.DisplaySize.y - bar_h));
            ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, bar_h));
            if (ImGui::Begin("##status", nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus)) {
                if (view.hover_x >= 0) {
                    ImGui::Text("tile %d, %d", view.hover_x, view.hover_y);
                } else {
                    ImGui::TextUnformatted("tile -");
                }
                ImGui::SameLine(0, 24);
                ImGui::Text("zoom %.3g", view.camera.zoom);
                ImGui::SameLine(0, 24);
                ImGui::Text("%d chunks, %zu items, loaded in %.2f s", map.chunk_files, map.items.size(),
                            map.load_seconds);
                ImGui::SameLine(0, 24);
                if (!overview.done()) {
                    ImGui::Text("overview %d%%", (int)(overview.progress() * 100));
                } else {
                    ImGui::TextUnformatted("overview ready");
                }
                ImGui::SameLine(0, 24);
                ImGui::Text("%.0f fps", fps);
            }
            ImGui::End();

            view.update(area, !io.WantCaptureMouse, dt);

            ImGui::Render();
            SDL_SetRenderDrawColor(renderer, 18, 18, 24, 255);
            SDL_RenderClear(renderer);
            view.draw(renderer, area);
            if (view.showing_overview() && !overview.done()) {
                /* nothing to show yet: the status bar tells the progress */
            }
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);

            frame++;
            if (!opt.screenshot.empty() && frame >= 6 && overview.done()) {
                SDL_Surface *shot = SDL_RenderReadPixels(renderer, nullptr);

                if (shot) {
                    SDL_SavePNG(shot, opt.screenshot.c_str());
                    SDL_DestroySurface(shot);
                    printf("wrote %s\n", opt.screenshot.c_str());
                }
                running = false;
            }
            SDL_RenderPresent(renderer);
        }
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
