#pragma once
#include <SDL3/SDL.h>
#include "visual_settings.h"
#include <memory>
#include <string>
namespace slam {
class Presentation {
public:
  explicit Presentation(SDL_Renderer*);~Presentation();
  Presentation(const Presentation&)=delete;Presentation& operator=(const Presentation&)=delete;
  bool available() const;const std::string& status() const;
  // Source and destination coordinates remain entirely presentation-only.
  // source_scale: source texels per original pixel (>1 for the supersampled
  // Smooth motion scene), so scanlines stay one per original row.
  void draw(SDL_Texture*,const SDL_FRect&,const VisualSettings&,bool dmd=false,float source_scale=1.f);
private:
  struct Impl;std::unique_ptr<Impl> impl_;
};
SDL_Renderer* create_presentation_renderer(SDL_Window*,bool prefer_gpu);
}
