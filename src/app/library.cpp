#include "app/library.h"
#include "assets/windows_table.h"
#include "core/atomic_file.h"
#include "import/import_media.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>

namespace slam::app {
namespace {
namespace fs = std::filesystem;
using nlohmann::json;
using reborn::Text;

constexpr std::array<AssetSource, 2> sources{AssetSource::WindowsDat, AssetSource::AmigaAdf};
constexpr std::size_t index_of(AssetSource source) { return source == AssetSource::AmigaAdf ? 1 : 0; }

fs::path path_of(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
std::string utf8(const fs::path &path) {
  const auto text = path.u8string();
  return {text.begin(), text.end()};
}

// The recipes for the import and the profiles of the tables, beside the installed program or in the sources.
fs::path installed_files() {
  const char *base = SDL_GetBasePath();
  const fs::path here = base ? path_of(base) : fs::path();
  for (const auto &candidate : {here / "share/slamtilt", here / ".." / "share/slamtilt", here / "slamtilt"})
    if (fs::exists(candidate / "table-profiles.json"))
      return fs::weakly_canonical(candidate);
  return {};
}

// Version 1.0 to 1.4 kept the scores of Mean Machines in a form of their own.
std::optional<Table::Records> converted(const fs::path &file, const Table::Records &present) {
  std::ifstream stream(file);
  const auto root = json::parse(stream, nullptr, false);
  if (!root.is_object() || !root.contains("entries") || !root["entries"].is_array())
    return std::nullopt;
  auto all = scores_of(present);
  for (const auto &entry : root["entries"]) {
    Score score{std::min<std::uint64_t>(entry.at("score").get<std::uint64_t>(), 999999999999ULL),
                entry.at("initials").get<std::string>()};
    for (char &c : score.initials)
      if (c < 'A' || c > 'Z')
        c = ' ';
    all.push_back(std::move(score));
  }
  std::stable_sort(all.begin(), all.end(), [](const Score &a, const Score &b) { return a.points > b.points; });
  Table::Records records{};
  for (std::size_t place = 0; place < 5 && place < all.size(); ++place) {
    auto points = all[place].points;
    for (std::size_t i = 6; i-- > 0; points /= 100)
      records[place * 10 + i] = std::uint8_t(points % 100 / 10 << 4 | points % 10);
    for (std::size_t i = 0; i < 3 && i < all[place].initials.size(); ++i)
      records[place * 10 + 6 + i] = std::uint8_t(all[place].initials[i]);
  }
  return records;
}
} // namespace

Library::Library(fs::path folder)
    : folder_(std::move(folder)),
      items_{{{"mean", "Mean Machines", "MEAN.DAT", {"Cars, races and a lot of rubber", "Autos, Rennen und viel Gummi"}, {}},
              {"pirate", "The Pirate", "PIRATE.DAT", {"Treasure, cannons and a crocodile", "Schätze, Kanonen und ein Krokodil"}, {}},
              {"space", "Ace of Space", "SPACE.DAT", {"Asteroids, aliens and big guns", "Asteroiden, Aliens und große Kanonen"}, {}},
              {"demon", "Night of the Demon", "DEMON.DAT", {"A haunted castle at midnight", "Ein Spukschloss um Mitternacht"}, {}}}} {
  fs::create_directories(folder_);
  recipes_ = installed_files();
  installed_ = !recipes_.empty();
  if (!installed_)
    recipes_ = path_of(SLAM_SOURCE_DIR) / "analysis";
  profiles_ = recipes_ / "table-profiles.json";
  read_places();
  statistics_.load(folder_ / "stats.json");
}

const Library::Item *Library::find(const std::string &id) const {
  const auto item = std::find_if(items_.begin(), items_.end(), [&](const Item &i) { return i.id == id; });
  return item == items_.end() ? nullptr : &*item;
}

bool Library::has(const Item &item, AssetSource source) const {
  const auto &place = item.places[index_of(source)];
  std::error_code error;
  return !place.data.empty() && fs::is_regular_file(place.data / item.file, error) &&
         fs::is_regular_file(place.data / "MAIN.DAT", error) && fs::is_directory(place.prepared, error);
}

std::optional<AssetSource> Library::choose(const Item &item, AssetSource wanted) const {
  if (has(item, wanted))
    return wanted;
  for (const auto source : sources)
    if (has(item, source))
      return source;
  return std::nullopt;
}

std::unique_ptr<Table> Library::open(const Item &item, AssetSource source) const {
  const auto &place = item.places[index_of(source)];
  return std::make_unique<Table>(profiles_, item.id, source, place.data, place.prepared);
}

reborn::Image Library::artwork(const Item &item, AssetSource source) const {
  try {
    const auto table = load_windows_table(item.places[index_of(source)].data / item.file);
    reborn::Image image(table.width, table.height);
    for (std::size_t i = 0; i < image.pixels.size(); ++i)
      image.pixels[i] = 0xFF000000U | std::uint32_t(table.rgba[i * 4]) << 16 | std::uint32_t(table.rgba[i * 4 + 1]) << 8 |
                        table.rgba[i * 4 + 2];
    return image;
  } catch (const std::exception &problem) {
    SDL_Log("%s: %s", item.title, problem.what());
    return {};
  }
}

// frontend.json has the form of the versions before 2.0, so that nobody has to import again.
void Library::read_places() {
  std::ifstream file(folder_ / "frontend.json");
  const auto root = json::parse(file, nullptr, false);
  const auto place = [](const json &value) {
    const auto text = [&](const char *name) {
      return value.is_object() && value.contains(name) && value[name].is_string() ? value[name].get<std::string>() : std::string();
    };
    return Place{path_of(text("data")), path_of(text("prepared"))};
  };
  for (auto &item : items_) {
    if (root.is_object() && root.contains("tables") && root["tables"].is_object() && root["tables"].contains(item.id)) {
      const auto &value = root["tables"][item.id];
      if (value.is_object() && value.contains("sources") && value["sources"].is_object()) {
        for (const auto source : sources)
          if (value["sources"].contains(asset_source_name(source)))
            item.places[index_of(source)] = place(value["sources"][asset_source_name(source)]);
      } else {
        item.places[0] = place(value);
      }
      continue;
    }
    std::ifstream old(folder_ / (std::string(item.id) + "-data-path.txt"));
    if (std::string line; std::getline(old, line) && !line.empty())
      item.places[0] = {path_of(line), path_of(line) / (std::string(item.id) + "-prepared")};
  }
}

void Library::write_places() const {
  json root{{"version", 1}, {"tables", json::object()}};
  for (const auto &item : items_) {
    json entry;
    for (const auto source : sources) {
      const auto &place = item.places[index_of(source)];
      entry["sources"][asset_source_name(source)] = {{"data", utf8(place.data)}, {"prepared", utf8(place.prepared)}};
    }
    const auto chosen = choose(item, AssetSource::WindowsDat).value_or(AssetSource::WindowsDat);
    entry["source"] = asset_source_name(chosen);
    entry["data"] = utf8(item.places[index_of(chosen)].data);
    entry["prepared"] = utf8(item.places[index_of(chosen)].prepared);
    root["tables"][item.id] = std::move(entry);
  }
  const auto file = folder_ / "frontend.json", temporary = folder_ / "frontend.json.tmp";
  {
    std::ofstream stream(temporary);
    stream << root.dump(2) << '\n';
    stream.flush();
    if (!stream)
      throw std::runtime_error("The import could not be saved");
  }
  atomic_replace_file(temporary, file);
}

std::vector<reborn::ImportNote> Library::import(const std::vector<fs::path> &files) {
  media::ImportPaths paths;
  const auto recipe = [&](const std::string &name) { return installed_ ? recipes_ / name : recipes_ / "import" / name; };
  paths.prefs = folder_;
  paths.mean_recipe = recipe("mean-demo-startup.json");
  paths.mean_profile = installed_ ? recipes_ / "mean-data.sha256" : path_of(SLAM_SOURCE_DIR) / "packaging/mean-data.sha256";
  paths.retail_recipes = {recipe("pirate-retail-startup.json"), recipe("space-retail-startup.json"), recipe("demon-retail-startup.json")};
  paths.amiga_metadata = installed_ ? recipes_ : recipes_ / "import";

  // The disks of the Amiga version may come one after the other.
  auto selection = pending_;
  for (const auto &file : files)
    if (std::find(selection.begin(), selection.end(), file) == selection.end())
      selection.push_back(file);
  const auto report = media::import_media(selection, paths);

  std::vector<reborn::ImportNote> notes;
  std::map<std::string, std::string> imported; // version, tables
  std::set<std::string> told;
  bool incomplete = false;
  for (const auto &result : report.tables) {
    const auto item = std::find_if(items_.begin(), items_.end(), [&](const Item &i) { return i.id == result.table; });
    if (item == items_.end())
      continue;
    if (result.state == media::TableState::Imported) {
      item->places[index_of(parse_asset_source(result.source))] = {result.data, result.prepared};
      auto &list = imported[result.version];
      list += (list.empty() ? "" : ", ") + std::string(item->title);
      continue;
    }
    if (const auto missing = result.detail.find(" of 5 "); result.source == "amiga" && missing != std::string::npos) {
      incomplete = true;
      if (!told.insert(result.detail).second)
        continue;
      // "Disks 2, 4 of 5 are missing."
      const auto start = result.detail.rfind("Disk", missing);
      const auto numbers = result.detail.substr(result.detail.find(' ', start) + 1, missing - result.detail.find(' ', start) - 1);
      const bool several = numbers.size() > 1;
      notes.push_back({false, {(several ? "Still missing: disks " : "Still missing: disk ") + numbers + " of 5",
                               (several ? "Es fehlen noch die Disketten " : "Es fehlt noch Diskette ") + numbers + " von 5"}});
      continue;
    }
    if (!told.insert(result.detail).second)
      continue;
    const std::string name = result.source == "amiga" ? "Amiga" : item->title;
    const char *german = result.state == media::TableState::Unsupported ? "Diese Ausgabe wird nicht unterstützt."
                         : result.state == media::TableState::Missing   ? "MAIN.DAT fehlt oder ist beschädigt; jeder Tisch braucht sie."
                                                                        : "Die Dateien sind beschädigt oder gehören zu einer unbekannten Ausgabe.";
    notes.push_back({false, {name + ": " + result.detail, name + ": " + german}});
  }
  pending_ = incomplete ? selection : std::vector<fs::path>();
  for (const auto &problem : report.problems) {
    if (!told.insert(problem).second)
      continue;
    Text text(problem);
    if (problem.rfind("No Slam Tilt game files", 0) == 0)
      text.german = "In der Auswahl sind keine Dateien von Slam Tilt.";
    else if (problem.find("Resurrection") != std::string::npos)
      text.german = "Das ist „Slam Tilt Resurrection“, ein anderes Spiel. Gebraucht wird das Original von 1996.";
    else if (const auto name = problem.find(": not a Slam Tilt disk"); name != std::string::npos)
      text.german = problem.substr(0, name) + ": keine Diskette von Slam Tilt";
    notes.push_back({false, std::move(text)});
  }
  if (!imported.empty()) {
    write_places();
    for (const auto &[version, tables] : imported)
      notes.insert(notes.begin(), {true, {version + ": " + tables, version + ": " + tables}});
  }
  return notes;
}

fs::path Library::records_file(const Item &item, AssetSource source) const {
  return folder_ / highscore_filename(item.id, source);
}

std::vector<Score> Library::scores(const Item &item, AssetSource source) const {
  PirateHighscores store;
  const auto records = store.load(records_file(item, source));
  return records ? scores_of(*records) : std::vector<Score>();
}

void Library::load_records(const Item &item, AssetSource source, Table &table) {
  const auto file = records_file(item, source);
  records_usable_ = true;
  try {
    if (fs::exists(file)) {
      if (const auto records = converted(file, table.records())) {
        auto backup = file;
        backup += ".native-backup";
        fs::copy_file(file, backup, fs::copy_options::skip_existing);
        if (!store_.save(file, *records))
          throw std::runtime_error(store_.error);
      }
    }
    if (const auto records = store_.load(file))
      table.set_records(*records);
    else if (!store_.error.empty())
      throw std::runtime_error(store_.error);
  } catch (const std::exception &problem) {
    // A damaged file stays as it is, and nothing is written over it.
    SDL_Log("Highscores of %s: %s", item.title, problem.what());
    records_usable_ = false;
  }
}

bool Library::save_records(const Item &item, AssetSource source, const Table::Records &records) {
  if (!records_usable_)
    return false;
  if (store_.save(records_file(item, source), records))
    return true;
  SDL_Log("Highscores of %s: %s", item.title, store_.error.c_str());
  return false;
}

void Library::played(const Item &item, AssetSource source, double seconds) {
  std::string error;
  if (!statistics_.record(std::string(item.id) + "-" + asset_source_name(source), std::uint64_t(seconds), error))
    SDL_Log("Statistics: %s", error.c_str());
}

ui::TableStats Library::statistics(const Item &item, AssetSource source) const {
  return statistics_.get(std::string(item.id) + "-" + asset_source_name(source));
}

} // namespace slam::app
