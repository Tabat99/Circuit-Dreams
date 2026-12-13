/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* I2C transfer controls and bus log inspection. */

/* Calculate the bounds of the utility. */
static void utility_bounds(App *a, float *x, float *y, float *w, float *h) {
  *w = fminf(900, WIDTH - 24);
  *h = fminf(650, HEIGHT - 24);
  *x = (WIDTH - *w) / 2;
  *y = (HEIGHT - *h) / 2;
}
/* Open the utility dialog. */
static void utility_open(App *a) {
  a->modal = 21;
  a->utility_mode = 0;
  a->hw_field = 0;
  a->utility_log = false;
  a->utility_time_result = false;
  a->utility_scroll = -1;
  a->hw_message[0] = 0;
  const char *defaults[] = {"50",
                            "00000",
                            "16",
                            "100000",
                            "text:Hello world!",
                            "2026-01-01 00:00:00"};
  for (unsigned i = 0; i < 6; i++)
    strcpy(a->hw_text[i], defaults[i]);
  strcpy(a->input, a->hw_text[0]);
  a->caret = strlen(a->input);
  a->replace_text = true;
  SDL_StartTextInput(a->window);
}
/* Decode a hexadecimal digit in an I2C field. */
static bool utility_hex(const char *s, unsigned *out) {
  char *end;
  unsigned long v = strtoul(s, &end, 16);
  if (!*s || *end || v > 0x1ffff)
    return false;
  *out = (unsigned)v;
  return true;
}
/* Decode the requested I2C transfer bytes from the input field. */
static bool utility_data(const char *s, unsigned char *bytes, unsigned *count) {
  *count = 0;
  if (!strncmp(s, "text:", 5)) {
    s += 5;
    size_t len = strlen(s);
    if (!len || len > 512)
      return false;
    memcpy(bytes, s, len);
    *count = len;
    return true;
  }
  while (*s) {
    while (*s == ' ' || *s == ',' || *s == '\t')
      s++;
    if (!*s)
      break;
    char *end;
    unsigned long v = strtoul(s, &end, 16);
    if (end == s || v > 255 ||
        (*end && *end != ' ' && *end != ',' && *end != '\t') || *count == 512)
      return false;
    bytes[(*count)++] = (unsigned char)v;
    s = end;
  }
  return *count > 0;
}
/* Validate the I2C form and start the requested transfer. */
static void utility_transfer(App *a, unsigned action) {
  hw_focus(a, a->hw_field);
  unsigned dev, address, count;
  double hz;
  if (!utility_hex(a->hw_text[0], &dev) || dev > 127 ||
      !utility_hex(a->hw_text[1], &address) || !hw_number(a->hw_text[3], &hz) ||
      hz < 1 || hz > 1e6) {
    strcpy(a->hw_message,
           "Check 7-bit slave address, memory address and bus frequency.");
    return;
  }
  double length;
  if (!hw_number(a->hw_text[2], &length) || length < 1 || length > 512 ||
      length != floor(length)) {
    strcpy(a->hw_message, "Read length must be 1-512 bytes.");
    return;
  }
  count = (unsigned)length;
  unsigned width = a->utility_mode == 0 ? 2 : a->utility_mode == 1 ? 1 : 0;
  unsigned char bytes[512] = {0};
  bool read = action == 0 || action == 2;
  if (action == 1 && !utility_data(a->hw_text[4], bytes, &count)) {
    strcpy(a->hw_message,
           "Enter hex bytes separated by spaces, or text:your message.");
    return;
  }
  if (action >= 2) {
    dev = 0x6f;
    address = 0;
    width = 1;
    count = 7;
    if (action == 3) {
      unsigned y, m, d, h, mi, se;
      char tail;
      if (sscanf(a->hw_text[5], "%u-%u-%u %u:%u:%u%c", &y, &m, &d, &h, &mi, &se,
                 &tail) != 6 ||
          y < 2000 || y > 2099 || m < 1 || m > 12 || d < 1 ||
          d > rtc_month_days(m, y) || h > 23 || mi > 59 || se > 59) {
        strcpy(a->hw_message,
               "Date/time must be YYYY-MM-DD HH:MM:SS (2000-2099).");
        return;
      }
      /* User-visible weekdays use ISO Monday=1; device itself leaves mapping to
       * software. */
      unsigned yy = y, mm = m;
      if (mm < 3) {
        mm += 12;
        yy--;
      }
      unsigned dow =
          (d + (13 * (mm + 1)) / 5 + yy + yy / 4 - yy / 100 + yy / 400) % 7;
      unsigned weekday = ((dow + 5) % 7) + 1;
      bytes[0] = 128 | rtc_bcd(se);
      bytes[1] = rtc_bcd(mi);
      bytes[2] = rtc_bcd(h);
      bytes[3] = 8 | weekday;
      bytes[4] = rtc_bcd(d);
      bytes[5] = rtc_bcd(m);
      bytes[6] = rtc_bcd(y % 100);
    }
  }
  if (!power_up(a)) {
    strcpy(a->hw_message, "Cannot power circuit");
    return;
  }
  if (!cd_i2c_transfer(a->runtime, a->selected, dev, address, width, bytes,
                       count, read, hz, a->utility_log)) {
    snprintf(a->hw_message, sizeof a->hw_message, "%s", cd_error(a->runtime));
    return;
  }
  if (action >= 2) {
    a->utility_mode = 1;
    strcpy(a->hw_text[0], "6F");
    strcpy(a->hw_text[1], "00000");
    strcpy(a->hw_text[2], "7");
    strcpy(a->input, a->hw_text[a->hw_field]);
    a->caret = strlen(a->input);
    a->replace_text = true;
  }
  a->utility_time_result = action == 2;
  a->running = true;
  a->utility_scroll = -1;
  strcpy(a->hw_message,
         action == 3
             ? "Setting time: ST and battery backup enabled through I2C."
             : "Transfer started through the simulated wires.");
}
/* Copy the simulated I2C signal log to the clipboard. */
static void utility_log_copy(App *a) {
  unsigned count = cd_i2c_log_count(a->runtime, a->selected, NULL);
  size_t cap = (size_t)count * 120 + 128;
  char *out = malloc(cap);
  if (!out)
    return;
  size_t used = 0;
  for (unsigned i = 0; i < count; i++) {
    cd_i2c_log_entry e;
    cd_i2c_log_get(a->runtime, a->selected, i, &e);
    used += (size_t)snprintf(out + used, cap - used, "%.9f s  %s %s by %s\n",
                             e.seconds, e.line ? "SDA" : "SCL",
                             e.state == 0   ? "pulled LOW"
                             : e.state == 1 ? "HIGH"
                                            : "released",
                             e.owner == 0   ? "MASTER"
                             : e.owner == 1 ? "SLAVE/external"
                                            : "pull-up");
  }
  out[used] = 0;
  SDL_SetClipboardText(out);
  free(out);
  strcpy(a->hw_message, "Signal log copied to clipboard.");
}
/* Return the display width of the utility field. */
static float utility_field_width(unsigned field, float window) {
  static const float widths[] = {80, 112, 80, 112, 0, 224};
  return field == 4 ? window - 224 : fminf(widths[field], window - 224);
}
/* Handle edits to the selected I2C transfer field. */
static void utility_edit(App *a, SDL_Event *e) {
  static const unsigned limits[] = {4, 7, 3, 9, 1024, 19};
  char before[1100];
  snprintf(before, sizeof before, "%.1099s", a->input);
  size_t caret = a->caret;
  bool replace = a->replace_text;
  if (e->type == SDL_EVENT_TEXT_INPUT)
    hw_insert(a, e->text.text, limits[a->hw_field]);
  else
    hw_key(a, e, limits[a->hw_field]);
  const char *p = a->input;
  bool valid = true;
  unsigned dots = 0;
  if (a->hw_field < 2) {
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
      p += 2;
    for (; *p; p++)
      valid &= (*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') ||
               (*p >= 'A' && *p <= 'F');
  } else if (a->hw_field == 2 || a->hw_field == 3) {
    for (; *p; p++) {
      if (*p == '.' && a->hw_field == 3) {
        if (++dots > 1)
          valid = false;
      } else if (*p < '0' || *p > '9')
        valid = false;
    }
  } else if (a->hw_field == 5)
    for (; *p; p++)
      valid &= (*p >= '0' && *p <= '9') || *p == '-' || *p == ':' || *p == ' ';
  if (!valid) {
    strcpy(a->input, before);
    a->caret = caret;
    a->replace_text = replace;
    strcpy(a->hw_message, "Invalid character for this field.");
  }
}
/* Handle input for the utility view. */
static bool utility_event(App *a, SDL_Event *e) {
  if (a->modal != 21)
    return false;
  float x, y, w, h;
  utility_bounds(a, &x, &y, &w, &h);
  if (e->type == SDL_EVENT_TEXT_INPUT)
    utility_edit(a, e);
  else if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE) {
      a->modal = 0;
      SDL_StopTextInput(a->window);
    } else if (e->key.key == SDLK_TAB)
      hw_focus(a, (a->hw_field + 1) % 6);
    else if (e->key.key == SDLK_RETURN)
      utility_transfer(a, 0);
    else
      utility_edit(a, e);
  } else if (e->type == SDL_EVENT_MOUSE_WHEEL) {
    unsigned count = cd_i2c_log_count(a->runtime, a->selected, NULL);
    if (a->utility_scroll < 0)
      a->utility_scroll = (int)count - 1;
    a->utility_scroll = (int)fmaxf(
        0, fminf((float)count - 1, a->utility_scroll - e->wheel.y * 3));
  } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
             e->button.button == SDL_BUTTON_LEFT) {
    float px = e->button.x, py = e->button.y;
    for (unsigned f = 0; f < 6; f++)
      if (inside(px, py, x + 208, y + 88 + 36 * f, utility_field_width(f, w),
                 28))
        hw_focus(a, f);
    for (unsigned mode = 0; mode < 3; mode++)
      if (inside(px, py, x + 16 + 180 * mode, y + 44, 168, 28)) {
        hw_focus(a, a->hw_field);
        a->utility_mode = mode;
        strcpy(a->hw_text[0], mode == 1 ? "6F" : "50");
        strcpy(a->hw_text[1], "00000");
        strcpy(a->input, a->hw_text[a->hw_field]);
        a->caret = strlen(a->input);
        a->replace_text = true;
      }
    for (unsigned action = 0; action < 4; action++)
      if (inside(px, py, x + 16 + 120 * action, y + 312, 112, 28))
        utility_transfer(a, action);
    if (inside(px, py, x + 504, y + 312, 112, 28))
      cd_i2c_cancel(a->runtime, a->selected);
    if (inside(px, py, x + w - 120, y + 312, 104, 28)) {
      a->modal = 0;
      SDL_StopTextInput(a->window);
    }
    if (inside(px, py, x + 16, y + 444, 180, 28))
      a->utility_log = !a->utility_log;
    if (inside(px, py, x + 208, y + 444, 144, 28))
      utility_log_copy(a);
    if (inside(px, py, x + 368, y + 444, 112, 28)) {
      unsigned char data[512];
      unsigned count = 512;
      char out[1537];
      size_t used = 0;
      cd_i2c_result(a->runtime, a->selected, NULL, NULL, data, &count, NULL, 0);
      for (unsigned j = 0; j < count; j++)
        used += (size_t)snprintf(out + used, sizeof out - used, "%02X%s",
                                 data[j], j + 1 < count ? " " : "");
      out[used] = 0;
      SDL_SetClipboardText(out);
      strcpy(a->hw_message, "All transfer bytes copied to clipboard.");
    }
  }
  return e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
         e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
         e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_WHEEL;
}
/* Draw the utility window. */
static void draw_utility_window(App *a) {
  float x, y, w, h;
  utility_bounds(a, &x, &y, &w, &h);
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 16, y + 20,
       "I2C UTILITY - external SDA and SCL pull-up resistors required");
  const char *modes[] = {"EEPROM 1026", "RTCC / SRAM", "Raw bytes"};
  for (unsigned i = 0; i < 3; i++)
    button(a, x + 16 + 180 * i, y + 44, 168, modes[i], a->utility_mode == i);
  const char *labels[] = {"7-bit slave (hex)",   "Memory address (hex)",
                          "Read length (bytes)", "Bus frequency (Hz)",
                          "Write bytes / text:", "Date/time to set"};
  for (unsigned f = 0; f < 6; f++) {
    text(a, x + 16, y + 96 + 36 * f, labels[f]);
    hw_box(a, x + 208, y + 88 + 36 * f, utility_field_width(f, w), f);
  }
  const char *actions[] = {"Read bytes", "Write bytes", "Read time",
                           "Set time"};
  for (unsigned i = 0; i < 4; i++)
    button(a, x + 16 + 120 * i, y + 312, 112, actions[i], false);
  button(a, x + 504, y + 312, 112, "Cancel bus", false);
  button(a, x + w - 120, y + 312, 104, "Close", false);
  bool busy = false, failed = false;
  char status[128];
  unsigned char bytes[512];
  unsigned count = 512;
  cd_i2c_result(a->runtime, a->selected, &busy, &failed, bytes, &count, status,
                sizeof status);
  text(a, x + 16, y + 356, *status ? status : "Idle");
  text(a, x + 16, y + 378, a->hw_message);
  char b[180];
  int off = snprintf(b, sizeof b, "Data: ");
  for (unsigned j = 0; j < count && j < 24; j++)
    off += snprintf(b + off, sizeof b - (size_t)off, "%02X ", bytes[j]);
  text(a, x + 16, y + 404, b);
  if (a->utility_time_result && count == 7 && !busy && !failed) {
    snprintf(b, sizeof b, "Time: 20%02u-%02u-%02u %02u:%02u:%02u",
             rtc_dec(bytes[6]), rtc_dec(bytes[5] & 31), rtc_dec(bytes[4]),
             rtc_hour(bytes[2]), rtc_dec(bytes[1]), rtc_dec(bytes[0] & 127));
    text(a, x + 16, y + 426, b);
  }
  button(a, x + 16, y + 444, 180,
         a->utility_log ? "Log signals: ON" : "Log signals: OFF",
         a->utility_log);
  button(a, x + 208, y + 444, 144, "Copy full log", false);
  button(a, x + 368, y + 444, 112, "Copy data", false);
  bool truncated = false;
  unsigned total = cd_i2c_log_count(a->runtime, a->selected, &truncated);
  unsigned lines = (unsigned)fmaxf(1, (h - 510) / 18),
           end = a->utility_scroll < 0
                     ? total
                     : (unsigned)fminf(total, a->utility_scroll + 1),
           start = end > lines ? end - lines : 0;
  for (unsigned i = start; i < end; i++) {
    cd_i2c_log_entry e;
    cd_i2c_log_get(a->runtime, a->selected, i, &e);
    snprintf(b, sizeof b, "%12.3f us  %s %s by %s", e.seconds * 1e6,
             e.line ? "SDA" : "SCL",
             e.state == 0   ? "pulled LOW"
             : e.state == 1 ? "HIGH"
                            : "released",
             e.owner == 0   ? "MASTER"
             : e.owner == 1 ? "SLAVE/external"
                            : "pull-up");
    text(a, x + 16, y + 480 + 18 * (i - start), b);
  }
  text(a, x + 16, y + h - 18,
       truncated ? "Log limit reached (8192 events). Scroll to inspect; Copy "
                   "retains all captured events."
                 : "Scroll: signal log. Times use simulation seconds. EEPROM "
                   "page writes wait 5 ms.");
}
