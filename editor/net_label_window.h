/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Naming changes connectivity; only Apply commits the pending name. */
static void net_label_open(App *a) {
  if (a->selected < 0 || a->doc.node[a->selected].type != CD_NET_LABEL)
    return;
  if(a->doc.node[a->selected].bus_segment){notice(a,"Double-click the bus connector to choose its member.");return;}
  snprintf(a->input, sizeof a->input, "%s", a->doc.node[a->selected].net_label);
  a->net_tag_choice = a->doc.node[a->selected].net_tag;
  a->caret = strlen(a->input);
  a->replace_text = true;
  a->hw_field = 0;
  a->modal = 23;
  SDL_StartTextInput(a->window);
}
/* Validate and apply named net label settings. */
static void net_label_apply(App *a) {
  if (!cd_net_name_valid(a->input)) {
    notice(a,
           "Name: 1-47 letters/digits, underscore, dash, dot, slash, plus or braces");
    return;
  }
  EdDocument before = a->doc;
  snprintf(a->doc.node[a->selected].net_label, 48, "%.47s", a->input);
  a->doc.node[a->selected].net_tag = a->net_tag_choice;
  if (memcmp(&before, &a->doc, sizeof before) && !commit(a, &before))
    return;
  a->modal = 0;
  SDL_StopTextInput(a->window);
  notice(a, "Net label applied: matching names are electrically connected");
}
/* Handle input for the named net label view. */
static bool net_label_event(App *a, SDL_Event *e) {
  if (a->modal != 23)
    return false;
  float w = fminf(640, WIDTH - 24), h = 324, x = (WIDTH - w) / 2,
        y = (HEIGHT - h) / 2;
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE) {
      a->modal = 0;
      SDL_StopTextInput(a->window);
    } else if (e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER)
      net_label_apply(a);
    else
      hw_key(a, e, 47);
  } else if (e->type == SDL_EVENT_TEXT_INPUT)
    hw_insert(a, e->text.text, 47);
  else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
           e->button.button == SDL_BUTTON_LEFT) {
    if (inside(e->button.x, e->button.y, x + 20, y + 112, 152, 28))
      a->net_tag_choice = false;
    else if (inside(e->button.x, e->button.y, x + 184, y + 112, 100, 28))
      a->net_tag_choice = true;
    else if (inside(e->button.x, e->button.y, x + 20, y + h - 52, 120, 28))
      net_label_apply(a);
    else if (inside(e->button.x, e->button.y, x + 152, y + h - 52, 120, 28)) {
      a->modal = 0;
      SDL_StopTextInput(a->window);
    } else if (inside(e->button.x, e->button.y, x + 20, y + 68, w - 40, 28)) {
      a->replace_text = true;
      a->caret = strlen(a->input);
    }
  }
  return true;
}
/* Draw the net label window. */
static void draw_net_label_window(App *a) {
  float w = fminf(640, WIDTH - 24), h = 324, x = (WIDTH - w) / 2,
        y = (HEIGHT - h) / 2;
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 20, y + 24, "NET LABEL");
  text(a, x + 20, y + 48, "Name (case-sensitive)");
  hw_box(a, x + 20, y + 68, w - 40, 0);
  button(a, x + 20, y + 112, 152, "On-wire text", !a->net_tag_choice);
  button(a, x + 184, y + 112, 100, "Tag", a->net_tag_choice);
  text(a,x+20,y+146,"Preview:");
  formatted_text(a,x+100,y+146,a->input,a->doc.node[a->selected].text_overbars);
  text(a, x + 20, y + 170,
       "Matching names join their wires across this design.");
  text(a, x + 20, y + 194, "A label does not create a power or ground rail.");
  text(a, x + 20, y + 218, "Use 1-47 letters/digits or _ - . / + { }");
  char message[80];
  snprintf(message, sizeof message, "%.*s", (int)fminf(72, (w - 40) / 8),
           a->message);
  text(a, x + 20, y + 236, message);
  button(a, x + 20, y + h - 52, 120, "Apply", false);
  button(a, x + 152, y + h - 52, 120, "Cancel", false);
}
