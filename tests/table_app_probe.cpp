// Plays a table of the application with recorded inputs and writes what happened, for the comparison with the
// programs that were checked against the original (tools/verify_table_app.py).
#include "app/table.h"
#include "core/sha256.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

using nlohmann::json;
using slam::app::Action;

int main(int argc, char **argv) {
  try {
    if (argc != 9)
      throw std::runtime_error("Usage: table_app_probe PROFILES TABLE DATA PREPARED REPLAY STEPS TRACE PICTURE");
    const std::string id = argv[2];
    slam::app::Table table(argv[1], id, slam::AssetSource::WindowsDat, argv[3], argv[4]);
    json replay;
    std::ifstream(argv[5]) >> replay;
    std::multimap<unsigned, json> inputs;
    for (const auto &event : replay.at("inputs"))
      inputs.emplace(event.at("tick").get<unsigned>(), event);
    const auto steps = unsigned(std::stoul(argv[6]));

    json trace{{"ball_pool_sha256", json::array()}, {"dmd_sha256", json::array()}, {"poses", json::array()},
               {"phase", json::array()},            {"audio", json::array()},      {"periods", json::array()},
               {"highscore_sha256", json::array()}};
    unsigned now = 0;
    table.listen(
        [&](const slam::AudioRequest &r) { trace["audio"].push_back({now, r.service, r.bank, r.order, r.descriptor}); },
        [&](int channel, int period) { trace["periods"].push_back({now, channel, period}); });
    static const std::map<std::string, Action> actions{
        {"enter", Action::Plunger},        {"left", Action::LeftFlipper},         {"right", Action::RightFlipper},
        {"nudge_left", Action::NudgeLeft}, {"nudge_right", Action::NudgeRight},   {"nudge_up", Action::NudgeUp},
        {"special_left", Action::SpecialLeft}, {"special_right", Action::SpecialRight}};
    slam::app::View view;
    for (unsigned step = 0; step < steps; ++step) {
      now = step + 1;
      for (auto [event, end] = inputs.equal_range(step); event != end; ++event) {
        const std::string action = event->second.at("action");
        const bool down = event->second.at("down");
        if (action == "new_game")
          table.start(1);
        else if (action == "type")
          table.type(event->second.at("character").get<std::string>().at(0));
        else
          table.act(actions.at(action), down);
      }
      table.step();
      const auto &image = table.machine().image();
      const auto part = [&](std::size_t from, std::size_t count) {
        return slam::sha256({image.begin() + std::ptrdiff_t(from), image.begin() + std::ptrdiff_t(from + count)});
      };
      trace["ball_pool_sha256"].push_back(part(0x6c15c, 800));
      const auto &dmd = table.dmd_levels();
      trace["dmd_sha256"].push_back(slam::sha256({dmd.begin(), dmd.end()}));
      trace["poses"].push_back(table.machine().poses());
      trace["phase"].push_back(table.machine().phase());
      const auto records = table.records();
      trace["highscore_sha256"].push_back(slam::sha256({records.begin(), records.end()}));
      if ((step + 1) % 4 == 0)
        view = table.draw(0, false, false);
    }
    trace["top"] = view.top;
    std::ofstream(argv[7]) << trace.dump() << '\n';
    // The visible part, as a portable pixmap.
    std::ofstream picture(argv[8], std::ios::binary);
    picture << "P6\n320 " << view.rows << "\n255\n";
    for (int y = 0; y < view.rows; ++y)
      for (int x = 0; x < 320; ++x) {
        const auto pixel = table.pixels()[std::size_t((int(view.top) + y) * 320 + x)];
        for (const int shift : {16, 8, 0})
          picture.put(char(pixel >> shift & 255));
      }
    return 0;
  } catch (const std::exception &problem) {
    std::cerr << problem.what() << '\n';
    return 1;
  }
}
