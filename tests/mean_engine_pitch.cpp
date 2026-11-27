// Original engine service +0x94 (Retail 4061b4) sets a tracker channel's
// period; Mean's race minigame uses it for a speed-dependent engine pitch.
#include "audio/mean_sound_assets.h"
#include "audio/stim_player.h"
#include "physics/pirate_step_lift.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>
static std::vector<std::uint8_t> read(const char *p) {
  std::ifstream f(p, std::ios::binary);
  if (!f) throw std::runtime_error(std::string("Cannot read ") + p);
  return {std::istreambuf_iterator<char>(f), {}};
}
static std::vector<std::int16_t> pcm(const std::vector<std::uint8_t> &stim, int channel, int period) {
  slam::StimPlayer p(stim, 0);
  std::vector<std::int16_t> out(slam::StimPlayer::sample_rate * 2);
  p.render(out.data(), 2205);  // let row 0 start its notes
  if (period && !p.set_period(channel, period)) throw std::runtime_error("set_period rejected");
  p.render(out.data(), out.size() / 2);
  return out;
}
int main(int argc, char **argv) {
  try {
    if (argc != 3) throw std::runtime_error("PREPARED_DIR MEAN.DAT");
    const std::string prepared = argv[1];
    // 1. Lifted original service writes channel+0x0c and is observable.
    slam::PirateStepLift m;
    m.image = read((prepared + "/human-image.bin").c_str());
    m.runtime = read((prepared + "/human-runtime.bin").c_str());
    std::vector<std::pair<unsigned, unsigned>> seen;
    m.call_observer = [&](slam::PirateStepLift &s, std::uint32_t a) {
      if (a == 0x4061b4) seen.push_back({s.r[0], s.r[2]});
    };
    m.r[2] = 330;
    m.invoke(0x4061b4, 3);
    if (m.rd(0x46758c + 3 * 0xac, 4) != 330) throw std::runtime_error("4061b4 did not write channel 3 period");
    if (seen.size() != 1 || seen[0].first != 3 || seen[0].second != 330)
      throw std::runtime_error("4061b4 call not observed");
    // 2. Tracker applies the period: output changes, invalid channel rejected.
    const auto banks = slam::mean_sound_banks(read(argv[2]));
    slam::StimPlayer probe(banks[0].stim, 0);
    if (probe.set_period(4, 330) || probe.set_period(-1, 330) || probe.set_period(3, 0))
      throw std::runtime_error("invalid channel/period accepted");
    unsigned changed = 0;
    for (int ch = 0; ch < 4; ++ch) changed += pcm(banks[0].stim, ch, 160) != pcm(banks[0].stim, ch, 0);
    if (!changed) throw std::runtime_error("period override did not change any channel output");
    if (pcm(banks[0].stim, 3, 0) != pcm(banks[0].stim, 3, 0)) throw std::runtime_error("nondeterministic");
    std::cout << "PASS engine pitch service: lifted 4061b4 observed, tracker override changes "
              << changed << "/4 channels\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
