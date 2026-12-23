#pragma once
// Keys and gamepad buttons of the player, turned into actions of the table.
#include "app/table.h"
#include <SDL3/SDL.h>
#include <array>
#include <set>
#include <vector>

namespace slam::app {

using Bindings = std::array<int, action_count>;
inline constexpr Bindings default_keys{SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_RETURN, SDL_SCANCODE_LALT,
                                       SDL_SCANCODE_RALT,   SDL_SCANCODE_SPACE,  SDL_SCANCODE_LCTRL,  SDL_SCANCODE_RCTRL};
inline constexpr Bindings default_buttons{
    SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_SOUTH,
    SDL_GAMEPAD_BUTTON_DPAD_LEFT,     SDL_GAMEPAD_BUTTON_DPAD_RIGHT,     SDL_GAMEPAD_BUTTON_EAST,
    SDL_GAMEPAD_BUTTON_WEST,          SDL_GAMEPAD_BUTTON_NORTH};

// Gives the action a new key or button. An action that had it before gets the old one.
void rebind(Bindings &bindings, std::size_t action, int code);

class Controls {
public:
  struct Change {
    Action action;
    bool down;
  };
  Bindings keys = default_keys, buttons = default_buttons;

  void handle(const SDL_Event &event);
  void pass(double seconds); // for the plunger on the trigger
  void release();            // everything, for example before a menu
  std::vector<Change> take();

private:
  void hold(Action action, int source, bool down);
  std::array<std::set<int>, action_count> held_; // by which keys and buttons
  std::vector<Change> changes_;
  bool pulled_ = false; // the right trigger, ready to launch
  double plunger_ = 0;  // seconds until the launched plunger is at rest
};

} // namespace slam::app
