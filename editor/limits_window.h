/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Circuit capacity preferences and live memory estimates. */
enum { LIMIT_FIELD_X = 238, LIMIT_FIELD_WIDTH = 56, LIMIT_FIELD_INSET = 8 };

/* Calculate the bounds of the limits dialog. */
static void limits_box(App *a, float *x, float *y, float *w, float *h) {
  *w = fminf(680, WIDTH - 24);
  *h = 356;
  *x = (WIDTH - *w) / 2;
  *y = (HEIGHT - *h) / 2;
}
/* Copy capacity limits into the preferences form fields. */
static void limits_draft(App *a, EdLimits limits) {
  snprintf(a->limit_draft[0], sizeof a->limit_draft[0], "%u", limits.nodes);
  snprintf(a->limit_draft[1], sizeof a->limit_draft[1], "%u", limits.wires);
  a->limit_replace = false;
  a->limit_caret = strlen(a->limit_draft[a->limit_field]);
  a->limit_error[0] = 0;
}
/* Open the limits dialog. */
static void limits_open(App *a) {
  wire_abort(a);
  a->modal = ED_MODAL_LIMITS;
  a->limit_field = 0;
  limits_draft(a, a->pending_limits);
  SDL_StartTextInput(a->window);
}
/* Close the limits view and end its input session. */
static void limits_close(App *a) {
  a->modal = 0;
  SDL_StopTextInput(a->window);
}
/* Read and validate the draft node and wire limits. */
static bool limits_value(const App *a, EdLimits *limits) {
  limits->nodes = (unsigned)atoi(a->limit_draft[0]);
  limits->wires = (unsigned)atoi(a->limit_draft[1]);
  return limits->nodes >= ED_MIN_NODES && limits->nodes <= CD_MAX_NODES &&
         limits->wires >= ED_MIN_WIRES && limits->wires <= CD_MAX_WIRES;
}
/* Validate and apply limits settings. */
static void limits_apply(App *a) {
  EdLimits limits;
  if (!limits_value(a, &limits)) {
    snprintf(a->limit_error, sizeof a->limit_error, "Enter both values within the ranges shown.");
    return;
  }
  char body[64];
  snprintf(body, sizeof body, "MaxNodes=%u\nMaxWires=%u\n", limits.nodes, limits.wires);
  if (!settings_write_section(a, "[Nodes & Wires]", body)) {
    snprintf(a->limit_error, sizeof a->limit_error, "Unable to save settings.ini.");
    return;
  }
  a->pending_limits = limits;
  limits_close(a);
  notice(a, "Limits saved. Restart to apply.");
}
/* Insert valid digits while enforcing the selected capacity limit. */
static void limits_input(App *a, const char *input) {
  char *field = a->limit_draft[a->limit_field];
  size_t length = a->limit_replace ? 0 : strlen(field);
  size_t caret = a->limit_replace ? 0 : a->limit_caret;
  size_t added = strlen(input);
  if (!added || added > sizeof a->limit_draft[0] - 1 - length ||
      strspn(input, "0123456789") != added)
    return;
  char candidate[5];
  memcpy(candidate, field, caret);
  memcpy(candidate + caret, input, added);
  if (a->limit_replace)
    candidate[added] = 0;
  else
    memcpy(candidate + caret + added, field + caret, length - caret + 1);
  unsigned max = a->limit_field ? CD_MAX_WIRES : CD_MAX_NODES;
  if ((unsigned)atoi(candidate) > max) {
    snprintf(a->limit_error, sizeof a->limit_error, "Maximum for this field is %u.", max);
    return;
  }
  memcpy(field, candidate, length + added + 1);
  a->limit_replace = false;
  a->limit_caret = caret + added;
  a->limit_error[0] = 0;
}
/* Handle input for the limits view. */
static bool limits_event(App *a, SDL_Event *e) {
  if (a->modal != ED_MODAL_LIMITS)
    return false;
  if (e->type == SDL_EVENT_TEXT_INPUT)
    limits_input(a, e->text.text);
  else if (e->type == SDL_EVENT_KEY_DOWN) {
    SDL_Keycode key = e->key.key;
    bool command = (e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
    char *field = a->limit_draft[a->limit_field];
    if (key == SDLK_ESCAPE) limits_close(a);
    else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) limits_apply(a);
    else if (key == SDLK_TAB) {
      a->limit_field ^= 1;
      a->limit_caret = strlen(a->limit_draft[a->limit_field]);
      a->limit_replace = false;
    } else if (command && key == SDLK_A) {
      a->limit_caret = strlen(field);
      a->limit_replace = true;
    } else if (key == SDLK_LEFT || key == SDLK_RIGHT ||
               key == SDLK_HOME || key == SDLK_END) {
      size_t length = strlen(field);
      if (key == SDLK_HOME || (key == SDLK_LEFT && a->limit_replace))
        a->limit_caret = 0;
      else if (key == SDLK_END || (key == SDLK_RIGHT && a->limit_replace))
        a->limit_caret = length;
      else if (key == SDLK_LEFT && a->limit_caret)
        a->limit_caret--;
      else if (key == SDLK_RIGHT && a->limit_caret < length)
        a->limit_caret++;
      a->limit_replace = false;
    } else if (command && key == SDLK_V) {
      char *clipboard = SDL_GetClipboardText();
      if (clipboard) limits_input(a, clipboard);
      SDL_free(clipboard);
    } else if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
      size_t length = strlen(field);
      if (a->limit_replace) {
        field[0] = 0;
        a->limit_caret = 0;
      } else if (key == SDLK_BACKSPACE && a->limit_caret) {
        size_t at = --a->limit_caret;
        memmove(field + at, field + at + 1, length - at);
      } else if (key == SDLK_DELETE && a->limit_caret < length) {
        size_t at = a->limit_caret;
        memmove(field + at, field + at + 1, length - at);
      }
      a->limit_replace = false;
      a->limit_error[0] = 0;
    }
  } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT) {
    float x, y, w, h;
    limits_box(a, &x, &y, &w, &h);
    float px = e->button.x, py = e->button.y;
    for (unsigned i = 0; i < 2; i++)
      if (inside(px, py, x + LIMIT_FIELD_X, y + 55 + 34 * i, LIMIT_FIELD_WIDTH, 28)) {
        a->limit_field = i;
        float digit = (px - x - LIMIT_FIELD_X - LIMIT_FIELD_INSET) / 8;
        a->limit_caret = (size_t)fminf(strlen(a->limit_draft[i]), fmaxf(0, roundf(digit)));
        a->limit_replace = false;
      }
    if (inside(px, py, x + 20, y + h - 44, 104, 28))
      limits_draft(a, (EdLimits){ED_DEFAULT_NODES, ED_DEFAULT_WIRES});
    else if (inside(px, py, x + w - 220, y + h - 44, 94, 28))
      limits_apply(a);
    else if (inside(px, py, x + w - 114, y + h - 44, 94, 28))
      limits_close(a);
  }
  return e->type != SDL_EVENT_QUIT && e->type != SDL_EVENT_WINDOW_RESIZED &&
         e->type != SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED &&
         e->type != SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED;
}
/* Draw the limits window. */
static void draw_limits_window(App *a) {
  float x, y, w, h;
  limits_box(a, &x, &y, &w, &h);
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 20, y + 20, "NODES & WIRES");
  text(a, x + 20, y + 65, "Maximum nodes (64-256)");
  text(a, x + 20, y + 99, "Maximum wires (128-1024)");
  for (unsigned i = 0; i < 2; i++) {
    float fx = x + LIMIT_FIELD_X, fy = y + 55 + 34 * i;
    bool focused = a->limit_field == i;
    child_field(a, fx, fy, LIMIT_FIELD_WIDTH, "", focused);
    if (focused && a->limit_replace)
      fill(a, fx + LIMIT_FIELD_INSET, fy + 5, 8 * strlen(a->limit_draft[i]),
           18, 38, 89, 105);
    text(a, fx + LIMIT_FIELD_INSET, fy + 9, a->limit_draft[i]);
    if (focused) {
      float cursor = fx + LIMIT_FIELD_INSET + 8 * a->limit_caret;
      color(a, 236, 247, 252);
      SDL_RenderLine(a->renderer, cursor, fy + 5, cursor, fy + 23);
    }
  }
  EdLimits active = ed_limits_current(), draft;
  char line[128];
  snprintf(line, sizeof line, "Active limits: %u nodes, %u wires. ",
           active.nodes, active.wires);
  text(a, x + 20, y + 137, line);
  cd_font_styled_text(&a->font, a->renderer, x + 20 + 8 * strlen(line), y + 137,
                      "Changes apply on restart.", 1);
  if (limits_value(a, &draft)) {
    const double mib = 1024.0 * 1024.0;
    snprintf(line, sizeof line, "Undo + redo storage: %.1f MiB active, %.1f MiB proposed",
             2 * ED_HISTORY * history_slot_bytes(active) / mib,
             2 * ED_HISTORY * history_slot_bytes(draft) / mib);
    text(a, x + 20, y + 167, line);
    snprintf(line, sizeof line, "Solver matrix maximum: %.1f MiB active, %.1f MiB proposed",
             cd_matrix_max_bytes(active.nodes) / mib, cd_matrix_max_bytes(draft.nodes) / mib);
    text(a, x + 20, y + 189, line);
  } else
    text(a, x + 20, y + 167, "Enter valid limits to see memory estimates.");
  text(a, x + 20, y + 219, "Solver memory also includes a factorization cache.");
  text(a, x + 20, y + 241, "Doubling the wires used can make Check compare four times");
  text(a, x + 20, y + 261, "as many wire pairs. Raising the limit alone adds no checks.");
  text(a, x + 20, y + 285, a->limit_error);
  button(a, x + 20, y + h - 44, 104, "Defaults", false);
  button(a, x + w - 220, y + h - 44, 94, "OK", false);
  button(a, x + w - 114, y + h - 44, 94, "Cancel", false);
}
