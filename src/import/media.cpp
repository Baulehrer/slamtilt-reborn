#include "import/media.h"
#include "import/installshield.h"
#include "import/dms.h"

#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <cstring>
#include <fstream>
#include <functional>
#include <memory>
#include <stdexcept>

namespace fs = std::filesystem;

namespace slam::media {
namespace {

constexpr std::size_t kSector = 2048, kRawSector = 2352;

std::string lower(std::string s) {
  for (auto &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string extension(const std::string &path) {
  const auto slash = path.find_last_of('/');
  const auto dot = path.find_last_of('.');
  if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return {};
  return lower(path.substr(dot));
}

std::string leaf(const std::string &path) {
  const auto slash = path.find_last_of('/');
  return lower(slash == std::string::npos ? path : path.substr(slash + 1));
}

// Files that can be game data or another container. Everything else (CD audio,
// videos, installers, documents) is skipped without reading it.
bool wanted(const std::string &path) {
  static const char *exts[] = {".dat", ".adf", ".dms", ".bin", ".raw", ".exe", ".zip",
                               ".7z", ".rar", ".lha", ".lzh", ".iso", ".cue", ".img"};
  const auto ext = extension(path);
  if (std::find(std::begin(exts), std::end(exts), ext) != std::end(exts)) return true;
  const auto name = leaf(path);
  return name == "slam-tilt" || name == "slamtilt";
}

bool starts(const Bytes &b, std::size_t at, const char *magic, std::size_t n) {
  return b.size() >= at + n && std::memcmp(b.data() + at, magic, n) == 0;
}

bool is_archive(const Bytes &b) {
  return starts(b, 0, "PK\x03\x04", 4) || starts(b, 0, "7z\xBC\xAF\x27\x1C", 6) ||
         starts(b, 0, "Rar!\x1A\x07", 6) ||
         (b.size() > 7 && b[2] == '-' && b[3] == 'l' && (b[4] == 'h' || b[4] == 'z') && b[6] == '-');
}

class Walker {
public:
  Walker(const Limits &limits, Scan &scan) : limits_(limits), scan_(scan) {}

  void keep(std::string path, Bytes data, unsigned depth) {
    if (is_archive(data) || is_iso9660(data) || is_raw_cd(data)) {
      container(path, data, depth);
      return;
    }
    // Packed Amiga disks: keep the unpacked ADF instead.
    if (is_dms(data)) {
      try {
        auto adf = dms_to_adf(data);
        scan_.opened.push_back(path + " (DMS disk)");
        keep(path + ".adf", std::move(adf), depth + 1);
      } catch (const std::exception &e) {
        scan_.problems.push_back(path + ": " + e.what());
      }
      return;
    }
    // Old Windows setup programs carry the game files in an InstallShield archive.
    if (extension(path) == ".exe" && data.size() > (1u << 20)) {
      if (const auto base = find_installshield3(data); base != std::string::npos) {
        try {
          auto inner = read_installshield3(data, base, limits_.max_entry_bytes);
          scan_.opened.push_back(path + " (setup archive)");
          for (auto &f : inner) {
            count();
            keep(path + "/" + f.path, std::move(f.data), depth + 1);
          }
        } catch (const std::exception &e) {
          scan_.problems.push_back(path + ": " + e.what());
        }
        return;
      }
    }
    if (total_ + data.size() > limits_.max_total_bytes)
      throw std::runtime_error("Selection is too large to import");
    total_ += data.size();
    scan_.files.push_back({std::move(path), std::move(data)});
  }

  void container(const std::string &path, const Bytes &data, unsigned depth) {
    if (depth >= limits_.max_depth) {
      scan_.problems.push_back(path + ": nested too deeply, skipped");
      return;
    }
    try {
      std::vector<File> inner;
      std::string kind;
      if (is_iso9660(data)) {
        kind = "CD image";
        inner = read_iso9660(data, false, limits_);
      } else if (is_raw_cd(data)) {
        kind = "CD image (raw)";
        inner = read_iso9660(data, true, limits_);
      } else {
        kind = "archive";
        inner = read_archive(data);
      }
      scan_.opened.push_back(path + " (" + kind + ")");
      for (auto &f : inner) {
        count();
        keep(path + "/" + f.path, std::move(f.data), depth + 1);
      }
    } catch (const std::exception &e) {
      scan_.problems.push_back(path + ": " + e.what());
    }
  }

  void count() {
    if (++visited_ > limits_.max_files) throw std::runtime_error("Selection contains too many files");
  }

  std::vector<File> read_archive(const Bytes &data) {
    std::unique_ptr<archive, decltype(&archive_read_free)> a(archive_read_new(), archive_read_free);
    archive_read_support_format_zip(a.get());
    archive_read_support_format_7zip(a.get());
    archive_read_support_format_rar(a.get());
    archive_read_support_format_rar5(a.get());
    archive_read_support_format_lha(a.get());
    archive_read_support_filter_all(a.get());
    if (archive_read_open_memory(a.get(), data.data(), data.size()) != ARCHIVE_OK)
      throw std::runtime_error(archive_error_string(a.get()) ? archive_error_string(a.get()) : "unreadable archive");
    std::vector<File> out;
    archive_entry *entry = nullptr;
    for (;;) {
      const int r = archive_read_next_header(a.get(), &entry);
      if (r == ARCHIVE_EOF) break;
      if (r < ARCHIVE_WARN) throw std::runtime_error(archive_error_string(a.get()) ? archive_error_string(a.get()) : "damaged archive");
      count();
      if (archive_entry_filetype(entry) != AE_IFREG) continue;
      const char *name = archive_entry_pathname(entry);
      if (!name) continue;
      std::string path = name;
      std::replace(path.begin(), path.end(), '\\', '/');
      if (path.find("..") != std::string::npos || path.empty() || path[0] == '/') continue;
      if (!wanted(path)) continue;
      const auto size = archive_entry_size(entry);
      if (size < 0 || (std::uint64_t(size) > limits_.max_entry_bytes && !is_container_name(path)))
        continue;
      Bytes bytes;
      bytes.reserve(size > 0 ? std::size_t(size) : 0);
      char buffer[65536];
      for (;;) {
        const auto n = archive_read_data(a.get(), buffer, sizeof buffer);
        if (n < 0) throw std::runtime_error(path + ": " + (archive_error_string(a.get()) ? archive_error_string(a.get()) : "read error"));
        if (n == 0) break;
        bytes.insert(bytes.end(), buffer, buffer + n);
        if (bytes.size() > limits_.max_total_bytes) throw std::runtime_error("Archive entry is too large");
      }
      out.push_back({path, std::move(bytes)});
    }
    return out;
  }

  static bool is_container_name(const std::string &path) {
    const auto e = extension(path);
    return e == ".iso" || e == ".bin" || e == ".img" || e == ".zip" || e == ".7z" || e == ".rar" ||
           e == ".lha" || e == ".lzh";
  }

private:
  const Limits &limits_;
  Scan &scan_;
  std::uint64_t total_ = 0;
  unsigned visited_ = 0;
};

Bytes read_file(const fs::path &p, std::uint64_t limit) {
  std::ifstream in(p, std::ios::binary | std::ios::ate);
  if (!in) throw std::runtime_error("cannot open");
  const auto size = std::uint64_t(in.tellg());
  if (size > limit) throw std::runtime_error("file is too large");
  Bytes b(size);
  in.seekg(0);
  if (size && !in.read(reinterpret_cast<char *>(b.data()), std::streamsize(size)))
    throw std::runtime_error("cannot read");
  return b;
}

std::string display(const fs::path &p) { return p.filename().string(); }

// Path relative to the selected folder (with that folder's name), or the file name.
std::string name_for(const fs::path &p, const std::vector<fs::path> &selection) {
  for (const auto &root : selection) {
    std::error_code ec;
    if (!fs::is_directory(root, ec)) continue;
    const auto rel = p.lexically_relative(root);
    if (!rel.empty() && *rel.begin() != "..")
      return (root.filename() / rel).generic_string();
  }
  return p.filename().string();
}

} // namespace

bool is_iso9660(const Bytes &b) { return starts(b, 16 * kSector + 1, "CD001", 5); }

bool is_raw_cd(const Bytes &b) {
  static const char sync[12] = {0, char(0xff), char(0xff), char(0xff), char(0xff), char(0xff),
                                char(0xff), char(0xff), char(0xff), char(0xff), char(0xff), 0};
  if (!starts(b, 16 * kRawSector, sync, 12)) return false;
  const std::size_t user = b.size() > 16 * kRawSector + 15 && b[16 * kRawSector + 15] == 2 ? 24 : 16;
  return starts(b, 16 * kRawSector + user + 1, "CD001", 5);
}

std::vector<File> read_iso9660(const Bytes &image, bool raw, const Limits &limits) {
  // Logical sector accessor: cooked 2048-byte images or raw 2352-byte sectors
  // (MODE1 user data at 16, MODE2/XA form 1 at 24).
  auto sector = [&](std::uint32_t lba) -> const std::uint8_t * {
    if (!raw) {
      if ((std::uint64_t(lba) + 1) * kSector > image.size()) throw std::runtime_error("CD image is truncated");
      return image.data() + std::size_t(lba) * kSector;
    }
    const auto at = std::uint64_t(lba) * kRawSector;
    if (at + kRawSector > image.size()) throw std::runtime_error("CD image is truncated");
    return image.data() + at + (image[at + 15] == 2 ? 24 : 16);
  };
  auto le32 = [](const std::uint8_t *p) {
    return std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 | std::uint32_t(p[2]) << 16 | std::uint32_t(p[3]) << 24;
  };
  auto read_extent = [&](std::uint32_t lba, std::uint32_t size) {
    Bytes out;
    out.reserve(size);
    for (std::uint32_t done = 0; done < size; done += kSector, ++lba) {
      const auto n = std::min<std::uint32_t>(kSector, size - done);
      const auto *s = sector(lba);
      out.insert(out.end(), s, s + n);
    }
    return out;
  };
  // Prefer the Joliet supplementary descriptor for long names, else primary.
  const std::uint8_t *root = nullptr;
  bool joliet = false;
  for (std::uint32_t lba = 16; lba < 32; ++lba) {
    const auto *d = sector(lba);
    if (std::memcmp(d + 1, "CD001", 5) != 0) break;
    if (d[0] == 255) break;
    if (d[0] == 1 && !root) root = d + 156;
    if (d[0] == 2 && d[88] == 0x25 && d[89] == 0x2f && (d[90] == 0x40 || d[90] == 0x43 || d[90] == 0x45)) {
      root = d + 156;
      joliet = true;
    }
  }
  if (!root) throw std::runtime_error("no ISO 9660 volume descriptor");
  std::vector<File> out;
  unsigned visited = 0;
  std::function<void(std::uint32_t, std::uint32_t, const std::string &, unsigned)> walk =
      [&](std::uint32_t lba, std::uint32_t size, const std::string &prefix, unsigned depth) {
        if (depth > 16) throw std::runtime_error("CD directory tree too deep");
        const auto dir = read_extent(lba, std::min<std::uint32_t>(size, 4u << 20));
        for (std::size_t at = 0; at < dir.size();) {
          const unsigned len = dir[at];
          if (!len) { at = (at / kSector + 1) * kSector; continue; }
          if (at + len > dir.size() || len < 34) break;
          const auto *r = dir.data() + at;
          at += len;
          const unsigned name_len = r[32];
          if (33 + name_len > len) continue;
          std::string name;
          if (joliet) {
            for (unsigned i = 0; i + 1 < name_len; i += 2) {
              const unsigned c = unsigned(r[33 + i]) << 8 | r[34 + i];
              name += c < 128 ? char(c) : '_';
            }
          } else {
            name.assign(reinterpret_cast<const char *>(r + 33), name_len);
          }
          if (name_len == 1 && (r[33] == 0 || r[33] == 1)) continue; // "." and ".."
          if (const auto semi = name.find(';'); semi != std::string::npos) name.resize(semi);
          if (!name.empty() && name.back() == '.') name.pop_back();
          if (name.empty() || name.find('/') != std::string::npos) continue;
          if (++visited > limits.max_files) throw std::runtime_error("CD image contains too many files");
          const auto extent = le32(r + 2), length = le32(r + 10);
          const auto path = prefix.empty() ? name : prefix + "/" + name;
          if (r[25] & 2) {
            walk(extent, length, path, depth + 1);
          } else if (wanted(path) && length <= limits.max_entry_bytes) {
            out.push_back({path, read_extent(extent, length)});
          }
        }
      };
  walk(le32(root + 2), le32(root + 10), "", 0);
  return out;
}

Scan scan(const std::vector<fs::path> &selection, const Limits &limits) {
  Scan result;
  Walker walker(limits, result);
  std::vector<fs::path> files;
  for (const auto &p : selection) {
    std::error_code ec;
    if (fs::is_directory(p, ec)) {
      result.opened.push_back(display(p) + " (folder)");
      for (auto it = fs::recursive_directory_iterator(p, fs::directory_options::skip_permission_denied, ec);
           it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        if (it.depth() > 8) { it.disable_recursion_pending(); continue; }
        if (it->is_regular_file(ec)) files.push_back(it->path());
      }
    } else if (fs::is_regular_file(p, ec)) {
      files.push_back(p);
    } else {
      result.problems.push_back(display(p) + ": not found");
    }
  }
  std::error_code ec;
  // A cue sheet stands for its data track, also when the pair was renamed and the name inside is an old one.
  for (std::size_t i = 0, count = files.size(); i < count; ++i) {
    const auto sheet = files[i];
    if (lower(sheet.extension().string()) != ".cue") continue;
    std::vector<fs::path> tracks;
    std::ifstream input(sheet);
    std::string line;
    if (std::getline(input, line)) {
      const auto from = line.find('"'), to = line.rfind('"');
      if (from != std::string::npos && to > from)
        tracks.push_back(sheet.parent_path() / fs::path(line.substr(from + 1, to - from - 1)).filename());
    }
    for (const auto *extension : {".bin", ".BIN", ".img", ".IMG", ".iso", ".ISO"})
      tracks.push_back(fs::path(sheet).replace_extension(extension));
    const auto track = std::find_if(tracks.begin(), tracks.end(), [&](const auto &p) { return fs::is_regular_file(p, ec); });
    if (track == tracks.end()) {
      result.problems.push_back(display(sheet.filename()) + ": the image file (BIN) is missing next to it");
      continue;
    }
    if (std::none_of(files.begin(), files.end(), [&](const auto &p) { return fs::equivalent(p, *track, ec); }))
      files.push_back(*track);
  }
  for (const auto &p : files) {
    const auto name = p.filename().string();
    if (!wanted(name)) continue;
    if (lower(p.extension().string()) == ".cue") continue; // Its data track is read instead.
    try {
      walker.count();
      // CD images and archives may be large; game files are small.
      const bool big = Walker::is_container_name(name);
      walker.keep(name_for(p, selection), read_file(p, big ? (4ull << 30) : limits.max_entry_bytes), 0);
    } catch (const std::exception &e) {
      result.problems.push_back(name + ": " + e.what());
    }
  }
  return result;
}

} // namespace slam::media
