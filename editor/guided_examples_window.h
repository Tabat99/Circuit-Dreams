/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Guided example picker and document-open workflow. */

/* Calculate how many examples fit on the current dialog page. */
static int examples_rows(const App *a) {
  int rows = (int)((fminf(440, HEIGHT - 24) - 164) / 48);
  return rows < 1 ? 1 : rows > 5 ? 5 : rows;
}
/* Open the examples dialog. */
static void examples_open(App *a) {
  a->example_page = 0;
  a->modal = 25;
  a->file_menu = a->file_export_menu = false;
}
/* Load the requested examples. */
static void examples_load(App *a, unsigned lesson) {
  a->example_pending = lesson;
  if (!confirm_discard(a, 3))
    return;
  EdDocument *next = malloc(sizeof *next), *before = malloc(sizeof *before);
  char error[256] = "Out of memory";
  if (!next || !before || !ed_guided_build(lesson, next, error, sizeof error)) {
    free(next);
    free(before);
    notice(a, error);
    return;
  }
  if (!ed_ref_repair(next,ED_REF_FILL|ED_REF_DEDUP,error,sizeof error)) {
    free(next);free(before);notice(a,error);return;
  }
  *before = a->doc;
  bool powered_off = a->depowered;
  wire_abort(a);
  a->doc = *next;
  a->depowered = true;
  if (!rebuild(a)) {
    a->doc = *before;
    a->depowered = powered_off;
    free(next);
    free(before);
    return;
  }
  free(next);
  free(before);
  recovery_clear(a);
  a->recovered = false;
  a->saved = a->doc;
  a->path[0] = 0;
  a->undos = a->redos = 0;
  a->selected = a->source = a->tool = -1;
  a->wire_tool = false;
  a->modal = 0;
  fit(a);
  notice(a, "Guided example ready, unpowered. Read its notes, then click Run. "
            "Save As keeps a copy.");
  designators_review_open(a);
}
/* Handle input for the examples view. */
static bool examples_event(App *a, SDL_Event *e) {
  if (a->modal != 25)
    return false;
  float w = fminf(720, WIDTH - 24), h = fminf(440, HEIGHT - 24);
  float x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  int rows = examples_rows(a);
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE)
      a->modal = 0;
    else if (e->key.key == SDLK_PAGEDOWN || e->key.key == SDLK_RIGHT)
      a->example_page++;
    else if (e->key.key == SDLK_PAGEUP || e->key.key == SDLK_LEFT)
      a->example_page--;
  } else if (e->type == SDL_EVENT_MOUSE_WHEEL)
    a->example_page -= (int)e->wheel.y;
  else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
           e->button.button == SDL_BUTTON_LEFT) {
    for (unsigned i = 0;
         i < (unsigned)rows &&
         (unsigned)(a->example_page * rows) + i < ed_guided_count();
         i++)
      if (inside(e->button.x, e->button.y, x + 20, y + 100 + i * 48, w - 40,
                 36)) {
        examples_load(a, (unsigned)a->example_page * (unsigned)rows + i);
        return true;
      }
    if (inside(e->button.x, e->button.y, x + 20, y + h - 48, 100, 28))
      a->example_page--;
    else if (inside(e->button.x, e->button.y, x + 132, y + h - 48, 100, 28))
      a->example_page++;
    else if (inside(e->button.x, e->button.y, x + w - 140, y + h - 48, 120, 28))
      a->modal = 0;
  }
  if (a->example_page < 0)
    a->example_page = 0;
  int last=ed_guided_count()?(int)((ed_guided_count()-1)/(unsigned)rows):0;
  if(a->example_page>last) a->example_page=last;
  return true;
}
/* Draw the examples window. */
static void draw_examples_window(App *a) {
  float w = fminf(720, WIDTH - 24), h = fminf(440, HEIGHT - 24);
  float x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  int rows = examples_rows(a);
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 20, y + 24, "GUIDED EXAMPLES");
  text(a, x + 20, y + 52,
       "Choose a lesson. Read the notes on its canvas, then click Run.");
  text(a, x + 20, y + 76,
       "Examples open unpowered. Save As creates your own design file.");
  for (unsigned i = 0; i < (unsigned)rows &&
                       (unsigned)(a->example_page * rows) + i < ed_guided_count();
       i++)
    button(a, x + 20, y + 100 + i * 48, w - 40,
           ed_guided_title((unsigned)a->example_page * (unsigned)rows + i),
           false);
  button(a, x + 20, y + h - 48, 100, "Previous", false);
  button(a, x + 132, y + h - 48, 100, "Next", false);
  char page[40];
  snprintf(page, sizeof page, "Page %d / %d", a->example_page + 1,
           (int)((ed_guided_count() + (unsigned)rows - 1) / (unsigned)rows));
  text(a, x + 248, y + h - 38, page);
  button(a, x + w - 140, y + h - 48, 120, "Close", false);
}
