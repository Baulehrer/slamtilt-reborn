// InstallShield 3 archives (magic 13 5D 65 8C), as found inside the setup
// program of the German/EU Windows CD. Files are compressed with the PKWARE
// Data Compression Library "implode" method. The decoder follows the
// algorithm of Mark Adler's blast.c (zlib contrib, zlib license).
#include "import/installshield.h"

#include <cstring>
#include <stdexcept>

namespace slam::media {
namespace {

struct Huffman {
  short count[14] = {};
  short symbol[256] = {};
};

// Compact code-length tables: low nibble = length, high nibble + 1 = repeat.
void construct(Huffman &h, const unsigned char *rep, int n) {
  short length[256];
  int symbol = 0;
  do {
    int len = *rep++;
    int left = (len >> 4) + 1;
    len &= 15;
    do length[symbol++] = short(len);
    while (--left);
  } while (--n);
  n = symbol;
  for (auto &c : h.count) c = 0;
  for (symbol = 0; symbol < n; symbol++) h.count[length[symbol]]++;
  short offs[14];
  offs[1] = 0;
  for (int len = 1; len < 13; len++) offs[len + 1] = short(offs[len] + h.count[len]);
  for (symbol = 0; symbol < n; symbol++)
    if (length[symbol]) h.symbol[offs[length[symbol]]++] = short(symbol);
}

const unsigned char kLitLen[] = {
    11, 124, 8, 7, 28, 7, 188, 13, 76, 4, 10, 8, 12, 10, 12, 10, 8, 23, 8,
    9, 7, 6, 7, 8, 7, 6, 55, 8, 23, 24, 12, 11, 7, 9, 11, 12, 6, 7, 22, 5,
    7, 24, 6, 11, 9, 6, 7, 22, 7, 11, 38, 7, 9, 8, 25, 11, 8, 11, 9, 12,
    8, 12, 5, 38, 5, 38, 5, 11, 7, 5, 6, 21, 6, 10, 53, 8, 7, 24, 10, 27,
    44, 253, 253, 253, 252, 252, 252, 13, 12, 45, 12, 45, 12, 61, 12, 45,
    44, 173};
const unsigned char kLenLen[] = {2, 35, 36, 53, 38, 23};
const unsigned char kDistLen[] = {2, 20, 53, 230, 247, 151, 248};
const short kBase[16] = {3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264};
const char kExtra[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8};

class Blast {
public:
  Blast(const std::uint8_t *in, std::size_t size, std::size_t expected) : in_(in), size_(size), expected_(expected) {
    static Huffman lit, len, dist;
    static bool ready = false;
    if (!ready) {
      construct(lit, kLitLen, sizeof kLitLen);
      construct(len, kLenLen, sizeof kLenLen);
      construct(dist, kDistLen, sizeof kDistLen);
      ready = true;
    }
    lit_ = &lit;
    len_ = &len;
    dist_ = &dist;
  }

  Bytes run() {
    const int coded = bits(8);
    const int dict = bits(8);
    if (coded > 1 || dict < 4 || dict > 6) throw std::runtime_error("not an implode stream");
    Bytes out;
    out.reserve(expected_);
    for (;;) {
      if (bits(1)) {
        int symbol = decode(*len_);
        const int len = kBase[symbol] + bits(kExtra[symbol]);
        if (len == 519) break;
        symbol = len == 2 ? 2 : dict;
        std::size_t distance = std::size_t(decode(*dist_)) << symbol;
        distance += bits(symbol);
        distance++;
        if (distance > out.size()) throw std::runtime_error("implode distance too far back");
        for (int i = 0; i < len; ++i) out.push_back(out[out.size() - distance]);
      } else {
        out.push_back(std::uint8_t(coded ? decode(*lit_) : bits(8)));
      }
      if (out.size() > expected_) throw std::runtime_error("implode output larger than expected");
    }
    return out;
  }

private:
  int bits(int need) {
    long val = bitbuf_;
    while (bitcnt_ < need) {
      if (pos_ >= size_) throw std::runtime_error("implode stream truncated");
      val |= long(in_[pos_++]) << bitcnt_;
      bitcnt_ += 8;
    }
    bitbuf_ = int(val >> need);
    bitcnt_ -= need;
    return int(val & ((1L << need) - 1));
  }
  int decode(const Huffman &h) {
    int code = 0, first = 0, index = 0;
    int bitbuf = bitbuf_, left = bitcnt_;
    const short *next = h.count + 1;
    for (;;) {
      while (left--) {
        code |= (bitbuf & 1) ^ 1; // Codes are stored inverted.
        bitbuf >>= 1;
        const int count = *next++;
        if (code < first + count) {
          bitbuf_ = bitbuf;
          bitcnt_ = (bitcnt_ - int(next - h.count) + 1) & 7;
          return h.symbol[index + (code - first)];
        }
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
      }
      left = 13 - int(next - h.count);
      if (left <= 0) throw std::runtime_error("invalid implode code");
      if (pos_ >= size_) throw std::runtime_error("implode stream truncated");
      bitbuf = in_[pos_++];
      if (left > 8) left = 8;
    }
  }

  const std::uint8_t *in_;
  std::size_t size_, pos_ = 0, expected_;
  int bitbuf_ = 0, bitcnt_ = 0;
  const Huffman *lit_, *len_, *dist_;
};

std::uint32_t le32(const Bytes &b, std::size_t at) {
  if (at + 4 > b.size()) throw std::runtime_error("InstallShield archive truncated");
  return std::uint32_t(b[at]) | std::uint32_t(b[at + 1]) << 8 | std::uint32_t(b[at + 2]) << 16 | std::uint32_t(b[at + 3]) << 24;
}
unsigned le16(const Bytes &b, std::size_t at) {
  if (at + 2 > b.size()) throw std::runtime_error("InstallShield archive truncated");
  return unsigned(b[at]) | unsigned(b[at + 1]) << 8;
}

} // namespace

Bytes implode_decode(const std::uint8_t *data, std::size_t size, std::size_t expected) {
  return Blast(data, size, expected).run();
}

std::size_t find_installshield3(const Bytes &b) {
  static const std::uint8_t magic[4] = {0x13, 0x5d, 0x65, 0x8c};
  for (std::size_t i = 0; i + 4 <= b.size(); ++i)
    if (std::memcmp(b.data() + i, magic, 4) == 0 && i + 0xff < b.size()) return i;
  return std::string::npos;
}

std::vector<File> read_installshield3(const Bytes &b, std::size_t base, std::uint64_t max_entry) {
  // Header (255 bytes): +0x0c file count (u16), +0x29 directory offset
  // (u32), +0x31 folder count (u16). The directory lists the folders
  // ({u16 files, u16 entry length, ...}), then the files: +0x03 size,
  // +0x07 compressed size, +0x0b data offset (from the archive start), +0x17 entry
  // length, +0x1d name length, +0x1e name.
  const unsigned files = le16(b, base + 0x0c), folders = le16(b, base + 0x31);
  std::size_t at = base + le32(b, base + 0x29);
  for (unsigned i = 0; i < folders; ++i) {
    const unsigned entry = le16(b, at + 2);
    if (!entry) throw std::runtime_error("damaged InstallShield directory");
    at += entry;
  }
  std::vector<File> out;
  for (unsigned i = 0; i < files; ++i) {
    const auto size = le32(b, at + 0x03), packed = le32(b, at + 0x07), offset = le32(b, at + 0x0b);
    const unsigned entry = le16(b, at + 0x17), name_len = b.at(at + 0x1d);
    if (entry < 0x1e + name_len || at + 0x1e + name_len > b.size()) throw std::runtime_error("damaged InstallShield directory");
    std::string name(reinterpret_cast<const char *>(b.data() + at + 0x1e), name_len);
    at += entry;
    if (name.find('/') != std::string::npos || name.find('\\') != std::string::npos || name.find("..") != std::string::npos) continue;
    if (size > max_entry) continue;
    const std::size_t start = base + offset;
    if (start + packed > b.size()) throw std::runtime_error("InstallShield entry outside archive: " + name);
    auto data = implode_decode(b.data() + start, packed, size);
    if (data.size() != size) throw std::runtime_error("InstallShield entry has wrong size: " + name);
    out.push_back({name, std::move(data)});
  }
  return out;
}

} // namespace slam::media
