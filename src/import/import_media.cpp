#include "import/import_media.h"

#include "assets/amiga_disk.h"
#include "assets/mean_import.h"
#include "core/sha256.h"
#include "import/media.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>

namespace fs = std::filesystem;

namespace slam::media {
namespace {

const char *const kTables[4] = {"mean", "pirate", "space", "demon"};
const char *const kDatNames[4] = {"MEAN.DAT", "PIRATE.DAT", "SPACE.DAT", "DEMON.DAT"};

// The Windows table and shared files are identical on every known Windows
// release (UK/US/German CDs, budget re-releases, downloads).
const std::map<std::string, std::string> kWindowsFiles = {
    {"1169210c52fb4cb8785a0ef87e42bcabbc9d7b17bf9b9062f4642fb2cb69755f", "MEAN.DAT"},
    {"6050b576678ec9b1878c203c057089b1c2499cdfd4a1ebdd7220f9d665fac7d6", "PIRATE.DAT"},
    {"18a308bdfa9fe141f57d4462a44dc4dd69cb32c35f9e6f83462fce770600115b", "SPACE.DAT"},
    {"0d78f5dbc069c5082cecce06f9620385288f615c03c83696483a43f272069c4d", "DEMON.DAT"},
    {"e82addadc9b40b172615983034825ebf3e077c3ff3c167531520c50dd8c9188c", "MAIN.DAT"},
};

// Known Amiga disk 1 variants (all v1.224) for the version label.
const std::map<std::string, std::string> kAmigaDisk1 = {
    {"aabadef0246d7888ef3dda1a2a2257936c3d3c7a2d144f548fb9469ecaaeecdf", "original disk 1"},
    {"724fc0f506a9bdfd56d3e45a17cec3fd03a17d3411e688eef97821950810f520", "DLM disk 1"},
    {"a099da1428c60502fe5c8ddf60062b34d5da8d1c58208f3af9208d1a836fbc4d", "DLM disk 1, alternate"},
    {"65c26b933380018042ab0654fb036876a45de4b004729b1a30b5dc8c8ae76f05", "68040 fix disk 1"},
    {"35a05f15d152c6ae246ce6a25ffea5808a1948c4fe5feb756f33652286f22fb9", "HD Ninja disk 1"},
};

// Disk images that are known to be bad copies, with what is wrong.
const std::map<std::string, std::string> kBadDisks = {
    {"ea732488ec862e6432a35daffd2457f501f50509edf2769cf4c5ced3f0a3c6fc",
     "Disk 4 is a damaged copy (2 bytes in Space.Bin are wrong; a common TOSEC dump). "
     "Use another copy of disk 4."},
};

std::string lower(std::string s) {
  for (auto &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
std::string leaf(const std::string &p) {
  const auto s = p.find_last_of('/');
  return s == std::string::npos ? p : p.substr(s + 1);
}
std::string top(const std::string &p) {
  const auto s = p.find('/');
  return s == std::string::npos ? p : p.substr(0, s);
}
bool is_adf(const Bytes &b) { return b.size() == 901120 && b[0] == 'D' && b[1] == 'O' && b[2] == 'S'; }

fs::path unique_dir(const fs::path &prefs, const std::string &stem) {
  const auto t = std::chrono::steady_clock::now().time_since_epoch().count();
  fs::path p = prefs / (stem + "-" + std::to_string(t));
  for (unsigned n = 1; fs::exists(p); ++n) p = prefs / (stem + "-" + std::to_string(t) + "-" + std::to_string(n));
  return p;
}

void write(const fs::path &p, const Bytes &b) {
  fs::create_directories(p.parent_path());
  std::ofstream o(p, std::ios::binary);
  o.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
  if (!o) throw std::runtime_error("Cannot write " + p.filename().string());
}

// Turns low-level importer errors into something a player can act on.
std::string plain(const std::string &e) {
  if (e.find("Missing Slam Tilt ADF disk") != std::string::npos) {
    const auto at = e.find("disk ");
    return "Disk " + e.substr(at + 5, 1) + " of 5 is missing.";
  }
  if (e.find("duplicate disk") != std::string::npos) return "Two different copies of the same disk were selected.";
  if (e.find("SLAM") != std::string::npos || e.find("checksum") != std::string::npos)
    return "A disk is damaged: its game data cannot be unpacked.";
  if (e.find("shared graphics") != std::string::npos)
    return "This version stores its game program packed (StoneCracker/RNC). Packed programs are not supported yet.";
  if (e.find("profile mismatch") != std::string::npos || e.find("differs") != std::string::npos)
    return "The files do not match any known release.";
  return e;
}

void windows(const std::vector<File> &files, const ImportPaths &paths, Report &report) {
  // Exact files first, then same-named files with other content (damaged/unknown).
  std::map<std::string, const File *> found;
  std::map<std::string, std::string> origin, wrong;
  for (const auto &f : files) {
    const auto name = lower(leaf(f.path));
    const bool dat_name = name == "mean.dat" || name == "pirate.dat" || name == "space.dat" ||
                          name == "demon.dat" || name == "main.dat";
    if (!dat_name || f.data.size() < 50000) continue; // Amiga .dat files are tiny.
    const auto hash = sha256(f.data);
    const auto known = kWindowsFiles.find(hash);
    if (known != kWindowsFiles.end()) {
      if (!found.count(known->second)) { found[known->second] = &f; origin[known->second] = top(f.path); }
    } else {
      auto upper = name;
      std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
      wrong[upper] = f.path;
    }
  }
  for (unsigned i = 0; i < 4; ++i) {
    TableResult r;
    r.table = kTables[i];
    r.source = "windows";
    const auto dat = std::string(kDatNames[i]);
    if (!found.count(dat)) {
      if (wrong.count(dat)) {
        r.state = TableState::Damaged;
        r.detail = dat + " was found (" + wrong[dat] + ") but its content is not a known release; the file may be damaged.";
        report.tables.push_back(r);
      }
      continue;
    }
    r.version = "Windows (" + origin[dat] + ")";
    if (!found.count("MAIN.DAT")) {
      r.state = TableState::Missing;
      r.detail = wrong.count("MAIN.DAT") ? "MAIN.DAT is damaged or from an unknown release."
                                         : "MAIN.DAT is missing; it is needed for every table.";
      report.tables.push_back(r);
      continue;
    }
    const auto stage = unique_dir(paths.prefs, std::string(".stage-") + kTables[i]);
    const auto dest = unique_dir(paths.prefs, std::string(kTables[i]) + "-menu-data");
    try {
      write(stage / "DAT" / dat, found[dat]->data);
      write(stage / "DAT" / "MAIN.DAT", found["MAIN.DAT"]->data);
      if (i == 0)
        import_mean({}, stage / "DAT", dest, paths.mean_recipe, paths.mean_profile);
      else
        import_retail({}, stage / "DAT", dest, paths.retail_recipes[i - 1]);
      r.state = TableState::Imported;
      r.data = dest;
      r.prepared = dest / (std::string(kTables[i]) + "-prepared");
      report.created.push_back(dest);
    } catch (const std::exception &e) {
      std::error_code ec;
      fs::remove_all(dest, ec);
      r.state = TableState::Damaged;
      r.detail = plain(e.what());
    }
    std::error_code ec;
    fs::remove_all(stage, ec);
    report.tables.push_back(r);
  }
}

void amiga_result(Report &report, const std::string &version, const fs::path &root, const std::string &error) {
  for (const auto *t : kTables) {
    TableResult r;
    r.table = t;
    r.source = "amiga";
    r.version = version;
    if (error.empty()) {
      r.state = TableState::Imported;
      r.data = root / t;
      r.prepared = root / t / (std::string(t) + "-prepared");
    } else {
      r.state = error.find("not supported") != std::string::npos ? TableState::Unsupported : TableState::Damaged;
      r.detail = error;
    }
    report.tables.push_back(r);
  }
}

void amiga_import(AmigaFiles inputs, const std::string &version, const ImportPaths &paths, Report &report) {
  const auto dest = unique_dir(paths.prefs, "amiga-import");
  try {
    import_amiga_files(std::move(inputs), dest, paths.amiga_metadata, paths.mean_profile);
    report.created.push_back(dest);
    amiga_result(report, version, dest, {});
  } catch (const std::exception &e) {
    std::error_code ec;
    fs::remove_all(dest, ec);
    amiga_result(report, version, {}, plain(e.what()));
  }
}

void amiga_disks(const std::vector<File> &files, const ImportPaths &paths, Report &report) {
  // Pick one image per disk number; prefer copies that are not known to be bad.
  std::map<unsigned, std::vector<const File *>> slots;
  std::set<std::string> seen;
  for (const auto &f : files) {
    if (!is_adf(f.data)) continue;
    const auto hash = sha256(f.data);
    if (!seen.insert(hash).second) continue;
    try {
      slots[amiga_adf_slot(f.data)].push_back(&f);
    } catch (...) {
      report.problems.push_back(leaf(f.path) + ": not a Slam Tilt disk");
    }
  }
  if (slots.empty()) return;
  std::vector<Bytes> chosen;
  std::string bad, version = "Amiga v1.224";
  for (unsigned n = 1; n <= 5; ++n) {
    auto it = slots.find(n);
    if (it == slots.end()) continue;
    const File *pick = nullptr;
    for (const auto *f : it->second)
      if (!kBadDisks.count(sha256(f->data))) { pick = f; break; }
    if (!pick) {
      pick = it->second.front();
      bad = kBadDisks.at(sha256(pick->data));
    }
    if (n == 1) {
      const auto v = kAmigaDisk1.find(sha256(pick->data));
      if (v != kAmigaDisk1.end()) version += " (" + v->second + ")";
    }
    chosen.push_back(pick->data);
  }
  std::string missing;
  for (unsigned n = 1; n <= 5; ++n)
    if (!slots.count(n)) missing += (missing.empty() ? "" : ", ") + std::to_string(n);
  if (!missing.empty())
    missing = (missing.size() == 1 ? "Disk " : "Disks ") + missing + " of 5 " + (missing.size() == 1 ? "is" : "are") + " missing.";
  if (!bad.empty() || !missing.empty()) {
    amiga_result(report, version, {}, bad.empty() ? missing : missing.empty() ? bad : bad + " " + missing);
    return;
  }
  AmigaFiles inputs;
  try {
    inputs = read_amiga_adf_set(chosen);
  } catch (const std::exception &e) {
    amiga_result(report, version, {}, plain(e.what()));
    return;
  }
  amiga_import(std::move(inputs), version, paths, report);
}

// Hard-disk installs (WHDLoad and similar): the game files lie in one folder.
void amiga_installs(const std::vector<File> &files, const ImportPaths &paths, Report &report) {
  std::set<std::string> roots;
  for (const auto &f : files) {
    const auto p = lower(f.path);
    if (p.size() >= 9 && p.compare(p.size() - 9, 9, "/mean.bin") == 0 && f.data.size() > 100000)
      roots.insert(f.path.substr(0, f.path.size() - 9));
  }
  for (const auto &root : roots) {
    AmigaFiles inputs;
    for (const auto &f : files) {
      if (f.path.compare(0, root.size() + 1, root + "/") != 0) continue;
      const auto rel = lower(f.path.substr(root.size() + 1));
      if (rel.find('/') != std::string::npos && rel.rfind("flippers/", 0) != 0) continue;
      inputs.emplace(rel, f.data);
    }
    if (!inputs.count("game.exe") && !inputs.count("slam-tilt")) {
      // WHDLoad 3.6 keeps the data one level deeper; the program sits next to it.
      continue;
    }
    amiga_import(std::move(inputs), "Amiga hard-disk install (" + top(root) + ")", paths, report);
  }
}

} // namespace

unsigned Report::imported() const {
  return unsigned(std::count_if(tables.begin(), tables.end(), [](const TableResult &t) { return t.state == TableState::Imported; }));
}

const char *state_name(TableState s) {
  switch (s) {
  case TableState::Imported: return "imported";
  case TableState::Missing: return "missing";
  case TableState::Damaged: return "damaged";
  case TableState::Unsupported: return "unsupported";
  }
  return "?";
}

Report import_media(const std::vector<fs::path> &selection, const ImportPaths &paths) {
  Report report;
  auto found = scan(selection);
  report.opened = std::move(found.opened);
  report.problems = std::move(found.problems);
  fs::create_directories(paths.prefs);
  windows(found.files, paths, report);
  amiga_disks(found.files, paths, report);
  amiga_installs(found.files, paths, report);
  if (report.tables.empty()) {
    bool resurrection = false;
    for (const auto &o : report.opened) resurrection = resurrection || lower(o).find("resurrection") != std::string::npos;
    for (const auto &f : found.files) resurrection = resurrection || lower(leaf(f.path)) == "a_game.bmb";
    report.problems.push_back(resurrection
        ? "This is \"Slam Tilt Resurrection\", a different game. Only the original Slam Tilt (1996) is supported."
        : "No Slam Tilt game files were found in the selection.");
  }
  return report;
}

std::string report_json(const Report &r) {
  nlohmann::json j{{"format", 1}, {"opened", r.opened}, {"problems", r.problems}, {"tables", nlohmann::json::array()}};
  for (const auto &t : r.tables)
    j["tables"].push_back({{"table", t.table}, {"source", t.source}, {"state", state_name(t.state)},
                           {"version", t.version}, {"detail", t.detail}, {"data", t.data.string()}});
  return j.dump(2) + "\n";
}

} // namespace slam::media
