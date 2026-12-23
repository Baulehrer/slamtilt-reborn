// Keys, buttons, stick and trigger of the player become actions of the table.
#undef NDEBUG
#include "app/controls.h"
#include <cassert>
#include <iostream>

using namespace slam::app;

namespace {
SDL_Event key(SDL_Scancode code, bool down, bool repeat = false) {
  SDL_Event event{};
  event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
  event.key.scancode = code;
  event.key.down = down;
  event.key.repeat = repeat;
  return event;
}

SDL_Event button(int code, bool down) {
  SDL_Event event{};
  event.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
  event.gbutton.button = Uint8(code);
  event.gbutton.down = down;
  return event;
}

SDL_Event axis(int code, int value) {
  SDL_Event event{};
  event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
  event.gaxis.axis = Uint8(code);
  event.gaxis.value = Sint16(value);
  return event;
}

void expect(Controls &controls, std::initializer_list<Controls::Change> wanted) {
  const auto changes = controls.take();
  assert(changes.size() == wanted.size());
  std::size_t i = 0;
  for (const auto &change : wanted) {
    assert(changes[i].action == change.action && changes[i].down == change.down);
    ++i;
  }
}
} // namespace

int main() {
  Controls controls;
  controls.handle(key(SDL_SCANCODE_LSHIFT, true));
  controls.handle(key(SDL_SCANCODE_LSHIFT, true, true));
  expect(controls, {{Action::LeftFlipper, true}});
  // Held twice, a flipper only falls when both are free.
  controls.handle(button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true));
  controls.handle(key(SDL_SCANCODE_LSHIFT, false));
  expect(controls, {});
  controls.handle(button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, false));
  expect(controls, {{Action::LeftFlipper, false}});

  controls.handle(axis(SDL_GAMEPAD_AXIS_LEFTX, -30000));
  controls.handle(axis(SDL_GAMEPAD_AXIS_LEFTX, -31000));
  controls.handle(axis(SDL_GAMEPAD_AXIS_LEFTX, 0));
  expect(controls, {{Action::NudgeLeft, true}, {Action::NudgeLeft, false}});

  // The trigger launches when it is let go.
  controls.handle(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32000));
  expect(controls, {});
  controls.handle(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0));
  expect(controls, {{Action::Plunger, true}});
  controls.pass(0.05);
  expect(controls, {});
  controls.pass(0.05);
  expect(controls, {{Action::Plunger, false}});

  controls.handle(key(SDL_SCANCODE_SPACE, true));
  controls.handle(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32000));
  controls.take();
  controls.release();
  expect(controls, {{Action::NudgeUp, false}});
  controls.handle(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0));
  expect(controls, {});

  // A key given to another action changes places with the old one.
  rebind(controls.keys, std::size_t(Action::LeftFlipper), SDL_SCANCODE_SPACE);
  assert(controls.keys[std::size_t(Action::LeftFlipper)] == SDL_SCANCODE_SPACE);
  assert(controls.keys[std::size_t(Action::NudgeUp)] == SDL_SCANCODE_LSHIFT);
  controls.handle(key(SDL_SCANCODE_SPACE, true));
  expect(controls, {{Action::LeftFlipper, true}});
  std::cout << "Controls passed\n";
}
