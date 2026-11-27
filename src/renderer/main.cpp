// slamview: host for the Pirate session player. The former native Mean
// rebuild (MeanSimulation) was retired; Mean now runs the lifted original
// Retail code via slamslice like Space and Demon.
#include "frontend/pirate_play.h"
#include <iostream>
#include <string>

int main(int argc, char **argv) {
#ifdef SLAM_PIRATE_SESSION
  if (argc >= 3 && std::string(argv[2]) == "--pirate-play")
    return slam::run_pirate_play(argc, argv);
#endif
  if (argc >= 3 && std::string(argv[2]) == "--play") {
    std::cerr << "Mean Machines data was imported by an older version. "
                 "Please re-import your original data (F2).\n";
    return 2;
  }
  std::cerr << "Usage: slamview PIRATE.DAT --pirate-play PREPARED [options]\n";
  return 2;
}
