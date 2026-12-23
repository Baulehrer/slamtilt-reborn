// Slamtilt Reborn: four pinball tables with the rules of the original.
#include "app/app.h"
#include "app/library.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cstdio>
#include <iostream>
#include <stdexcept>

namespace {
constexpr const char *usage =
    "Usage: slamtilt-reborn [options] [FILE...]\n"
    "Without options the start menu opens. Files of the original game are imported first.\n\n"
    "  --import PATH       Import a file or folder; with --import-only the program ends afterwards\n"
    "  --check             Play every imported table for a moment without a window, to see whether it works\n"
    "  --table NAME        Start a table at once: mean, pirate, space or demon\n"
    "  --data DIR          Folder for imports, highscores and settings\n"
    "  --fullscreen        Fill the screen\n"
    "  --windowed          Open a window\n"
    "  --no-audio          Stay silent\n"
    "  --help, -h          Show this help\n"
    "  --version           Show the version\n";

std::filesystem::path path_of(const char *utf8) {
  const std::string text = utf8;
  return std::filesystem::absolute(std::filesystem::path(std::u8string(text.begin(), text.end())));
}
} // namespace

int main(int argc, char **argv) {
  try {
    slam::app::Options options;
    bool import_only = false, check = false;
    for (int i = 1; i < argc; ++i) {
      const std::string name = argv[i];
      const auto value = [&] {
        if (i + 1 >= argc)
          throw std::invalid_argument(name + " needs a value");
        return argv[++i];
      };
      if (name == "--help" || name == "-h") {
        std::cout << usage;
        return 0;
      }
      if (name == "--version") {
        std::cout << "slamtilt-reborn " SLAMTILT_VERSION "\n";
        return 0;
      }
      if (name == "--import")
        options.import.push_back(path_of(value()));
      else if (name == "--import-only")
        import_only = true;
      else if (name == "--check")
        check = true;
      else if (name == "--data")
        options.folder = path_of(value());
      else if (name == "--config") // up to version 1.8 the name of frontend.json in this folder
        options.folder = path_of(value()).parent_path();
      else if (name == "--table") {
        options.table = value();
        if (options.table != "mean" && options.table != "pirate" && options.table != "space" && options.table != "demon")
          throw std::invalid_argument("There is no table " + options.table);
      } else if (name == "--fullscreen")
        options.fullscreen = true;
      else if (name == "--windowed")
        options.fullscreen = false;
      else if (name == "--no-audio")
        options.silent = true;
      else if (name[0] == '-')
        throw std::invalid_argument("Unknown option: " + name);
      else
        options.import.push_back(path_of(argv[i]));
    }
    if (import_only) {
      if (options.import.empty())
        throw std::invalid_argument("--import-only needs --import");
      slam::app::Library library(options.folder.empty() ? slam::app::player_folder() : options.folder);
      bool good = false;
      for (const auto &note : library.import(options.import)) {
        std::cout << note.text.english << '\n';
        good = good || note.good;
      }
      return good ? 0 : 1;
    }
    if (check)
      return slam::app::check(options.folder.empty() ? slam::app::player_folder() : options.folder) ? 0 : 1;
    return slam::app::run(options);
  } catch (const std::invalid_argument &problem) {
    std::cerr << problem.what() << "\n\n" << usage;
    return 2;
  } catch (const std::exception &problem) {
    std::cerr << problem.what() << '\n';
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Slamtilt Reborn", problem.what(), nullptr);
    return 1;
  }
}
