/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Multiline note editor, included by main.c after the shared note dialog. */
static void block_box(App *a, float *x, float *y, float *w, float *h) {
  *w = fminf(840, WIDTH - 24);
  *h = fminf(580, HEIGHT - 24);
  *x = (WIDTH - *w) / 2;
  *y = (HEIGHT - *h) / 2;
}
/* Return the rectangle used by a note text size control. */
static float block_size_button(App *a, unsigned index, float *width) {
  float x, y, w, h;
  block_box(a, &x, &y, &w, &h);
  *width = fminf(108, (w - 174) / 4);
  return x + 144 + (float)index * (*width + 6);
}
/* Calculate placement for the multiline note. */
static size_t block_layout(App *a, EdTextRow *rows, size_t *visible) {
  float x, y, w, h;
  block_box(a, &x, &y, &w, &h);
  *visible = (size_t)fmaxf(1, floorf((h - 198) / 18));
  return nt_wrap(a->block_text, (size_t)fmaxf(1, floorf((w - 68) / 8)), rows,
                 ED_NOTE_TEXT + 1);
}
/* Get the wrapped text row at the requested index. */
static size_t block_row(App *a, const EdTextRow *rows, size_t count) {
  size_t row = nt_row(rows, count, a->caret);
  if (a->block_affinity && row && a->caret == rows[row].start &&
      rows[row - 1].end == a->caret)
    row--;
  return row;
}
/* Scroll the note editor until the caret is visible. */
static void block_reveal(App *a) {
  EdTextRow rows[ED_NOTE_TEXT + 1];
  size_t visible, count = block_layout(a, rows, &visible);
  size_t row = block_row(a, rows, count);
  if (row < a->block_scroll)
    a->block_scroll = row;
  if (row >= a->block_scroll + visible)
    a->block_scroll = row - visible + 1;
}
/* Save note text and selection before an undoable edit. */
static void block_checkpoint(App *a) {
  if (a->block_undos == 16) {
    memmove(a->block_undo, a->block_undo + 1, 15 * sizeof a->block_undo[0]);
    a->block_undos--;
  }
  unsigned i = a->block_undos++;
  strcpy(a->block_undo[i].text, a->block_text);
  a->block_undo[i].caret = a->caret;
  a->block_undo[i].anchor = a->block_anchor;
  a->block_redos = 0;
}
/* Restore text and selection from the multiline note's undo or redo history. */
static void block_history(App *a, bool redo) {
  unsigned *count = redo ? &a->block_redos : &a->block_undos;
  unsigned *other = redo ? &a->block_undos : &a->block_redos;
  if (!*count)
    return;
  if (*other == 16) {
    if (redo)
      memmove(a->block_undo, a->block_undo + 1, 15 * sizeof a->block_undo[0]);
    else
      memmove(a->block_redo, a->block_redo + 1, 15 * sizeof a->block_redo[0]);
    (*other)--;
  }
  if (redo) {
    strcpy(a->block_undo[*other].text, a->block_text);
    a->block_undo[*other].caret = a->caret;
    a->block_undo[*other].anchor = a->block_anchor;
    strcpy(a->block_text, a->block_redo[*count - 1].text);
    a->caret = a->block_redo[*count - 1].caret;
    a->block_anchor = a->block_redo[*count - 1].anchor;
  } else {
    strcpy(a->block_redo[*other].text, a->block_text);
    a->block_redo[*other].caret = a->caret;
    a->block_redo[*other].anchor = a->block_anchor;
    strcpy(a->block_text, a->block_undo[*count - 1].text);
    a->caret = a->block_undo[*count - 1].caret;
    a->block_anchor = a->block_undo[*count - 1].anchor;
  }
  (*other)++;
  (*count)--;
  block_reveal(a);
}
/* Show the multiline note's maximum UTF-8 size in the status area. */
static void block_limit(App *a) {
  char message[96];snprintf(message,sizeof message,"Note limit: %u UTF-8 bytes",(unsigned)ED_NOTE_TEXT);notice(a,message);
}
/* Insert validated text into the multiline note. */
static void block_insert(App *a, const char *value) {
  size_t old;
  if(!nt_text_length(a->block_text,sizeof a->block_text,true,&old)) {
    notice(a,"Invalid or oversized note text");return;
  }
  size_t lo=a->caret<a->block_anchor?a->caret:a->block_anchor;
  size_t hi=a->caret>a->block_anchor?a->caret:a->block_anchor;
  if(hi>old||!nt_boundary(a->block_text,lo)||!nt_boundary(a->block_text,hi)) {
    notice(a,"Invalid note selection");return;
  }
  char clean[ED_NOTE_TEXT+1];size_t length=0,input_length=strlen(value);
  for(size_t i=0;i<input_length;) {
    unsigned ch=(unsigned char)value[i];
    if(ch=='\r') {
      if(i+1<input_length&&value[i+1]=='\n'){i++;continue;}
      if(length==ED_NOTE_TEXT){block_limit(a);return;}clean[length++]='\n';i++;continue;
    }
    if(ch=='\t') {
      if(ED_NOTE_TEXT-length<4){block_limit(a);return;}
      memcpy(clean+length,"    ",4);length+=4;i++;continue;
    }
    if((ch<32&&ch!='\n')||ch==127){i++;continue;}
    size_t bytes=nt_utf8_size(value+i,input_length-i);
    if(!bytes){notice(a,"Invalid UTF-8 note text");return;}
    if(bytes>ED_NOTE_TEXT-length){block_limit(a);return;}
    memcpy(clean+length,value+i,bytes);length+=bytes;i+=bytes;
  }
  clean[length]=0;
  if(length>ED_NOTE_TEXT-(old-(hi-lo))){block_limit(a);return;}
  if(!length&&hi==lo)return;
  block_checkpoint(a);
  memmove(a->block_text+lo+length,a->block_text+hi,old-hi+1);
  memcpy(a->block_text+lo,clean,length);
  a->block_affinity=false;a->caret=a->block_anchor=lo+length;block_reveal(a);
}
/* Find the multiline note at the supplied pointer position. */
static size_t block_hit(App *a, float px, float py) {
  float x, y, w, h;
  block_box(a, &x, &y, &w, &h);
  EdTextRow rows[ED_NOTE_TEXT + 1];
  size_t visible, count = block_layout(a, rows, &visible);
  int row = (int)floorf((py - y - 120) / 18) + (int)a->block_scroll;
  if (row < 0)
    row = 0;
  if (row >= (int)count)
    row = (int)count - 1;
  int col = (int)floorf((px - x - 34 + 4) / 8);
  if (col < 0)
    col = 0;
  size_t p = rows[row].start;
  while (col-- && p < rows[row].end)
    p = nt_next(a->block_text, p);
  a->block_affinity = p == rows[row].end;
  return p;
}
/* Handle input for the multiline note view. */
static bool block_event(App *a, SDL_Event *e) {
  if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST)
    a->block_drag = false;
  if (e->type == SDL_EVENT_TEXT_INPUT)
    block_insert(a, e->text.text);
  if (e->type == SDL_EVENT_KEY_DOWN) {
    SDL_Keycode k = e->key.key;
    bool ctrl = (e->key.mod & SDL_KMOD_CTRL) != 0,
         shift = (e->key.mod & SDL_KMOD_SHIFT) != 0;
    size_t len = strlen(a->block_text),
           lo = a->caret < a->block_anchor ? a->caret : a->block_anchor,
           hi = a->caret > a->block_anchor ? a->caret : a->block_anchor;
    if (k == SDLK_ESCAPE) {
      a->modal = 0;
      a->block_drag = false;
      SDL_StopTextInput(a->window);
    } else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && ctrl)
      note_apply(a);
    else if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
      block_insert(a, "\n");
    else if (ctrl && k == SDLK_TAB)
      block_insert(a, "    ");
    else if (ctrl && k == SDLK_A) {
      a->block_anchor = 0;
      a->caret = len;
      block_reveal(a);
    } else if (ctrl && (k == SDLK_C || k == SDLK_X)) {
      if (hi > lo) {
        char copy[ED_NOTE_TEXT + 1];
        memcpy(copy, a->block_text + lo, hi - lo);
        copy[hi - lo] = 0;
        bool copied = SDL_SetClipboardText(copy);
        if (copied && k == SDLK_X)
          block_insert(a, "");
      }
    } else if (ctrl && k == SDLK_V) {
      char *value = SDL_GetClipboardText();
      if (value) {
        block_insert(a, value);
        SDL_free(value);
      }
    } else if (ctrl && (k == SDLK_Z || k == SDLK_Y))
      block_history(a, k == SDLK_Y || shift);
    else if (k == SDLK_BACKSPACE || k == SDLK_DELETE) {
      if (lo == hi)
        a->block_anchor = k == SDLK_BACKSPACE
                              ? nt_prev(a->block_text, a->caret)
                              : nt_next(a->block_text, a->caret);
      block_insert(a, "");
    } else if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_HOME ||
               k == SDLK_END || k == SDLK_UP || k == SDLK_DOWN ||
               k == SDLK_PAGEUP || k == SDLK_PAGEDOWN) {
      EdTextRow rows[ED_NOTE_TEXT + 1];
      size_t visible, count = block_layout(a, rows, &visible),
                      row = block_row(a, rows, count), p = a->caret;
      a->block_affinity = false;
      if (k == SDLK_HOME)
        p = ctrl ? 0 : rows[row].start;
      else if (k == SDLK_END) {
        p = ctrl ? len : rows[row].end;
        a->block_affinity = !ctrl;
      } else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
        if (!shift && lo != hi)
          p = k == SDLK_LEFT ? lo : hi;
        else {
          p = k == SDLK_LEFT ? nt_prev(a->block_text, p)
                             : nt_next(a->block_text, p);
          if (ctrl) {
            if (k == SDLK_LEFT) {
              while (p && a->block_text[p] == ' ')
                p = nt_prev(a->block_text, p);
              while (p && a->block_text[nt_prev(a->block_text, p)] != ' ' &&
                     a->block_text[nt_prev(a->block_text, p)] != '\n')
                p = nt_prev(a->block_text, p);
            } else {
              while (a->block_text[p] && a->block_text[p] != ' ' &&
                     a->block_text[p] != '\n')
                p = nt_next(a->block_text, p);
              while (a->block_text[p] == ' ')
                p = nt_next(a->block_text, p);
            }
          }
        }
      } else {
        size_t col = nt_columns(a->block_text, rows[row].start, a->caret),
               step = (k == SDLK_PAGEUP || k == SDLK_PAGEDOWN) ? visible : 1;
        size_t target = (k == SDLK_UP || k == SDLK_PAGEUP)
                            ? (row > step ? row - step : 0)
                            : (row + step < count ? row + step : count - 1);
        p = rows[target].start;
        a->block_affinity = true;
        while (col-- && p < rows[target].end)
          p = nt_next(a->block_text, p);
      }
      a->caret = p;
      if (!shift)
        a->block_anchor = p;
      block_reveal(a);
    }
  }
  if (e->type == SDL_EVENT_MOUSE_WHEEL) {
    EdTextRow rows[ED_NOTE_TEXT + 1];
    size_t visible, count = block_layout(a, rows, &visible);
    int scroll = (int)a->block_scroll - (int)(e->wheel.y * 3),
        max = count > visible ? (int)(count - visible) : 0;
    if (scroll < 0)
      scroll = 0;
    if (scroll > max)
      scroll = max;
    a->block_scroll = (size_t)scroll;
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
      e->button.button == SDL_BUTTON_LEFT) {
    float x, y, w, h;
    block_box(a, &x, &y, &w, &h);
    if (inside(e->button.x, e->button.y, x + w - 136, y + 12, 112, 28)) {
      a->block_borderless = !a->block_borderless;
      return true;
    }
    for (unsigned align = 0; align < 3; align++)
      if (inside(e->button.x, e->button.y, x + 88 + 90 * (float)align, y + 50,
                 84, 28)) {
        a->block_alignment = align;
        return true;
      }
    for (unsigned size = 0; size < 4; size++) {
      float width, xx = block_size_button(a, size, &width);
      if (inside(e->button.x, e->button.y, xx, y + 18, width, 28)) {
        a->block_size = size;
        return true;
      }
    }
    if (inside(e->button.x, e->button.y, x + 24, y + 110, w - 48, h - 182)) {
      a->caret = block_hit(a, e->button.x, e->button.y);
      if (!(SDL_GetModState() & SDL_KMOD_SHIFT))
        a->block_anchor = a->caret;
      a->block_drag = true;
    } else if (inside(e->button.x, e->button.y, x + 24, y + h - 48, 112, 28))
      note_apply(a);
    else if (inside(e->button.x, e->button.y, x + 152, y + h - 48, 112, 28)) {
      a->modal = 0;
      a->block_drag = false;
      SDL_StopTextInput(a->window);
    }
  }
  if (e->type == SDL_EVENT_MOUSE_MOTION && a->block_drag) {
    a->caret = block_hit(a, e->motion.x, e->motion.y);
    block_reveal(a);
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_UP &&
      e->button.button == SDL_BUTTON_LEFT)
    a->block_drag = false;
  return e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
         e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
         e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_WHEEL;
}
/* Draw the block note. */
static void draw_block_note(App *a) {
  float x, y, w, h;
  block_box(a, &x, &y, &w, &h);
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 24, y + 24, "NOTE SIZE");
  static const char *names[] = {"Normal", "Double", "Triple", "Quadruple"};
  for (unsigned size = 0; size < 4; size++) {
    float width, xx = block_size_button(a, size, &width);
    button(a, xx, y + 18, width, names[size], a->block_size == size);
  }
  text(a, x + 24, y + 60, "Align:");
  static const char *alignments[] = {"Left", "Centre", "Right"};
  for (unsigned align = 0; align < 3; align++)
    button(a, x + 88 + 90 * (float)align, y + 50, 84, alignments[align],
           a->block_alignment == align);
  if (w > 720)
    text(a, x + 380, y + 60, "Enter: new line. Ctrl+Enter: apply.");
  text(a,x+24,y+90,a->doc.node[a->selected].text_overbars
       ? "Canvas: /word or /{phrase} bars text. // shows a slash."
       : "Literal text mode. Enable overbars using PREFS > Text overbars.");
  fill(a, x + 24, y + 110, w - 48, h - 182, 14, 24, 36);
  border(a, x + 24, y + 110, w - 48, h - 182, 69, 192, 167);
  child_control(a, x + 24, y + 110, w - 48, h - 182, true);
  EdTextRow rows[ED_NOTE_TEXT + 1];
  size_t visible, count = block_layout(a, rows, &visible);
  size_t lo = a->caret < a->block_anchor ? a->caret : a->block_anchor,
         hi = a->caret > a->block_anchor ? a->caret : a->block_anchor;
  for (size_t row = a->block_scroll;
       row < count && row < a->block_scroll + visible; row++) {
    float yy = y + 120 + 18 * (float)(row - a->block_scroll);
    size_t start = rows[row].start, end = rows[row].end;
    if (lo < end && hi > start) {
      size_t left = lo > start ? lo : start, right = hi < end ? hi : end;
      fill(a, x + 34 + 8 * (float)nt_columns(a->block_text, start, left),
           yy - 2, 8 * (float)nt_columns(a->block_text, left, right), 18, 39,
           101, 125);
    }
    if (end < hi && a->block_text[end] == '\n' && end >= lo)
      fill(a, x + 34 + 8 * (float)nt_columns(a->block_text, start, end), yy - 2,
           8, 18, 39, 101, 125);
    char line[ED_NOTE_TEXT + 1];
    memcpy(line, a->block_text + start, end - start);
    line[end - start] = 0;
    text(a, x + 34, yy, line);
    size_t caretrow = block_row(a, rows, count);
    if (row == caretrow && (SDL_GetTicks() / 500) % 2 == 0) {
      float xx = x + 34 + 8 * (float)nt_columns(a->block_text, start, a->caret);
      color(a, 240, 240, 240);
      SDL_RenderLine(a->renderer, xx, yy - 2, xx, yy + 14);
    }
  }
  char status[96];
  snprintf(status, sizeof status,
           "%zu / %u bytes   %zu lines   Scroll: mouse wheel",
           strlen(a->block_text), ED_NOTE_TEXT, count);
  text(a, x + 24, y + h - 66, status);
  button(a, x + 24, y + h - 48, 112, "Apply", false);
  button(a, x + 152, y + h - 48, 112, "Cancel", false);
  button(a, x + w - 136, y + 12, 112,
         a->block_borderless ? "Border: Off" : "Border: On",
         !a->block_borderless);
}
