#pragma once
// One entry point for every supported original medium. Finds the game files
// in whatever the player selected, imports each table on its own and reports
// per table what happened, in plain words.
#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace slam::media {

enum class TableState { Imported, Missing, Damaged, Unsupported };

struct TableResult {
  std::string table;   // mean, pirate, space, demon
  std::string source;  // windows, amiga
  TableState state = TableState::Missing;
  std::string version; // e.g. "Windows CD" or "Amiga v1.224 (DLM disk 1)"
  std::string detail;  // Reason for a problem, empty when imported
  std::filesystem::path data, prepared; // Set when imported
};

struct Report {
  std::vector<TableResult> tables;  // Only tables that were found or attempted
  std::vector<std::string> opened;  // Containers/folders that were read
  std::vector<std::string> problems;// Things that could not be read
  std::vector<std::filesystem::path> created; // New data folders (for rollback)
  unsigned imported() const;
};

struct ImportPaths {
  std::filesystem::path prefs;            // Where new data folders are created
  std::filesystem::path mean_recipe, mean_profile;
  std::array<std::filesystem::path, 3> retail_recipes; // pirate, space, demon
  std::filesystem::path amiga_metadata;   // Folder with *-retail-startup.json
};

Report import_media(const std::vector<std::filesystem::path>& selection, const ImportPaths& paths);

const char* state_name(TableState state);
std::string report_json(const Report& report);

} // namespace slam::media
