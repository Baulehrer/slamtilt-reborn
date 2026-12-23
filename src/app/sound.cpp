#include "app/sound.h"
#include <SDL3/SDL.h>
#include <stdexcept>
#include <utility>
#ifdef SLAM_AUDIO_XMP
#include "audio/demon_sound_assets.h"
#include "audio/mean_sample_mixer.h"
#include "audio/mean_sound_assets.h"
#include "audio/native_audio.h"
#include "audio/pirate_sound_assets.h"
#include "audio/space_sound_assets.h"
#else
namespace slam {
class NativeAudio {};
} // namespace slam
#endif

namespace slam::app {

#ifdef SLAM_AUDIO_XMP
namespace {
template <typename Banks> std::vector<std::vector<std::uint8_t>> modules(Banks banks) {
  std::vector<std::vector<std::uint8_t>> result;
  for (auto &bank : banks)
    result.push_back(std::move(bank.stim));
  return result;
}
std::unique_ptr<NativeAudio> open(const std::string &id, const std::vector<std::uint8_t> &data) {
  std::unique_ptr<NativeAudio> audio;
  std::vector<SampleProfile> profiles;
  if (id == "mean") {
    audio = std::make_unique<NativeAudio>(modules(mean_sound_banks(data)));
    profiles = mean_sample_profiles();
    // The full version keeps the records of the demo 0x2c0b4 further on.
    for (auto &profile : profiles)
      profile.descriptor += 0x2c0b4;
  } else if (id == "pirate") {
    audio = std::make_unique<NativeAudio>(modules(pirate_sound_banks(data)));
    profiles = pirate_sample_profiles();
  } else if (id == "space") {
    audio = std::make_unique<NativeAudio>(modules(space_sound_banks(data)));
    profiles = space_sample_profiles();
  } else {
    audio = std::make_unique<NativeAudio>(modules(demon_sound_banks(data)));
    profiles = demon_sample_profiles();
  }
  audio->set_samples(data, std::move(profiles));
  return audio;
}
} // namespace

Sound::Sound(const std::string &id, Table &table) {
  try {
    audio_ = open(id, table.data());
  } catch (const std::exception &problem) {
    SDL_Log("There is no sound: %s", problem.what());
    return;
  }
  table.listen(
      [audio = audio_.get()](const AudioRequest &r) {
        audio->request(r.service, r.bank, r.order, r.descriptor, r.period, r.volume);
      },
      [audio = audio_.get()](int channel, int period) { audio->set_channel_period(channel, period); });
}
void Sound::levels(int all, int music, int effects) {
  if (audio_)
    audio_->set_levels(float(all) / 100.f, float(music) / 100.f, float(effects) / 100.f);
}
void Sound::pause(bool paused) {
  if (audio_)
    audio_->set_paused(paused);
}
void Sound::pump() {
  if (audio_)
    audio_->pump();
}
#else
Sound::Sound(const std::string &, Table &) { SDL_Log("There is no sound: built without libxmp"); }
void Sound::levels(int, int, int) {}
void Sound::pause(bool) {}
void Sound::pump() {}
#endif
Sound::~Sound() = default;

} // namespace slam::app
