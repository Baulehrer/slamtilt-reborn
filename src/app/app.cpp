#include "app/app.h"
#include "app/controls.h"
#include "app/library.h"
#include "app/sound.h"
#include "renderer/cabinet_dmd.h"
#include <reborn/shell.hpp>
#include <slamtilt_menu.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <utility>

namespace slam::app {
namespace {
namespace fs = std::filesystem;
using reborn::Text;

constexpr const char *app_title = "Slamtilt Reborn";

// Steel, gold and the orange light of the display.
reborn::Theme make_theme() {
  reborn::Theme theme;
  theme.title = app_title;
  theme.pattern = reborn::Theme::Pattern::metal;
  theme.skyTop = 0xFF0B0C12;
  theme.skyBottom = 0xFF2A3040;
  theme.panelDark = 0xFF0C0D12;
  theme.panel = 0xFF171A23;
  theme.panelRaised = 0xFF272C3A;
  theme.accent = 0xFFD98A12;
  theme.accentDark = 0xFF7A3E06;
  theme.accentLine = 0xFFFFD27A;
  theme.onAccent = 0xFF1A0E02;
  theme.highlight = 0xFFFFA62B;
  theme.onHighlight = 0xFF1A0E02;
  theme.ready = 0xFF8BE36A;
  theme.warning = 0xFFFF8A5C;
  theme.line = 0xFF4A5368;
  theme.text = 0xFFD3D7E0;
  theme.textMuted = 0xFF99A1B2;
  theme.textStrong = 0xFFFFFFFF;
  theme.mascot = reborn::decodePng(slamtilt_menu::mascot);
  return theme;
}

std::string grouped(std::uint64_t number, reborn::Language language) {
  std::string text = std::to_string(number);
  for (std::size_t i = text.size(); i > 3;)
    text.insert(i -= 3, 1, language == reborn::Language::german ? '.' : ',');
  return text;
}

std::string minutes(std::uint64_t seconds) {
  const auto total = seconds / 60;
  return total < 60 ? std::to_string(total) + " min" : std::to_string(total / 60) + " h " + std::to_string(total % 60) + " min";
}

const std::array<Text, action_count> &action_names() {
  static const std::array<Text, action_count> names{{{"Left flipper", "Linker Flipper"},
                                                     {"Right flipper", "Rechter Flipper"},
                                                     {"Launch the ball, new game", "Kugel abschießen, neues Spiel"},
                                                     {"Nudge to the left", "Nach links stoßen"},
                                                     {"Nudge to the right", "Nach rechts stoßen"},
                                                     {"Nudge upwards", "Nach oben stoßen"},
                                                     {"Special of the table, left", "Extra des Tisches, links"},
                                                     {"Special of the table, right", "Extra des Tisches, rechts"}}};
  return names;
}

// Where the table, the display and the scores are in the window, in parts of its size.
struct Layout {
  reborn::Rect table{0, 0, 1, 1}, dots, panel;
  bool beside = false; // the display stands beside the table
};

Layout arrange(int width, int height, int rows, bool wide, bool cabinet) {
  const auto w = float(width), h = float(height);
  const float table_aspect = float(Table::width) / float(rows);
  constexpr float dots_w = Table::dmd_width, dots_h = Table::dmd_height;
  Layout layout;
  if (cabinet)
    return layout;
  const float gap = std::round(h * 0.028f);
  const float table_w = std::round(h * table_aspect);
  const float room = w - table_w - 3 * gap;
  if (wide && room > h * 0.55f) {
    const float dot = std::max(1.f, std::floor(std::min(room, h * 1.0f) / dots_w));
    const float side_w = dot * dots_w;
    const float left = std::floor((w - table_w - gap - side_w) / 2), side = left + table_w + gap;
    const float top = std::round(h * 0.055f);
    const float below = top + dot * dots_h + gap;
    layout.beside = true;
    layout.table = {left / w, 0, table_w / w, 1};
    layout.dots = {side / w, top / h, side_w / w, dot * dots_h / h};
    layout.panel = {side / w, below / h, side_w / w, (h - below - top) / h};
    return layout;
  }
  // Above each other, as in the original.
  const float table_h = std::min((h - 2 * gap) / (1 + table_aspect * dots_h / dots_w), (w * 0.98f) / table_aspect);
  const float dot = std::max(1.f, std::floor(table_h * table_aspect / dots_w));
  const float used = dot * dots_h + gap + table_h, top = std::floor(std::max(0.f, (h - used - gap / 2) / 2)) + gap / 2;
  layout.dots = {std::floor((w - dot * dots_w) / 2) / w, std::floor(top) / h, dot * dots_w / w, dot * dots_h / h};
  layout.table = {0, (top + dot * dots_h + gap / 2) / h, 1, table_h / h};
  return layout;
}

// The options of the versions before 2.0, for the first start of this one.
reborn::Settings defaults(const fs::path &folder) {
  reborn::Settings settings;
  settings.language = reborn::systemLanguage();
  settings.format = reborn::Format::wide;
  std::ifstream file(folder / "options.json");
  if (!file)
    return settings;
  const auto old = nlohmann::json::parse(file, nullptr, false);
  if (!old.is_object())
    return settings;
  const auto number = [&](const char *name, double otherwise) {
    return old.contains(name) && old[name].is_number() ? old[name].get<double>() : otherwise;
  };
  const auto flag = [&](const char *name, bool otherwise) {
    return old.contains(name) && old[name].is_boolean() ? old[name].get<bool>() : otherwise;
  };
  const auto percent = [&](const char *name) { return std::clamp(int(std::lround(number(name, 1) * 100)), 0, 100); };
  settings.fullscreen = flag("fullscreen", settings.fullscreen);
  settings.volume = percent("volume");
  settings.music = percent("music_volume");
  settings.effects = percent("sfx_volume");
  settings.set("whole", flag("original_camera", true) ? 0 : 1);
  settings.set("smooth", flag("smooth_motion", false) ? 1 : 0);
  settings.set("dots", std::clamp(int(number("color", 0)), 0, 2));
  const auto bindings = [&](const char *name, const char *target) {
    if (old.contains(name) && old[name].is_array() && old[name].size() == action_count)
      for (std::size_t i = 0; i < action_count; ++i)
        if (old[name][i].is_number_integer())
          settings.set(target + std::to_string(i), old[name][i].get<int>());
  };
  bindings("keys", "key_");
  bindings("gamepad_buttons", "pad_");
  return settings;
}

class Application final : public reborn::Port {
public:
  explicit Application(const Options &options)
      : options_(options), library_(options.folder.empty() ? player_folder() : options.folder),
        shell_(*this, make_theme(), library_.folder() / "settings.txt", defaults(library_.folder())) {
    if (options.fullscreen && *options.fullscreen != shell_.settings().fullscreen) {
      shell_.settings().fullscreen = *options.fullscreen;
      shell_.settingsChanged();
    }
    for (std::size_t i = 0; i < action_count; ++i) {
      controls_.keys[i] = shell_.settings().number("key_" + std::to_string(i), controls_.keys[i]);
      controls_.buttons[i] = shell_.settings().number("pad_" + std::to_string(i), controls_.buttons[i]);
    }
    // One word above each table; the menu shows a part of the artwork.
    read_artwork();
  }

  void run() {
    if (!options_.import.empty())
      shell_.import(options_.import);
    if (!options_.table.empty()) {
      if (const auto *item = library_.find(options_.table)) {
        shell_.openAt(item->id);
        if (library_.choose(*item, wanted()) && play(*item) == Next::Quit)
          return;
      }
    }
    while (true) {
      const auto choice = shell_.startMenu();
      if (choice.what != reborn::Choice::What::start)
        return;
      const auto *item = library_.find(choice.entry);
      if (!item || play(*item) == Next::Quit)
        return;
    }
  }

  // --- For the menus -------------------------------------------------------------------------------------------

  std::vector<reborn::Entry> entries() override {
    std::vector<reborn::Entry> list;
    for (std::size_t i = 0; i < table_count; ++i) {
      const auto &item = library_.items()[i];
      reborn::Entry entry;
      entry.id = item.id;
      entry.title = item.title;
      entry.subtitle = item.about;
      const auto source = library_.choose(item, wanted());
      entry.playable = source.has_value();
      if (source) {
        const auto &art = artwork_[i];
        entry.cover = art.cover;
        entry.shots = art.shots;
        if (const auto scores = library_.scores(item, *source); !scores.empty()) {
          const auto &best = scores.front();
          entry.subtitle = {"Best: " + grouped(best.points, reborn::Language::english) + " · " + best.initials,
                            "Rekord: " + grouped(best.points, reborn::Language::german) + " · " + best.initials};
        }
        const std::string version = *source == AssetSource::AmigaAdf ? "Amiga" : "PC";
        const auto played = library_.statistics(item, *source);
        const std::string games = std::to_string(played.games);
        entry.status = {"Ready to play · " + version, "Spielbereit · " + version};
        if (played.games) {
          entry.status.english += " · played " + (played.games == 1 ? "once" : games + " times") + ", " + minutes(played.seconds);
          entry.status.german += " · " + games + "-mal gespielt, " + minutes(played.seconds);
        }
      }
      list.push_back(std::move(entry));
    }
    return list;
  }

  std::vector<reborn::Disk> disks() override {
    std::vector<reborn::Disk> list;
    for (const auto &item : library_.items()) {
      const bool windows = library_.has(item, AssetSource::WindowsDat), amiga = library_.has(item, AssetSource::AmigaAdf);
      reborn::Disk disk{item.title, windows || amiga, {}};
      if (disk.present)
        disk.note = windows && amiga ? Text("PC and Amiga", "PC und Amiga") : windows ? Text("PC") : Text("Amiga");
      list.push_back(std::move(disk));
    }
    return list;
  }

  std::vector<reborn::ImportNote> import(const std::vector<fs::path> &files) override {
    auto notes = library_.import(files);
    read_artwork();
    return notes;
  }

  Text diskHelp() override {
    return {"Slamtilt Reborn plays with the files of the original by Liquid Dezign (1996). PC version: the CD, an image of it "
            "(ISO, BIN/CUE), an archive (ZIP, 7z, RAR) or MAIN.DAT with the files of the tables. Amiga version 1.224: the five "
            "disks as ADF or DMS, or an installation for WHDLoad. Your files stay unchanged.",
            "Slamtilt Reborn spielt mit den Dateien des Originals von Liquid Dezign (1996). PC-Version: die CD, ihr Abbild (ISO, "
            "BIN/CUE), ein Archiv (ZIP, 7z, RAR) oder MAIN.DAT mit den Dateien der Tische. Amiga-Version 1.224: die fünf "
            "Disketten als ADF oder DMS, oder eine Installation für WHDLoad. Deine Dateien bleiben unverändert."};
  }
  std::string fileKinds() override {
    return "adf;ADF;dms;DMS;iso;ISO;bin;BIN;cue;CUE;img;IMG;zip;ZIP;7z;7Z;rar;RAR;lha;LHA;dat;DAT;gz;xz;adz;cab;CAB";
  }

  std::vector<reborn::Control> controls() override {
    std::vector<reborn::Control> list;
    for (std::size_t i = 0; i < action_count; ++i) {
      reborn::Control control;
      control.action = action_names()[i];
      control.key = [this, i] { return reborn::keyName(SDL_Scancode(controls_.keys[i]), shell_.language()); };
      control.button = [this, i] {
        const std::string name = reborn::buttonName(SDL_GamepadButton(controls_.buttons[i]));
        const auto action = Action(i);
        return action == Action::Plunger                                          ? name + " / RT"
               : action >= Action::NudgeLeft && action <= Action::NudgeUp ? name + " / Stick"
                                                                                  : name;
      };
      control.setKey = [this, i](SDL_Scancode key) {
        rebind(controls_.keys, i, int(key));
        write_bindings();
      };
      control.setButton = [this, i](SDL_GamepadButton button) {
        rebind(controls_.buttons, i, int(button));
        write_bindings();
      };
      list.push_back(std::move(control));
    }
    reborn::Control players;
    players.action = {"New game or more players", "Neues Spiel oder mehr Spieler"};
    players.key = [] { return std::string("F1 – F8"); };
    players.button = [] { return std::string("–"); };
    list.push_back(std::move(players));
    return list;
  }
  void resetControls() override {
    controls_.keys = default_keys;
    controls_.buttons = default_buttons;
    write_bindings();
  }

  std::vector<Text> about() override {
    return {std::string(app_title) + " " SLAMTILT_VERSION,
            {"The four tables of the pinball game \"Slam Tilt\" (Liquid Dezign and 21st Century Entertainment, 1996) with the "
             "rules and the physics of the original program, translated for the computers of today.",
             "Die vier Tische des Flipperspiels „Slam Tilt“ (Liquid Dezign und 21st Century Entertainment, 1996) mit den Regeln "
             "und der Physik des Originalprogramms, übersetzt für heutige Computer."},
            {"Each table keeps its highscores, apart for the PC and the Amiga version. Nothing of the original is part of this "
             "program; pictures, sounds and music come from your own files.",
             "Jeder Tisch merkt sich seine Rekorde, getrennt nach PC- und Amiga-Version. Vom Original ist nichts Teil dieses "
             "Programms; Bilder, Klänge und Musik kommen aus deinen eigenen Dateien."},
            {"The rights to the original game stay with its owners.", "Die Rechte am Original bleiben bei seinen Inhabern."},
            {"Further parts: libxmp (MIT) for the music, libarchive (BSD) for archives, ancient (BSD) for packed Amiga files, "
             "nlohmann/json (MIT).",
             "Weitere Teile: libxmp (MIT) für die Musik, libarchive (BSD) für Archive, ancient (BSD) für gepackte "
             "Amiga-Dateien, nlohmann/json (MIT)."}};
  }

  std::vector<reborn::Option> options() override {
    using Tab = reborn::Option::Tab;
    std::vector<reborn::Option> list;
    const auto add = [&](Tab tab, Text label, const char *name, std::vector<Text> choices) {
      reborn::Option option;
      option.tab = tab;
      option.label = std::move(label);
      option.choices = std::move(choices);
      option.get = [this, name] { return shell_.settings().number(name, 0); };
      option.set = [this, name](int value) { shell_.settings().set(name, value); };
      list.push_back(std::move(option));
    };
    add(Tab::picture, {"Table", "Tisch"}, "whole", {{"Scrolls with the ball", "Folgt der Kugel"}, {"All of it", "Ganz zu sehen"}});
    add(Tab::picture, {"Motion", "Bewegung"}, "smooth", {{"Original", "Original"}, {"Smooth", "Weich"}});
    add(Tab::picture, {"Display", "Anzeige"}, "dots",
        {{"Original", "Original"}, {"Amber", "Bernstein"}, {"White", "Weiß"}, {"Red", "Rot"}, {"Blue", "Blau"}});
    reborn::Option players;
    players.tab = Tab::game;
    players.label = {"Players", "Spieler"};
    for (int i = 1; i <= 8; ++i)
      players.choices.emplace_back(std::to_string(i));
    players.get = [this] { return players_wanted() - 1; };
    players.set = [this](int value) { shell_.settings().set("players", value + 1); };
    list.push_back(std::move(players));
    const bool both = std::any_of(library_.items().begin(), library_.items().end(), [&](const auto &item) {
      return library_.has(item, AssetSource::WindowsDat) && library_.has(item, AssetSource::AmigaAdf);
    });
    if (both && !table_) {
      add(Tab::game, {"Version", "Version"}, "amiga", {"PC", "Amiga"});
      list.back().set = [this](int value) {
        shell_.settings().set("amiga", value);
        read_artwork();
      };
    }
    return list;
  }

  Abilities abilities() override {
    Abilities can;
    can.music = can.effects = true;
    can.stereo = false;
    can.decorates = true;
    can.folders = true;
    can.disks = false;
    return can;
  }

  void decorate(reborn::Canvas &canvas) override {
    if (!table_ || cabinet_)
      return;
    const auto &theme = shell_.theme();
    const auto place = [&](const reborn::Rect &part, float more) {
      return reborn::Rect{part.x * canvas.width() - more, part.y * canvas.height() - more, part.w * canvas.width() + 2 * more,
                          part.h * canvas.height() + 2 * more};
    };
    canvas.outline(place(layout_.dots, 5), reborn::faded(theme.line, 0.9f), 2);
    if (!layout_.beside)
      return;
    const auto box = place(layout_.panel, 5);
    canvas.box(box, reborn::faded(theme.panelDark, 0.82f));
    canvas.outline(box, reborn::faded(theme.line, 0.9f), 2);
    canvas.box({box.x, box.y, 5, box.h}, theme.accent);
    const auto say = [&](const Text &text) { return text.in(shell_.language()); };
    const float x = box.x + 30, w = box.w - 60, unit = std::clamp(box.h / 460, 0.62f, 1.25f);
    float y = box.y + 20 * unit;
    canvas.textIn({x, y, w, 40 * unit}, item_->title, reborn::Face::bold, 30 * unit, theme.textStrong);
    y += 50 * unit;
    canvas.textIn({x, y, w, 20 * unit}, reborn::upper(say({"Highscores", "Rekorde"})), reborn::Face::semibold, 12.5f * unit, theme.highlight,
                  reborn::Align::left, 1.5f);
    y += 28 * unit;
    int rank = 1;
    for (const auto &score : scores_) {
      const reborn::Rect row{x, y, w, 32 * unit};
      canvas.textIn({row.x, row.y, 30 * unit, row.h}, std::to_string(rank++), reborn::Face::semibold, 16 * unit, theme.textMuted);
      canvas.textIn({row.x + 34 * unit, row.y, 120 * unit, row.h}, score.initials, reborn::Face::bold, 19 * unit, theme.text);
      canvas.textIn(row, grouped(score.points, shell_.language()), reborn::Face::bold, 19 * unit, theme.textStrong, reborn::Align::right);
      y += 34 * unit;
    }
    if (scores_.empty())
      canvas.textIn({x, y, w, 30 * unit}, say({"None yet", "Noch keine"}), reborn::Face::regular, 16 * unit, theme.textMuted);
    // At the bottom: what to press now.
    const auto press = [&](Action action) {
      const auto i = std::size_t(action);
      return with_pad_ ? reborn::buttonName(SDL_GamepadButton(controls_.buttons[i])) : reborn::keyName(SDL_Scancode(controls_.keys[i]), shell_.language());
    };
    const bool typing = table_->asks_initials(), playing = table_->playing();
    const float bottom = box.y + box.h;
    const reborn::Rect call{x, bottom - 112 * unit, w, 30 * unit};
    if (typing)
      canvas.textIn(call, with_pad_ ? say({"New highscore: up/down for the letter, right for the next one, A to finish",
                                               "Neuer Rekord: hoch/runter wählt, rechts weiter, A fertig"})
                                    : say({"New highscore: type your initials", "Neuer Rekord: Tippe deine Initialen"}),
                    reborn::Face::bold, 18 * unit, theme.highlight);
    else if (!playing)
      canvas.textIn(call, say({"New game: ", "Neues Spiel: "}) + press(Action::Plunger), reborn::Face::bold, 20 * unit, theme.highlight);
    canvas.box({x, bottom - 74 * unit, w, 1}, theme.line);
    canvas.textIn({x, bottom - 66 * unit, w, 22 * unit},
                  say({"Flippers: ", "Flipper: "}) + press(Action::LeftFlipper) + " / " + press(Action::RightFlipper) + "   ·   " +
                      say({"Launch: ", "Abschuss: "}) + press(Action::Plunger),
                  reborn::Face::semibold, 13.5f * unit, theme.textMuted);
    canvas.textIn({x, bottom - 40 * unit, w, 22 * unit},
                  say({"Nudge: ", "Stoßen: "}) + press(Action::NudgeLeft) + " / " + press(Action::NudgeRight) + " / " + press(Action::NudgeUp) +
                      "   ·   " + say({"Menu: ", "Menü: "}) + (with_pad_ ? "Start" : "Esc"),
                  reborn::Face::semibold, 13.5f * unit, theme.textMuted);
  }

private:
  enum class Next { StartMenu, Quit };
  struct Artwork {
    reborn::Image cover;
    std::vector<reborn::Image> shots;
  };

  AssetSource wanted() { return shell_.settings().number("amiga", 0) ? AssetSource::AmigaAdf : AssetSource::WindowsDat; }
  int players_wanted() { return std::clamp(shell_.settings().number("players", 1), 1, 8); }

  void read_artwork() {
    for (std::size_t i = 0; i < table_count; ++i) {
      const auto &item = library_.items()[i];
      artwork_[i] = {};
      const auto source = library_.choose(item, wanted());
      if (!source)
        continue;
      if (const auto image = library_.artwork(item, *source); !image.empty()) {
        artwork_[i].cover = image.crop(0, 60, 320, 240);
        artwork_[i].shots = {image.crop(0, 0, 320, 213), image.crop(0, 380, 320, 213)};
      }
    }
  }

  void write_bindings() {
    for (std::size_t i = 0; i < action_count; ++i) {
      shell_.settings().set("key_" + std::to_string(i), controls_.keys[i]);
      shell_.settings().set("pad_" + std::to_string(i), controls_.buttons[i]);
    }
  }

  // --- Playing -------------------------------------------------------------------------------------------------

  Next play(const Library::Item &item) {
    const auto source = library_.choose(item, wanted()).value();
    std::unique_ptr<Table> table;
    try {
      table = library_.open(item, source);
    } catch (const std::exception &problem) {
      SDL_Log("%s: %s", item.title, problem.what());
      shell_.message({std::string(item.title) + ": " + problem.what(), std::string(item.title) + ": Die Dateien sind unbrauchbar. Bitte lade das Original noch einmal."});
      return Next::StartMenu;
    }
    library_.load_records(item, source, *table);
    std::unique_ptr<Sound> sound;
    if (!options_.silent)
      sound = std::make_unique<Sound>(item.id, *table);
    item_ = &item;
    source_ = source;
    table_ = table.get();
    sound_ = sound.get();
    records_ = table->records();
    scores_ = scores_of(records_);
    late_ = 0;
    with_pad_ = !shell_.gamepads().empty();
    letter_ = -1;
    double seconds = 0;
    controls_.release();
    controls_.take();
    SDL_HideCursor();
    shell_.pace(0);
    std::optional<Next> next;
    try {
      // The imported state begins with a game for one player.
      if (!table->playing() || players_wanted() > 1)
        table->start(unsigned(players_wanted()));
      if (sound)
        sound->pause(false);
      while (!next)
        next = picture(seconds);
    } catch (const std::exception &problem) {
      // The translated program met something it does not know.
      SDL_Log("%s, step %llu: %s", item.title, static_cast<unsigned long long>(table->steps()), problem.what());
      shell_.message({"The table had to stop: " + std::string(problem.what()), "Der Tisch musste anhalten: " + std::string(problem.what())});
      next = Next::StartMenu;
    }
    library_.played(item, source, seconds);
    table_ = nullptr;
    sound_ = nullptr;
    return *next;
  }

  std::optional<Next> picture(double &played) {
    SDL_Event event;
    while (shell_.next(event))
      handle(event);
    if (shell_.wantsQuit())
      return Next::Quit;
    if (shell_.wantsMenu() || std::exchange(menu_, false))
      if (const auto next = menu())
        return next;
    const double passed = shell_.pace(0);
    played += passed;
    controls_.pass(passed);
    apply();
    late_ += std::uint64_t(passed * 1e9 + 0.5);
    for (; late_ >= Table::step_ns; late_ -= Table::step_ns)
      table_->step();
    if (sound_) {
      const auto &settings = shell_.settings();
      sound_->levels(settings.volume, settings.music, settings.effects);
      sound_->pump();
    }
    keep_records();
    show();
    return std::nullopt;
  }

  void handle(const SDL_Event &event) {
    if (event.type == SDL_EVENT_KEY_DOWN)
      with_pad_ = false;
    else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
      with_pad_ = true;
    if (table_->asks_initials()) {
      type(event);
      if (event.type == SDL_EVENT_KEY_UP || event.type == SDL_EVENT_GAMEPAD_BUTTON_UP)
        controls_.handle(event); // A flipper held until now.
      return;
    }
    letter_ = -1;
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
      if (event.key.scancode >= SDL_SCANCODE_F1 && event.key.scancode <= SDL_SCANCODE_F8) {
        controls_.release();
        apply();
        table_->start(unsigned(event.key.scancode - SDL_SCANCODE_F1) + 1);
        return;
      }
      if (event.key.key == SDLK_P && !bound(event.key.scancode)) {
        menu_ = true;
        return;
      }
    }
    controls_.handle(event);
  }

  void apply() {
    for (const auto &change : controls_.take()) {
      if (change.action == Action::Plunger && change.down && !table_->playing())
        table_->start(unsigned(players_wanted()));
      else
        table_->act(change.action, change.down);
    }
  }

  bool bound(SDL_Scancode key) const {
    return std::find(controls_.keys.begin(), controls_.keys.end(), int(key)) != controls_.keys.end();
  }

  // The original asks for three letters. With a gamepad, up and down change the last one.
  void type(const SDL_Event &event) {
    static constexpr std::string_view letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
    if (event.type == SDL_EVENT_KEY_DOWN) {
      const auto key = event.key.key;
      letter_ = -1;
      if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
        table_->type('\r');
      else if (key == SDLK_BACKSPACE)
        table_->type('\b');
      else if ((key >= SDLK_A && key <= SDLK_Z) || (key >= SDLK_0 && key <= SDLK_9) || key == SDLK_SPACE)
        table_->type(char(key));
    } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
      const auto count = int(letters.size());
      switch (event.gbutton.button) {
      case SDL_GAMEPAD_BUTTON_DPAD_UP:
      case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        if (letter_ >= 0)
          table_->type('\b');
        letter_ = letter_ < 0 ? 0 : (letter_ + (event.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_DOWN ? 1 : count - 1)) % count;
        table_->type(letters[std::size_t(letter_)]);
        break;
      case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: letter_ = -1; break; // on to the next one
      case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
      case SDL_GAMEPAD_BUTTON_EAST:
        letter_ = -1;
        table_->type('\b');
        break;
      case SDL_GAMEPAD_BUTTON_SOUTH:
        letter_ = -1;
        table_->type('\r');
        break;
      default: break;
      }
    }
  }

  void keep_records() {
    const auto now = table_->records();
    if (now == records_ || (table_->playing() && std::string_view(item_->id) != "pirate"))
      return;
    records_ = now;
    scores_ = scores_of(now);
    if (!library_.save_records(*item_, source_, now))
      shell_.message({"The highscores could not be saved.", "Die Rekorde ließen sich nicht speichern."});
  }

  void show() {
    auto &settings = shell_.settings();
    auto &video = shell_.video();
    const bool whole = cabinet_ || settings.number("whole", 0) != 0;
    const auto view = table_->draw(late_, whole, settings.number("smooth", 0) != 0);
    layout_ = arrange(video.width(), video.height(), view.rows, settings.format == reborn::Format::wide, cabinet_);
    reborn::Frame frame;
    frame.pixels = table_->pixels().data();
    frame.width = Table::width;
    frame.height = Table::height + Table::border;
    frame.pixelAspect = 1;
    frame.area = layout_.table;
    frame.part = {0, view.top, float(Table::width), float(view.rows)};

    static constexpr std::array<std::uint32_t, 4> full{0xFFFF9F00, 0xFFFFFFFF, 0xFFFF3020, 0xFF4F9BFF};
    const int choice = std::clamp(settings.number("dots", 0), 0, int(full.size()));
    std::array<std::uint32_t, 4> colours{};
    for (unsigned level = 0; level < 4; ++level) {
      colours[level] = table_->dmd_colour(level);
      if (choice) {
        const auto colour = full[std::size_t(choice - 1)];
        const auto part = [&](unsigned shift) { return (colour >> shift & 255U) * level / 3 << shift; };
        colours[level] = 0xFF000000U | part(16) | part(8) | part(0);
      }
    }
    const auto &levels = table_->dmd_levels();
    std::transform(levels.begin(), levels.end(), lamps_.begin(), [&](std::uint8_t level) { return colours[level]; });
    if (cabinet_) {
      std::array<std::uint8_t, Table::dmd_width * Table::dmd_height * 4> rgba;
      for (std::size_t i = 0; i < lamps_.size(); ++i)
        for (unsigned c = 0; c < 4; ++c)
          rgba[i * 4 + c] = c == 3 ? 255 : std::uint8_t(lamps_[i] >> (16 - 8 * c));
      cabinet_display_.draw(rgba.data());
      shell_.show(frame);
      return;
    }
    const reborn::Dots dots{lamps_.data(), Table::dmd_width, Table::dmd_height, layout_.dots};
    shell_.show(frame, &dots);
  }

  std::optional<Next> menu() {
    if (sound_)
      sound_->pause(true);
    controls_.release();
    apply();
    const auto choice = shell_.pauseMenu();
    SDL_HideCursor();
    shell_.pace(0); // the time in the menu does not count
    if (sound_)
      sound_->pause(false);
    if (choice.what == reborn::Choice::What::quit)
      return Next::Quit;
    if (choice.what == reborn::Choice::What::startMenu)
      return Next::StartMenu;
    return std::nullopt;
  }

  Options options_;
  Library library_;
  std::array<Artwork, table_count> artwork_;
  Controls controls_;
  CabinetDmd cabinet_display_;
  const bool cabinet_ = cabinet_dmd_enabled();

  // The running table.
  Table *table_ = nullptr;
  Sound *sound_ = nullptr;
  const Library::Item *item_ = nullptr;
  AssetSource source_ = AssetSource::WindowsDat;
  Table::Records records_{};
  std::vector<Score> scores_;
  std::uint64_t late_ = 0; // nanoseconds since the last step
  bool with_pad_ = false;  // the last input came from a gamepad
  int letter_ = -1;        // of the initials, while a gamepad changes it
  bool menu_ = false;
  Layout layout_;
  std::array<std::uint32_t, Table::dmd_width * Table::dmd_height> lamps_{};

  reborn::Shell shell_;
};
} // namespace

std::filesystem::path player_folder() {
  // The folder of the versions before 2.0.
  char *path = SDL_GetPrefPath("SlamTiltNative", "SlamTilt");
  if (!path)
    return reborn::userFolder("slamtilt-reborn");
  const std::string utf8 = path;
  SDL_free(path);
  return fs::path(std::u8string(utf8.begin(), utf8.end()));
}

bool check(const fs::path &folder) {
  const Library library(folder);
  bool any = false, good = true;
  for (const auto &item : library.items())
    for (const auto source : {AssetSource::WindowsDat, AssetSource::AmigaAdf}) {
      if (!library.has(item, source))
        continue;
      any = true;
      std::cout << item.id << (source == AssetSource::AmigaAdf ? " (Amiga): " : " (PC): ");
      try {
        const auto table = library.open(item, source);
        table->act(Action::Plunger, true);
        for (int step = 0; step < 4000; ++step) {
          if (step == 300)
            table->act(Action::Plunger, false);
          if (step % 100 == 0) {
            table->act(Action::LeftFlipper, step % 200 == 0);
            table->act(Action::RightFlipper, step % 200 == 0);
            table->draw(0, false, false);
          }
          table->step();
        }
        std::cout << "ok\n";
      } catch (const std::exception &problem) {
        good = false;
        std::cout << problem.what() << '\n';
      }
    }
  if (!any)
    std::cout << "No tables are imported.\n";
  return any && good;
}

int run(const Options &options) {
  SDL_SetAppMetadata(app_title, SLAMTILT_VERSION, "slamtilt-reborn");
  // A pinball cabinet sends keys for its buttons and would act twice.
  if (const char *mode = SDL_getenv("SLAMTILT_CABINET_KEYBOARD"); mode && mode[0] == '1')
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0x0000/0x0001");
  Application(options).run();
  return 0;
}

} // namespace slam::app
