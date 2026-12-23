// Runs single translated functions from given states and reports what they changed (tools/verify_display_transitions.py).
#include "physics/pirate_step_lift.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
int main(int argc, char **argv) {
  if (argc != 5) return 2;
  try {
    const auto read = [](const std::string &name) {
      std::ifstream file(name, std::ios::binary);
      if (!file) throw std::runtime_error("Cannot read " + name);
      return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(file), {});
    };
    slam::PirateStepLift start;
    const std::string folder = argv[1];
    start.image = read(folder + "/human-image.bin");
    start.runtime = read(folder + "/human-runtime.bin");
    start.dat = read(argv[2]);
    std::ifstream input(argv[3]);
    const auto cases = nlohmann::json::parse(input);
    auto results = nlohmann::json::array();
    for (const auto &entry : cases) {
      auto m = start;
      for (const auto &patch : entry.at("memory")) {
        auto address = patch.at(0).get<std::uint32_t>();
        for (const auto value : patch.at(1).get<std::vector<std::uint8_t>>()) m.wr(address++, value, 1);
      }
      const auto before = m;
      for (unsigned i = 0; i < 8; ++i)
        if (i != 4) m.r[i] = entry.at("registers").at(i).get<std::uint32_t>();
      m.invoke(entry.at("entry").get<std::uint32_t>(), m.r[0]);
      auto changed = nlohmann::json::array();
      const auto compare = [&](std::uint32_t address, const auto &old, const auto &now) {
        for (std::uint32_t i = 0; i < old.size(); ++i)
          if (now[i] != old[i]) changed.push_back({address + i, now[i]});
      };
      compare(0x400000, before.image, m.image);
      compare(0x1000000, before.runtime, m.runtime);
      compare(0x1100000, before.dat, m.dat);
      results.push_back({{"registers", m.r}, {"changed", changed}});
    }
    std::ofstream(argv[4]) << results.dump() << '\n';
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
