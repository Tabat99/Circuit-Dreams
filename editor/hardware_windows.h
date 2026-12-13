/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Shared controls for editing hardware model parameters. */

/* Open the hardware dialog. */
static void hardware_open(App *a) {
  if (a->selected < 0)
    return;
  EdNode *n = &a->doc.node[a->selected];
  a->modal = n->type == CD_MCP7940N ? 20 : 19;
  a->hw_field = 0;
  a->hw_message[0] = 0;
  if (a->modal == 20) {
    SDL_StopTextInput(a->window);
    return;
  }
  if (n->type == CD_INDUCTOR)
    ed_format_value(n->type, n->rate, a->hw_text[0], 1100);
  else
    snprintf(a->hw_text[0], 1100, "%.9g", n->rate);
  snprintf(a->hw_text[1],1100,"%.9g",n->crystal.rm);
  snprintf(a->hw_text[2],1100,"%.9g",n->crystal.cm*1e15);
  snprintf(a->hw_text[3],1100,"%.9g",n->crystal.c0*1e12);
  snprintf(a->hw_text[4],1100,"%.9g",n->crystal.cl*1e12);
  SDL_strlcpy(a->input, a->hw_text[0], sizeof a->input);
  a->caret = strlen(a->input);
  a->replace_text = true;
  SDL_StartTextInput(a->window);
}
/* Give input focus to the selected hardware property field. */
static void hw_focus(App *a, unsigned field) {
  snprintf(a->hw_text[a->hw_field], 1100, "%.1099s", a->input);
  a->hw_field = field;
  SDL_strlcpy(a->input, a->hw_text[field], sizeof a->input);
  a->caret = strlen(a->input);
  a->replace_text = true;
  SDL_StartTextInput(a->window);
}
/* Insert validated text into the hardware property. */
static void hw_insert(App *a, const char *value, unsigned limit) {
  size_t used = a->replace_text ? 0 : strlen(a->input),
         at = a->replace_text ? 0 : a->caret, len = strlen(value);
  size_t capacity = sizeof a->input - 1;
  if (limit > capacity) limit = (unsigned)capacity;
  if (at > used || used > limit || len > limit - used)
    return;
  for (const char *p = value; *p; p++)
    if ((unsigned char)*p < 32 || (unsigned char)*p > 126)
      return;
  if (a->replace_text)
    a->input[0] = 0;
  memmove(a->input + at + len, a->input + at, used - at + 1);
  memcpy(a->input + at, value, len);
  a->caret = at + len;
  a->replace_text = false;
}
/* Handle a key press in the hardware property. */
static void hw_key(App *a, SDL_Event *e, unsigned limit) {
  SDL_Keycode k = e->key.key;
  bool ctrl = e->key.mod & SDL_KMOD_CTRL;
  size_t len = strlen(a->input);
  if (ctrl && k == SDLK_A) {
    a->replace_text = true;
    a->caret = len;
  } else if (ctrl && k == SDLK_C && a->replace_text)
    SDL_SetClipboardText(a->input);
  else if (ctrl && k == SDLK_V) {
    char *v = SDL_GetClipboardText();
    if (v) {
      hw_insert(a, v, limit);
      SDL_free(v);
    }
  } else if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_HOME ||
             k == SDLK_END) {
    if (k == SDLK_HOME)
      a->caret = 0;
    else if (k == SDLK_END)
      a->caret = len;
    else if (k == SDLK_LEFT && a->caret)
      a->caret--;
    else if (k == SDLK_RIGHT && a->caret < len)
      a->caret++;
    a->replace_text = false;
  } else if (k == SDLK_BACKSPACE || k == SDLK_DELETE) {
    if (a->replace_text) {
      a->input[0] = 0;
      a->caret = 0;
    } else if (k == SDLK_BACKSPACE && a->caret) {
      memmove(a->input + a->caret - 1, a->input + a->caret, len - a->caret + 1);
      a->caret--;
    } else if (k == SDLK_DELETE && a->caret < len)
      memmove(a->input + a->caret, a->input + a->caret + 1, len - a->caret);
    a->replace_text = false;
  }
}
/* Calculate the bounds of the hardware property dialog. */
static void hw_box(App *a, float x, float y, float w, unsigned field) {
  child_control(a, x, y, w, 28, true);
  bool active = a->hw_field == field;
  const char *v = active ? a->input : a->hw_text[field];
  fill(a, x, y, w, 28, 15, 24, 34);
  border(a, x, y, w, 28, active ? 69 : 80, active ? 192 : 104,
         active ? 167 : 126);
  size_t chars = (size_t)fmaxf(1, (w - 16) / 8),
         start = active && a->caret > chars ? a->caret - chars : 0;
  char b[160];
  snprintf(b, sizeof b, "%.*s", (int)fminf(chars, 150), v + start);
  if (active && a->replace_text)
    fill(a, x + 6, y + 4, 8 * (float)strlen(b), 20, 42, 91, 109);
  text(a, x + 8, y + 8, b);
  if (active && (SDL_GetTicks() / 500) % 2 == 0) {
    float cx = x + 8 + 8 * (float)(a->caret - start);
    color(a, 213, 224, 238);
    SDL_RenderLine(a->renderer, cx, y + 4, cx, y + 24);
  }
}
/* Parse the numeric text used for the hardware property. */
static bool hw_number(const char *s, double *v) {
  char *end;
  *v = strtod(s, &end);
  return *s && !*end && isfinite(*v);
}
/* Validate and apply hardware settings. */
static void hardware_apply(App *a) {
  EdNode *n = &a->doc.node[a->selected];
  hw_focus(a, a->hw_field);
  double v, lo;
  bool valid = n->type == CD_INDUCTOR
                   ? ed_parse_value(n->type, a->hw_text[0], &v)
                   : hw_number(a->hw_text[0], &v);
  if (!valid ||
      (n->type == CD_BATTERY ? (v < 1 || v > 9) : (v <= 0 || v > 1e9))) {
    strcpy(a->hw_message, n->type == CD_INDUCTOR
                              ? "Use 1 nH to 1000 H (H, mH, uH, nH)."
                          : n->type == CD_BATTERY
                              ? "Battery voltage must be 1 to 9 V."
                              : "Crystal frequency must be >0 and <=1 GHz.");
    return;
  }
  cd_crystal_model model=n->crystal;
  if(n->type==CD_CRYSTAL){double cm,c0,cl;
    if(!hw_number(a->hw_text[1],&lo)||!hw_number(a->hw_text[2],&cm)||!hw_number(a->hw_text[3],&c0)||!hw_number(a->hw_text[4],&cl)){
      strcpy(a->hw_message,"Enter numeric Rm, Cm, C0 and CL values.");return;}
    model=(cd_crystal_model){lo,cm*1e-15,c0*1e-12,cl*1e-12};
    if(!cd_crystal_valid(&model)||1/(model.rm*model.cm*6.283185307179586*cd_crystal_series_hz(v,&model))<10){strcpy(a->hw_message,"Use positive physical parameters with Q >= 10; CL may be zero.");return;}
  }
  EdDocument before = a->doc;
  n->rate = v;
  if (n->type == CD_CRYSTAL) {
    n->crystal=model;
  }
  if (commit(a, &before)) {
    a->modal = 0;
    SDL_StopTextInput(a->window);
    notice(a, "Component settings applied");
  }
}
/* Handle input for the hardware view. */
static bool hardware_event(App *a, SDL_Event *e) {
  if (a->modal != 19 && a->modal != 20)
    return false;
  float w = fminf(660, WIDTH - 24), h = a->modal == 19 ? (a->doc.node[a->selected].type==CD_CRYSTAL?400:300) : 430,
        x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE) {
      a->modal = 0;
      SDL_StopTextInput(a->window);
    } else if (a->modal == 20 && e->key.key == SDLK_RETURN)
      a->modal = 0;
    else if (a->modal == 19) {
      if (e->key.key == SDLK_RETURN)
        hardware_apply(a);
      else if (e->key.key == SDLK_TAB)
        hw_focus(a, (a->hw_field + 1) %
                        (a->doc.node[a->selected].type == CD_CRYSTAL ? 5 : 1));
      else
        hw_key(a, e, 24);
    }
  } else if (e->type == SDL_EVENT_TEXT_INPUT && a->modal == 19)
    hw_insert(a, e->text.text, 24);
  else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
           e->button.button == SDL_BUTTON_LEFT) {
    if (a->modal == 19) {
      unsigned count = a->doc.node[a->selected].type == CD_CRYSTAL ? 5 : 1;
      for (unsigned f = 0; f < count; f++)
        if (inside(e->button.x, e->button.y, x + 280, y + 56 + 44 * f, 240, 28))
          hw_focus(a, f);
      if (inside(e->button.x, e->button.y, x + 16, y + h - 60, 120, 28))
        hardware_apply(a);
      if (inside(e->button.x, e->button.y, x + 152, y + h - 60, 120, 28)) {
        a->modal = 0;
        SDL_StopTextInput(a->window);
      }
    } else if (inside(e->button.x, e->button.y, x + 16, y + h - 52, 120, 28))
      a->modal = 0;
  }
  return e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
         e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
         e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_WHEEL;
}
/* Draw the hardware window. */
static void draw_hardware_window(App *a) {
  bool config = a->modal == 19;
  float w = fminf(660, WIDTH - 24), h = config ? (a->doc.node[a->selected].type==CD_CRYSTAL?400:300) : 430, x = (WIDTH - w) / 2,
        y = (HEIGHT - h) / 2;
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  if (config) {
    bool battery = a->doc.node[a->selected].type == CD_BATTERY,
         inductor = a->doc.node[a->selected].type == CD_INDUCTOR;
    text(a, x + 16, y + 20,
         inductor  ? "INDUCTOR"
         : battery ? "BATTERY"
                   : "CRYSTAL");
    const char *labels[] = {inductor  ? "Inductance (H/mH/uH/nH)"
                            : battery ? "Voltage (V, 1-9)"
                                      : "Frequency (Hz)",
                            "Motional resistance Rm (ohm)", "Motional capacitance Cm (fF)", "Shunt capacitance C0 (pF)", "Rated load CL (pF)"};
    for (unsigned f = 0; f < (battery || inductor ? 1u : 5u); f++) {
      text(a, x + 16, y + 64 + 44 * f, labels[f]);
      hw_box(a, x + 280, y + 56 + 44 * f, 240, f);
    }
    text(a, x + 16, y + (battery||inductor?200:292),
         inductor ? "Ideal inductor: zero winding resistance; initial current "
                    "is zero."
         : battery
             ? "Battery remains connected when simulation is stopped."
             : "Passive resonator: needs an oscillator circuit; enter datasheet values.");
    button(a, x + 16, y + h - 60, 120, "Apply", false);
    button(a, x + 152, y + h - 60, 120, "Cancel", false);
    text(a, x + 16, y + h - 20, a->hw_message);
  } else {
    text(a, x + 16, y + 20, "MCP7940N - RTCC / 64-byte SRAM");
    unsigned char r[96];
    memset(r, 0, sizeof r);
    cd_eeprom_read_memory(a->runtime, a->selected, 0, r, 96);
    bool osc = false, backup = false;
    cd_rtcc_info(a->runtime, a->selected, &osc, &backup);
    char b[160];
    unsigned hour = rtc_hour(r[2]);
    snprintf(b, sizeof b, "20%02u-%02u-%02u %02u:%02u:%02u  weekday %u",
             rtc_dec(r[6]), rtc_dec(r[5] & 31), rtc_dec(r[4]), hour,
             rtc_dec(r[1]), rtc_dec(r[0] & 127), r[3] & 7);
    text(a, x + 16, y + 56, b);
    snprintf(b, sizeof b, "Oscillator: %s   %s   VBATEN: %s",
             osc ? "crystal/clock valid"
                 : "not oscillating / starting up",
             backup ? "BACKUP" : "MAIN", r[3] & 8 ? "ON" : "OFF");
    text(a, x + 16, y + 84, b);
    text(a, x + 16, y + 116, "Registers 00-1F and SRAM 20-5F (hex)");
    for (unsigned row = 0; row < 6; row++) {
      int off = snprintf(b, sizeof b, "%02X: ", row * 16);
      for (unsigned col = 0; col < 16; col++)
        off += snprintf(b + off, sizeof b - (size_t)off, "%02X ",
                        r[row * 16 + col]);
      text(a, x + 16, y + 148 + 28 * row, b);
    }
    text(a, x + 16, y + 332,
         "Use the wired I2C utility to read/write registers and time.");
    button(a, x + 16, y + h - 52, 120, "Close", false);
  }
}
