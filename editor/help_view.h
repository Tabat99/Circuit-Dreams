/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Help-file presentation. Coordinates are DPI-scaled UI units. */
static HelpFile help_file;
static bool help_loaded;
static int help_jump_token = -1, help_subject_scroll;
typedef struct {
  SDL_FRect rect;
  int target;
} HelpHit;
static HelpHit help_hit[HF_TOKENS];
static int help_hits;
static float help_anchor_y[HF_TOKENS];
static void draw_nodes(App *a, SDL_Rect clip);
static bool help_symbol(App *a, const char *name, float x, float y, float w,
                        float h, bool draw);
/* Reload the Guide and reset its navigation state. */
static void help_reload(App *a) {
  char path[ED_PATH_MAX + 32];
  snprintf(path, sizeof path, "%s/help.txt", a->defaults_path);
  hf_load(&help_file, path);
  help_loaded = true;
  a->help_topic = 0;
  a->help_tab = 0;
  a->help_scroll = 0;
  help_jump_token = -1;
  help_subject_scroll = 0;
  if (!help_file.error[0])
    for (int i = 0; i < help_file.tokens; i++)
      if (help_file.token[i].kind == HF_SYMBOL &&
          !help_symbol(a, help_file.token[i].text, 0, 0, 0, 0, false)) {
        hf_fail(&help_file, help_file.token[i].line,
                "unknown library symbol '%s'", help_file.token[i].text);
        break;
      }
}
/* Calculate the position and size of the Guide window. */
static void help_layout(App *a, float *x, float *y, float *w, float *h) {
  *w = fminf(help_file.custom_window ? help_file.width : 1180, WIDTH - 24);
  *h = fminf(help_file.custom_window ? help_file.height : 790, HEIGHT - 24);
  *x = (WIDTH - *w) / 2;
  *y = (HEIGHT - *h) / 2;
}
/* Set the current Guide drawing colour. */
static void help_colour(App *a, unsigned rgb) {
  color(a, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
}
/* Prepare display text for the help. */
static void help_text(App *a, float x, float y, const char *s, unsigned rgb,
                      int style) {
  help_colour(a, rgb);
  cd_font_styled_text(&a->font, a->renderer, x, y, s, style);
}
/* Find the first page under a Guide subject. */
static int help_first_page(int subject) {
  for (int i = 0; i < help_file.pages; i++)
    if (help_file.page_subject[i] == subject)
      return i;
  return 0;
}
/* Navigate to a Guide anchor and reveal its position. */
static void help_jump(App *a, int target) {
  if (target < 0 || target >= help_file.tags)
    return;
  HfTag *tag = &help_file.tag[target];
  a->help_topic = tag->subject;
  help_subject_scroll = tag->subject;
  a->help_tab = tag->page;
  a->help_scroll = 0;
  help_jump_token = tag->token;
}
typedef struct {
  int token;
  float x, y, w, h;
  char text[256];
} HelpItem;
/* A row is laid out before drawing, so centring includes styled text, symbols
 * and buttons. */
static HelpItem help_row[2048];
static int help_row_count;
/* Place and draw one accumulated row of Guide content. */
static void help_flush(App *a, float x, float y, float width, float used,
                       bool center, bool draw, bool header, float *height) {
  float offset = center ? fmaxf(0, (width - used) / 2) : 0;
  for (int j = 0; j < help_row_count; j++) {
    HelpItem *item = &help_row[j];
    HfToken *t = &help_file.token[item->token];
    float px = x + offset + item->x, py = y + item->y;
    if (t->kind == HF_ANCHOR) {
      help_anchor_y[item->token] = y;
      continue;
    }
    if (!draw)
      continue;
    if (t->kind == HF_TEXT)
      help_text(a, px, py, item->text, t->color, t->style);
    else if (t->kind == HF_BUTTON) {
      border(a, px, py, item->w, 24, (t->color >> 16) & 255,
             (t->color >> 8) & 255, t->color & 255);
      help_text(a, px + 8, py + 6, item->text, t->color, t->style);
      if (help_hits < HF_TOKENS) {
        SDL_Rect scissor;
        SDL_GetRenderClipRect(a->renderer, &scissor);
        float left = fmaxf(px, scissor.x), top = fmaxf(py, scissor.y);
        float right = fminf(px + item->w, scissor.x + scissor.w);
        float bottom = fminf(py + 24, scissor.y + scissor.h);
        if (right > left && bottom > top) {
          help_hit[help_hits++] =
              (HelpHit){{left, top, right - left, bottom - top}, t->target};
          child_control(a, left, top, right - left, bottom - top, false);
        }
      }
    } else if (t->kind == HF_SYMBOL)
      help_symbol(a, t->text, px, py, item->w, item->h, true);
    else if (t->kind == HF_LINE) {
      help_colour(a, t->color);
      float scale =
          item->w /
          t->height; /* intrinsic drawing width stored during layout */
      float thick = t->width * scale;
      for (int k = 1; k < t->points; k++) {
        float ax = px + t->xy[(k - 1) * 2] * scale,
              ay = py + t->xy[(k - 1) * 2 + 1] * scale;
        float bx = px + t->xy[k * 2] * scale,
              by = py + t->xy[k * 2 + 1] * scale;
        float dx = bx - ax, dy = by - ay, len = hypotf(dx, dy);
        if (len > 0) {
          float nx = -dy / len * thick / 2, ny = dx / len * thick / 2;
          SDL_FColor c = {((t->color >> 16) & 255) / 255.f,
                          ((t->color >> 8) & 255) / 255.f,
                          (t->color & 255) / 255.f, 1};
          SDL_Vertex v[4] = {{{ax + nx, ay + ny}, c, {0, 0}},
                             {{bx + nx, by + ny}, c, {0, 0}},
                             {{bx - nx, by - ny}, c, {0, 0}},
                             {{ax - nx, ay - ny}, c, {0, 0}}};
          int ix[] = {0, 1, 2, 0, 2, 3};
          SDL_RenderGeometry(a->renderer, NULL, v, 4, ix, 6);
        }
      }
    }
    (void)header;
  }
  help_row_count = 0;
  *height = fmaxf(*height, 20);
}
/* Return content height in pixels. Header rows contain only shared navigation
 * buttons. */
static float help_flow(App *a, float x, float y, float width, bool draw,
                       bool header) {
  float used = 0, rowheight = 20, total = 0;
  bool centered = false;
  int lastline = -1;
  help_row_count = 0;
  for (int i = 0; i < help_file.tokens; i++) {
    HfToken *t = &help_file.token[i];
    if (t->subject != a->help_topic ||
        (header ? t->page != -1 : t->page != a->help_tab))
      continue;
    if (header && lastline >= 0 && t->line != lastline) {
      help_flush(a, x, y + total, width, used, centered, draw, header,
                 &rowheight);
      total += rowheight + 6;
      used = 0;
      rowheight = 20;
      centered = false;
    }
    lastline = t->line;
    if (t->kind == HF_BREAK) {
      help_flush(a, x, y + total, width, used, centered, draw, header,
                 &rowheight);
      total += rowheight;
      used = 0;
      rowheight = 20;
      centered = false;
      continue;
    }
    centered |= t->center;
    const char *p = t->kind == HF_TEXT ? t->text : NULL;
    bool once = true;
    while (once || (p && *p)) {
      once = false;
      HelpItem item = {0};
      item.token = i;
      if (t->kind == HF_TEXT) {
        if (!*p)
          break;
        /* UTF-8 glyphs have a fixed advance. Wrap words without splitting a
         * codepoint. */
        int count = 0, bytes = 0, lastspace = -1, spaceglyph = 0;
        int maxchars = (int)((width - used) / 8);
        if (maxchars < 1)
          maxchars = 1;
        while (p[bytes] && count < maxchars && bytes < 248) {
          if (p[bytes] == ' ') {
            lastspace = bytes;
            spaceglyph = count;
          }
          unsigned char ch = (unsigned char)p[bytes];
          int n = ch < 128              ? 1
                  : (ch & 0xe0) == 0xc0 ? 2
                  : (ch & 0xf0) == 0xe0 ? 3
                                        : 4;
          int available = 0;
          while (available < n && p[bytes + available])
            available++;
          bytes += available;
          count++;
        }
        if (p[bytes] && lastspace > 0) {
          bytes = lastspace;
          count = spaceglyph;
        }
        /* If a whole word fits on a fresh line, avoid splitting it at an inline
         * style boundary. */
        if (used > 0 && p[bytes] && lastspace < 0 && bytes < (int)strlen(p)) {
          help_flush(a, x, y + total, width, used, centered, draw, header,
                     &rowheight);
          total += rowheight;
          used = 0;
          rowheight = 20;
          continue;
        }
        memcpy(item.text, p, (size_t)bytes);
        item.text[bytes] = 0;
        p += bytes;
        item.w = count * 8;
        item.h = 20;
      } else if (t->kind == HF_BUTTON) {
        snprintf(item.text, sizeof item.text, "%s", t->text);
        item.w = 16 + 8 * strlen(t->text);
        item.h = 30;
      } else if (t->kind == HF_SYMBOL) {
        item.w = t->width;
        item.h = t->height;
      } else if (t->kind == HF_LINE) {
        float mw = 0, mh = 0;
        for (int j = 0; j < t->points; j++) {
          mw = fmaxf(mw, t->xy[2 * j]);
          mh = fmaxf(mh, t->xy[2 * j + 1]);
        }
        t->height = fmaxf(1, mw + t->width);
        item.w = t->height;
        item.h = mh + t->width;
      }
      if (t->kind != HF_TEXT && item.w > width) {
        float scale = width / item.w;
        item.w *= scale;
        item.h *= scale;
      }
      if (used + item.w > width && used > 0) {
        help_flush(a, x, y + total, width, used, centered, draw, header,
                   &rowheight);
        total += rowheight;
        used = 0;
        rowheight = 20;
      }
      item.x = used;
      item.y = 0;
      if (help_row_count == 2048) {
        help_flush(a, x, y + total, width, used, centered, draw, header,
                   &rowheight);
        total += rowheight;
        used = 0;
        rowheight = 20;
        item.x = 0;
      }
      help_row[help_row_count++] = item;
      used += item.w;
      rowheight = fmaxf(rowheight, item.h);
      if (t->kind == HF_BUTTON)
        used += 8;
      if (p && *p) {
        help_flush(a, x, y + total, width, used, centered, draw, header,
                   &rowheight);
        total += rowheight;
        used = 0;
        rowheight = 20;
        while (*p == ' ')
          p++;
      }
    }
  }
  if (help_row_count) {
    help_flush(a, x, y + total, width, used, centered, draw, header,
               &rowheight);
    total += rowheight;
  }
  return total;
}
/* Return the display width of the help sidebar. */
static float help_sidebar_width(float window_width) {
  return fminf(308, window_width * .36f);
}
/* Draw a Guide subject label within the available sidebar width. */
static void help_subject_label(App *a, float x, float y, float width,
                               const char *subject) {
  size_t columns = (size_t)fmaxf(0, floorf((width - 12) / 8));
  if (ed_text_columns(subject, false) <= columns) {
    help_text(a, x, y, subject, help_file.fg, 0);
    return;
  }
  if (columns < 3)
    return;
  EdTextCursor cursor = ed_text_cursor(subject, false);
  EdTextGlyph glyph;
  size_t used = 0, bytes = 0;
  while (ed_text_next(&cursor, &glyph)) {
    used += *glyph.text == '\t' ? 4 : 1;
    if (used > columns - 3)
      break;
    bytes = cursor.pos;
  }
  char label[84]; /* Subject names are limited to 80 bytes by the parser. */
  memcpy(label, subject, bytes);
  memcpy(label + bytes, "...", 4);
  help_text(a, x, y, label, help_file.fg, 0);
}
static SDL_FRect help_body_rect;
/* Draw the help. */
static void draw_help(App *a) {
  if (!help_loaded)
    help_reload(a);
  float x, y, w, h;
  help_layout(a, &x, &y, &w, &h);
  unsigned bg =
      help_file.bg ? help_file.bg : 0; /* black is a valid custom colour */
  fill(a, x, y, w, h, (bg >> 16) & 255, (bg >> 8) & 255, bg & 255);
  border(a, x, y, w, h, 69, 192, 167);
  help_text(a, x + 20, y + 20, "CIRCUIT EDITOR HELP", help_file.fg, 1);
  button(a, x + w - 80, y + 10, 64, "Close", false);
  if (!help_file.error[0])
    button(a, x + w - 152, y + 10, 64, "Copy", false);
  help_hits = 0;
  if (help_file.error[0]) {
    help_text(a, x + 20, y + 64, "Help could not be loaded:", 0xffb080, 1);
    /* Bounded chunks keep diagnostics visible in smaller windows. */
    const char *s = help_file.error;
    int cols = SDL_max(8, (int)(w - 40) / 8);
    float py = y + 96;
    while (*s) {
      char chunk[256];
      int n = SDL_min((int)strlen(s), SDL_min(cols, 255));
      memcpy(chunk, s, n);
      chunk[n] = 0;
      help_text(a, x + 20, py, chunk, help_file.fg, 0);
      s += n;
      py += 20;
    }
    help_text(a, x + 20, y + h - 32,
              "Edit config/help.txt, then close and reopen Help.", help_file.fg,
              0);
    return;
  }
  a->help_topic = SDL_clamp(a->help_topic, 0, help_file.subjects - 1);
  if (a->help_tab < 0 || a->help_tab >= help_file.pages ||
      help_file.page_subject[a->help_tab] != a->help_topic)
    a->help_tab = help_first_page(a->help_topic);
  float menuwidth = help_sidebar_width(w), content = x + menuwidth + 24,
        cw = w - menuwidth - 48;
  int slots = SDL_max(1, (int)(h - 100) / 28);
  help_subject_scroll =
      SDL_clamp(help_subject_scroll, 0, SDL_max(0, help_file.subjects - slots));
  SDL_Rect menuclip = {(int)x + 8, (int)y + 52, (int)menuwidth + 8, slots * 28};
  SDL_SetRenderClipRect(a->renderer, &menuclip);
  for (int i = help_subject_scroll;
       i < help_file.subjects && i < help_subject_scroll + slots; i++) {
    float yy = y + 54 + 28 * (i - help_subject_scroll);
    if (i == a->help_topic)
      fill(a, x + 10, yy, menuwidth, 26, 37, 104, 105);
    else
      border(a, x + 10, yy, menuwidth, 26, 71, 91, 113);
    help_subject_label(a, x + 16, yy + 6, menuwidth, help_file.subject[i]);
    child_control(a, x + 10, yy, menuwidth, 26, false);
  }
  SDL_SetRenderClipRect(a->renderer, NULL);
  float hh = help_flow(a, content, y + 54, cw, false, true);
  /* Navigation may wrap, but never consumes the whole content pane. */
  hh = fminf(hh, fmaxf(30, h * .35f));
  SDL_Rect navclip = {(int)content, (int)y + 54, (int)cw, (int)ceilf(hh)};
  SDL_SetRenderClipRect(a->renderer, &navclip);
  help_flow(a, content, y + 54, cw, true, true);
  SDL_SetRenderClipRect(a->renderer, NULL);
  float by = y + 60 + hh, visible = fmaxf(20, y + h - 42 - by);
  help_body_rect = (SDL_FRect){content, by, cw - 16, visible};
  float total = help_flow(a, content, 0, cw - 20, false, false);
  a->help_max_scroll = SDL_max(0, (int)ceilf((total - visible) / 20));
  if (help_jump_token >= 0) {
    a->help_scroll = (int)(help_anchor_y[help_jump_token] / 20);
    help_jump_token = -1;
  }
  a->help_scroll = SDL_clamp(a->help_scroll, 0, a->help_max_scroll);
  SDL_Rect clip = {(int)content, (int)by, (int)cw - 16, (int)visible};
  SDL_SetRenderClipRect(a->renderer, &clip);
  help_flow(a, content, by - a->help_scroll * 20, cw - 20, true, false);
  SDL_SetRenderClipRect(a->renderer, NULL);
  if (a->help_max_scroll) {
    float thumb = fmaxf(20, visible * visible / total);
    fill(a, content + cw - 8, by, 6, visible, 37, 51, 71);
    fill(a, content + cw - 8,
         by + (visible - thumb) * a->help_scroll / a->help_max_scroll, 6, thumb,
         69, 139, 169);
  }
  help_text(a, content, y + h - 26, "Wheel / PgUp / PgDn | F1 / Esc: close",
            help_file.fg, 0);
}
/* Handle input for the help view. */
static bool help_event(App *a, SDL_Event *e) {
  if (!a->help) {
    help_loaded = false;
    return false;
  }
  if (!help_loaded)
    help_reload(a);
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE || e->key.key == SDLK_F1) {
      a->help = false;
      help_loaded = false;
    } else if (e->key.key == SDLK_DOWN)
      a->help_scroll += 3;
    else if (e->key.key == SDLK_UP)
      a->help_scroll -= 3;
    else if (e->key.key == SDLK_PAGEDOWN)
      a->help_scroll += 12;
    else if (e->key.key == SDLK_PAGEUP)
      a->help_scroll -= 12;
    else if (e->key.key == SDLK_HOME)
      a->help_scroll = 0;
    else if (e->key.key == SDLK_END)
      a->help_scroll = a->help_max_scroll;
    else if (e->key.key == SDLK_LEFT || e->key.key == SDLK_RIGHT) {
      int dir = e->key.key == SDLK_RIGHT ? 1 : -1;
      int p = a->help_tab + dir;
      if (p >= 0 && p < help_file.pages &&
          help_file.page_subject[p] == a->help_topic) {
        a->help_tab = p;
        a->help_scroll = 0;
      }
    }
    a->help_scroll = SDL_clamp(a->help_scroll, 0, a->help_max_scroll);
    return true;
  }
  if (e->type == SDL_EVENT_MOUSE_WHEEL) {
    float x, y, w, h;
    help_layout(a, &x, &y, &w, &h);
    int delta = (int)(e->wheel.y * 3 *
                      (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1));
    if (e->wheel.mouse_x < x + help_sidebar_width(w) + 24)
      help_subject_scroll = SDL_max(0, help_subject_scroll - delta);
    else
      a->help_scroll = SDL_clamp(a->help_scroll - delta, 0, a->help_max_scroll);
    return true;
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
    if (e->button.button != SDL_BUTTON_LEFT)
      return true;
    float x, y, w, h;
    help_layout(a, &x, &y, &w, &h);
    float px = e->button.x, py = e->button.y;
    if (inside(px, py, x + w - 80, y + 10, 64, 28)) {
      a->help = false;
      help_loaded = false;
      return true;
    }
    if (help_file.error[0])
      return true;
    if (inside(px, py, x + w - 152, y + 10, 64, 28)) {
      char *article = hf_article_text(&help_file, a->help_tab);
      bool copied = article && SDL_SetClipboardText(article);
      free(article);
      notice(a, copied ? "Guide article copied" : "Could not copy guide article");
      return true;
    }
    float mw = help_sidebar_width(w);
    int slots = SDL_max(1, (int)(h - 100) / 28);
    for (int i = help_subject_scroll;
         i < help_file.subjects && i < help_subject_scroll + slots; i++)
      if (inside(px, py, x + 10, y + 54 + 28 * (i - help_subject_scroll), mw,
                 26)) {
        a->help_topic = i;
        a->help_tab = help_first_page(i);
        a->help_scroll = 0;
        return true;
      }
    for (int i = 0; i < help_hits; i++) {
      HelpHit *hit = &help_hit[i];
      if (inside(px, py, hit->rect.x, hit->rect.y, hit->rect.w, hit->rect.h)) {
        help_jump(a, hit->target);
        return true;
      }
    }
    if (a->help_max_scroll &&
        inside(px, py, help_body_rect.x + help_body_rect.w, help_body_rect.y,
               16, help_body_rect.h))
      a->help_scroll =
          (int)(SDL_clamp((py - help_body_rect.y) / help_body_rect.h, 0, 1) *
                a->help_max_scroll);
    return true;
  }
  return e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_KEY_UP;
}
