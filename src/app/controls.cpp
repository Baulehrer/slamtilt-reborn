#include "app/controls.h"
#include <algorithm>
#include <utility>

namespace slam::app {
namespace {
// Numbers of the sources behind those of the keys.
constexpr int button_source = 1000, stick_source = 2000, trigger_source = 3000;
constexpr int stick_pushed = 16000, trigger_pulled = 18000, trigger_free = 5000;
constexpr double plunger_seconds = 0.08;
} // namespace

void rebind(Bindings &bindings, std::size_t action, int code) {
  const auto other = std::find(bindings.begin(), bindings.end(), code);
  if (other != bindings.end())
    *other = bindings.at(action);
  bindings.at(action) = code;
}

void Controls::hold(Action action, int source, bool down) {
  auto &sources = held_[std::size_t(action)];
  const bool before = !sources.empty();
  if (down)
    sources.insert(source);
  else
    sources.erase(source);
  if (before != !sources.empty())
    changes_.push_back({action, down});
}

void Controls::handle(const SDL_Event &event) {
  const auto matching = [&](const Bindings &bindings, int code, int source, bool down) {
    for (std::size_t i = 0; i < bindings.size(); ++i)
      if (bindings[i] == code)
        hold(Action(i), source, down);
  };
  switch (event.type) {
  case SDL_EVENT_KEY_DOWN:
  case SDL_EVENT_KEY_UP:
    if (!event.key.repeat)
      matching(keys, int(event.key.scancode), int(event.key.scancode), event.key.down);
    break;
  case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
  case SDL_EVENT_GAMEPAD_BUTTON_UP:
    matching(buttons, int(event.gbutton.button), button_source + int(event.gbutton.button), event.gbutton.down);
    break;
  case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
    const int value = event.gaxis.value;
    if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) {
      hold(Action::NudgeLeft, stick_source, value < -stick_pushed);
      hold(Action::NudgeRight, stick_source + 1, value > stick_pushed);
    } else if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) {
      hold(Action::NudgeUp, stick_source + 2, value < -stick_pushed);
    } else if (event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
      // As on a real table: pull, then let go.
      if (value > trigger_pulled) {
        pulled_ = true;
      } else if (pulled_ && value < trigger_free) {
        pulled_ = false;
        plunger_ = plunger_seconds;
        hold(Action::Plunger, trigger_source, true);
      }
    }
    break;
  }
  default: break;
  }
}

void Controls::pass(double seconds) {
  if (plunger_ > 0 && (plunger_ -= seconds) <= 0)
    hold(Action::Plunger, trigger_source, false);
}

void Controls::release() {
  for (std::size_t i = 0; i < held_.size(); ++i)
    if (!held_[i].empty()) {
      held_[i].clear();
      changes_.push_back({Action(i), false});
    }
  pulled_ = false;
  plunger_ = 0;
}

std::vector<Controls::Change> Controls::take() { return std::exchange(changes_, {}); }

} // namespace slam::app
