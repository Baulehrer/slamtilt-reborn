#include "frontend/ui/demo_menu.h"
#include "assets/windows_table.h"
#include "frontend/ui/i18n.h"
#include "frontend/ui/pixel_font.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
namespace slam::ui {
namespace {
constexpr int item_count = 7;
constexpr float item_y0 = 206, item_step = 31, item_h = 27;
constexpr SDL_FRect prev_arrow{14, 220, 34, 44}, next_arrow{592, 220, 34, 44};
constexpr SDL_FRect pc_button{262, 176, 64, 22}, amiga_button{334, 176, 92, 22};
constexpr SDL_FRect start_button{262, 414, 168, 28}, back_button{442, 414, 150, 28};
constexpr SDL_FRect center_back{245, 414, 150, 28};
constexpr SDL_Color white{255, 255, 255, 255}, gold{255, 204, 64, 255},
    cyan{96, 232, 240, 255}, grey{150, 160, 190, 255}, dim{90, 96, 130, 255},
    red{255, 96, 96, 255}, green{120, 240, 140, 255};

struct Canvas {
  float s = 1, x = 0, y = 0;
  SDL_FRect rect(SDL_FRect r) const { return {x + r.x * s, y + r.y * s, r.w * s, r.h * s}; }
  SDL_FPoint logical(float px, float py) const { return {(px - x) / s, (py - y) / s}; }
};
Canvas canvas(int w, int h) {
  const float s = std::min(w / DemoMenu::logical_w, h / DemoMenu::logical_h);
  return {s, (w - DemoMenu::logical_w * s) / 2, (h - DemoMenu::logical_h * s) / 2};
}
bool inside(SDL_FPoint p, SDL_FRect r) {
  return p.x >= r.x && p.y >= r.y && p.x < r.x + r.w && p.y < r.y + r.h;
}
SDL_FRect item_rect(int i) { return {170, item_y0 + i * item_step, 300, item_h}; }
SDL_FColor fc(SDL_Color c, float a = 1) {
  return {c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f * a};
}
// Smooth "copper" colour cycle; phase in [0,1).
SDL_Color copper(float phase) {
  const float p = phase * 6.2831853f;
  return {Uint8(128 + 127 * std::sin(p)), Uint8(128 + 127 * std::sin(p + 2.094f)),
          Uint8(128 + 127 * std::sin(p + 4.188f)), 255};
}
SDL_Color scaled(SDL_Color c, float k) {
  return {Uint8(std::clamp(c.r * k, 0.f, 255.f)), Uint8(std::clamp(c.g * k, 0.f, 255.f)),
          Uint8(std::clamp(c.b * k, 0.f, 255.f)), c.a};
}
std::string grouped(std::uint64_t v, int language) {
  auto s = std::to_string(v);
  const char sep = language == 1 ? '.' : ',';
  for (int i = int(s.size()) - 3; i > 0; i -= 3)
    s.insert(std::size_t(i), 1, sep);
  return s;
}
std::string duration(std::uint64_t seconds) {
  const auto minutes = seconds / 60, hours = minutes / 60;
  char buffer[32];
  if (hours)
    SDL_snprintf(buffer, sizeof buffer, "%lluH %02lluM", (unsigned long long)hours,
                 (unsigned long long)(minutes % 60));
  else
    SDL_snprintf(buffer, sizeof buffer, "%lluM", (unsigned long long)minutes);
  return buffer;
}
std::string upper(std::string s) {
  for (auto &c : s)
    if (c >= 'a' && c <= 'z')
      c = char(c - 'a' + 'A');
  return s;
}
// Replace non-ASCII (UTF-8) bytes and the middle dot so the pixel font shows
// readable text for status messages produced elsewhere in the frontend.
std::string ascii(const std::string &s) {
  std::string out;
  for (std::size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c < 0x80) {
      out += char(c);
      continue;
    }
    if (c == 0xC2 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xB7) {
      out += '-';
      ++i;
      continue;
    }
    if (c == 0xC3 && i + 1 < s.size()) {
      const unsigned char d = static_cast<unsigned char>(s[i + 1]);
      out += d == 0x84 || d == 0xA4 ? "AE" : d == 0x96 || d == 0xB6 ? "OE"
             : d == 0x9C || d == 0xBC ? "UE" : d == 0x9F ? "SS" : "?";
      ++i;
      continue;
    }
    while (i + 1 < s.size() && (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80)
      ++i;
    out += '?';
  }
  return out;
}
} // namespace

std::vector<ScoreEntry> load_table_scores(const std::filesystem::path &prefs,
                                          const std::string &table_id,
                                          AssetSource source) {
  std::vector<ScoreEntry> result;
  std::ifstream f(prefs / highscore_filename(table_id, source), std::ios::binary);
  if (!f)
    return result;
  std::string text(4097, '\0');
  f.read(text.data(), std::streamsize(text.size()));
  if (f.gcount() > 4096)
    return result;
  text.resize(std::size_t(f.gcount()));
  const auto root = nlohmann::json::parse(text, nullptr, false);
  if (!root.is_object() || root.value("version", 0) != 1)
    return result;
  if (root.contains("entries") && root["entries"].is_array()) {
    // Mean Machines: {"entries":[{"score":N,"initials":"ABC"}]}
    for (const auto &e : root["entries"])
      if (e.is_object() && e.contains("score") && e["score"].is_number_unsigned())
        result.push_back({e["score"].get<std::uint64_t>(),
                          e.value("initials", std::string("???"))});
  } else if (root.contains("records") && root["records"].is_array() &&
             root["records"].size() == 50) {
    // Retail tables: five records of 6 packed-BCD bytes, 3 initials, 1 zero.
    const auto &bytes = root["records"];
    for (int r = 0; r < 5; ++r) {
      std::uint64_t score = 0;
      bool valid = true;
      for (int i = 0; i < 6; ++i) {
        const auto &b = bytes[std::size_t(r * 10 + i)];
        if (!b.is_number_integer()) {
          valid = false;
          break;
        }
        const int v = b.get<int>();
        if (v < 0 || v > 255 || (v >> 4) > 9 || (v & 15) > 9) {
          valid = false;
          break;
        }
        score = score * 100 + std::uint64_t((v >> 4) * 10 + (v & 15));
      }
      if (!valid || score == 0)
        continue;
      std::string initials;
      for (int i = 6; i < 9; ++i) {
        const auto &b = bytes[std::size_t(r * 10 + i)];
        const int c = b.is_number_integer() ? b.get<int>() : 0;
        initials += (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? char(c) : ' ';
      }
      result.push_back({score, initials});
    }
  }
  std::stable_sort(result.begin(), result.end(),
                   [](const auto &a, const auto &b) { return a.score > b.score; });
  if (result.size() > 5)
    result.resize(5);
  return result;
}

struct DemoMenu::Impl {
  PixelFont font;
  SDL_Renderer *renderer = nullptr;
  std::array<SDL_Texture *, 4> previews{};
  std::array<std::filesystem::path, 4> paths{};
  std::array<bool, 4> attempted{};
  ~Impl() { clear(); }
  void clear() {
    for (auto *&t : previews) {
      SDL_DestroyTexture(t);
      t = nullptr;
    }
    attempted.fill(false);
  }
  SDL_Texture *preview(SDL_Renderer *r, int i, const std::filesystem::path &dat) {
    if (renderer != r) {
      clear();
      renderer = r;
    }
    auto idx = std::size_t(i);
    if (paths[idx] != dat) {
      SDL_DestroyTexture(previews[idx]);
      previews[idx] = nullptr;
      attempted[idx] = false;
      paths[idx] = dat;
    }
    if (attempted[idx] || dat.empty())
      return previews[idx];
    attempted[idx] = true;
    try {
      const auto image = load_windows_table(dat);
      auto *t = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                  image.width, image.height);
      if (t && SDL_UpdateTexture(t, nullptr, image.rgba.data(), image.width * 4)) {
        SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
        previews[idx] = t;
      } else
        SDL_DestroyTexture(t);
    } catch (const std::exception &) {
    }
    return previews[idx];
  }
};

DemoMenu::DemoMenu() : impl_(std::make_unique<Impl>()) {
  last_input_ms_ = SDL_GetTicks();
}
DemoMenu::~DemoMenu() = default;

const char *DemoMenu::screen_name() const {
  if (attract_)
    return "attract";
  switch (screen_) {
  case DemoScreen::Tables: return "tables";
  case DemoScreen::Scores: return "highscores";
  case DemoScreen::Help: return "help";
  case DemoScreen::Credits: return "credits";
  default: return "main";
  }
}
void DemoMenu::note_activity() {
  last_input_ms_ = SDL_GetTicks();
  if (attract_) {
    attract_ = false;
    screen_ = DemoScreen::Main;
  }
}
void DemoMenu::open(DemoScreen s) { screen_ = s; }

DemoResult DemoMenu::activate_main(int item) {
  switch (item) {
  case 0: open(DemoScreen::Tables); break;
  case 1: open(DemoScreen::Scores); break;
  case 2: return {DemoAction::Options, table_};
  case 3: return {DemoAction::Import, table_};
  case 4: open(DemoScreen::Help); break;
  case 5: open(DemoScreen::Credits); break;
  case 6: return {DemoAction::Quit, table_};
  default: break;
  }
  return {};
}

DemoResult DemoMenu::handle(const SDL_Event &e, int w, int h,
                            const std::array<DemoTable, 4> &tables) {
  const bool key = e.type == SDL_EVENT_KEY_DOWN;
  const bool click = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT;
  const bool motion = e.type == SDL_EVENT_MOUSE_MOTION;
  if (!key && !click && !motion && e.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN)
    return {};
  if (attract_) {
    // Any input leaves the attract loop and is consumed.
    note_activity();
    return {};
  }
  last_input_ms_ = SDL_GetTicks();
  const auto toggle_source = [&]() -> DemoResult {
    const bool amiga = tables[std::size_t(table_)].source == AssetSource::AmigaAdf;
    return {amiga ? DemoAction::SourcePc : DemoAction::SourceAmiga, table_};
  };
  if (key && !e.key.repeat) {
    const auto k = e.key.key;
    if (k >= SDLK_1 && k <= SDLK_4) {
      table_ = int(k - SDLK_1);
      open(DemoScreen::Tables);
      return {};
    }
    if (k == SDLK_O)
      return {DemoAction::Options, table_};
    if (k == SDLK_F2)
      return {DemoAction::Import, table_};
    if (k == SDLK_F3)
      return toggle_source();
  }
  if (key) {
    const auto k = e.key.key;
    const bool back = k == SDLK_ESCAPE || k == SDLK_BACKSPACE;
    const bool enter = k == SDLK_RETURN || k == SDLK_SPACE || k == SDLK_KP_ENTER;
    switch (screen_) {
    case DemoScreen::Main:
      if (k == SDLK_UP)
        main_selected_ = (main_selected_ + item_count - 1) % item_count;
      else if (k == SDLK_DOWN)
        main_selected_ = (main_selected_ + 1) % item_count;
      else if (enter && !e.key.repeat)
        return activate_main(main_selected_);
      break;
    case DemoScreen::Tables:
      if (k == SDLK_LEFT || k == SDLK_UP)
        set_table(table_ - 1);
      else if (k == SDLK_RIGHT || k == SDLK_DOWN)
        set_table(table_ + 1);
      else if (enter && !e.key.repeat)
        return {DemoAction::Start, table_};
      else if (back)
        open(DemoScreen::Main);
      break;
    case DemoScreen::Scores:
      if (k == SDLK_LEFT || k == SDLK_UP)
        set_table(table_ - 1);
      else if (k == SDLK_RIGHT || k == SDLK_DOWN)
        set_table(table_ + 1);
      else if ((back || enter) && !e.key.repeat)
        open(DemoScreen::Main);
      break;
    case DemoScreen::Help:
    case DemoScreen::Credits:
      if ((back || enter) && !e.key.repeat)
        open(DemoScreen::Main);
      break;
    }
    return {};
  }
  if (!click && !motion)
    return {};
  const auto c = canvas(w, h);
  const auto p = c.logical(click ? e.button.x : e.motion.x, click ? e.button.y : e.motion.y);
  switch (screen_) {
  case DemoScreen::Main:
    for (int i = 0; i < item_count; ++i)
      if (inside(p, item_rect(i))) {
        main_selected_ = i;
        if (click)
          return activate_main(i);
      }
    break;
  case DemoScreen::Tables:
    if (!click)
      break;
    if (inside(p, prev_arrow))
      set_table(table_ - 1);
    else if (inside(p, next_arrow))
      set_table(table_ + 1);
    else if (inside(p, pc_button))
      return {DemoAction::SourcePc, table_};
    else if (inside(p, amiga_button))
      return {DemoAction::SourceAmiga, table_};
    else if (inside(p, start_button))
      return {DemoAction::Start, table_};
    else if (inside(p, back_button))
      open(DemoScreen::Main);
    break;
  case DemoScreen::Scores:
    if (!click)
      break;
    if (inside(p, prev_arrow))
      set_table(table_ - 1);
    else if (inside(p, next_arrow))
      set_table(table_ + 1);
    else if (inside(p, center_back))
      open(DemoScreen::Main);
    break;
  default:
    if (click && inside(p, center_back))
      open(DemoScreen::Main);
    break;
  }
  return {};
}

void DemoMenu::draw(SDL_Renderer *r, int w, int h, const std::array<DemoTable, 4> &tables,
                    const std::string &status, int language, bool reduced_motion) {
  if (w <= 0 || h <= 0)
    return;
  language_ = language;
  auto &font = impl_->font;
  const auto c = canvas(w, h);
  const std::uint64_t now = SDL_GetTicks();
  const float t = reduced_motion ? 0.f : float(now % 3600000) / 1000.f;
  if (!attract_ && screen_ == DemoScreen::Main && now - last_input_ms_ > attract_after_ms) {
    attract_ = true;
    attract_started_ms_ = now;
  }
  DemoScreen shown = screen_;
  int shown_table = table_;
  if (attract_) {
    const auto page = int(((now - attract_started_ms_) / attract_page_ms) % 9);
    // Pages: logo, four highscore tables, three table previews, credits.
    shown = page == 0 ? DemoScreen::Main : page <= 4 ? DemoScreen::Scores
          : page <= 7 ? DemoScreen::Tables : DemoScreen::Credits;
    shown_table = page <= 4 ? std::max(0, page - 1) : (page - 5 + 1) % 4;
  }
  const auto tr_ = [&](Text id) { return tr(id, language); };
  SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

  // --- primitives in logical coordinates -----------------------------------
  const auto fill = [&](SDL_FRect b, SDL_Color col) {
    const auto rr = c.rect(b);
    SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
    SDL_RenderFillRect(r, &rr);
  };
  const auto vgrad = [&](SDL_FRect b, SDL_Color top, SDL_Color bottom, float a = 1) {
    const auto q = c.rect(b);
    SDL_Vertex v[4]{{{q.x, q.y}, fc(top, a), {0, 0}},
                    {{q.x + q.w, q.y}, fc(top, a), {0, 0}},
                    {{q.x + q.w, q.y + q.h}, fc(bottom, a), {0, 0}},
                    {{q.x, q.y + q.h}, fc(bottom, a), {0, 0}}};
    const int idx[]{0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(r, nullptr, v, 4, idx, 6);
  };
  const auto frame = [&](SDL_FRect b, SDL_Color col) {
    const auto rr = c.rect(b);
    SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
    SDL_RenderRect(r, &rr);
  };
  const auto text = [&](std::string_view s, float x, float y, float scale, SDL_Color col) {
    // 1-pixel drop shadow, the classic way.
    font.draw(r, s, c.x + (x + scale * .5f) * c.s, c.y + (y + scale * .5f) * c.s, scale * c.s,
              {0, 0, 0, Uint8(col.a * .7f)});
    font.draw(r, s, c.x + x * c.s, c.y + y * c.s, scale * c.s, col);
  };
  const auto centered = [&](std::string_view s, float y, float scale, SDL_Color col) {
    text(s, (logical_w - PixelFont::width(s, scale)) / 2, y, scale, col);
  };
  const auto button = [&](SDL_FRect b, std::string_view label, SDL_Color col, bool lit) {
    vgrad(b, scaled(col, lit ? .55f : .25f), scaled(col, lit ? .25f : .1f));
    frame(b, lit ? col : scaled(col, .6f));
    text(label, b.x + (b.w - PixelFont::width(label, 2)) / 2, b.y + (b.h - 16) / 2 + 1, 2,
         lit ? white : col);
  };

  // --- background: copper gradient, starfield ------------------------------
  {
    const auto full = SDL_FRect{0, 0, logical_w, logical_h};
    vgrad({0, 0, logical_w, 200}, {4, 2, 24, 255}, {18, 6, 52, 255});
    vgrad({0, 200, logical_w, 312}, {18, 6, 52, 255}, {2, 2, 10, 255});
    (void)full;
    // Deterministic three-layer parallax starfield.
    for (int i = 0; i < 140; ++i) {
      std::uint32_t hsh = std::uint32_t(i) * 2654435761u;
      const int layer = i % 3;
      const float speed = 10.f + layer * 22.f;
      const float sx = float(hsh % 640u), sy = float((hsh >> 10) % 500u);
      float x = std::fmod(sx - t * speed, logical_w);
      if (x < 0)
        x += logical_w;
      const Uint8 b = Uint8(90 + layer * 70);
      fill({x, sy, layer == 2 ? 2.f : 1.f, layer == 2 ? 2.f : 1.f}, {b, b, Uint8(std::min(255, b + 30)), 255});
    }
  }

  // --- copper raster bars behind the logo ----------------------------------
  const auto raster_bar = [&](float y, float height, SDL_Color col, float alpha) {
    vgrad({0, y, logical_w, height / 2}, scaled(col, .15f), col, alpha);
    vgrad({0, y + height / 2, logical_w, height / 2}, col, scaled(col, .15f), alpha);
  };
  if (shown == DemoScreen::Main)
    for (int i = 0; i < 4; ++i) {
      const float y = 66 + std::sin(t * 1.7f + i * .85f) * 46;
      raster_bar(y, 12, copper(i * .19f + t * .05f), .55f);
    }

  // --- logo ----------------------------------------------------------------
  const auto logo = [&](float top) {
    const std::string_view word = "SLAMTILT";
    const float scale = 8, cw = PixelFont::cell_w * scale;
    const float x0 = (logical_w - PixelFont::width(word, scale)) / 2;
    for (std::size_t i = 0; i < word.size(); ++i) {
      const float wobble = std::sin(t * 3.1f + float(i) * .7f) * 6;
      const float x = x0 + float(i) * cw, y = top + wobble;
      // Shadow, then three chrome bands via clip rectangles.
      font.draw_char(r, word[i], c.x + (x + 4) * c.s, c.y + (y + 4) * c.s, scale * c.s,
                     {0, 0, 0, 170});
      const std::array<SDL_Color, 3> bands{
          {{235, 240, 255, 255}, {150, 170, 230, 255}, copper(.62f + float(i) * .04f + t * .08f)}};
      // Glyph rows 0-2 white, 3-4 steel blue, 5-6 cycling copper.
      constexpr std::array<int, 4> band_rows{0, 3, 5, 8};
      for (std::size_t b = 0; b < 3; ++b) {
        const float top = y + band_rows[b] * scale, bottom = y + band_rows[b + 1] * scale;
        const int py0 = int(std::floor(c.y + top * c.s)), py1 = int(std::floor(c.y + bottom * c.s));
        const SDL_Rect clip{int(c.x + x * c.s), py0, int(cw * c.s) + 1, std::max(1, py1 - py0)};
        SDL_SetRenderClipRect(r, &clip);
        font.draw_char(r, word[i], c.x + x * c.s, c.y + y * c.s, scale * c.s, bands[b]);
      }
      SDL_SetRenderClipRect(r, nullptr);
    }
    const std::string_view sub = "R E B O R N";
    centered(sub, top + 72, 3, gold);
  };

  // --- screens ---------------------------------------------------------------
  const auto& table = tables[std::size_t(shown_table)];
  const auto arrows = [&]() {
    const float bob = std::sin(t * 5) * 3;
    text("<", prev_arrow.x + 8 - bob, prev_arrow.y + 10, 4, cyan);
    text(">", next_arrow.x + 4 + bob, next_arrow.y + 10, 4, cyan);
  };
  const auto title_bar = [&](std::string_view title) {
    raster_bar(18, 30, copper(.05f + t * .03f), .8f);
    centered(title, 26, 3, white);
  };
  if (shown == DemoScreen::Main) {
    logo(34);
    for (int i = 0; i < item_count; ++i) {
      const auto box = item_rect(i);
      const bool lit = i == main_selected_ && !attract_;
      const auto label = tr_(Text(std::size_t(Text::Play) + std::size_t(i)));
      if (lit) {
        raster_bar(box.y - 2, box.h + 4, copper(t * .12f), 1);
        const float nudge = std::sin(t * 6) * 3;
        text(">", box.x - 6 + nudge, box.y + 4, 3, white);
        text("<", box.x + box.w - 12 - nudge, box.y + 4, 3, white);
      }
      const float wave = lit ? std::sin(t * 4) * 1.5f : 0;
      centered(label, box.y + 4 + wave, 3, lit ? white : i == 6 ? red : grey);
    }
  } else if (shown == DemoScreen::Tables) {
    title_bar(tr_(Text::SelectTable));
    arrows();
    const SDL_FRect pv{58, 70, 190, 330};
    vgrad(pv, {30, 30, 60, 255}, {8, 8, 20, 255});
    frame(pv, copper(t * .1f));
    if (auto *tex = impl_->preview(r, shown_table, table.dat)) {
      float tw = 0, th = 0;
      SDL_GetTextureSize(tex, &tw, &th);
      if (tw > 0 && th > 0) {
        const float k = std::min((pv.w - 10) / tw, (pv.h - 10) / th);
        const SDL_FRect dst = c.rect({pv.x + (pv.w - tw * k) / 2, pv.y + (pv.h - th * k) / 2, tw * k, th * k});
        SDL_RenderTexture(r, tex, nullptr, &dst);
      }
    } else
      text("?", pv.x + pv.w / 2 - 12, pv.y + pv.h / 2 - 16, 4, dim);
    const float x = 262;
    text(upper(table.title), x, 80, 3, gold);
    text(std::to_string(shown_table + 1) + " / 4", x, 110, 2, dim);
    text(table.ready ? tr_(Text::Ready) : tr_(Text::NotImported), x, 136, 2, table.ready ? green : red);
    text(std::string_view(tr_(Text::Source)).substr(3), x, 160, 1.5f, grey);
    const bool amiga = table.source == AssetSource::AmigaAdf;
    button(pc_button, tr_(Text::PcData), table.pc_available ? cyan : dim, !amiga);
    button(amiga_button, tr_(Text::AmigaData), table.amiga_available ? cyan : dim, amiga);
    if (amiga)
      text(tr_(Text::SharedRules), x, 204, 1.5f, dim);
    const auto stat = [&](float y, Text label, const std::string &value) {
      text(tr_(label), x, y, 2, grey);
      text(value, x + 120, y, 2, white);
    };
    stat(232, Text::Games, std::to_string(table.games));
    stat(254, Text::Time, duration(table.seconds));
    stat(276, Text::Best, table.scores.empty() ? "-" : grouped(table.scores.front().score, language));
    for (std::size_t i = 0; i < std::min<std::size_t>(3, table.scores.size()); ++i) {
      const auto &s = table.scores[i];
      text(std::to_string(i + 1) + ". " + s.initials, x, 310 + float(i) * 22, 2, i == 0 ? gold : grey);
      const auto v = grouped(s.score, language);
      text(v, 600 - PixelFont::width(v, 2), 310 + float(i) * 22, 2, i == 0 ? gold : grey);
    }
    if (table.scores.empty())
      text(tr_(Text::NoScores), x, 310, 2, dim);
    button(start_button, tr_(Text::Start), green, table.ready);
    button(back_button, tr_(Text::Back), grey, false);
  } else if (shown == DemoScreen::Scores) {
    title_bar(tr_(Text::Hall));
    arrows();
    centered(upper(table.title), 84, 3, gold);
    if (table.scores.empty())
      centered(tr_(Text::NoScores), 210, 3, dim);
    for (std::size_t i = 0; i < table.scores.size(); ++i) {
      const auto &s = table.scores[i];
      const float y = 140 + float(i) * 48;
      const float wave = std::sin(t * 3 + float(i)) * 2;
      const auto col = i == 0 ? gold : copper(.55f + float(i) * .08f);
      text(std::to_string(i + 1) + ".", 100, y + wave, 4, col);
      text(s.initials, 170, y + wave, 4, white);
      const auto v = grouped(s.score, language);
      text(v, 560 - PixelFont::width(v, 4), y + wave, 4, col);
    }
    if (!attract_)
      button(center_back, tr_(Text::Back), grey, false);
  } else if (shown == DemoScreen::Help) {
    title_bar(tr_(Text::Help));
    float y = 80;
    for (auto id : {Text::HelpFlippers, Text::HelpLaunch, Text::HelpNudge, Text::HelpNewGame,
                    Text::HelpOptions, Text::HelpTableMenu, Text::HelpPlayers, Text::HelpPanel}) {
      text(tr_(id), 70, y, 2, white);
      y += 22;
    }
    y += 14;
    for (auto id : {Text::HelpImport1, Text::HelpImport2, Text::HelpImport3}) {
      text(tr_(id), 70, y, 2, cyan);
      y += 26;
    }
    y += 14;
    text(tr_(Text::HelpMenuNav), 70, y, 2, gold);
    button(center_back, tr_(Text::Back), grey, false);
  } else {
    title_bar(tr_(Text::Credits));
    float y = 110;
    int n = 0;
    for (auto id : {Text::CreditsPort, Text::CreditsOriginal, Text::CreditsThanks, Text::CreditsLicense}) {
      centered(tr_(id), y + std::sin(t * 2 + float(n)) * 3, 2, copper(float(n) * .2f + t * .06f));
      y += 52;
      ++n;
    }
    if (!attract_)
      button(center_back, tr_(Text::Back), grey, false);
  }

  // --- attract overlay, scroller and status line ----------------------------
  if (attract_ && (reduced_motion || (now / 500) % 2 == 0))
    centered(tr_(Text::PressAnyKey), 412, 3, white);
  {
    raster_bar(456, 34, {40, 20, 90, 255}, .9f);
    const std::string_view msg = tr_(Text::Scroller);
    const float scale = 3, cw = PixelFont::cell_w * scale;
    if (reduced_motion) {
      centered(tr_(Text::HelpMenuNav), 466, 2, gold);
    } else {
      const float span = float(msg.size()) * cw + logical_w;
      const float offset = std::fmod(t * 110, span);
      const SDL_Rect clip{int(c.x), int(c.y), int(logical_w * c.s), int(logical_h * c.s)};
      SDL_SetRenderClipRect(r, &clip);
      for (std::size_t i = 0; i < msg.size(); ++i) {
        const float x = logical_w - offset + float(i) * cw;
        if (x < -cw || x > logical_w)
          continue;
        const float y = 462 + std::sin(t * 4 + x * .025f) * 6;
        font.draw_char(r, msg[i], c.x + (x + 2) * c.s, c.y + (y + 2) * c.s, scale * c.s, {0, 0, 0, 160});
        font.draw_char(r, msg[i], c.x + x * c.s, c.y + y * c.s, scale * c.s, copper(x / 900 + t * .1f));
      }
      SDL_SetRenderClipRect(r, nullptr);
    }
  }
  auto line = upper(ascii(status));
  const std::size_t max_chars = std::size_t((logical_w - 16) / (PixelFont::cell_w * 1.5f));
  if (line.size() > max_chars)
    line = line.substr(0, max_chars - 3) + "...";
  text(line, 8, 498, 1.5f, grey);
}
} // namespace slam::ui
