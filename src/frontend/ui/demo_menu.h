#pragma once
// Slamtilt Reborn main menu: a reimagining of the original Slam Tilt menu
// (chrome logo, four bevelled gold table buttons on a steel plate), plus
// highscores, help, credits and the import assistant. Presentation and
// navigation only: the caller owns import, launching and settings and reacts
// to the returned actions.
#include "assets/asset_source.h"
#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
namespace slam::ui {
struct ScoreEntry {
  std::uint64_t score = 0;
  std::string initials;
};
struct DemoTable {
  std::string id, title;
  std::filesystem::path dat; // preview artwork (Windows DAT); may be empty
  bool ready = false;
  AssetSource source = AssetSource::WindowsDat;
  bool pc_available = false, amiga_available = false;
  std::uint32_t games = 0;
  std::uint64_t seconds = 0;
  std::vector<ScoreEntry> scores; // best first, at most five
};
enum class DemoAction { None, Start, Options, Import, ImportFiles, ImportFolder, Quit, SourcePc, SourceAmiga };
struct DemoResult {
  DemoAction action = DemoAction::None;
  int table = 0;
};
enum class DemoScreen { Main, Scores, Help, Credits, Import };

// What the import assistant shows. States per table and source:
// "" (not part of the last import), "imported", "missing", "damaged", "unsupported".
struct ImportView {
  bool busy = false, has_result = false;
  std::array<std::string, 4> pc, amiga;
  std::vector<std::string> notes; // Plain-language details, most important first
};

// Reads the native highscore file of one table; missing or damaged files
// yield an empty list. Never touches original STTF/CFG data.
std::vector<ScoreEntry> load_table_scores(const std::filesystem::path &prefs,
                                          const std::string &table_id,
                                          AssetSource source);

class DemoMenu {
public:
  static constexpr float logical_w = 640, logical_h = 512;
  static constexpr std::uint64_t attract_after_ms = 30000, attract_page_ms = 7000;
  DemoMenu();
  ~DemoMenu();
  DemoMenu(const DemoMenu &) = delete;
  DemoMenu &operator=(const DemoMenu &) = delete;

  // `w`/`h` are the render output size; mouse coordinates must already be in
  // render pixels.
  DemoResult handle(const SDL_Event &, int w, int h,
                    const std::array<DemoTable, 4> &tables);
  void draw(SDL_Renderer *, int w, int h, const std::array<DemoTable, 4> &,
            const std::string &status, int language, bool reduced_motion);

  int table() const { return table_; }
  void set_table(int t) { table_ = (t % 4 + 4) % 4; }
  DemoScreen screen() const { return screen_; }
  const char *screen_name() const;
  bool attract() const { return attract_; }
  int main_selection() const { return main_selected_; }
  void open_import() { open(DemoScreen::Import); }
  ImportView &import_view() { return import_; }
  // Wakes the menu (e.g. after returning from a table).
  void note_activity();

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  DemoScreen screen_ = DemoScreen::Main;
  ImportView import_;
  int import_selected_ = 0;
  int main_selected_ = 0, table_ = 0, language_ = 0;
  bool attract_ = false;
  std::uint64_t last_input_ms_ = 0, attract_started_ms_ = 0;
  DemoResult activate_main(int item);
  void open(DemoScreen s);
};
} // namespace slam::ui
