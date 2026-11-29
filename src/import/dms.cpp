// DMS (Disk Masher System) disk images -> standard 880 KiB ADF.
// Modes NONE, SIMPLE, QUICK, MEDIUM, DEEP, HEAVY1 and HEAVY2; every track is
// checked against the DMS checksum. Password-obfuscated images are rejected.
// Algorithms follow ancient's DMS decompressor (BSD-2-Clause, Teemu Suutari);
// see LICENSES/ancient-BSD-2-Clause.txt.
#include "import/dms.h"

#include <array>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

namespace slam::media {
namespace {

constexpr std::size_t kTrack = 11264, kDisk = 901120;

unsigned be16(const Bytes &b, std::size_t at) {
  if (at + 2 > b.size()) throw std::runtime_error("DMS image truncated");
  return unsigned(b[at]) << 8 | b[at + 1];
}

struct Damaged : std::runtime_error {
  Damaged() : std::runtime_error("damaged DMS data") {}
};

// MSB-first bit reader over a byte range.
class Bits {
public:
  void reset(const std::uint8_t *p, std::size_t n) { p_ = p; n_ = n; pos_ = 0; buf_ = 0; have_ = 0; }
  std::uint8_t byte() {
    if (pos_ >= n_) throw Damaged();
    return p_[pos_++];
  }
  unsigned bits(unsigned count) {
    while (have_ < count) {
      buf_ = (buf_ << 8) | byte();
      have_ += 8;
    }
    have_ -= count;
    return unsigned(buf_ >> have_) & ((1u << count) - 1);
  }

private:
  const std::uint8_t *p_ = nullptr;
  std::size_t n_ = 0, pos_ = 0;
  std::uint64_t buf_ = 0;
  unsigned have_ = 0;
};

// Output window into the track buffer.
struct Out {
  std::uint8_t *p;
  std::size_t n, pos = 0;
  bool eof() const { return pos >= n; }
  void put(std::uint8_t c) {
    if (pos >= n) throw Damaged();
    p[pos++] = c;
  }
};

// Canonical Huffman (lengths in symbol order), read MSB first.
struct Canonical {
  std::array<unsigned, 33> count{};
  std::vector<unsigned> symbol;
  bool has_empty = false;
  unsigned empty = 0;
  void build(const std::vector<unsigned> &length) {
    count.fill(0);
    symbol.clear();
    for (unsigned l = 1; l <= 32; ++l)
      for (unsigned i = 0; i < length.size(); ++i)
        if (length[i] == l) { symbol.push_back(i); count[l]++; }
    if (symbol.empty()) throw Damaged();
  }
  unsigned decode(Bits &b) const {
    if (has_empty) return empty;
    unsigned code = 0, first = 0, index = 0;
    for (unsigned l = 1; l <= 32; ++l) {
      code |= b.bits(1);
      if (code < first + count[l]) return symbol[index + code - first];
      index += count[l];
      first = (first + count[l]) << 1;
      code <<= 1;
    }
    throw Damaged();
  }
};

// Adaptive Huffman of LHarc/LH2 style with 314 symbols (DEEP mode).
class Dynamic {
public:
  static constexpr unsigned N = 314;
  Dynamic() {
    for (unsigned i = 0; i < N; ++i) {
      node_[i] = {1, i, N * 2 - N + (i >> 1), 0, 0};
      map_[i] = i;
    }
    for (unsigned i = N * 2 - N, j = 0; i < N * 2 - 1; ++i, j += 2) {
      node_[i] = {node_[j].freq + node_[j + 1].freq, i, N + (i >> 1), j, j + 1};
      map_[i] = i;
    }
  }
  unsigned decode(Bits &b) const {
    unsigned code = N * 2 - 2;
    while (code >= N) code = b.bits(1) ? node_[code].right : node_[code].left;
    return code;
  }
  unsigned max_frequency() const { return node_[N * 2 - 2].freq; }
  void update(unsigned code) {
    while (code != N * 2 - 2) {
      node_[code].freq++;
      const unsigned index = node_[code].index;
      unsigned dest = index;
      const unsigned freq = node_[code].freq;
      while (dest != N * 2 - 2 && freq > node_[map_[dest + 1]].freq) dest++;
      if (index != dest) {
        const unsigned other = map_[dest];
        std::swap(node_[code].index, node_[other].index);
        std::swap(map_[index], map_[dest]);
        std::swap(leaf(code), leaf(other));
        std::swap(node_[code].parent, node_[other].parent);
      }
      code = node_[code].parent;
    }
    node_[code].freq++;
  }
  void halve() {
    for (unsigned i = 0, j = 0; i < N * 2 - 1 && j < N * 2 - N; ++i)
      if (map_[i] < N) node_[map_[i]].index = j++;
    for (unsigned i = 0; i < N; ++i) {
      node_[i].freq = (node_[i].freq + 1) >> 1;
      node_[i].parent = N + (node_[i].index >> 1);
      map_[node_[i].index] = i;
    }
    for (unsigned i = N * 2 - N, j = 0; i < N * 2 - 1; ++i, j += 2) {
      const unsigned l = map_[j], r = map_[j + 1];
      const unsigned freq = node_[l].freq + node_[r].freq;
      node_[i] = {freq, i, N + (i >> 1), l, r};
      map_[i] = i;
      for (unsigned k = i; freq < node_[map_[k - 1]].freq; k--) {
        unsigned &a = map_[k], &c = map_[k - 1];
        std::swap(node_[a].index, node_[c].index);
        std::swap(node_[a].parent, node_[c].parent);
        std::swap(a, c);
      }
    }
  }

private:
  struct Node { unsigned freq, index, parent, left, right; };
  unsigned &leaf(unsigned code) {
    Node &p = node_[node_[code].parent];
    return p.left == code ? p.left : p.right;
  }
  std::array<Node, N * 2 - 1> node_{};
  std::array<unsigned, N * 2 - 1> map_{};
};

// Variable-length code: value = offset[base] + bits(length[base]).
struct Vlc {
  std::array<unsigned, 16> length{7, 7, 8, 8, 8, 9, 9, 9, 9, 10, 10, 10, 11, 11, 11, 12}, offset{};
  Vlc() {
    unsigned at = 0;
    for (unsigned i = 0; i < 16; ++i) { offset[i] = at; at += 1u << length[i]; }
  }
};
const Vlc kVlc;

class Decoder {
public:
  explicit Decoder(const Bytes &in) : in_(in) {}

  Bytes run() {
    if (in_.size() < 56 || std::memcmp(in_.data(), "DMS!", 4) != 0) throw std::runtime_error("not a DMS image");
    const unsigned info = be16(in_, 10);
    if (info & 2) throw std::runtime_error("password-protected DMS images are not supported");
    if (info & 16) throw std::runtime_error("high-density DMS images are not supported");
    Bytes disk(kDisk, 0);
    bool reset = true;
    std::size_t at = 56;
    unsigned tracks = 0;
    while (at + 20 <= in_.size() && in_[at] == 'T' && in_[at + 1] == 'R') {
      const unsigned track = be16(in_, at + 2), packed = be16(in_, at + 6), tmp_len = be16(in_, at + 8),
                     raw = be16(in_, at + 10), sum = be16(in_, at + 14);
      const unsigned flags = in_[at + 12], mode = in_[at + 13];
      if (at + 20 + packed > in_.size()) throw std::runtime_error("DMS image truncated");
      const auto *data = in_.data() + at + 20;
      at += 20 + packed;
      if (track >= 0x8000) continue;  // Banner/info tracks.
      if (track >= 80) break;
      if (raw > kTrack || mode > 6) throw std::runtime_error("unsupported DMS track");
      if (reset) { std::memset(ctx_.data(), 0, ctx_.size()); loc_ = 0; deep_.reset(); reset = false; }
      Out out{disk.data() + track * kTrack, raw};
      decode_track(mode, flags, data, packed, tmp_len, out);
      if (mode >= 5) fix_last(out, sum);
      unsigned check = 0;
      for (unsigned i = 0; i < raw; ++i) check += out.p[i];
      if ((check & 0xffff) != sum) throw std::runtime_error("DMS track " + std::to_string(track) + " is damaged");
      if (!(flags & 1)) reset = true;
      ++tracks;
    }
    if (!tracks) throw std::runtime_error("DMS image contains no tracks");
    return disk;
  }

private:
  void decode_track(unsigned mode, unsigned flags, const std::uint8_t *data, unsigned n, unsigned tmp_len, Out &out) {
    bits_.reset(data, n);
    auto staged = [&](auto &&method) {
      std::vector<std::uint8_t> tmp(tmp_len);
      Out t{tmp.data(), tmp.size()};
      try { method(t); } catch (const Damaged &) {}
      Bits r;
      r.reset(tmp.data(), t.pos);
      try { unrle(out, r); } catch (const Damaged &) {}
    };
    try {
      switch (mode) {
      case 0: while (!out.eof()) out.put(bits_.byte()); break;
      case 1: unrle(out, bits_); break;
      case 2: staged([&](Out &o) { quick(o); }); break;
      case 3: staged([&](Out &o) { medium(o); }); break;
      case 4: staged([&](Out &o) { deep(o); }); break;
      default:
        if (flags & 2) { tables(sym_, 9, 5); tables(off_, 5, 4); }
        if (flags & 4) staged([&](Out &o) { heavy(o, mode == 6); });
        else heavy(out, mode == 6);
      }
    } catch (const Damaged &) {
    }
  }

  static void unrle(Out &out, Bits &in) {
    while (!out.eof()) {
      std::uint8_t c = in.byte();
      unsigned count = 1;
      if (c == 0x90) {
        count = in.byte();
        if (!count) count = 1;
        else c = in.byte();
        if (count == 0xff) { count = unsigned(in.byte()) << 8; count |= in.byte(); }
      }
      while (count--) out.put(c);
    }
  }
  void emit(Out &o, std::uint8_t c, unsigned mask) {
    o.put(ctx_[loc_++] = c);
    loc_ &= mask;
  }
  void copy(Out &o, unsigned from, unsigned count, unsigned mask) {
    for (unsigned i = 0; i < count; ++i) emit(o, ctx_[(from + i) & mask], mask);
  }
  void quick(Out &o) {
    while (!o.eof()) {
      if (bits_.bits(1)) emit(o, std::uint8_t(bits_.bits(8)), 0xff);
      else {
        const unsigned count = bits_.bits(2) + 2;
        copy(o, std::uint8_t(loc_ - bits_.bits(8) - 1), count, 0xff);
      }
    }
    loc_ = (loc_ + 5) & 0xff;
  }
  void medium(Out &o) {
    while (!o.eof()) {
      if (bits_.bits(1)) emit(o, std::uint8_t(bits_.bits(8)), 0x3fff);
      else {
        unsigned base = bits_.bits(4);
        unsigned count = kVlc.offset[base] + bits_.bits(kVlc.length[base]);
        base = (count >> 4) & 0xf;
        const unsigned c = kVlc.length[base];
        const unsigned dist = kVlc.offset[base] + (((count & 0xf) << (c - 4)) | bits_.bits(c - 4));
        count = (count >> 8) + 3;
        copy(o, loc_ - dist - 1, count, 0x3fff);
      }
    }
    loc_ = (loc_ + 66) & 0x3fff;
  }
  void deep(Out &o) {
    if (!deep_) deep_ = std::make_unique<Dynamic>();
    while (!o.eof()) {
      const unsigned s = deep_->decode(bits_);
      if (deep_->max_frequency() == 0x8000) deep_->halve();
      deep_->update(s);
      if (s < 256) emit(o, std::uint8_t(s), 0x3fff);
      else {
        const unsigned base = bits_.bits(4);
        const unsigned dist = kVlc.offset[base] + bits_.bits(kVlc.length[base]);
        copy(o, loc_ - dist - 1, s - 253, 0x3fff);
      }
    }
    loc_ = (loc_ + 60) & 0x3fff;
  }
  void tables(Canonical &h, unsigned count_bits, unsigned value_bits) {
    h = Canonical{};
    const unsigned n = bits_.bits(count_bits);
    if (!n) { h.has_empty = true; h.empty = bits_.bits(count_bits); return; }
    std::vector<unsigned> length(n);
    for (auto &l : length) l = bits_.bits(value_bits);
    h.build(length);
  }
  void heavy(Out &o, bool big) {
    if (!heavy_init_) { last_ = big ? 0u : ~0u; heavy_init_ = true; }
    const unsigned mask = big ? 0x1fff : 0xfff, bit_length = big ? 14 : 13;
    while (!o.eof()) {
      const unsigned s = sym_.decode(bits_);
      if (s < 256) emit(o, std::uint8_t(s), mask);
      else {
        const unsigned len = off_.decode(bits_);
        unsigned raw = last_;
        if (len != bit_length) {
          raw = len ? ((1u << (len - 1)) | bits_.bits(len - 1)) : 0;
          last_ = raw;
        }
        copy(o, loc_ - raw - 1, s - 253, mask);
      }
    }
  }
  // HEAVY packers may trash the last byte; the track checksum restores it.
  static void fix_last(Out &out, unsigned sum) {
    const std::size_t missing = out.n - out.pos;
    if (missing > 1) return;
    if (missing) out.put(0);
    if (!out.n) return;
    unsigned proto = 0;
    for (std::size_t i = 0; i + 1 < out.n; ++i) proto += out.p[i];
    const unsigned fix = (sum - proto) & 0xffff;
    if (fix < 0x100) out.p[out.n - 1] = std::uint8_t(fix);
  }

  const Bytes &in_;
  Bits bits_;
  std::array<std::uint8_t, 16384> ctx_{};
  unsigned loc_ = 0, last_ = 0;
  bool heavy_init_ = false;
  std::unique_ptr<Dynamic> deep_;
  Canonical sym_, off_;
};

} // namespace

bool is_dms(const Bytes &b) { return b.size() >= 56 && std::memcmp(b.data(), "DMS!", 4) == 0; }

Bytes dms_to_adf(const Bytes &dms) { return Decoder(dms).run(); }

} // namespace slam::media
