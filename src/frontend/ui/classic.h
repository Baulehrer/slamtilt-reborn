#pragma once
// Drawing kit for the Slamtilt Reborn look: a reimagining of the original
// Slam Tilt menu (dark steel plate, chrome logo, bevelled gold buttons).
// All shapes are drawn procedurally; no original artwork is used.
// Coordinates are render coordinates (callers apply their own scale).
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace slam::ui::classic {

constexpr SDL_Color kGoldLight{255, 228, 140, 255}, kGold{226, 170, 52, 255}, kGoldDark{120, 74, 16, 255},
    kSteelLight{196, 206, 220, 255}, kSteel{104, 116, 136, 255}, kSteelDark{30, 36, 48, 255},
    kPlate{16, 20, 30, 255}, kInk{8, 10, 16, 255}, kText{236, 238, 244, 255}, kTextDim{150, 160, 182, 255},
    kGreen{128, 230, 140, 255}, kRed{255, 110, 96, 255}, kCyan{120, 220, 236, 255};

inline SDL_FColor fc(SDL_Color c, float a = 1) { return {c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f * a}; }

inline SDL_Color mix(SDL_Color a, SDL_Color b, float t) {
  t = std::clamp(t, 0.f, 1.f);
  return {Uint8(a.r + (b.r - a.r) * t), Uint8(a.g + (b.g - a.g) * t), Uint8(a.b + (b.b - a.b) * t),
          Uint8(a.a + (b.a - a.a) * t)};
}

inline void fill(SDL_Renderer *r, SDL_FRect b, SDL_Color c) {
  SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
  SDL_RenderFillRect(r, &b);
}

inline void vgrad(SDL_Renderer *r, SDL_FRect q, SDL_Color top, SDL_Color bottom, float a = 1) {
  SDL_Vertex v[4]{{{q.x, q.y}, fc(top, a), {0, 0}},
                  {{q.x + q.w, q.y}, fc(top, a), {0, 0}},
                  {{q.x + q.w, q.y + q.h}, fc(bottom, a), {0, 0}},
                  {{q.x, q.y + q.h}, fc(bottom, a), {0, 0}}};
  const int idx[]{0, 1, 2, 0, 2, 3};
  SDL_RenderGeometry(r, nullptr, v, 4, idx, 6);
}

// Light from the top left: bright upper/left edges, dark lower/right edges.
inline void bevel(SDL_Renderer *r, SDL_FRect b, float width, SDL_Color light, SDL_Color dark) {
  fill(r, {b.x, b.y, b.w, width}, light);
  fill(r, {b.x, b.y, width, b.h}, light);
  fill(r, {b.x, b.y + b.h - width, b.w, width}, dark);
  fill(r, {b.x + b.w - width, b.y, width, b.h}, dark);
}

inline void rivet(SDL_Renderer *r, float x, float y, float s) {
  fill(r, {x - s, y - s, 2 * s, 2 * s}, kSteelDark);
  fill(r, {x - s * .7f, y - s * .7f, 1.4f * s, 1.4f * s}, kSteel);
  fill(r, {x - s * .6f, y - s * .6f, s * .7f, s * .7f}, kSteelLight);
}

// Brushed steel plate with a bevelled rim and corner rivets.
inline void plate(SDL_Renderer *r, SDL_FRect b, float s, bool rivets = true) {
  fill(r, {b.x + 4 * s, b.y + 6 * s, b.w, b.h}, {0, 0, 0, 120});
  vgrad(r, b, {38, 44, 58, 255}, {14, 17, 26, 255});
  for (float y = b.y + 3 * s; y < b.y + b.h - 2 * s; y += 3 * s)
    fill(r, {b.x + 2 * s, y, b.w - 4 * s, std::max(1.f, s * .5f)}, {255, 255, 255, 7});
  bevel(r, b, std::max(1.f, 2 * s), kSteel, kInk);
  if (rivets)
    for (auto p : std::array<SDL_FPoint, 4>{{{b.x + 9 * s, b.y + 9 * s},
                                              {b.x + b.w - 9 * s, b.y + 9 * s},
                                              {b.x + 9 * s, b.y + b.h - 9 * s},
                                              {b.x + b.w - 9 * s, b.y + b.h - 9 * s}}})
      rivet(r, p.x, p.y, 3 * s);
}

// Recessed area inside a plate.
inline void inset(SDL_Renderer *r, SDL_FRect b, float s, SDL_Color base = kPlate) {
  fill(r, b, base);
  bevel(r, b, std::max(1.f, s), kInk, {70, 80, 100, 255});
}

// Bevelled gold frame (the original table buttons); `lit` brightens it.
inline void gold_frame(SDL_Renderer *r, SDL_FRect b, float s, bool lit, float thickness = 5) {
  const float t = thickness * s;
  const SDL_Color hi = lit ? SDL_Color{255, 245, 190, 255} : kGoldLight;
  const SDL_Color mid = lit ? SDL_Color{246, 196, 72, 255} : kGold;
  const SDL_Color lo = kGoldDark;
  vgrad(r, {b.x, b.y, b.w, t}, hi, mid);
  vgrad(r, {b.x, b.y + b.h - t, b.w, t}, mid, lo);
  vgrad(r, {b.x, b.y + t, t, b.h - 2 * t}, hi, mid);
  vgrad(r, {b.x + b.w - t, b.y + t, t, b.h - 2 * t}, mid, lo);
  fill(r, {b.x + t - s, b.y + t - s, b.w - 2 * t + 2 * s, s}, lo);
  fill(r, {b.x + t - s, b.y + b.h - t, b.w - 2 * t + 2 * s, s}, hi);
}

// Small bevelled button: gold when lit, steel otherwise.
inline void button(SDL_Renderer *r, SDL_FRect b, float s, bool lit, bool enabled = true) {
  if (lit)
    vgrad(r, b, {250, 210, 96, 255}, {150, 96, 22, 255});
  else
    vgrad(r, b, enabled ? SDL_Color{78, 88, 108, 255} : SDL_Color{44, 48, 58, 255},
          enabled ? SDL_Color{34, 40, 54, 255} : SDL_Color{24, 26, 32, 255});
  bevel(r, b, std::max(1.f, 1.5f * s), lit ? kGoldLight : kSteelLight, lit ? kGoldDark : kInk);
}

// Diagonal glint sweeping across `b`; phase in [0,1), no-op when < 0.
inline void glint(SDL_Renderer *r, SDL_FRect b, float phase) {
  if (phase < 0 || phase > 1) return;
  const float x = b.x - b.h + (b.w + 2 * b.h) * phase, w = b.h * .5f;
  SDL_Rect clip{int(b.x), int(b.y), int(b.w), int(b.h)};
  SDL_Rect old;
  const bool had = SDL_GetRenderClipRect(r, &old) && !SDL_RectEmpty(&old);
  SDL_SetRenderClipRect(r, &clip);
  SDL_Vertex v[4]{{{x, b.y + b.h}, fc(kText, 0), {0, 0}},
                  {{x + w, b.y + b.h}, fc(kText, .28f), {0, 0}},
                  {{x + w + b.h, b.y}, fc(kText, .28f), {0, 0}},
                  {{x + b.h, b.y}, fc(kText, 0), {0, 0}}};
  const int idx[]{0, 1, 2, 0, 2, 3};
  SDL_RenderGeometry(r, nullptr, v, 4, idx, 6);
  SDL_SetRenderClipRect(r, had ? &old : nullptr);
}

// Dark background with a faint playfield-like grid of lamp sockets.
inline void backdrop(SDL_Renderer *r, SDL_FRect b, float s) {
  vgrad(r, b, {10, 14, 30, 255}, {2, 3, 8, 255});
  const float step = 32 * s;
  for (float y = b.y + step / 2; y < b.y + b.h; y += step)
    for (float x = b.x + step / 2; x < b.x + b.w; x += step)
      fill(r, {x, y, std::max(1.f, s), std::max(1.f, s)}, {90, 110, 150, 40});
}

} // namespace slam::ui::classic
