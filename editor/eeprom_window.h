/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Memory inspection, byte editing, and device property dialogs. */

/* Return the storage capacity of the memory. */
static unsigned memory_capacity(App*a){cd_type t=a->doc.node[a->selected].type;return cd_is_parallel(t)?cd_parallel_capacity(t):CD_EEPROM_BYTES;}
/* Read-only live memory viewer; model changes remain ordinary undoable edits.
 */
static void rail_open(App *a);
/* Open the EEPROM dialog. */
static void eeprom_open(App *a) {
  if (a->selected < 0 || (a->doc.node[a->selected].type != CD_EEPROM1026 && !cd_is_parallel(a->doc.node[a->selected].type)))
    return;
  a->memory_page = 0;
  a->memory_focus = a->memory_marked = false;
  a->memory_error[0] = 0;
  strcpy(a->input, "00000");
  a->caret = 5;
  a->replace_text = false;
  a->modal = 18;
  SDL_StopTextInput(a->window);
}
/* Release keyboard focus from the EEPROM field. */
static void eeprom_unfocus(App *a) {
  a->memory_focus = false;
  SDL_StopTextInput(a->window);
}
/* Format the displayed starting address for the memory page. */
static void eeprom_page_text(App *a) {
  eeprom_unfocus(a);
  a->memory_marked = false;
  a->memory_error[0] = 0;
  snprintf(a->input, sizeof a->input, "%05X", a->memory_page * 128);
  a->caret = strlen(a->input);
  a->replace_text = false;
}
/* Give input focus to the selected EEPROM field. */
static void eeprom_focus(App *a) {
  a->memory_focus = true;
  a->caret = strlen(a->input);
  a->replace_text = true;
  SDL_StartTextInput(a->window);
}
/* Move the memory view to the address entered by the user. */
static bool eeprom_jump(App *a) {
  const char *s = a->input;
  if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
    s += 2;
  size_t len = strlen(s);
  unsigned address = 0;
  if (!len || len > 5)
    goto invalid;
  for (; *s; s++) {
    unsigned digit = *s >= '0' && *s <= '9'   ? (unsigned)(*s - '0')
                     : *s >= 'a' && *s <= 'f' ? (unsigned)(*s - 'a' + 10)
                     : *s >= 'A' && *s <= 'F' ? (unsigned)(*s - 'A' + 10)
                                              : 16;
    if (digit > 15)
      goto invalid;
    address = address * 16 + digit;
  }
  if (address >= memory_capacity(a))
    goto invalid;
  a->memory_page = address / 128;
  a->memory_highlight = address;
  a->memory_marked = true;
  a->memory_error[0] = 0;
  snprintf(a->input, sizeof a->input, "%05X", address);
  a->caret = 5;
  a->replace_text = false;
  return true;
invalid:
  snprintf(a->memory_error,sizeof a->memory_error,"Use hex 00000-%05X.",memory_capacity(a)-1);
  eeprom_focus(a);
  return false;
}
/* Insert validated text into the EEPROM. */
static void eeprom_insert(App *a, const char *value) {
  size_t len = strlen(value), used = a->replace_text ? 0 : strlen(a->input),
         at = a->replace_text ? 0 : a->caret;
  if (!len)
    return;
  if (used + len > 7) {
    snprintf(a->memory_error, sizeof a->memory_error,
             "Maximum five hex digits (optional 0x).");
    return;
  }
  char candidate[8];
  memcpy(candidate, a->input, at);
  memcpy(candidate + at, value, len);
  memcpy(candidate + at + len,
         a->input + (a->replace_text ? strlen(a->input) : at), used - at + 1);
  const char *s = candidate;
  if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
    s += 2;
  if (strlen(s) > 5)
    goto invalid;
  for (; *s; s++)
    if (!((*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'f') ||
          (*s >= 'A' && *s <= 'F')))
      goto invalid;
  strcpy(a->input, candidate);
  a->caret = at + len;
  a->replace_text = false;
  a->memory_error[0] = 0;
  return;
invalid:
  snprintf(a->memory_error, sizeof a->memory_error,
           "Use hex 00000-%05X (optional 0x).",memory_capacity(a)-1);
}
/* Change the displayed page of memory bytes. */
static void eeprom_page(App *a, int delta) {
  int page = (int)a->memory_page + delta;
  a->memory_page = (unsigned)(page < 0 ? 0 : page >= (int)(memory_capacity(a)/128) ? (int)(memory_capacity(a)/128)-1 : page);
  eeprom_page_text(a);
}
/* Open the selected memory device's model settings. */
static void eeprom_model(App *a, unsigned choice) {
  const EdModel *m = ed_model_at(CD_EEPROM1026, choice);
  if (!m)
    return;
  if (!ed_memory_sync(&a->doc, a->runtime)) {
    notice(a, "Cannot preserve EEPROM contents");
    return;
  }
  EdDocument before = a->doc;
  ed_model_apply(&a->doc.node[a->selected], m, true);
  if (commit(a, &before))
    notice(a, "EEPROM model changed; stored bytes retained");
}
/* Calculate the bounds of the EEPROM. */
static void eeprom_bounds(App *a, float *x, float *y, float *w, float *h) {
  *w = fminf(660, WIDTH - 24);
  *h = 504;
  *x = (WIDTH - *w) / 2;
  *y = (HEIGHT - *h) / 2;
}
/* Handle input for the EEPROM view. */
static bool eeprom_event(App *a, SDL_Event *e) {
  if (a->modal != 18)
    return false;
  float x, y, w, h;
  eeprom_bounds(a, &x, &y, &w, &h);
  if (e->type == SDL_EVENT_TEXT_INPUT && a->memory_focus) {
    eeprom_insert(a, e->text.text);
  } else if (e->type == SDL_EVENT_KEY_DOWN) {
    SDL_Keycode key = e->key.key;
    bool ctrl = (e->key.mod & SDL_KMOD_CTRL) != 0;
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
      eeprom_jump(a);
      return true;
    }
    if (key == SDLK_TAB) {
      if (a->memory_focus)
        eeprom_unfocus(a);
      else
        eeprom_focus(a);
      return true;
    }
    if (a->memory_focus && key != SDLK_ESCAPE) {
      size_t len = strlen(a->input);
      if (ctrl && key == SDLK_A) {
        a->replace_text = true;
        a->caret = len;
      } else if (ctrl && (key == SDLK_C || key == SDLK_X)) {
        if (a->replace_text) {
          SDL_SetClipboardText(a->input);
          if (key == SDLK_X) {
            a->input[0] = 0;
            a->caret = 0;
            a->replace_text = false;
          }
        }
      } else if (ctrl && key == SDLK_V) {
        char *value = SDL_GetClipboardText();
        if (value) {
          eeprom_insert(a, value);
          SDL_free(value);
        }
      } else if (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_HOME ||
                 key == SDLK_END) {
        if (key == SDLK_HOME)
          a->caret = 0;
        else if (key == SDLK_END)
          a->caret = len;
        else if (key == SDLK_LEFT && a->caret)
          a->caret--;
        else if (key == SDLK_RIGHT && a->caret < len)
          a->caret++;
        a->replace_text = false;
      } else if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
        if (a->replace_text) {
          a->input[0] = 0;
          a->caret = 0;
        } else if (key == SDLK_BACKSPACE && a->caret) {
          memmove(a->input + a->caret - 1, a->input + a->caret,
                  len - a->caret + 1);
          a->caret--;
        } else if (key == SDLK_DELETE && a->caret < len)
          memmove(a->input + a->caret, a->input + a->caret + 1, len - a->caret);
        a->replace_text = false;
        a->memory_error[0] = 0;
      } else if (key == SDLK_PAGEUP)
        eeprom_page(a, -1);
      else if (key == SDLK_PAGEDOWN)
        eeprom_page(a, 1);
      return true;
    }
    switch (key) {
    case SDLK_ESCAPE:
      eeprom_unfocus(a);
      a->modal = 0;
      break;
    case SDLK_PAGEUP:
    case SDLK_LEFT:
      eeprom_page(a, -1);
      break;
    case SDLK_PAGEDOWN:
    case SDLK_RIGHT:
      eeprom_page(a, 1);
      break;
    case SDLK_HOME:
      a->memory_page = 0;
      eeprom_page_text(a);
      break;
    case SDLK_END:
      a->memory_page = memory_capacity(a)/128-1;
      eeprom_page_text(a);
      break;
    case SDLK_J:
      eeprom_focus(a);
      break;
    case SDLK_P:
      eeprom_unfocus(a);
      a->modal = 0;
      rail_open(a);
      break;
    default:
      break;
    }
  } else if (e->type == SDL_EVENT_MOUSE_WHEEL)
    eeprom_page(a, e->wheel.y > 0 ? -1 : 1);
  else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
           e->button.button == SDL_BUTTON_LEFT) {
    float px = e->button.x, py = e->button.y;
    if (inside(px, py, x + 128, y + 128, 104, 28)) {
      if (!a->memory_focus)
        eeprom_focus(a);
      else {
        a->caret = (size_t)fmaxf(
            0, fminf((float)strlen(a->input), roundf((px - x - 136) / 8)));
        a->replace_text = false;
      }
      return true;
    }
    if (inside(px, py, x + 248, y + 128, 64, 28)) {
      eeprom_jump(a);
      return true;
    }
    if (inside(px, py, x + 16, y + 444, 152, 28)) {
      eeprom_binary_dialog(a, true);
      return true;
    }
    if (inside(px, py, x + 184, y + 444, 152, 28)) {
      eeprom_binary_dialog(a, false);
      return true;
    }
    eeprom_unfocus(a);
    if(a->doc.node[a->selected].type==CD_ROM23128)for(unsigned k=0;k<3;k++)if(inside(px,py,x+16+200*k,y+48,192,28)){
      EdDocument before=a->doc;
      a->doc.node[a->selected].parallel_cs^=1u<<k;commit(a,&before);return true;
    }
    unsigned count = cd_is_parallel(a->doc.node[a->selected].type)?0:ed_model_count(CD_EEPROM1026);
    for (unsigned i = 0; i < count; i++)
      if (inside(px, py, x + 16 + i * (w - 32) / count, y + 48,
                 (w - 40) / count, 28))
        eeprom_model(a, i);
    if (inside(px, py, x + 16, y + 404, 96, 28))
      eeprom_page(a, -1);
    if (inside(px, py, x + 120, y + 404, 96, 28))
      eeprom_page(a, 1);
    if (inside(px, py, x + 224, y + 404, 96, 28)) {
      a->memory_page = cd_is_parallel(a->doc.node[a->selected].type)?(a->memory_page/512?a->memory_page/512-1:0)*512:0;
      eeprom_page_text(a);
    }
    if (inside(px, py, x + 328, y + 404, 96, 28)) {
      a->memory_page = cd_is_parallel(a->doc.node[a->selected].type)?(unsigned)fmin(a->memory_page/512+1,(memory_capacity(a)-1)/65536)*512:512;
      eeprom_page_text(a);
    }
    if (inside(px, py, x + w - 112, y + 404, 96, 28))
      a->modal = 0;
  }
  return e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
         e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
         e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_WHEEL;
}
/* Draw the EEPROM window. */
static void draw_eeprom_window(App *a) {
  float x, y, w, h;
  eeprom_bounds(a, &x, &y, &w, &h);
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  const EdNode *n = &a->doc.node[a->selected];
  char b[160];
  snprintf(b,sizeof b,"%s - %u KiB",cd_is_parallel(n->type)?cd_type_description(n->type):n->eeprom.part,memory_capacity(a)/1024);
  text(a, x + 16, y + 20, b);
  unsigned count = cd_is_parallel(a->doc.node[a->selected].type)?0:ed_model_count(CD_EEPROM1026);
  for (unsigned i = 0; i < count; i++) {
    const EdModel *m = ed_model_at(CD_EEPROM1026, i);
    button(a, x + 16 + i * (w - 32) / count, y + 48, (w - 40) / count, m->name,
           !strcmp(m->name, n->model));
  }
  bool busy = false;
  unsigned ptr = 0;
  cd_eeprom_status(a->runtime, a->selected, &busy, &ptr, NULL);
  double hi = 0, lo = 0;
  unsigned count_in=cd_is_parallel(n->type)?n->inputs:8;
  cd_get_voltage(a->runtime, a->selected, false, count_in-2, &hi);
  cd_get_voltage(a->runtime, a->selected, false, count_in-1, &lo);
  const char *status =
      a->depowered || hi - lo < n->eeprom.vmin || hi - lo > n->eeprom.vmax
          ? "NO POWER"
      : busy ? "BUSY"
             : "READY";
  snprintf(b, sizeof b,
           "%s  Pointer: %05X   Range: %.2g..%.2g V   Write: %.3g ms", status,
           ptr, n->eeprom.vmin, n->eeprom.vmax, n->eeprom.write_ms);
  if(cd_is_parallel(n->type))snprintf(b,sizeof b,"%s; binary attached to design. %s",busy?"BUSY":"READY",n->type>=CD_SRAM256?"SRAM resets to seed image":"Nonvolatile memory");
  text(a, x + 16, y + 96, b);
  if(n->type==CD_ROM23128){unsigned mask=cd_parallel_get_cs(a->runtime,a->selected);for(unsigned k=0;k<3;k++){snprintf(b,sizeof b,"CS%u active %s",k+1,(mask&(1u<<k))?"HIGH":"LOW");button(a,x+16+200*k,y+48,192,b,false);}}
  text(a, x + 16, y + 136, "Jump to (hex)");
  fill(a, x + 128, y + 128, 104, 28, 15, 24, 34);
  border(a, x + 128, y + 128, 104, 28, a->memory_focus ? 69 : 80,
         a->memory_focus ? 192 : 104, a->memory_focus ? 167 : 126);
  if (a->memory_focus && a->replace_text)
    fill(a, x + 134, y + 132, 8 * (float)strlen(a->input) + 4, 20, 42, 91, 109);
  text(a, x + 136, y + 136, a->input);
  if (a->memory_focus && (SDL_GetTicks() / 500) % 2 == 0) {
    color(a, 213, 224, 238);
    SDL_RenderLine(a->renderer, x + 136 + 8 * a->caret, y + 133,
                   x + 136 + 8 * a->caret, y + 151);
  }
  child_control(a, x + 128, y + 128, 104, 28, true);
  button(a, x + 248, y + 128, 64, "Go", false);
  text(a, x + 328, y + 136, a->memory_error);
  text(a, x + 16, y + 172,
       "HEX     00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F");
  unsigned base = a->memory_page * 128;
  unsigned char bytes[128],known[128];memset(known,255,sizeof known);
  if(cd_is_parallel(n->type))cd_parallel_known(a->runtime,a->selected,base,known,sizeof known);
  memset(bytes, 255, sizeof bytes);
  cd_eeprom_read_memory(a->runtime, a->selected, base, bytes, sizeof bytes);
  for (unsigned row = 0; row < 8; row++) {
    int off = snprintf(b, sizeof b, "%05X   ", base + 16 * row);
    for (unsigned col = 0; col < 16; col++)
      off += snprintf(b + off, sizeof b - (size_t)off, known[16*row+col]==255?"%02X ":"?? ",
                      bytes[16 * row + col]);
    if (a->memory_marked && a->memory_highlight >= base + 16 * row &&
        a->memory_highlight < base + 16 * (row + 1)) {
      float hx = x + 16 + 64 + 24 * (float)(a->memory_highlight % 16);
      fill(a, hx - 2, y + 196 + 20 * row, 20, 20, 35, 105, 100);
      border(a, hx - 2, y + 196 + 20 * row, 20, 20, 90, 235, 190);
    }
    text(a, x + 16, y + 198 + 20 * row, b);
  }
  snprintf(b, sizeof b,
           "Page %u/%u, bank %u. P: power/ground rails.",
           a->memory_page + 1, memory_capacity(a)/128, base >> 16);
  text(a, x + 16, y + 374, b);
  button(a, x + 16, y + 404, 96, "Previous", false);
  button(a, x + 120, y + 404, 96, "Next", false);
  button(a, x + 224, y + 404, 96, cd_is_parallel(n->type)?"Bank -":"Bank 0", !cd_is_parallel(n->type)&&base<65536);
  button(a, x + 328, y + 404, 96, cd_is_parallel(n->type)?"Bank +":"Bank 1", !cd_is_parallel(n->type)&&base>=65536);
  button(a, x + w - 112, y + 404, 96, "Close", false);
  button(a, x + 16, y + 444, 152, "Import binary...", false);
  button(a, x + 184, y + 444, 152, "Export binary...", false);
  text(a,x+352,y+452,cd_is_parallel(n->type)?"Import at 00000":"Import at highlighted byte");
  text(a, x + 16, y + 486,
       "J: address   Tab: move focus   PgUp/PgDn: page   Esc: close");
}
