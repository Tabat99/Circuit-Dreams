/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Reversible live component-value preview and deferred editor actions. */
static void event(App *a, SDL_Event *e);
enum { INCREMENT_APPLY, INCREMENT_DISCARD, INCREMENT_KEEP, INCREMENT_CHOICES };

/* Calculate the shared preview prompt bounds. */
static void increment_box(App *a, float *x, float *y, float *w) {
  *w = fminf(656, WIDTH - 24);
  *x = (WIDTH - *w) / 2;
  *y = (HEIGHT - 252) / 2;
}

/* Return the left edge of a prompt action button. */
static float increment_button_x(float x, float w, unsigned choice) {
  return x + 20 + choice * (w - 28) / INCREMENT_CHOICES;
}

/* Give each of the three prompt actions the same width. */
static float increment_button_width(float w) {
  return (w - 28) / INCREMENT_CHOICES - 12;
}

/* End the preview or return to it, replaying the deferred action when appropriate. */
static void increment_decide(App *a, unsigned choice) {
  SDL_Event deferred = a->increment_deferred;
  a->modal = 0;
  if (choice == INCREMENT_KEEP) {
    increment_message(a);
    return;
  }
  if (choice == INCREMENT_APPLY)
    increment_set(a);
  else
    increment_restore(a);
  event(a, &deferred);
  /* A delayed click is a click, never the beginning of an unintended drag. */
  if (deferred.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
    deferred.type = SDL_EVENT_MOUSE_BUTTON_UP;
    event(a, &deferred);
  }
}

/* Handle preview controls and defer actions that would leave an unapplied edit. */
static bool increment_event(App *a, SDL_Event *e) {
  if (a->modal == 14) {
    if (e->type == SDL_EVENT_QUIT) {
      a->increment_deferred = *e;
      return true;
    }
    if (e->type == SDL_EVENT_KEY_DOWN) {
      if (!e->key.repeat) {
        SDL_Keycode key = e->key.key;
        if (key == SDLK_Y)
          increment_decide(a, INCREMENT_DISCARD);
        else if (key == SDLK_ESCAPE)
          increment_decide(a, INCREMENT_KEEP);
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
          increment_decide(a, a->increment_choice);
        else if (key == SDLK_SPACE)
          increment_decide(a, INCREMENT_APPLY);
        else if (key == SDLK_TAB || key == SDLK_LEFT || key == SDLK_RIGHT) {
          bool backwards = key == SDLK_LEFT ||
                           (key == SDLK_TAB && (e->key.mod & SDL_KMOD_SHIFT));
          a->increment_choice = (a->increment_choice + INCREMENT_CHOICES +
                                 (backwards ? -1 : 1)) % INCREMENT_CHOICES;
        }
      }
      return true;
    }
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
      if (e->button.button != SDL_BUTTON_LEFT)
        return true;
      float x, y, w;
      increment_box(a, &x, &y, &w);
      for (unsigned choice = 0; choice < INCREMENT_CHOICES; choice++)
        if (inside(e->button.x, e->button.y, increment_button_x(x, w, choice),
                   y + 144, increment_button_width(w), 28)) {
          increment_decide(a, choice);
          break;
        }
      return true;
    }
    return e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
           e->type == SDL_EVENT_MOUSE_MOTION ||
           e->type == SDL_EVENT_MOUSE_WHEEL ||
           e->type == SDL_EVENT_TEXT_INPUT || e->type == SDL_EVENT_KEY_UP;
  }
  if (a->modal || a->help || a->speed_edit || a->dialog_pending)
    return false;
  if (e->type == SDL_EVENT_KEY_DOWN && a->source < 0 && a->drag < 0 &&
      a->drag_wire < 0 && !a->banding && !a->group_drag) {
    int selected = single_selected_node(a);
    bool command = e->key.key == SDLK_PLUS || e->key.key == SDLK_EQUALS ||
                   e->key.key == SDLK_KP_PLUS || e->key.key == SDLK_MINUS ||
                   e->key.key == SDLK_KP_MINUS || e->key.key == SDLK_HOME ||
                   e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER ||
                   e->key.scancode == SDL_SCANCODE_EQUALS ||
                   e->key.scancode == SDL_SCANCODE_MINUS ||
                   e->key.scancode == SDL_SCANCODE_KP_PLUS ||
                   e->key.scancode == SDL_SCANCODE_KP_MINUS;
    if (command && selected >= 0 && is_value(a->doc.node[selected].type))
      a->selected = selected;
  }
  if (e->type == SDL_EVENT_KEY_DOWN && a->selected >= 0 &&
      (unsigned)a->selected < a->doc.nodes &&
      is_value(a->doc.node[a->selected].type)) {
    SDL_Keycode key = e->key.key;
    /* Keycode and physical-key routes cover shifted layouts and keypad keys. */
    if (e->key.scancode == SDL_SCANCODE_KP_PLUS ||
        e->key.scancode == SDL_SCANCODE_EQUALS)
      key = SDLK_PLUS;
    else if (e->key.scancode == SDL_SCANCODE_KP_MINUS ||
             e->key.scancode == SDL_SCANCODE_MINUS)
      key = SDLK_MINUS;
    bool plus = key == SDLK_PLUS || key == SDLK_EQUALS || key == SDLK_KP_PLUS;
    bool minus = key == SDLK_MINUS || key == SDLK_KP_MINUS;
    if (plus || minus) {
      /* Never fall through to Ctrl+/- UI scaling for a selected passive. */
      if (!ed_increment_supported(a->doc.node[a->selected].type))
        notice(a, "Increment control is disabled for this type in "
                  "config/defaults_passives.txt");
      else {
        if (a->source < 0 && a->drag < 0 && a->drag_wire < 0 && !a->banding &&
            !a->group_drag) {
          a->tool = -1;
          a->wire_tool = false;
          a->selected_wire = -1;
        }
        if (!increment_selected(a))
          notice(a, "Finish wiring or dragging, then select one component to "
                    "adjust its value");
        else if (!(e->key.mod & SDL_KMOD_ALT)) {
          int multiplier = (e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) ? 100
                           : (e->key.mod & SDL_KMOD_SHIFT)               ? 10
                                                                         : 1;
          increment_adjust(a, (minus ? -1 : 1) * multiplier);
        }
      }
      return true;
    }
    if (!increment_selected(a))
      return false;
    if (key == SDLK_HOME) {
      increment_restore(a);
      return true;
    }
    if (a->increment_active && key == SDLK_SPACE) {
      if (!e->key.repeat)
        increment_set(a);
      return true;
    }
    if (a->increment_active && (key == SDLK_RETURN || key == SDLK_KP_ENTER))
      return true; /* There is no focused button while previewing a value. */
  }
  if (!a->increment_active)
    return false;
  bool interrupt = e->type == SDL_EVENT_QUIT;
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
    bool left = e->button.button == SDL_BUTTON_LEFT;
    if (canvas(a, e->button.x, e->button.y)) {
      if (e->button.button == SDL_BUTTON_MIDDLE)
        return false;
      if (left && (SDL_GetModState() & SDL_KMOD_CTRL))
        return false;
    }
    /* Repeated inspector +/- clicks adjust the same preview. */
    float inspector_y = e->button.y + a->inspector_scroll + 104 - TOP;
    if (left && a->inspector_open && e->button.y >= TOP &&
        e->button.y < BOTTOM - 72 &&
        (inside(e->button.x, inspector_y, RIGHT + 144, 342, 38, 28) ||
         inside(e->button.x, inspector_y, RIGHT + 194, 342, 38, 28)))
      return false;
    /* A single click on the selected symbol does not change selection or drag
     * it. */
    if (left && e->button.clicks < 2 && canvas(a, e->button.x, e->button.y) &&
        hit_node(a, e->button.x, e->button.y) == a->increment_node)
      return true;
    interrupt = true;
  }
  if (e->type == SDL_EVENT_KEY_DOWN) {
    SDL_Keycode key = e->key.key;
    bool modifier = key == SDLK_LSHIFT || key == SDLK_RSHIFT ||
                    key == SDLK_LCTRL || key == SDLK_RCTRL ||
                    key == SDLK_LALT || key == SDLK_RALT || key == SDLK_LGUI ||
                    key == SDLK_RGUI;
    bool harmless =
        modifier || key == SDLK_F8 || key == SDLK_F9 || key == SDLK_F10 ||
        key == SDLK_SPACE ||
        (key == SDLK_0 && (e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)));
    if (!harmless && !e->key.repeat)
      interrupt = true;
  }
  if (interrupt) {
    a->increment_deferred = *e;
    a->modal = 14;
    a->increment_choice = INCREMENT_KEEP;
    notice(a, "Choose whether to apply, discard or keep adjusting the value");
    return true;
  }
  return false;
}
