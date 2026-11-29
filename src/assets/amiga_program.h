#pragma once
#include <cstdint>
#include <optional>
#include <vector>
namespace slam {
// Rob Northen ProPack RNC1 (new format), whole-file packing.
std::vector<std::uint8_t> unpack_rnc1(const std::vector<std::uint8_t>& file);
// Last (data) hunk of a StoneCracker 4.10 packed executable, or nullopt if
// the file is not such an executable.
std::optional<std::vector<std::uint8_t>> amiga_program_data_hunk(const std::vector<std::uint8_t>& file);
}
