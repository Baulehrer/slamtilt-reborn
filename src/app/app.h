#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace slam::app {

struct Options {
  std::filesystem::path folder;              // of the player; empty: the usual one
  std::vector<std::filesystem::path> import; // before the menu opens
  std::string table;                         // start this one at once
  bool silent = false;
  std::optional<bool> fullscreen;
};

std::filesystem::path player_folder();

// Plays a ball on every imported table without window and sound and prints the results. False if one fails or none is there.
bool check(const std::filesystem::path &folder);

// Returns the exit code. Throws std::runtime_error if there is no window.
int run(const Options &options);

} // namespace slam::app
