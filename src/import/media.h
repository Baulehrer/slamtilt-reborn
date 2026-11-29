#pragma once
// Reads user-selected original media (folders, CD images, archives, disk
// images) into memory, keeping only files that can matter for Slam Tilt.
// Nothing is executed and nothing is written; nested containers are opened
// recursively within fixed limits.
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace slam::media {

using Bytes = std::vector<std::uint8_t>;

struct File {
  std::string path;   // Logical path, '/'-separated, e.g. "SLAM_TILT.ISO/DAT/MEAN.DAT".
  Bytes data;
};

struct Limits {
  std::uint64_t max_total_bytes = 1ull << 30;  // Kept file bytes.
  std::uint64_t max_entry_bytes = 64ull << 20; // One kept file.
  unsigned max_depth = 4;                      // Nested containers.
  unsigned max_files = 20000;                  // Directory entries visited.
};

struct Scan {
  std::vector<File> files;          // Candidate files (DATs, ADFs, Amiga game files).
  std::vector<std::string> opened;  // Human-readable list of containers that were read.
  std::vector<std::string> problems;// Containers that could not be read, with reason.
};

// Expands every selected path (file or folder).
Scan scan(const std::vector<std::filesystem::path>& selection, const Limits& limits = {});

// Exposed for tests.
bool is_iso9660(const Bytes& image);
bool is_raw_cd(const Bytes& image);
std::vector<File> read_iso9660(const Bytes& image, bool raw_sectors, const Limits& limits);

} // namespace slam::media
