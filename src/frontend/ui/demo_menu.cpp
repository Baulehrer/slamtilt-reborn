#include "frontend/ui/demo_menu.h"
#include "assets/windows_table.h"
#include "frontend/ui/classic.h"
#include "frontend/ui/i18n.h"
#include "frontend/ui/pixel_font.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
namespace slam::ui {
namespace {
namespace k = classic;
// Main screen: tables 0-3 (2x2 gold buttons), bottom row 4-9.
constexpr int bottom_count = 6, item_count = 4 + bottom_count;
constexpr SDL_FRect table_rects[4]{{36, 118, 278, 124}, {326, 118, 278, 124},
                                   {36, 254, 278, 124}, {326, 254, 278, 124}};
constexpr float bottom_y = 420, bottom_h = 30, bottom_x = 24, bottom_w = 592, bottom_gap = 6;
constexpr SDL_FRect back_button{245, 444, 150, 30};
// Import screen buttons.
constexpr SDL_FRect files_button{40, 444, 180, 30}, folder_button{230, 444, 180, 30},
    import_back{420, 444, 180, 30};
constexpr SDL_Color white = k::kText, gold = k::kGold, gold_light = k::kGoldLight, grey = k::kTextDim,
                    dim{90, 98, 120, 255}, red = k::kRed, green = k::kGreen, cyan = k::kCyan;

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
SDL_FRect bottom_rect(int i) {
  const float w = (bottom_w - bottom_gap * (bottom_count - 1)) / bottom_count;
  return {bottom_x + i * (w + bottom_gap), bottom_y, w, bottom_h};
}
// Source badge in the top right corner of a table button.
SDL_FRect badge_rect(int t) {
  const auto b = table_rects[t];
  return {b.x + b.w - 70, b.y + 10, 60, 16};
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
// Replace non-ASCII (UTF-8) bytes so the pixel font shows readable text.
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
    if (c == 0xE2 && i + 2 < s.size()) { // en/em dash, quotes
      out += '-';
      i += 2;
      continue;
    }
    while (i + 1 < s.size() && (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80)
      ++i;
    out += '?';
  }
  return out;
}
// Word wrap for the pixel font.
std::vector<std::string> wrap(const std::string &text, std::size_t width) {
  std::vector<std::string> lines;
  std::string line, word;
  auto flush_word = [&]() {
    if (word.empty()) return;
    if (!line.empty() && line.size() + 1 + word.size() > width) {
      lines.push_back(line);
      line.clear();
    }
    while (word.size() > width) {
      lines.push_back(word.substr(0, width));
      word.erase(0, width);
    }
    line += (line.empty() ? "" : " ") + word;
    word.clear();
  };
  for (char c : text) {
    if (c == ' ') flush_word();
    else word += c;
  }
  flush_word();
  if (!line.empty()) lines.push_back(line);
  return lines;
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
  case DemoScreen::Scores: return "highscores";
  case DemoScreen::Help: return "help";
  case DemoScreen::Credits: return "credits";
  case DemoScreen::Import: return "import";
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
void DemoMenu::open(DemoScreen s) {
  screen_ = s;
  if (s == DemoScreen::Import)
    import_selected_ = 0;
}

DemoResult DemoMenu::activate_main(int item) {
  if (item < 4)
    return {DemoAction::Start, item};
  switch (item - 4) {
  case 0: open(DemoScreen::Scores); break;
  case 1: return {DemoAction::Options, table_};
  case 2: open(DemoScreen::Import); break;
  case 3: open(DemoScreen::Help); break;
  case 4: open(DemoScreen::Credits); break;
  case 5: return {DemoAction::Quit, table_};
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
  const auto toggle_source = [&](int t) -> DemoResult {
    const bool amiga = tables[std::size_t(t)].source == AssetSource::AmigaAdf;
    return {amiga ? DemoAction::SourcePc : DemoAction::SourceAmiga, t};
  };
  const auto start = [&](int t) -> DemoResult {
    table_ = t;
    if (!tables[std::size_t(t)].ready) {
      open(DemoScreen::Import);
      return {};
    }
    return {DemoAction::Start, t};
  };
  if (key && !e.key.repeat) {
    const auto k = e.key.key;
    if (k >= SDLK_1 && k <= SDLK_4 && screen_ == DemoScreen::Main) {
      main_selected_ = int(k - SDLK_1);
      table_ = main_selected_;
      return {};
    }
    if (k == SDLK_O)
      return {DemoAction::Options, table_};
    if (k == SDLK_F2) {
      if (screen_ == DemoScreen::Import)
        return {DemoAction::ImportFiles, table_};
      open(DemoScreen::Import);
      return {};
    }
    if (k == SDLK_F3)
      return toggle_source(table_);
  }
  if (key) {
    const auto k = e.key.key;
    const bool back = k == SDLK_ESCAPE || k == SDLK_BACKSPACE;
    const bool enter = k == SDLK_RETURN || k == SDLK_SPACE || k == SDLK_KP_ENTER;
    switch (screen_) {
    case DemoScreen::Main: {
      int &s = main_selected_;
      if (k == SDLK_LEFT)
        s = s < 4 ? (s ^ 1) : 4 + (s - 4 + bottom_count - 1) % bottom_count;
      else if (k == SDLK_RIGHT)
        s = s < 4 ? (s ^ 1) : 4 + (s - 4 + 1) % bottom_count;
      else if (k == SDLK_UP)
        s = s < 2 ? s : s < 4 ? s - 2 : (s < 7 ? 2 : 3);
      else if (k == SDLK_DOWN)
        s = s < 2 ? s + 2 : s < 4 ? (s == 2 ? 4 : 7) : s;
      else if (enter && !e.key.repeat)
        return s < 4 ? start(s) : activate_main(s);
      if (s < 4)
        table_ = s;
      break;
    }
    case DemoScreen::Scores:
      if (k == SDLK_LEFT || k == SDLK_UP)
        set_table(table_ - 1);
      else if (k == SDLK_RIGHT || k == SDLK_DOWN)
        set_table(table_ + 1);
      else if ((back || enter) && !e.key.repeat)
        open(DemoScreen::Main);
      break;
    case DemoScreen::Import:
      if (import_.busy)
        break;
      if (k == SDLK_LEFT)
        import_selected_ = (import_selected_ + 2) % 3;
      else if (k == SDLK_RIGHT || k == SDLK_TAB)
        import_selected_ = (import_selected_ + 1) % 3;
      else if (back && !e.key.repeat)
        open(DemoScreen::Main);
      else if (enter && !e.key.repeat) {
        if (import_selected_ == 0)
          return {DemoAction::ImportFiles, table_};
        if (import_selected_ == 1)
          return {DemoAction::ImportFolder, table_};
        open(DemoScreen::Main);
      }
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
    for (int i = 0; i < 4; ++i) {
      if (click && inside(p, badge_rect(i)) && tables[std::size_t(i)].pc_available &&
          tables[std::size_t(i)].amiga_available)
        return toggle_source(i);
      if (inside(p, table_rects[i])) {
        main_selected_ = table_ = i;
        if (click)
          return start(i);
      }
    }
    for (int i = 0; i < bottom_count; ++i)
      if (inside(p, bottom_rect(i))) {
        main_selected_ = 4 + i;
        if (click)
          return activate_main(4 + i);
      }
    break;
  case DemoScreen::Scores:
    if (!click)
      break;
    if (p.x < 90 && p.y > 180 && p.y < 360)
      set_table(table_ - 1);
    else if (p.x > 550 && p.y > 180 && p.y < 360)
      set_table(table_ + 1);
    else if (inside(p, back_button))
      open(DemoScreen::Main);
    break;
  case DemoScreen::Import: {
    if (import_.busy)
      break;
    const SDL_FRect buttons[3]{files_button, folder_button, import_back};
    for (int i = 0; i < 3; ++i)
      if (inside(p, buttons[i])) {
        import_selected_ = i;
        if (click)
          return i == 0 ? DemoResult{DemoAction::ImportFiles, table_}
                 : i == 1 ? DemoResult{DemoAction::ImportFolder, table_}
                          : (open(DemoScreen::Main), DemoResult{});
      }
    break;
  }
  default:
    if (click && inside(p, back_button))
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
  const float s = c.s;
  const std::uint64_t now = SDL_GetTicks();
  const float t = reduced_motion ? 0.f : float(now % 3600000) / 1000.f;
  if (!attract_ && screen_ == DemoScreen::Main && now - last_input_ms_ > attract_after_ms) {
    attract_ = true;
    attract_started_ms_ = now;
  }
  DemoScreen shown = screen_;
  int shown_table = table_;
  if (attract_) {
    const auto page = int(((now - attract_started_ms_) / attract_page_ms) % 6);
    // Pages: main screen, four highscore tables, credits.
    shown = page == 0 ? DemoScreen::Main : page <= 4 ? DemoScreen::Scores : DemoScreen::Credits;
    shown_table = std::max(0, page - 1) % 4;
  }
  const auto tr_ = [&](Text id) { return tr(id, language); };
  SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

  const auto text = [&](std::string_view str, float x, float y, float scale, SDL_Color col) {
    font.draw(r, str, c.x + (x + scale * .6f) * s, c.y + (y + scale * .6f) * s, scale * s,
              {0, 0, 0, Uint8(col.a * .75f)});
    font.draw(r, str, c.x + x * s, c.y + y * s, scale * s, col);
  };
  const auto centered = [&](std::string_view str, float y, float scale, SDL_Color col) {
    text(str, (logical_w - PixelFont::width(str, scale)) / 2, y, scale, col);
  };
  const auto centered_in = [&](SDL_FRect b, std::string_view str, float scale, SDL_Color col) {
    text(str, b.x + (b.w - PixelFont::width(str, scale)) / 2, b.y + (b.h - PixelFont::cell_h * scale) / 2 + scale * .5f,
         scale, col);
  };
  const auto button = [&](SDL_FRect b, std::string_view label, bool lit, bool enabled = true) {
    k::button(r, c.rect(b), s, lit, enabled);
    float scale = 1.5f;
    while (scale > 1 && PixelFont::width(label, scale) > b.w - 8)
      scale -= .125f;
    centered_in(b, label, scale, lit ? SDL_Color{40, 22, 0, 255} : enabled ? white : dim);
  };
  // Chrome lettering: bright top, steel middle, dark horizon, light bottom.
  const auto chrome = [&](std::string_view word, float top, float scale) {
    const float cw = PixelFont::cell_w * scale;
    const float x0 = (logical_w - PixelFont::width(word, scale)) / 2;
    constexpr std::array<int, 5> rows{0, 2, 4, 5, 8};
    const std::array<SDL_Color, 4> bands{{{250, 252, 255, 255}, {190, 204, 228, 255}, {64, 74, 104, 255},
                                         {176, 190, 220, 255}}};
    for (std::size_t i = 0; i < word.size(); ++i) {
      const float x = x0 + float(i) * cw;
      font.draw_char(r, word[i], c.x + (x + scale * .5f) * s, c.y + (top + scale * .7f) * s, scale * s,
                     {0, 0, 0, 200});
      for (std::size_t b = 0; b < bands.size(); ++b) {
        const int py0 = int(std::floor(c.y + (top + rows[b] * scale) * s));
        const int py1 = int(std::floor(c.y + (top + rows[b + 1] * scale) * s));
        const SDL_Rect clip{int(c.x + x * s), py0, int(cw * s) + 1, std::max(1, py1 - py0)};
        SDL_SetRenderClipRect(r, &clip);
        font.draw_char(r, word[i], c.x + x * s, c.y + top * s, scale * s, bands[b]);
      }
      SDL_SetRenderClipRect(r, nullptr);
    }
  };
  const auto logo = [&](float top, float scale) {
    chrome("SLAMTILT", top, scale);
    const std::string_view sub = "R E B O R N";
    centered(sub, top + 7.6f * scale, scale * .34f, gold_light);
  };
  const auto page = [&](std::string_view title) {
    logo(10, 5);
    k::plate(r, c.rect({24, 76, 592, 358}), s);
    centered(title, 92, 2.5f, gold_light);
  };

  k::backdrop(r, c.rect({0, 0, logical_w, logical_h}), s);
  const auto &table = tables[std::size_t(shown_table)];

  if (shown == DemoScreen::Main) {
    logo(10, 8);
    k::plate(r, c.rect({20, 106, 600, 306}), s);
    for (int i = 0; i < 4; ++i) {
      const auto &tb = tables[std::size_t(i)];
      const auto b = table_rects[i];
      const bool lit = i == main_selected_ && !attract_;
      if (lit) {
        const float pulse = reduced_motion ? .6f : .45f + .25f * std::sin(t * 4);
        for (int g = 1; g <= 4; ++g)
          k::fill(r, c.rect({b.x - g * 1.5f, b.y - g * 1.5f, b.w + g * 3, b.h + g * 3}),
                  {255, 210, 90, Uint8(255 * pulse / (g * 2.5f))});
      }
      k::gold_frame(r, c.rect(b), s, lit, lit ? 6 : 5);
      const SDL_FRect inner{b.x + 5, b.y + 5, b.w - 10, b.h - 10};
      k::inset(r, c.rect(inner), s, {6, 8, 14, 255});
      if (auto *tex = impl_->preview(r, i, tb.dat)) {
        float tw = 0, th = 0;
        SDL_GetTextureSize(tex, &tw, &th);
        if (tw > 0 && th > 0) {
          const float src_h = std::min(th, tw * inner.h / inner.w);
          const SDL_FRect src{0, (th - src_h) * .32f, tw, src_h};
          const auto dst = c.rect(inner);
          SDL_RenderTexture(r, tex, &src, &dst);
        }
      }
      k::fill(r, c.rect(inner), {0, 0, 0, Uint8(!tb.ready ? 170 : lit ? 40 : 110)});
      k::vgrad(r, c.rect({inner.x, inner.y + inner.h - 34, inner.w, 34}), {0, 0, 0, 0}, {0, 0, 0, 230});
      {
        const auto title = upper(tb.title);
        float scale = 2.5f;
        while (scale > 1.5f && PixelFont::width(title, scale) > inner.w - 20) scale -= .125f;
        text(title, inner.x + 10, inner.y + inner.h - 6 - PixelFont::cell_h * scale, scale,
             lit ? SDL_Color{255, 250, 220, 255} : gold);
      }
      if (!tb.ready) {
        centered_in({inner.x, inner.y + 26, inner.w, 20}, tr_(Text::NotImported), 2, red);
        centered_in({inner.x, inner.y + 48, inner.w, 14}, tr_(Text::ClickToImport), 1.25f, grey);
      }
      if (tb.pc_available || tb.amiga_available) {
        const bool amiga = tb.source == AssetSource::AmigaAdf;
        const auto bb = badge_rect(i);
        k::button(r, c.rect(bb), s, false, tb.pc_available && tb.amiga_available);
        centered_in(bb, amiga ? tr_(Text::AmigaData) : tr_(Text::PcData), 1.25f, amiga ? cyan : white);
      }
      if (lit && !reduced_motion)
        k::glint(r, c.rect(b), std::fmod(t, 3.f) / 1.2f);
    }
    // Info strip for the selected table.
    if (!attract_) {
      const auto &sel = tables[std::size_t(table_)];
      std::string info = std::string(tr_(Text::Games)) + " " + std::to_string(sel.games) + "   " +
                         tr_(Text::Time) + " " + duration(sel.seconds) + "   " + tr_(Text::Best) + " " +
                         (sel.scores.empty() ? std::string("-") : grouped(sel.scores.front().score, language));
      if (sel.pc_available && sel.amiga_available)
        info += std::string("   ") + tr_(Text::SourceSwitch);
      centered(info, 388, 1.5f, grey);
    }
    for (int i = 0; i < bottom_count; ++i) {
      const auto id = Text(std::size_t(Text::Highscores) + std::size_t(i));
      button(bottom_rect(i), tr_(id), main_selected_ == 4 + i && !attract_);
    }
  } else if (shown == DemoScreen::Scores) {
    page(tr_(Text::Hall));
    const float bob = std::sin(t * 4) * 2;
    text("<", 44 - bob, 250, 4, gold);
    text(">", 572 + bob, 250, 4, gold);
    centered(upper(table.title), 126, 3, white);
    if (table.scores.empty())
      centered(tr_(Text::NoScores), 250, 2.5f, dim);
    for (std::size_t i = 0; i < table.scores.size(); ++i) {
      const auto &e = table.scores[i];
      const float y = 172 + float(i) * 46;
      const auto col = i == 0 ? gold_light : i < 3 ? gold : grey;
      text(std::to_string(i + 1) + ".", 120, y, 3.5f, col);
      text(e.initials, 190, y, 3.5f, white);
      const auto v = grouped(e.score, language);
      text(v, 520 - PixelFont::width(v, 3.5f), y, 3.5f, col);
    }
    if (!attract_)
      button(back_button, tr_(Text::Back), true);
  } else if (shown == DemoScreen::Help) {
    page(tr_(Text::Help));
    float y = 132;
    for (auto id : {Text::HelpFlippers, Text::HelpLaunch, Text::HelpNudge, Text::HelpNewGame,
                    Text::HelpOptions, Text::HelpTableMenu, Text::HelpPanel}) {
      text(tr_(id), 72, y, 2, white);
      y += 26;
    }
    y += 12;
    text(tr_(Text::HelpImport), 72, y, 2, cyan);
    text(tr_(Text::HelpMenuNav), 72, y + 30, 2, gold);
    button(back_button, tr_(Text::Back), true);
  } else if (shown == DemoScreen::Credits) {
    page(tr_(Text::Credits));
    float y = 150;
    for (auto id : {Text::CreditsPort, Text::CreditsOriginal, Text::CreditsThanks, Text::CreditsLicense}) {
      centered(tr_(id), y, 2, id == Text::CreditsPort ? gold_light : white);
      y += 56;
    }
    if (!attract_)
      button(back_button, tr_(Text::Back), true);
  } else {
    page(tr_(Text::ImportTitle));
    const auto panel = [&](float x, Text title, std::initializer_list<Text> lines) {
      k::inset(r, c.rect({x, 116, 278, 116}), s);
      text(tr_(title), x + 10, 124, 2, gold_light);
      float y = 148;
      for (auto id : lines) {
        text(tr_(id), x + 10, y, 1.25f, white);
        y += 14;
      }
    };
    panel(36, Text::ImportPcTitle, {Text::ImportPc1, Text::ImportPc2, Text::ImportPc3, Text::ImportPc4});
    panel(326, Text::ImportAmigaTitle, {Text::ImportAmiga1, Text::ImportAmiga2, Text::ImportAmiga3, Text::ImportAmiga4});
    const SDL_FRect result{36, 240, 568, 186};
    k::inset(r, c.rect(result), s);
    if (import_.busy) {
      const int dots = reduced_motion ? 3 : int(now / 400 % 4);
      centered(std::string(tr_(Text::Reading)) + std::string(std::size_t(dots), '.'), 310, 2.5f, gold_light);
      const float phase = reduced_motion ? .5f : std::fmod(t, 1.6f) / 1.6f;
      k::fill(r, c.rect({160, 346, 320, 6}), {30, 36, 50, 255});
      k::fill(r, c.rect({160 + 260 * phase, 346, 60, 6}), gold);
    } else if (!import_.has_result) {
      centered(tr_(Text::DropHint), 320, 2, grey);
    } else {
      text(tr_(Text::LastResult), 48, 250, 2, gold_light);
      text(tr_(Text::ResultTable), 48, 274, 1.5f, grey);
      text(tr_(Text::PcData), 330, 274, 1.5f, grey);
      text(tr_(Text::AmigaData), 470, 274, 1.5f, grey);
      const auto state = [&](const std::string &st) -> std::pair<const char *, SDL_Color> {
        if (st == "imported") return {tr_(Text::StateImported), green};
        if (st == "damaged") return {tr_(Text::StateDamaged), red};
        if (st == "unsupported") return {tr_(Text::StateUnsupported), red};
        if (st == "missing") return {tr_(Text::StateMissing), red};
        return {"-", dim};
      };
      for (int i = 0; i < 4; ++i) {
        const float y = 292 + float(i) * 18;
        text(upper(tables[std::size_t(i)].title), 48, y, 1.5f, white);
        const auto pc = state(import_.pc[std::size_t(i)]), am = state(import_.amiga[std::size_t(i)]);
        text(pc.first, 330, y, 1.5f, pc.second);
        text(am.first, 470, y, 1.5f, am.second);
      }
      float y = 368;
      for (const auto &note : import_.notes) {
        for (const auto &line : wrap(upper(ascii(note)), 70)) {
          if (y > 414) break;
          text(line, 48, y, 1.25f, cyan);
          y += 12;
        }
        if (y > 414) break;
      }
    }
    button(files_button, tr_(Text::ChooseFiles), import_selected_ == 0, !import_.busy);
    button(folder_button, tr_(Text::ChooseFolder), import_selected_ == 1, !import_.busy);
    button(import_back, tr_(Text::Back), import_selected_ == 2, !import_.busy);
  }

  if (attract_ && (reduced_motion || (now / 600) % 2 == 0))
    centered(tr_(Text::PressAnyKey), 456, 2.5f, white);
  if (!attract_) {
    auto line = upper(ascii(status));
    const std::size_t max_chars = std::size_t((logical_w - 16) / (PixelFont::cell_w * 1.5f));
    if (line.size() > max_chars)
      line = line.substr(0, max_chars - 3) + "...";
    if (shown == DemoScreen::Main) {
      centered(line, 466, 1.5f, white);
      centered(tr_(Text::KeyHints), 492, 1.25f, dim);
    } else if (shown != DemoScreen::Import) {
      centered(line, 490, 1.5f, grey);
    }
  }
}
} // namespace slam::ui
