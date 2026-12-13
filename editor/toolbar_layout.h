/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Toolbar IDs retain their existing actions and keyboard behaviour. */
static const char *toolbar_names[] = {
    "New", "Open", "Save", "Save as", "Run (F9)", "Step", "Reset",
    "Undo", "Redo", "Fit", "Grid", "PREFS", "HELP", "Check"};
static const unsigned toolbar_order[] = {0, 11, 12, 13, 4, 5, 6, 7, 8, 9, 10};
/* Identify toolbar buttons that start a visually separated group. */
static bool toolbar_separator(unsigned id) {
  return id == 7 || id == 9;
}
/* Return the preceding button in toolbar display order. */
static unsigned toolbar_previous(unsigned id) {
  for (unsigned k = 1; k < sizeof toolbar_order / sizeof *toolbar_order; k++)
    if (toolbar_order[k] == id)
      return toolbar_order[k - 1];
  return 0;
}
/* Return the display width of the toolbar button. */
static float toolbar_button_width(unsigned id) { return id == 4 ? 112 : 66; }
/* Calculate the toolbar's width before applying window scaling. */
static float toolbar_natural_width(void) {
  float width = 0;
  for (unsigned k = 0; k < sizeof toolbar_order / sizeof *toolbar_order; k++) {
    unsigned id = toolbar_order[k];
    if (k)
      width += 9;
    if (toolbar_separator(id) || id == 13)
      width += 20;
    width += toolbar_button_width(id);
  }
  return width;
}
/* Find the right edge available to the main toolbar buttons. */
static float toolbar_right(const App *a) {
  return WIDTH - (WIDTH >= 1000 ? 246 : 142);
}
/* Share hit targets and drawing positions between toolbar layouts. */
static float toolbar_ui_x(const App *a, unsigned control) {
  static const int wide[] = {230, 100, 58};
  static const int compact[] = {134, 96, 58};
  return WIDTH - (WIDTH >= 1000 ? wide[control] : compact[control]);
}
/* Return the width of a UI zoom control. */
static float toolbar_ui_width(unsigned control) { return control == 2 ? 56 : 34; }
/* Calculate how much the toolbar must shrink to fit. */
static float toolbar_scale(const App *a) {
  return fmaxf(.01f, fminf(1, (toolbar_right(a) - 16) / toolbar_natural_width()));
}
/* Identify buttons that open a toolbar menu. */
static bool toolbar_menu_button(unsigned id) { return id==0||id==11||id==12; }
/* Return the display width of the toolbar group. */
static float toolbar_group_width(bool menus) {
  float width=0;bool first=true;
  for(unsigned k=0;k<sizeof toolbar_order/sizeof *toolbar_order;++k) {
    unsigned id=toolbar_order[k];if(toolbar_menu_button(id)!=menus)continue;
    if(!first)width+=9;
    if(toolbar_separator(id)&&id!=13)width+=20;
    width+=toolbar_button_width(id);first=false;
  }
  return width;
}
/* Calculate the rectangle occupied by the toolbar. */
static float toolbar_rect(const App *a,unsigned index,float *width) {
  float scale=toolbar_scale(a);bool menus=toolbar_menu_button(index);
  float left=16;
  if(!menus) {
    float available_left=16+(toolbar_group_width(true)+29)*scale;
    float group_width=toolbar_group_width(false)*scale;
    left=available_left+fmaxf(0,(toolbar_right(a)-available_left-group_width)/2);
  }
  float offset=0;bool first=true;
  for(unsigned k=0;k<sizeof toolbar_order/sizeof *toolbar_order;++k) {
    unsigned id=toolbar_order[k];if(toolbar_menu_button(id)!=menus)continue;
    if(!first)offset+=9;
    if(toolbar_separator(id)&&id!=13)offset+=20;
    if(id==index){*width=toolbar_button_width(id);return left+offset*scale;}
    offset+=toolbar_button_width(id);first=false;
  }
  *width=0;return left;
}
