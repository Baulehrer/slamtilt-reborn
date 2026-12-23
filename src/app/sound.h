#pragma once
// Music and effects of one table. Without a sound device, or without libxmp, the game stays silent.
#include "app/table.h"
#include <memory>
#include <string>

namespace slam {
class NativeAudio;
}
namespace slam::app {

class Sound {
public:
  Sound(const std::string &id, Table &table);
  ~Sound();
  Sound(const Sound &) = delete;
  Sound &operator=(const Sound &) = delete;

  void levels(int all, int music, int effects); // 0..100
  void pause(bool paused);
  void pump(); // after the steps of every picture

private:
  std::unique_ptr<NativeAudio> audio_;
};

} // namespace slam::app
