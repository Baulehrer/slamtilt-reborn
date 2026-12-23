#include "app/table.h"
#include "assets/ball_mask.h"
#include "assets/ball_occlusion.h"
#include "assets/table_definition.h"
#include "assets/table_lamps.h"
#include "assets/table_sprites.h"
#include "assets/windows_table.h"
#include "core/retail_music_start.h"
#include "core/sha256.h"
#include "physics/pirate_session.h"
#include "physics/pirate_step_lift.h"
#include "renderer/ball_display.h"
#include "renderer/pirate_camera.h"
#include "renderer/pirate_scene.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace slam::app {
namespace {
namespace fs = std::filesystem;

std::vector<std::uint8_t> read(const fs::path &path) {
  std::ifstream file(path, std::ios::binary);
  if (!file)
    throw std::runtime_error("Missing file: " + path.filename().string());
  return {std::istreambuf_iterator<char>(file), {}};
}

std::int32_t value(const Table::Machine::Ball &ball, unsigned offset) {
  std::uint32_t result = 0;
  for (unsigned i = 0; i < 4; ++i)
    result |= std::uint32_t(ball.at(offset + i)) << (8 * i);
  return std::int32_t(result);
}

std::uint32_t colour(const std::uint8_t *rgba) {
  return 0xFF000000U | std::uint32_t(rgba[0]) << 16 | std::uint32_t(rgba[1]) << 8 | rgba[2];
}

std::uint32_t mixed(std::uint32_t below, float red, float green, float blue, float cover) {
  const auto part = [&](unsigned shift, float above) {
    const float sum = above + float(below >> shift & 255U) * (1 - cover);
    return std::uint32_t(std::clamp(sum, 0.f, 255.f) + 0.5f) << shift;
  };
  return 0xFF000000U | part(16, red) | part(8, green) | part(0, blue);
}

// Mean Machines, Ace of Space and Night of the Demon: the original keyboard handler gets the keys.
class Keyboard final : public Table::Machine {
public:
  Keyboard(const TableDefinition &definition, const fs::path &dat, const fs::path &prepared)
      : space_(definition.id == "space") {
    if (!fs::is_regular_file(prepared / "summary.json"))
      throw std::runtime_error("These files were imported by an older version. Please load the original again.");
    nlohmann::json summary;
    std::ifstream(prepared / "summary.json") >> summary;
    if (summary.at("build_sha256").get<std::string>() != definition.geometry_build.executable_sha256 ||
        summary.at("dat_sha256").get<std::string>() != definition.geometry.dat_sha256)
      throw std::runtime_error("This version of the table is not supported");
    m_.image = read(prepared / "human-image.bin");
    m_.runtime = read(prepared / "human-runtime.bin");
    m_.dat = read(dat);
    for (auto [name, bytes] : {std::pair{"human-image.bin", &m_.image}, std::pair{"human-runtime.bin", &m_.runtime},
                               std::pair{"human-dat.bin", &m_.dat}})
      if (sha256(*bytes) != summary.at("context_hashes").at(name).get<std::string>())
        throw std::runtime_error("The imported files are damaged: " + std::string(name));
    validate_table_dat(definition, m_.dat);
    // Original 405b6a copies the startup pointer 46c66c (sine table) into engine+0x30; the prepared state was taken
    // before. The races of Mean Machines and the cannon of the Pirate need it.
    m_.wr(0x46b778, m_.rd(0x46c66c, 4), 4);
    initialize_retail_music_start(m_);
  }
  const std::vector<std::uint8_t> &image() const override { return m_.image; }
  const std::vector<std::uint8_t> &data() const override { return m_.dat; }
  unsigned phase() const override { return get(0x46c6ac); }
  unsigned balls() const override {
    const unsigned count = get(0x46c67c);
    if (count > 8)
      throw std::runtime_error("Invalid original ball count");
    return count;
  }
  Ball ball(unsigned index) const override {
    Ball result{};
    const unsigned start = get(0x454b68) + 100 * index;
    for (unsigned i = 0; i < result.size(); ++i)
      result[i] = std::uint8_t(get(start + i, 1));
    return result;
  }
  std::array<std::uint16_t, 3> poses() const override {
    return {std::uint16_t(get(0x46c786, 2)), std::uint16_t(get(0x46c76c, 2)), std::uint16_t(get(0x46c752, 2))};
  }
  std::array<std::int32_t, 2> nudge() const override {
    return {std::int32_t(get(0x46c5f4)), std::int32_t(get(0x46c4a4))};
  }
  void dmd(std::array<std::uint8_t, 1920> &levels) const override {
    const unsigned start = get(0x46c47c);
    for (unsigned i = 0; i < levels.size(); ++i)
      levels[i] = std::uint8_t(get(start + i, 1));
  }
  std::array<std::uint8_t, 4> dmd_palette() const override {
    const unsigned start = get(get(0x46c644) + 8) + 0x20;
    return {std::uint8_t(get(start, 1)), std::uint8_t(get(start + 1, 1)), std::uint8_t(get(start + 2, 1)),
            std::uint8_t(get(start + 3, 1))};
  }
  bool asks_initials() const override { return phase() == 3 && get(0x46c61c) == 6; }
  void type(char character) override {
    if (character == '\r') {
      key(0x1c, true);
      key(0x1c, false);
    } else if (character == '\b') {
      key(0x0e, true);
    } else {
      for (unsigned entry = 0x454b88; get(entry); entry += 8)
        if (get(entry + 4) == unsigned(std::uint8_t(character))) {
          key(get(entry), true);
          break;
        }
    }
  }
  // 0x40404c takes F1 to F8 itself: a new game while none is running, more players during the first ball.
  void start(unsigned players) override { key(0x3a + players, true); }
  void act(Action action, bool down) override {
    switch (action) {
    case Action::LeftFlipper: key(0x2a, down); return;
    case Action::RightFlipper: key(0x36, down); return;
    case Action::Plunger: key(0x1c, down); return;
    case Action::NudgeLeft:
    case Action::NudgeRight:
    case Action::NudgeUp:
      if (down && phase()) {
        const int direction = action == Action::NudgeLeft ? -1 : action == Action::NudgeRight ? 1 : 0;
        m_.wr(direction ? 0x454aac : 0x454af8, std::uint32_t(direction ? direction : -1), 4);
        m_.invoke(0x405eec);
      }
      return;
    case Action::SpecialLeft:
      if (space_)
        key(0x1d, down);
      return;
    case Action::SpecialRight:
      if (space_)
        key(0x9d, down);
      return;
    }
  }
  void step(std::uint64_t number) override {
    m_.invoke(0x405234, std::uint32_t(number * 5));
    if (number % 4 == 0) {
      m_.invoke(0x408da8);
      m_.invoke(0x408674);
    }
  }
  unsigned camera_phase(unsigned, unsigned after) const override { return after; }
  Table::Records records() const override {
    Table::Records result{};
    const unsigned start = get(0x46c498);
    for (unsigned i = 0; i < result.size(); ++i)
      result[i] = std::uint8_t(get(start + i, 1));
    return result;
  }
  void set_records(const Table::Records &records) override {
    const unsigned start = get(0x46c498);
    for (unsigned i = 0; i < records.size(); ++i)
      m_.wr(start + i, records[i], 1);
  }
  void listen(std::function<void(const AudioRequest &)> request, std::function<void(int, int)> period) override {
    request({0x90, int(get(0x454a68)), int(get(0x454a64))}); // the music that runs already
    m_.call_observer = [request = std::move(request), period = std::move(period)](PirateStepLift &m, unsigned address) {
      const auto first = int(std::int32_t(m.r[0])), third = int(std::int32_t(m.r[2]));
      switch (address) {
      case 0x4061b4: period(first, third); return; // pitch of the engine in the races of Mean Machines
      case 0x406600: request({0x5c, third, int(std::int32_t(m.r[3])), m.r[0]}); return;
      case 0x406268: request({0x80, 0, 0}); return;
      case 0x406240: request({0x84, third, first}); return;
      case 0x40621c: request({0x88, third, first}); return;
      case 0x4061f8: request({0x8c, 0, 0}); return;
      case 0x4061c4: request({0x90, third, first}); return;
      default: return;
      }
    };
  }

private:
  unsigned get(unsigned address, unsigned bytes = 4) const { return m_.rd(address, bytes); }
  void key(unsigned scan, bool down) {
    m_.r[2] = scan;
    m_.invoke(0x40404c, down ? 0 : 1);
  }
  mutable PirateStepLift m_; // reading is not const there
  bool space_;
};

class Pirate final : public Table::Machine {
public:
  Pirate(const fs::path &dat, const fs::path &prepared) : session_(prepared, dat, PirateTickMode::Full) {
    session_.enable_lamps(true);
  }
  const std::vector<std::uint8_t> &image() const override { return session_.executable_image(); }
  const std::vector<std::uint8_t> &data() const override { return session_.table_data(); }
  unsigned phase() const override { return session_.phase(); }
  unsigned balls() const override { return std::min(8U, session_.ball_count()); }
  Ball ball(unsigned index) const override { return session_.ball(index); }
  std::array<std::uint16_t, 3> poses() const override { return session_.poses(); }
  std::array<std::int32_t, 2> nudge() const override {
    const auto state = session_.nudge_state();
    return {std::int32_t(state[9]), std::int32_t(state[7])};
  }
  void dmd(std::array<std::uint8_t, 1920> &levels) const override { levels = session_.dmd_pixels(); }
  std::array<std::uint8_t, 4> dmd_palette() const override { return session_.dmd_palette_indices(); }
  bool asks_initials() const override { return session_.initials_active(); }
  void type(char character) override { session_.initials_character(character); }
  void start(unsigned players) override {
    if (session_.new_game(players))
      left_ = right_ = false;
  }
  void act(Action action, bool down) override {
    switch (action) {
    case Action::LeftFlipper: left_ = down; break;
    case Action::RightFlipper: right_ = down; break;
    case Action::Plunger:
      if (down)
        session_.launch();
      return;
    case Action::NudgeLeft:
    case Action::NudgeRight:
    case Action::NudgeUp:
      if (down)
        session_.nudge(action == Action::NudgeLeft ? -1 : action == Action::NudgeRight ? 1 : 0);
      return;
    case Action::SpecialLeft:
      if (down)
        session_.special_left();
      return;
    case Action::SpecialRight: return;
    }
    session_.flippers(left_, right_);
  }
  void step(std::uint64_t) override {
    session_.step();
    deliver();
  }
  unsigned camera_phase(unsigned before, unsigned) const override { return before; }
  Table::Records records() const override { return session_.highscores(); }
  void set_records(const Table::Records &records) override { session_.set_highscores(records); }
  void listen(std::function<void(const AudioRequest &)> request, std::function<void(int, int)>) override {
    request_ = std::move(request);
    session_.enable_audio_events(true);
    deliver();
  }

private:
  void deliver() {
    if (request_)
      for (const auto &request : session_.take_audio_requests())
        request_(request);
  }
  PirateSession session_;
  std::function<void(const AudioRequest &)> request_;
  bool left_ = false, right_ = false;
};
} // namespace

std::vector<Score> scores_of(const PirateHighscores::Records &records) {
  // Five places with six bytes of packed decimal digits, three initials and a zero.
  std::vector<Score> scores;
  for (std::size_t place = 0; place < records.size(); place += 10) {
    Score score;
    for (std::size_t i = 0; i < 6; ++i)
      score.points = score.points * 100 + std::uint64_t((records[place + i] >> 4) * 10 + (records[place + i] & 15));
    for (std::size_t i = 6; i < 9; ++i)
      score.initials += records[place + i] ? char(records[place + i]) : ' ';
    if (score.points)
      scores.push_back(std::move(score));
  }
  return scores;
}

struct Table::Art {
  AssetSource source{};
  TableImage table;
  std::vector<std::uint32_t> background;
  std::vector<FlipperFrames> flippers;
  std::vector<TableFlipperSprite> flipper_profiles;
  std::vector<TableLampFrames> lamps;
  BallMask outline;
  BallPixelBank ball_pixels;
  PirateCamera camera;
  std::vector<PirateCamera::Ball> camera_balls; // where the last picture showed them
};

Table::Table(const fs::path &profiles, const std::string &id, AssetSource source, const fs::path &data,
             const fs::path &prepared)
    : art_(std::make_unique<Art>()) {
  inferred_asset_source = source;
  std::string file = id + ".DAT";
  std::transform(file.begin(), file.end(), file.begin(), [](unsigned char c) { return char(std::toupper(c)); });
  const auto dat = data / file;
  const auto definition = load_table_definition_for_data(profiles, id, dat);
  if (id == "pirate")
    machine_ = std::make_unique<Pirate>(dat, prepared);
  else
    machine_ = std::make_unique<Keyboard>(definition, dat, prepared);
  Art &art = *art_;
  art.source = source;
  art.table = load_windows_table(dat);
  art.flippers = load_table_flippers(dat, definition, art.table);
  art.flipper_profiles = table_flipper_sprite_profiles(definition);
  art.lamps = load_table_lamps(dat, definition, art.table, machine_->image());
  art.outline = load_windows_ball_mask(data / "MAIN.DAT");
  art.ball_pixels = load_windows_ball_pixel_bank(data / "MAIN.DAT");
  art.background.resize(std::size_t(width * height));
  for (std::size_t i = 0; i < art.background.size(); ++i)
    art.background[i] = colour(&art.table.rgba[i * 4]);
  pixels_.assign(std::size_t(width * (height + border)), 0xFF000000U);
}
Table::~Table() = default;

void Table::listen(std::function<void(const AudioRequest &)> request, std::function<void(int, int)> period) {
  machine_->listen(std::move(request), std::move(period));
}
void Table::start(unsigned players) { machine_->start(std::clamp(players, 1U, 8U)); }
void Table::act(Action action, bool down) { machine_->act(action, down); }
void Table::step() {
  const unsigned before = machine_->phase();
  machine_->step(++steps_);
  art_->camera.step(machine_->camera_phase(before, machine_->phase()), art_->camera_balls);
}
bool Table::playing() const { return machine_->phase() != 0; }
bool Table::asks_initials() const { return machine_->asks_initials(); }
void Table::type(char character) {
  if (character >= 'a' && character <= 'z')
    character = char(character - 'a' + 'A');
  machine_->type(character);
}
Table::Records Table::records() const { return machine_->records(); }
void Table::set_records(const Records &records) { machine_->set_records(records); }
const std::vector<std::uint8_t> &Table::data() const { return machine_->data(); }

View Table::draw(std::uint64_t late, bool whole, bool smooth) {
  Art &art = *art_;
  late = std::min(late, step_ns - 1);
  const auto late_ms = unsigned(late / 1000000);
  // A nudge moves the table below the glass: to the side by whole pixels, up and down by the view.
  const auto nudge = machine_->nudge();
  const int scroll = whole ? 0 : art.camera.scroll(late_ms);
  const auto origin = pirate_scene_origin(scroll, nudge[0], nudge[1]);
  const int left = std::clamp(origin[0], -width, width);
  View view{float(-origin[1]), whole ? int(height) : 400};
  if (smooth) {
    const int up = nudge[1] / 65536 - (nudge[1] < 0 && nudge[1] % 65536 != 0);
    view.top = std::clamp((whole ? 0.f : art.camera.scroll_smooth(late)) + float(up), 0.f, 208.f);
  }
  view.top = std::min(view.top, float(height + border - view.rows));

  for (int y = 0; y < height; ++y) {
    const auto from = art.background.begin() + std::ptrdiff_t(y * width);
    const auto to = pixels_.begin() + std::ptrdiff_t(y * width);
    if (left == 0) {
      std::copy_n(from, width, to);
    } else {
      std::fill_n(to, width, 0xFF000000U);
      std::copy_n(from + std::max(0, -left), width - std::abs(left), to + std::max(0, left));
    }
  }
  const auto put = [&](int x, int y, std::uint32_t pixel) {
    x += left;
    if (x >= 0 && x < width && y >= 0 && y < height)
      pixels_[std::size_t(y * width + x)] = pixel;
  };
  const auto sprite = [&](const std::vector<std::uint8_t> &rgba, int x, int y, int w, int h) {
    for (int row = 0; row < h; ++row)
      for (int column = 0; column < w; ++column)
        if (const auto *pixel = &rgba[std::size_t((row * w + column) * 4)]; pixel[3])
          put(x + column, y + row, colour(pixel));
  };
  for (const auto &lamp : art.lamps)
    sprite(lamp.rgba.at(lamp.frame(machine_->image())), lamp.x, lamp.y, lamp.width, lamp.height);
  const auto poses = machine_->poses();
  for (std::size_t i = 0; i < art.flippers.size(); ++i) {
    const auto &flipper = art.flippers[i];
    sprite(compose_table_flipper(art.flipper_profiles[i], flipper, flipper.frame(poses[i]), art.table,
                                 machine_->image(), machine_->data()),
           flipper.x, flipper.y, flipper.width, flipper.height);
  }

  struct Shown {
    Machine::Ball ball;
    std::array<int, 2> place;
  };
  std::vector<Shown> balls;
  for (unsigned i = 0; i < machine_->balls(); ++i) {
    const auto ball = machine_->ball(i);
    balls.push_back({ball, ball_display_position(value(ball, 0), value(ball, 4), value(ball, 8), value(ball, 12), late_ms)});
  }
  std::stable_sort(balls.begin(), balls.end(), [](const Shown &a, const Shown &b) { return a.place[1] < b.place[1]; });
  art.camera_balls.clear();
  for (const auto &[ball, place] : balls)
    art.camera_balls.push_back({place[1], unsigned(value(ball, 0x58)) & 0xffff});
  for (const auto &[ball, place] : balls) {
    if ((unsigned(value(ball, 0x58)) & 0xffff) == 0xffff || place[0] < 0 || place[0] > 303 || place[1] < 0 || place[1] >= height)
      continue;
    // What of the table lies above the ball.
    const auto bitmap = std::uint32_t(value(ball, 0x54));
    const auto mask = bitmap >= 0x1100000
                          ? windows_ball_occlusion(art.outline, machine_->data(), bitmap - 0x1100000, place[0], place[1])
                          : art.outline;
    const auto &pixels = art.ball_pixels[unsigned(place[1]) / 8];
    constexpr int w = BallMask::width, h = BallMask::height;
    const auto pixel = [&](int x, int y) { return &art.table.palette_rgba[std::size_t(pixels[std::size_t(y * w + x)]) * 4]; };
    const auto cover = [&](int x, int y) { return float(255 - mask.preserve_background[std::size_t(y * w + x)]) / 255.f; };
    if (!smooth) {
      for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
          if (cover(x, y) > 0)
            put(place[0] + x, place[1] + y, colour(pixel(x, y)));
      continue;
    }
    const auto exact = ball_display_position_smooth(value(ball, 0), value(ball, 4), value(ball, 8), value(ball, 12), late);
    const int x0 = int(std::floor(exact[0])), y0 = int(std::floor(exact[1]));
    const float fx = exact[0] - float(x0), fy = exact[1] - float(y0);
    for (int y = 0; y <= h; ++y)
      for (int x = 0; x <= w; ++x) {
        float sum[3] = {0, 0, 0}, covered = 0;
        for (int j = 0; j < 2; ++j)
          for (int i = 0; i < 2; ++i) {
            const int sx = x - i, sy = y - j;
            if (sx < 0 || sy < 0 || sx >= w || sy >= h)
              continue;
            const float weight = (i ? fx : 1 - fx) * (j ? fy : 1 - fy) * cover(sx, sy);
            covered += weight;
            for (int c = 0; c < 3; ++c)
              sum[c] += weight * float(pixel(sx, sy)[c]);
          }
        const int tx = x0 + x + left, ty = y0 + y;
        if (covered > 0 && tx >= 0 && tx < width && ty >= 0 && ty < height) {
          auto &below = pixels_[std::size_t(ty * width + tx)];
          below = mixed(below, sum[0], sum[1], sum[2], covered);
        }
      }
  }
  return view;
}

const std::array<std::uint8_t, Table::dmd_width * Table::dmd_height> &Table::dmd_levels() {
  machine_->dmd(dmd_);
  for (const auto level : dmd_)
    if (level > 3)
      throw std::runtime_error("Invalid original DMD level");
  return dmd_;
}
std::uint32_t Table::dmd_colour(unsigned level) const {
  // The PC palettes reserve four places for the display. In the Amiga palettes these hold other colours of the
  // table (or a marker, in Ace of Space), so Amiga tables get the amber that all four PC tables have there.
  static constexpr std::array<std::uint32_t, 4> amber{0xFF2E2000, 0xFF745100, 0xFFB88500, 0xFFFFBF00};
  if (art_->source == AssetSource::AmigaAdf)
    return amber.at(level);
  return colour(&art_->table.palette_rgba[std::size_t(machine_->dmd_palette().at(level)) * 4]);
}

} // namespace slam::app
