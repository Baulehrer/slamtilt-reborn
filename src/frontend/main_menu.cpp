#include "assets/mean_import.h"
#include "core/atomic_file.h"
#include "assets/menu_assets.h"
#include "frontend/frontend_runtime.h"
#include "frontend/port_options.h"
#include "frontend/reborn_menu.h"
#include "frontend/ui/demo_menu.h"
#include "frontend/ui/play_stats.h"
#include "frontend/ui_skin.h"
#include <SDL3/SDL.h>
#include <array>
#include <atomic>
#include <future>
#include <set>
#include "import/import_media.h"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <nlohmann/json.hpp>
#include <stdexcept>
using json = nlohmann::json;
namespace fs = std::filesystem;
namespace {
using slam::frontend::Table;
struct Dialog {
  std::atomic<bool> done{false};
  std::vector<std::string> paths;
  std::string error;
};
void SDLCALL chosen(void *p, const char *const *files, int) {
  std::unique_ptr<std::shared_ptr<Dialog>> ownership(
      static_cast<std::shared_ptr<Dialog> *>(p));
  auto d = *ownership;
  if (!files)
    d->error = SDL_GetError();
  else
    for (auto f = files; *f; ++f)
      d->paths.emplace_back(*f);
  d->done = true;
}
json read(const fs::path &p) {
  std::ifstream f(p);
  if (!f)
    return json::object();
  return json::parse(f);
}
void check(bool ok) {
  if (!ok)
    throw std::runtime_error(SDL_GetError());
}
} // namespace
int main(int argc, char **argv) {
  try {
    fs::path bin = slam::frontend::binary_directory();
    fs::path source = SLAM_MENU_SOURCE,
             share = bin.parent_path() / "share/slamtilt";
    bool bundled = fs::exists(share / "table-profiles.json");
    if (!bundled)
      share = source / "analysis";
    auto recipe = [&](const std::string &id) {
      return bundled ? share / (id + "-retail-startup.json")
                     : share / "import" / (id + "-retail-startup.json");
    };
    check(SDL_Init(SDL_INIT_VIDEO));
    struct SDLGuard {
      ~SDLGuard() { SDL_Quit(); }
    } sdl_guard;
    char *preference = SDL_GetPrefPath("SlamTiltNative", "SlamTilt");
    check(preference != nullptr);
    fs::path prefs = preference;
    SDL_free(preference);
    fs::path config = prefs / "frontend.json", menu_path, import_path, capture,
             trace, events_path, session_reports;
    unsigned frames = 0, child_frames = 0;
    int preview_width = 1280, preview_height = 800;
    bool preview_size = false;
    bool fullscreen = true, fullscreen_explicit = false, exercise = false;
    for (int i = 1; i < argc; ++i) {
      std::string a = argv[i];
      if (a == "--windowed") {
        fullscreen = false;
        fullscreen_explicit = true;
        continue;
      }
      if (a == "--fullscreen") {
        fullscreen = true;
        fullscreen_explicit = true;
        continue;
      }
      if (a == "--exercise-all") {
        exercise = true;
        continue;
      }
      if (a == "--help") {
        std::cout
            << "slamtilt-reborn [--fullscreen|--windowed] [--import "
               "DAT_OR_GAME_FOLDER] [--config FILE]\nArrows/Enter select, F2 "
               "import data, O options, F10 return from a table.\n";
        return 0;
      }
      if (i + 1 >= argc)
        throw std::runtime_error("Missing argument: " + a);
      if (a == "--config")
        config = argv[++i];
      else if (a == "--menu")
        menu_path = argv[++i];
      else if (a == "--import")
        import_path = argv[++i];
      else if (a == "--preview-size") {
        const std::string size = argv[++i];
        const auto split = size.find('x');
        if (split == std::string::npos)
          throw std::runtime_error("Size must be WIDTHxHEIGHT");
        std::size_t used_w = 0, used_h = 0;
        preview_width = std::stoi(size.substr(0, split), &used_w);
        preview_height = std::stoi(size.substr(split + 1), &used_h);
        if (used_w != split || used_h != size.size() - split - 1 ||
            preview_width < 640 || preview_width > 7680 ||
            preview_height < 480 || preview_height > 4320)
          throw std::runtime_error("Invalid preview dimensions");
        preview_size = true;
      } else if (a == "--frames")
        frames = std::stoul(argv[++i]);
      else if (a == "--child-frames")
        child_frames = std::stoul(argv[++i]);
      else if (a == "--capture")
        capture = argv[++i];
      else if (a == "--trace")
        trace = argv[++i];
      else if (a == "--session-reports")
        session_reports = fs::absolute(argv[++i]);
      else if (a == "--ui-events")
        events_path = argv[++i];
      else
        throw std::runtime_error("Unknown argument: " + a);
    }
    if (exercise && !child_frames)
      throw std::runtime_error("--exercise-all requires --child-frames");
    auto tables = slam::frontend::catalog();
    std::string preference_warning;
    auto saved = slam::frontend::preferences(config, preference_warning);
    int selected = saved.value("selected", 0);
    selected = std::clamp(selected, 0, 3);
    int last_table = selected;
    int source_table=selected;
    if (menu_path.empty())
      menu_path = saved.value("menu", std::string{});
    for (auto &t : tables) {
      if (saved.contains("tables") && saved["tables"].contains(t.id)) {
        auto v = saved["tables"][t.id];
        slam::frontend::restore_table(t,v);
      } else {
        std::ifstream f(prefs / (std::string(t.id) + "-data-path.txt"));
        std::string p;
        std::getline(f, p);
        if (!p.empty()) {
          t.location().data = p;
          t.location().prepared = t.location().data / (std::string(t.id) + "-prepared");
        }
      }
    }
    if (!bundled) {
      auto game = source / "build/corpus/win95/_dokumente/Slam_Tilt_Win_RIP_EN/"
                           "Game Files/SLAMTILT";
      if (menu_path.empty())
        menu_path = game / "DAT/MENU.DAT";
      for (auto &t : tables)
        if (t.location().data.empty()) {
          if (std::string(t.id) == "mean") {
            t.location().data = source / "build/corpus/win95/demo-1997/Slam Tilt Demo "
                              "(Windows, 1996) - SLAMTILT/DAT";
            t.location().prepared = source / "build/mean-prepared";
          } else if (std::string(t.id) == "pirate") {
            t.location().data = source / "build/imported/pirate-retail";
            t.location().prepared = t.location().data / "pirate-prepared";
          } else {
            t.location().data = game / "DAT";
            t.location().prepared =
                source / "build/oracle" / (std::string(t.id) + "-full-game");
          }
        }
    }
    auto save = [&]() {
      json x{{"version", 1},
             {"selected", last_table},
             {"menu", menu_path.string()}};
      for (auto &t : tables)
        x["tables"][t.id] = slam::frontend::table_preferences(t);
      fs::create_directories(fs::absolute(config).parent_path());
      auto tmp = config;
      tmp += ".tmp";
      {
        std::ofstream f(tmp);
        f << x.dump(2) << '\n';
        if (!f)
          throw std::runtime_error("Cannot save menu preferences");
      }
      slam::atomic_replace_file(tmp, config);
    };
    std::string status = preference_warning.empty()
                             ? "Choose a table · F2 imports your original data"
                             : preference_warning;
    // Imports any supported original medium (folders, CD images, archives,
    // disk images) and records the per-table result for the import screen.
    slam::media::ImportPaths import_paths;
    import_paths.prefs = prefs;
    import_paths.mean_recipe = bundled ? share / "mean-demo-startup.json" : share / "import/mean-demo-startup.json";
    import_paths.mean_profile = bundled ? share / "mean-data.sha256" : source / "packaging/mean-data.sha256";
    import_paths.retail_recipes = {recipe("pirate"), recipe("space"), recipe("demon")};
    import_paths.amiga_metadata = bundled ? share : share / "import";
    slam::ui::ImportView last_import;
    auto apply_import = [&](const slam::media::Report &report) {
      const auto previous = tables;
      last_import = {};
      last_import.has_result = true;
      for (const auto &r : report.tables) {
        int i = 0;
        while (i < 4 && tables[std::size_t(i)].id != r.table) ++i;
        if (i == 4) continue;
        auto &slot = r.source == "amiga" ? last_import.amiga[std::size_t(i)] : last_import.pc[std::size_t(i)];
        slot = slam::media::state_name(r.state);
        if (r.state == slam::media::TableState::Imported)
          tables[std::size_t(i)].set_location(r.source == "amiga" ? slam::AssetSource::AmigaAdf : slam::AssetSource::WindowsDat,
                                              r.data, r.prepared);
      }
      std::set<std::string> notes, versions;
      std::string found;
      for (const auto &r : report.tables)
        if (r.state == slam::media::TableState::Imported && versions.insert(r.version).second)
          found += (found.empty() ? "Found: " : ", ") + r.version;
      if (!found.empty()) last_import.notes.push_back(found);
      for (const auto &r : report.tables)
        if (!r.detail.empty() && notes.insert(r.detail).second) last_import.notes.push_back(r.detail);
      for (const auto &p : report.problems) last_import.notes.push_back(p);
      try {
        if (report.imported())
          save();
      } catch (...) {
        tables = previous;
        for (const auto &p : report.created) { std::error_code ec; fs::remove_all(p, ec); }
        throw;
      }
      const auto count = report.imported();
      status = count ? std::to_string(count) + (count == 1 ? " table imported" : " tables imported")
                     : std::string("Nothing was imported - see the import screen");
    };
    if (!import_path.empty()) {
      const auto report = slam::media::import_media({fs::absolute(import_path)}, import_paths);
      apply_import(report);
      if (!report.imported()) {
        std::string reason = "No supported table data found";
        if (!last_import.notes.empty()) reason += ": " + last_import.notes.front();
        throw std::runtime_error(reason);
      }
    }

    auto *window =
        SDL_CreateWindow("Slamtilt Reborn", preview_width, preview_height,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    check(window != nullptr);
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window_owner(
        window, SDL_DestroyWindow);
    auto *renderer = SDL_CreateRenderer(window, nullptr);
    check(renderer != nullptr);
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)>
        renderer_owner(renderer, SDL_DestroyRenderer);
    SDL_SetRenderVSync(renderer, 1);

    slam::GamepadInput gamepad;
    json controller_frames=json::array();
    PortOptions options;
    options.full_controls = false;
    options.load(true);
    options.main_menu_available = false;
    if (fullscreen_explicit)
      options.settings.fullscreen = fullscreen;
    bool applied_fullscreen = false;
    int applied_width = preview_width, applied_height = preview_height;
    if (preview_size) {
      options.settings.window_width = preview_width;
      options.settings.window_height = preview_height;
    }
    slam::RebornMenu menu_view;
    slam::ui::DemoMenu demo;
    demo.set_table(std::clamp(selected, 0, 3));
    demo.import_view() = last_import;
    slam::ui::PlayStats stats;
    stats.load(fs::absolute(config).parent_path() / "stats.json");
    const auto stats_key = [&](int i) {
      const auto &t = tables[std::size_t(i)];
      return std::string(t.id) + "-" + slam::asset_source_name(t.source);
    };
    std::array<std::vector<slam::ui::ScoreEntry>, 4> scores;
    const auto reload_scores = [&]() {
      for (std::size_t i = 0; i < tables.size() && i < scores.size(); ++i)
        scores[i] = slam::ui::load_table_scores(prefs, tables[i].id, tables[i].source);
    };
    reload_scores();
    std::uint64_t launched_ms = 0;
    SDL_Texture *background = nullptr;
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>
        background_owner(nullptr, SDL_DestroyTexture);
    auto load_menu = [&]() {
      if (background) {
        background_owner.reset();
        background = nullptr;
      }
      if (menu_path.empty() || !fs::exists(menu_path))
        return;
      try {
        auto image = slam::load_windows_menu(menu_path);
        background = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                       SDL_TEXTUREACCESS_STATIC, image.width,
                                       image.height);
        check(background != nullptr);
        background_owner.reset(background);
        check(SDL_UpdateTexture(background, nullptr, image.rgba.data(),
                                image.width * 4));
        SDL_SetTextureScaleMode(background, SDL_SCALEMODE_LINEAR);
      } catch (const std::exception &e) {
        background_owner.reset();
        background = nullptr;
        status = e.what();
      }
    };
    load_menu();
    auto dialog = std::make_shared<Dialog>();
    bool dialog_open = false, running = true;
    slam::frontend::ChildSession process;
    json journal = json::array(), scheduled = json::array();
    if (!events_path.empty())
      scheduled = read(events_path).at("events");
    unsigned exercise_index = 0;
    const auto menu_started = SDL_GetTicksNS();
    unsigned menu_frames = 0;
    auto start = [&]() {
      last_table = selected;
      auto &t = tables[selected];
      if (!fs::exists(t.location().data / t.dat) || !fs::is_directory(t.location().prepared)) {
        status = std::string(t.title) + ": import original data with F2";
        return;
      }
      auto args = slam::frontend::launch_arguments(
          t, unsigned(selected), bin,
          bundled ? share / "initial-state.json"
                  : source / "analysis/traces/mean-flight-100.json",
          child_frames);
      try {
        save();
      } catch (const std::exception &e) {
        status = e.what();
        journal.push_back(
            {{"event", "launch_failed"}, {"table", t.id}, {"error", status}});
        return;
      }
      if (!session_reports.empty()) {
        fs::create_directories(session_reports);
        const auto stem = session_reports / (std::string(t.id) + "-" +
                                             std::to_string(SDL_GetTicksNS()));
        args.push_back(selected < 2 ? "--trace-output" : "--trace");
        args.push_back(stem.string() + ".json");
        if (selected == 1)
          args.push_back("--full-state-trace");
        if (selected > 0) {
          args.push_back("--audio-trace");
          args.push_back(stem.string() + "-audio.json");
        }
      }
      if (!process.start(args, share / "table-profiles.json",t.source)) {
        status = SDL_GetError();
        journal.push_back(
            {{"event", "launch_failed"}, {"table", t.id}, {"error", status}});
        return;
      }
      journal.push_back({{"event", "launched"}, {"table", t.id}});
      launched_ms = SDL_GetTicks();
      SDL_HideWindow(window);
    };
    // One fresh Dialog per request; SDL always invokes `chosen`, which frees
    // the heap-held shared_ptr, also when the user cancels.
    std::future<slam::media::Report> pending_import;
    std::vector<fs::path> dropped;
    const auto start_import = [&](std::vector<fs::path> selection) {
      if (selection.empty() || pending_import.valid())
        return;
      demo.open_import();
      demo.import_view() = {};
      demo.import_view().busy = true;
      status = "Reading your files...";
      pending_import = std::async(std::launch::async, [selection, import_paths]() {
        return slam::media::import_media(selection, import_paths);
      });
    };
    const auto open_import_dialog = [&](bool folder) {
      if (dialog_open || pending_import.valid())
        return;
      dialog = std::make_shared<Dialog>();
      dialog_open = true;
      if (folder)
        SDL_ShowOpenFolderDialog(chosen, new std::shared_ptr<Dialog>(dialog), window, nullptr, false);
      else
        SDL_ShowOpenFileDialog(chosen, new std::shared_ptr<Dialog>(dialog), window, nullptr, 0, nullptr, true);
    };
    auto choose_source=[&](slam::AssetSource source){
      const int i=selected<4?selected:source_table;auto& table=tables[i];const auto previous=table.source;
      if(!table.select_source(source)){status=std::string(table.title)+": import "+slam::asset_source_label(source)+" data with F2";return;}
      try{save();status=std::string(table.title)+" · "+slam::asset_source_label(source);}
      catch(const std::exception&e){table.source=previous;status=e.what();}
    };
    for (unsigned frame = 0; running && (!frames || frame < frames); ++frame) {
      if (process) {
        auto completed = process.poll();
        if (completed) {
          const int code = *completed;
          journal.push_back({{"event", "returned"},
                             {"table", tables[selected].id},
                             {"exit_code", code}});
          if (exercise && code)
            throw std::runtime_error("Table smoke test failed");
          SDL_ShowWindow(window);
          SDL_RaiseWindow(window);
          options.load(true);
          status = code ? "Table exited with an error. Your data is preserved."
                        : "Choose your next table";
          if (!code && !exercise) {
            std::string stats_error;
            if (!stats.record(stats_key(selected), (SDL_GetTicks() - launched_ms) / 1000,
                              stats_error))
              status = stats_error;
          }
          reload_scores();
          demo.note_activity();
        } else {
          SDL_Event pending;
          while (SDL_PollEvent(&pending))
            if (pending.type == SDL_EVENT_QUIT ||
                pending.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
              running = false;
          if (!running)
            break;
          SDL_Delay(10);
          continue;
        }
      }
      if (exercise) {
        if (exercise_index == 4) {
          running = false;
          break;
        }
        selected = int(exercise_index++);
        start();
        if (!process)
          throw std::runtime_error(status);
        continue;
      }
      for (const auto &e : scheduled)
        if (e.at("frame") == frame) {
          SDL_Event event{};
          if(e.value("type",std::string("key"))=="click"){
            event.type=SDL_EVENT_MOUSE_BUTTON_DOWN;event.button.button=SDL_BUTTON_LEFT;
            event.button.x=e.at("x").get<float>();event.button.y=e.at("y").get<float>();
          }else{
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.key =SDL_GetKeyFromName(e.at("key").get<std::string>().c_str());
          }
          SDL_PushEvent(&event);
        }
      if (dialog_open && dialog->done) {
        dialog_open = false;
        if (!dialog->error.empty())
          status = dialog->error;
        else
          start_import({dialog->paths.begin(), dialog->paths.end()});
      }
      if (pending_import.valid() &&
          pending_import.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try {
          apply_import(pending_import.get());
          reload_scores();
        } catch (const std::exception &e) {
          last_import = {};
          last_import.has_result = true;
          last_import.notes.push_back(e.what());
          status = e.what();
        }
        demo.import_view() = last_import;
      }
      if (!frames && (options.settings.fullscreen != applied_fullscreen ||
                      options.settings.window_width != applied_width ||
                      options.settings.window_height != applied_height)) {
        check(SDL_SetWindowFullscreen(window, false));
        check(SDL_SetWindowSize(window, options.settings.window_width,
                                options.settings.window_height));
        check(SDL_SetWindowFullscreen(window, options.settings.fullscreen));
        applied_fullscreen = options.settings.fullscreen;
        applied_width = options.settings.window_width;
        applied_height = options.settings.window_height;
      }
      int w, h;
      SDL_GetRenderOutputSize(renderer, &w, &h);
      const auto boxes =
          slam::RebornMenu::regions(w, h, !options.settings.modern_menu);
      const auto source_boxes=slam::RebornMenu::source_regions(w,h,!options.settings.modern_menu);
      std::array<slam::ui::DemoTable, 4> demo_views;
      for (std::size_t i = 0; i < demo_views.size(); ++i) {
        const auto &t = tables[i];
        const auto key = stats_key(int(i));
        const auto played = stats.get(key);
        demo_views[i] = {t.id, t.title, t.location().data / t.dat,
                         fs::exists(t.location().data / t.dat) &&
                             fs::is_directory(t.location().prepared),
                         t.source,
                         !t.location(slam::AssetSource::WindowsDat).data.empty(),
                         !t.location(slam::AssetSource::AmigaAdf).data.empty(),
                         played.games, played.seconds, scores[i]};
      }
      const bool modern = true; // The MENU.DAT-based classic menu was retired in 1.6.
      SDL_Event e;
      while (gamepad.poll(e,options.settings.keys,options.settings.gamepad_buttons,true,options.gamepad_binding())) {
        if (e.type == SDL_EVENT_QUIT ||
            e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
          running = false;
        // Files dropped onto the window are imported together.
        if (e.type == SDL_EVENT_DROP_BEGIN) { dropped.clear(); continue; }
        if (e.type == SDL_EVENT_DROP_FILE) { if (e.drop.data) dropped.emplace_back(e.drop.data); continue; }
        if (e.type == SDL_EVENT_DROP_COMPLETE) { start_import(dropped); dropped.clear(); continue; }
        // Sub-screens use Escape for "back", and any key during the attract
        // loop only wakes the menu: neither may open the options overlay.
        if (modern && !options.open && e.type == SDL_EVENT_KEY_DOWN &&
            (demo.attract() || (e.key.key == SDLK_ESCAPE &&
                                demo.screen() != slam::ui::DemoScreen::Main))) {
          demo.handle(e, w, h, demo_views);
          continue;
        }
        if (options.handle(e))
          continue;
        if (options.open)
          continue;
        if (modern) {
          auto ev = e;
          if (ev.type == SDL_EVENT_MOUSE_MOTION || ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            int ww, wh;
            SDL_GetWindowSize(window, &ww, &wh);
            if (ww <= 0 || wh <= 0)
              continue;
            auto &x = ev.type == SDL_EVENT_MOUSE_MOTION ? ev.motion.x : ev.button.x;
            auto &y = ev.type == SDL_EVENT_MOUSE_MOTION ? ev.motion.y : ev.button.y;
            x = x * float(w) / float(ww);
            y = y * float(h) / float(wh);
          }
          const auto result = demo.handle(ev, w, h, demo_views);
          selected = demo.table();
          using Action = slam::ui::DemoAction;
          switch (result.action) {
          case Action::Start:
            selected = result.table;
            start();
            break;
          case Action::Options: {
            SDL_Event key{};
            key.type = SDL_EVENT_KEY_DOWN;
            key.key.key = SDLK_ESCAPE;
            options.handle(key);
            break;
          }
          case Action::Import:
            demo.open_import();
            break;
          case Action::ImportFiles:
            open_import_dialog(false);
            break;
          case Action::ImportFolder:
            open_import_dialog(true);
            break;
          case Action::Quit:
            running = false;
            break;
          case Action::SourcePc:
          case Action::SourceAmiga:
            selected = result.table;
            choose_source(result.action == Action::SourceAmiga
                              ? slam::AssetSource::AmigaAdf
                              : slam::AssetSource::WindowsDat);
            reload_scores();
            break;
          case Action::None:
            break;
          }
          if (process)
            break;
          continue;
        }
        bool activate = false;
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
          if (e.key.key >= SDLK_1 && e.key.key <= SDLK_4)
            selected = int(e.key.key - SDLK_1);
          else if (e.key.key == SDLK_UP)
            selected = (selected + 6) % 7;
          else if (e.key.key == SDLK_DOWN)
            selected = (selected + 1) % 7;
          else if (e.key.key == SDLK_LEFT)
            selected = selected == 4 ? 5 : std::max(0, selected - 1);
          else if (e.key.key == SDLK_RIGHT)
            selected = selected == 5 ? 4 : std::min(6, selected + 1);
          else if (e.key.key == SDLK_RETURN || e.key.key == SDLK_SPACE ||
                   (e.key.key == SDLK_R && SDL_getenv("SLAMTILT_CABINET_KEYBOARD")))
            activate = true;
          else if (e.key.key == SDLK_V) {
            menu_view.preview_open = !menu_view.preview_open;
          } else if (e.key.key == SDLK_O) {
            selected = 4;
            activate = true;
          } else if(e.key.key==SDLK_F3){
            const auto source=tables[selected<4?selected:source_table].source;
            choose_source(source==slam::AssetSource::WindowsDat?slam::AssetSource::AmigaAdf:slam::AssetSource::WindowsDat);
          } else if (e.key.key == SDLK_F2) {
            demo.open_import();
          }
        }
        if (e.type == SDL_EVENT_MOUSE_MOTION ||
            e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
          float x = (e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.x
                                                      : e.button.x),
                y = (e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.y
                                                      : e.button.y);
          int ww, wh;
          SDL_GetWindowSize(window, &ww, &wh);
          if (ww <= 0 || wh <= 0)
            continue;
          SDL_FPoint p{x * w / ww, y * h / wh};
          if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.button==SDL_BUTTON_LEFT){
            auto preview_box = boxes[6];
            preview_box.y -= 29.f * (preview_box.h / 25.f);
            preview_box.h *= 22.f / 25.f;
            if(options.settings.modern_menu && SDL_PointInRectFloat(&p,&preview_box)) {
              menu_view.preview_open = !menu_view.preview_open;
              continue;
            }
            bool handled=false;for(unsigned i=0;i<2;++i)if(SDL_PointInRectFloat(&p,&source_boxes[i])){choose_source(i?slam::AssetSource::AmigaAdf:slam::AssetSource::WindowsDat);handled=true;}
            if(handled)continue;
          }
          for (int i = 0; i < 7; ++i)
            if (SDL_PointInRectFloat(&p, &boxes[i])) {
              selected = i;
              activate = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                         e.button.button == SDL_BUTTON_LEFT;
            }
        }
        if (activate) {
          if (selected < 4) {
            start();
            if (process)
              break;
          } else if (selected == 4) {
            SDL_Event key{};
            key.type = SDL_EVENT_KEY_DOWN;
            key.key.key = SDLK_ESCAPE;
            options.handle(key);
          } else if (selected == 6) {
            demo.open_import();
          } else if (selected == 5)
            running = false;
        }
      }
      if (process)
        continue;
      if(selected<4)source_table=selected;
      std::array<slam::MenuTableView, 4> views;
      for (unsigned i = 0; i < 4; ++i)
        views[i] = {tables[i].title, tables[i].location().data / tables[i].dat,
                    fs::exists(tables[i].location().data / tables[i].dat) &&
                        fs::is_directory(tables[i].location().prepared),tables[i].source,
                    !tables[i].location(slam::AssetSource::WindowsDat).data.empty(),
                    !tables[i].location(slam::AssetSource::AmigaAdf).data.empty()};
      SDL_SetRenderDrawColor(renderer, 3, 5, 8, 255);
      SDL_RenderClear(renderer);
      demo.draw(renderer, w, h, demo_views, status, options.settings.language,
                options.settings.reduced_motion);
      options.draw(renderer, w, h);
      if (!capture.empty() && frames && frame + 1 == frames) {
        auto *s = SDL_RenderReadPixels(renderer, nullptr);
        check(s != nullptr);
        check(SDL_SaveBMP(s, capture.string().c_str()));
        SDL_DestroySurface(s);
      }
      SDL_RenderPresent(renderer);
      if(!trace.empty() && gamepad.connected())controller_frames.push_back({{"event","controller_frame"},{"selected",selected},{"options_open",options.open}});
      ++menu_frames;
      SDL_Delay(8);
    }
    process.stop();
    save();
    if (!trace.empty()) {
      std::ofstream f(trace);
      int logical_w = 0, logical_h = 0, pixel_w = 0, pixel_h = 0;
      SDL_GetWindowSize(window, &logical_w, &logical_h);
      SDL_GetRenderOutputSize(renderer, &pixel_w, &pixel_h);
      f << json{{"project", "Slamtilt Reborn"},
                {"screen", demo.screen_name()},
                {"language", options.settings.language},
                {"renderer", SDL_GetRendererName(renderer)},
                {"window_size", {logical_w, logical_h}},
                {"render_size", {pixel_w, pixel_h}},
                {"pixel_density", SDL_GetWindowPixelDensity(window)},
                {"preview_open", menu_view.preview_open},
                {"frames", menu_frames},
                {"elapsed_ms", (SDL_GetTicksNS() - menu_started) / 1e6},
                {"selected", selected},
                {"asset_source",slam::asset_source_name(tables[source_table].source)},
                {"original_menu", background != nullptr},
                {"options_open", options.open},
                {"menu_style",
                 options.settings.modern_menu ? "reborn" : "classic"},
                {"events", journal},
                {"controller_frames",controller_frames},
                {"status", status}}
               .dump(2)
        << '\n';
    }
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "Slam Tilt menu: " << e.what() << '\n';
    return 2;
  }
}
