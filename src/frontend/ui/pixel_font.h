#pragma once
#include <SDL3/SDL.h>
#include <string_view>
namespace slam::ui {
// Original 5x7 bitmap font (6x8 cell) for the Reborn demo-style menu.
// Glyphs live in one white atlas texture; colour comes from texture modulation.
class PixelFont {
public:
  static constexpr int cell_w = 6, cell_h = 8;
  PixelFont() = default;
  ~PixelFont();
  PixelFont(const PixelFont &) = delete;
  PixelFont &operator=(const PixelFont &) = delete;
  // `scale` is the size of one font pixel in render coordinates.
  void draw(SDL_Renderer *, std::string_view text, float x, float y,
            float scale, SDL_Color color);
  // Draws one glyph with a per-character vertical offset (sine scrollers).
  void draw_char(SDL_Renderer *, char c, float x, float y, float scale,
                 SDL_Color color);
  static float width(std::string_view text, float scale) {
    return float(text.size()) * cell_w * scale;
  }
  void draw_centered(SDL_Renderer *r, std::string_view text, float cx, float y,
                     float scale, SDL_Color color) {
    draw(r, text, cx - width(text, scale) / 2, y, scale, color);
  }

private:
  bool ensure(SDL_Renderer *);
  SDL_Renderer *renderer_ = nullptr;
  SDL_Texture *atlas_ = nullptr;
};
} // namespace slam::ui
