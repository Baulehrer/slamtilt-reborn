#pragma once
// Per-table play statistics for the Reborn menu (games started, time played).
// Stored as stats.json beside frontend.json; written atomically. A damaged
// file is ignored (stats start at zero) and never blocks the menu.
#include "core/atomic_file.h"
#include <nlohmann/json.hpp>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
namespace slam::ui {
struct TableStats {
  std::uint32_t games = 0;
  std::uint64_t seconds = 0;
};
class PlayStats {
public:
  void load(const std::filesystem::path &path) {
    path_ = path;
    entries_.clear();
    std::ifstream f(path);
    if (!f)
      return;
    const auto root = nlohmann::json::parse(f, nullptr, false);
    if (!root.is_object() || root.value("version", 0) != 1 ||
        !root.contains("tables") || !root["tables"].is_object())
      return;
    for (const auto &[key, value] : root["tables"].items()) {
      if (!value.is_object())
        continue;
      TableStats s;
      s.games = value.value("games", 0u);
      s.seconds = value.value("seconds", std::uint64_t{0});
      entries_[key] = s;
    }
  }
  TableStats get(const std::string &key) const {
    const auto it = entries_.find(key);
    return it == entries_.end() ? TableStats{} : it->second;
  }
  // Records one finished session; failures to save are reported, not thrown.
  bool record(const std::string &key, std::uint64_t seconds, std::string &error) {
    auto &s = entries_[key];
    ++s.games;
    s.seconds += seconds;
    if (path_.empty())
      return true;
    try {
      nlohmann::json root{{"version", 1}, {"tables", nlohmann::json::object()}};
      for (const auto &[k, v] : entries_)
        root["tables"][k] = {{"games", v.games}, {"seconds", v.seconds}};
      auto tmp = path_;
      tmp += ".tmp";
      {
        std::ofstream f(tmp, std::ios::trunc);
        f << root.dump(2) << '\n';
        f.flush();
        if (!f)
          throw std::runtime_error("Cannot write play statistics");
      }
      slam::atomic_replace_file(tmp, path_);
      return true;
    } catch (const std::exception &e) {
      error = e.what();
      return false;
    }
  }

private:
  std::filesystem::path path_;
  std::map<std::string, TableStats> entries_;
};
} // namespace slam::ui
