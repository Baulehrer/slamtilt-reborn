#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
namespace slam {
using AmigaFiles = std::map<std::string, std::vector<std::uint8_t>>;
// Read a complete standard DD retail set without executing or extracting files.
// All files have slam1/... through slam5/... keys. Game .bin/.raw/.dat assets
// additionally have merged root-relative aliases; conflicting aliases fail.
AmigaFiles read_amiga_adf_set(const std::filesystem::path& folder);
// Same for in-memory disk images (any order). Throws on missing/duplicate disks.
AmigaFiles read_amiga_adf_set(const std::vector<std::vector<std::uint8_t>>& images);
// Disk number 1..5 from the volume name; throws if not a Slam Tilt disk.
unsigned amiga_adf_slot(const std::vector<std::uint8_t>& image);
std::vector<std::uint8_t> decode_slam(const std::vector<std::uint8_t>& data,
                                    std::size_t max_output = 64 * 1024 * 1024);
}
