#pragma once
// The tables of the player: where their imported files are, their highscores and how often they were played.
#include "app/table.h"
#include "assets/asset_source.h"
#include "frontend/ui/play_stats.h"
#include <reborn/image.hpp>
#include <reborn/shell.hpp>
#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace slam::app {

inline constexpr std::size_t table_count = 4;

class Library {
public:
  struct Place {
    std::filesystem::path data, prepared;
  };
  struct Item {
    const char *id;
    const char *title;
    const char *file; // of the original
    reborn::Text about;
    std::array<Place, 2> places; // Windows, Amiga
  };

  // `folder` keeps everything of the player.
  explicit Library(std::filesystem::path folder);

  const std::array<Item, table_count> &items() const { return items_; }
  const Item *find(const std::string &id) const;
  bool has(const Item &item, AssetSource source) const;
  // The wanted version, or the other one if only that is there.
  std::optional<AssetSource> choose(const Item &item, AssetSource wanted) const;
  std::unique_ptr<Table> open(const Item &item, AssetSource source) const;
  reborn::Image artwork(const Item &item, AssetSource source) const; // empty if it cannot be read

  std::vector<reborn::ImportNote> import(const std::vector<std::filesystem::path> &files);

  // Kept apart for the two versions, because their rules differ a little.
  std::vector<Score> scores(const Item &item, AssetSource source) const;
  void load_records(const Item &item, AssetSource source, Table &table);
  bool save_records(const Item &item, AssetSource source, const Table::Records &records);

  void played(const Item &item, AssetSource source, double seconds);
  ui::TableStats statistics(const Item &item, AssetSource source) const;

  const std::filesystem::path &folder() const { return folder_; }

private:
  std::filesystem::path records_file(const Item &item, AssetSource source) const;
  void read_places();
  void write_places() const;
  std::filesystem::path folder_, recipes_, profiles_;
  bool installed_ = false;
  std::array<Item, table_count> items_;
  std::vector<std::filesystem::path> pending_; // disks of an incomplete set
  PirateHighscores store_;
  bool records_usable_ = true;
  ui::PlayStats statistics_;
};

} // namespace slam::app
