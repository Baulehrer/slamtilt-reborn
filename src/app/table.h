#pragma once
// One pinball table: the original rules in steps of 5 ms, and its picture as plain pixels. The same class serves
// all four tables. It knows no window, no sound device and no files of the player.
#include "assets/asset_source.h"
#include "core/audio_request.h"
#include "frontend/pirate_highscores.h"
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace slam::app {

enum class Action {
  LeftFlipper,
  RightFlipper,
  Plunger,
  NudgeLeft,
  NudgeRight,
  NudgeUp,
  SpecialLeft,
  SpecialRight
};
inline constexpr std::size_t action_count = 8;

struct Score {
  std::uint64_t points = 0;
  std::string initials;
};
// Best first, without empty places.
std::vector<Score> scores_of(const PirateHighscores::Records &records);

// The part of the picture the original camera shows, in pixels and parts of them.
struct View {
  float top = 0;
  int rows = 400;
};

class Table {
public:
  using Records = PirateHighscores::Records;
  static constexpr int width = 320, height = 600;
  static constexpr int border = 8; // empty rows below the table, visible when it is nudged
  static constexpr int dmd_width = 96, dmd_height = 20;
  static constexpr std::uint64_t step_ns = 5000000;

  // Throws std::runtime_error in plain English if the data does not belong to a supported version.
  Table(const std::filesystem::path &profiles, const std::string &id, AssetSource source,
        const std::filesystem::path &data, const std::filesystem::path &prepared);
  ~Table();
  Table(const Table &) = delete;
  Table &operator=(const Table &) = delete;

  // Sounds and music of the original, and the pitch of a music channel. Set before the first step.
  void listen(std::function<void(const AudioRequest &)> request, std::function<void(int, int)> period);

  void start(unsigned players); // a new game, or more players during the first ball
  void act(Action action, bool down);
  void step();
  std::uint64_t steps() const { return steps_; }

  bool playing() const;     // false: game over, the original shows its text
  bool asks_initials() const;
  void type(char character); // A-Z, 0-9, blank, '\b', '\r'

  Records records() const;
  void set_records(const Records &records); // before the first step

  // The table with lamps, flippers and balls. `late` is the time since the last step. Smooth motion places the balls
  // and the camera between the pixels; the rules never notice.
  View draw(std::uint64_t late, bool whole, bool smooth);
  const std::vector<std::uint32_t> &pixels() const { return pixels_; } // width x (height + border), 0xFFRRGGBB
  const std::array<std::uint8_t, dmd_width * dmd_height> &dmd_levels(); // 0..3
  std::uint32_t dmd_colour(unsigned level) const;                       // of the original

  const std::vector<std::uint8_t> &data() const;     // of the table, for its sounds
  struct Machine;
  const Machine &machine() const { return *machine_; } // for the comparison with the original

private:
  struct Art;
  std::unique_ptr<Machine> machine_;
  std::unique_ptr<Art> art_;
  std::vector<std::uint32_t> pixels_;
  std::array<std::uint8_t, dmd_width * dmd_height> dmd_{};
  std::uint64_t steps_ = 0;
};

// The original program behind a table.
struct Table::Machine {
  using Ball = std::array<std::uint8_t, 100>;
  virtual ~Machine() = default;
  virtual const std::vector<std::uint8_t> &image() const = 0;
  virtual const std::vector<std::uint8_t> &data() const = 0;
  virtual unsigned phase() const = 0;
  virtual unsigned balls() const = 0;
  virtual Ball ball(unsigned index) const = 0;
  virtual std::array<std::uint16_t, 3> poses() const = 0;
  virtual std::array<std::int32_t, 2> nudge() const = 0; // horizontal pixels, vertical 16.16
  virtual void dmd(std::array<std::uint8_t, dmd_width * dmd_height> &levels) const = 0;
  virtual std::array<std::uint8_t, 4> dmd_palette() const = 0;
  virtual bool asks_initials() const = 0;
  virtual void type(char character) = 0;
  virtual void start(unsigned players) = 0;
  virtual void act(Action action, bool down) = 0;
  virtual void step(std::uint64_t number) = 0;
  virtual unsigned camera_phase(unsigned before, unsigned after) const = 0;
  virtual Records records() const = 0;
  virtual void set_records(const Records &records) = 0;
  virtual void listen(std::function<void(const AudioRequest &)>, std::function<void(int, int)>) = 0;
};

} // namespace slam::app
