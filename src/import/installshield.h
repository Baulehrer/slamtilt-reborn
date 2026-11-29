#pragma once
#include "import/media.h"
#include <string>
namespace slam::media {
// PKWARE DCL implode decoder (blast algorithm). Throws on damaged input.
Bytes implode_decode(const std::uint8_t* data, std::size_t size, std::size_t expected);
// Offset of an InstallShield 3 archive inside a file (e.g. a setup program), or npos.
std::size_t find_installshield3(const Bytes& file);
// Files of an InstallShield 3 archive starting at `base`.
std::vector<File> read_installshield3(const Bytes& file, std::size_t base, std::uint64_t max_entry);
}
