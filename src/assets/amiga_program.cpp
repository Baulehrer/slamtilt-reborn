// Packed Amiga game programs found on hard-disk/repacked releases:
//  - Rob Northen ProPack "RNC\1" (whole file; WHDLoad 3.6)
//  - StoneCracker 4.10 "S404" executables (HD Ninja, BTTR HD)
// Algorithms follow the descriptions in ancient (BSD-2-Clause, Teemu Suutari);
// see LICENSES/ancient-BSD-2-Clause.txt. Results are always verified later
// against the supported import profile hashes.
#include "assets/amiga_program.h"
#include "assets/amiga_disk.h"

#include <array>
#include <stdexcept>

namespace slam {
namespace {
using Bytes = std::vector<std::uint8_t>;

std::uint32_t be32(const Bytes &b, std::size_t at) {
  if (at + 4 > b.size()) throw std::runtime_error("Truncated Amiga program");
  return std::uint32_t(b[at]) << 24 | std::uint32_t(b[at + 1]) << 16 | std::uint32_t(b[at + 2]) << 8 | b[at + 3];
}

// Canonical Huffman table as used by RNC1: symbols in index order per length.
struct Huffman {
  std::array<unsigned, 17> count{};
  std::array<unsigned, 32> symbol{};
  bool empty = true;
};

class Rnc1 {
public:
  explicit Rnc1(const Bytes &in) : in_(in) {}

  Bytes run() {
    const auto raw = be32(in_, 4), packed = be32(in_, 8);
    if (!raw || raw > (16u << 20) || std::size_t(packed) + 18 > in_.size()) throw std::runtime_error("Invalid RNC header");
    pos_ = 18;
    end_ = 18 + std::size_t(packed);
    Bytes out;
    out.reserve(raw);
    bits(2);
    while (out.size() < raw) {
      Huffman lit, dist, len;
      table(lit);
      table(dist);
      table(len);
      const unsigned count = bits(16);
      for (unsigned sub = 1; sub < count; ++sub) {
        literals(lit, out, raw);
        std::size_t distance = value(dist) + 1;
        std::size_t n = value(len) + 2;
        if (distance > out.size() || out.size() + n > raw) throw std::runtime_error("Damaged RNC data");
        while (n--) out.push_back(out[out.size() - distance]);
      }
      literals(lit, out, raw);
    }
    return out;
  }

private:
  std::uint8_t byte() {
    if (pos_ >= end_) {
      if (overrun_) { --overrun_; return 0; }
      throw std::runtime_error("RNC data truncated");
    }
    return in_[pos_++];
  }
  unsigned bits(unsigned n) {
    unsigned result = 0, at = 0;
    while (n) {
      if (!have_) {
        const unsigned lo = byte(), hi = byte();
        buffer_ = lo | hi << 8;
        have_ = 16;
      }
      const unsigned take = std::min(n, have_);
      result |= (buffer_ & ((1u << take) - 1)) << at;
      buffer_ >>= take;
      have_ -= take;
      at += take;
      n -= take;
    }
    return result;
  }
  void table(Huffman &h) {
    const unsigned n = bits(5);
    if (!n) return;
    std::array<unsigned, 32> length{};
    for (unsigned i = 0; i < n; ++i) length[i] = bits(4);
    unsigned k = 0;
    for (unsigned l = 1; l <= 16; ++l)
      for (unsigned i = 0; i < n; ++i)
        if (length[i] == l) { h.symbol[k++] = i; h.count[l]++; }
    h.empty = k == 0;
  }
  unsigned decode(const Huffman &h) {
    if (h.empty) throw std::runtime_error("Damaged RNC table");
    unsigned code = 0, first = 0, index = 0;
    for (unsigned l = 1; l <= 16; ++l) {
      code |= bits(1);
      const unsigned c = h.count[l];
      if (code < first + c) return h.symbol[index + code - first];
      index += c;
      first = (first + c) << 1;
      code <<= 1;
    }
    throw std::runtime_error("Damaged RNC code");
  }
  unsigned value(const Huffman &h) {
    unsigned v = decode(h);
    if (v >= 2) v = (1u << (v - 1)) | bits(v - 1);
    return v;
  }
  void literals(const Huffman &h, Bytes &out, std::size_t raw) {
    const unsigned n = value(h);
    if (out.size() + n > raw) throw std::runtime_error("Damaged RNC literals");
    for (unsigned i = 0; i < n; ++i) out.push_back(byte());
  }

  const Bytes &in_;
  std::size_t pos_ = 0, end_ = 0;
  unsigned buffer_ = 0, have_ = 0, overrun_ = 1;
};

bool magic(const Bytes &b, std::size_t at, const char *m) {
  return b.size() >= at + 4 && b[at] == std::uint8_t(m[0]) && b[at + 1] == std::uint8_t(m[1]) &&
         b[at + 2] == std::uint8_t(m[2]) && b[at + 3] == std::uint8_t(m[3]);
}

} // namespace

Bytes unpack_rnc1(const Bytes &file) {
  if (!magic(file, 0, "RNC\x01")) throw std::runtime_error("Not an RNC1 file");
  return Rnc1(file).run();
}

std::optional<Bytes> amiga_program_data_hunk(const Bytes &file) {
  // StoneCracker 4.10 executable: a small HUNK loader whose first hunk holds
  // the "S404" stream at offset 0x200. The stream unpacks to
  //   u32 last hunk, u32 size[] (with memory flags), hunk 0 bytes, relocs...,
  //   last hunk bytes, u16 0xffff.
  if (!magic(file, 0, "\0\0\x03\xf3") || !magic(file, 0x200, "S404")) return std::nullopt;
  const Bytes stream(file.begin() + 0x200, file.end());
  const auto image = decode_slam(stream, 4u << 20);
  const auto last = be32(image, 0);
  if (last != 1) throw std::runtime_error("Unsupported packed program layout");
  const std::size_t data = std::size_t(be32(image, 8) & 0x3fffffffu) * 4;
  if (image.size() < 2 + data || image[image.size() - 2] != 0xff || image[image.size() - 1] != 0xff)
    throw std::runtime_error("Unsupported packed program layout");
  return Bytes(image.end() - 2 - std::ptrdiff_t(data), image.end() - 2);
}

} // namespace slam
