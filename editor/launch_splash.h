/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Startup screen rendering and text placement. */
#ifndef CD_LAUNCH_SPLASH_H
#define CD_LAUNCH_SPLASH_H
/* Code-drawn ASCII-style block lettering: no image/font asset dependencies. */
static const char *splash_glyph(char ch) {
  switch (ch) {
  case 'C': return ".###." "#...#" "#...." "#...." "#...." "#...#" ".###.";
  case 'I': return "#####" "..#.." "..#.." "..#.." "..#.." "..#.." "#####";
  case 'R': return "####." "#...#" "#...#" "####." "#.#.." "#..#." "#...#";
  case 'U': return "#...#" "#...#" "#...#" "#...#" "#...#" "#...#" ".###.";
  case 'T': return "#####" "..#.." "..#.." "..#.." "..#.." "..#.." "..#..";
  case 'D': return "####." "#...#" "#...#" "#...#" "#...#" "#...#" "####.";
  case 'E': return "#####" "#...." "#...." "####." "#...." "#...." "#####";
  case 'A': return ".###." "#...#" "#...#" "#####" "#...#" "#...#" "#...#";
  case 'M': return "#...#" "##.##" "#.#.#" "#...#" "#...#" "#...#" "#...#";
  case 'S': return ".####" "#...." "#...." ".###." "....#" "....#" "####.";
  default: return NULL;
  }
}
/* Prepare display text for the splash center. */
static void splash_center_text(App *a, const char *value, float y, float font) {
  SDL_SetRenderScale(a->renderer, a->pixel_scale * font, a->pixel_scale * font);
  text(a, ((float)WIDTH - 8 * (float)strlen(value) * font) / (2 * font), y / font, value);
  SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
}
/* Draw the launch splash. */
static void draw_launch_splash(App *a) {
  const char *name = "CIRCUIT DREAMS";
  float columns = 6 * (float)strlen(name) - 1;
  float panel_w = fminf(1120, WIDTH - 64), panel_h = fminf(360, HEIGHT - 96);
  float panel_x = (WIDTH - panel_w) / 2, panel_y = (HEIGHT - panel_h) / 2;
  float unit = fminf(12, fminf((panel_w - 56) / (columns + 1.2f), (panel_h - 64) / 20));
  unit = fmaxf(1, unit);
  float row = 1.6f * unit, banner_height = 8.2f * row;
  float font = fminf(2, fmaxf(1, unit / 7));
  float gap = 2.5f * unit;
  float total = 32 * font + 2 * gap + banner_height;
  float top = ((float)HEIGHT - total) / 2;
  float x = (WIDTH - (columns + 1.2f) * unit) / 2;
  float y = top + 16 * font + gap;
  SDL_SetRenderClipRect(a->renderer, NULL);
  SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
  fill(a, panel_x + 7, panel_y + 8, panel_w, panel_h, 8, 13, 20);
  fill(a, panel_x, panel_y, panel_w, panel_h, 27, 40, 55);
  border(a, panel_x, panel_y, panel_w, panel_h, 69, 192, 167);
  splash_center_text(a, "Welcome to", top, font);
  /* Stippled down-right shadow, echoing a terminal block-art banner. */
  color(a, 93, 112, 129);
  for (unsigned letter = 0; name[letter]; letter++) {
    const char *glyph = splash_glyph(name[letter]);
    if (!glyph) continue;
    for (unsigned r = 0; r < 7; r++)
      for (unsigned c = 0; c < 5; c++) if (glyph[5*r+c] == '#') {
        float left = x + (6*letter+c+1.2f)*unit, top_row = y + (r+1.2f)*row;
        for (float dy=1;dy<row;dy+=3)
          for (float dx=1;dx<unit;dx+=3)
            SDL_RenderPoint(a->renderer,left+dx,top_row+dy);
      }
  }
  for (unsigned letter = 0; name[letter]; letter++) {
    const char *glyph = splash_glyph(name[letter]);
    if (!glyph) continue;
    for (unsigned r=0;r<7;r++)
      for (unsigned c=0;c<5;c++) if(glyph[5*r+c]=='#') {
        float left=x+(6*letter+c)*unit, top_row=y+r*row;
        fill(a,left,top_row,unit,row,228,237,244);
        color(a,184,199,210);
        SDL_RenderLine(a->renderer,left,top_row,left,top_row+row);
      }
  }
  splash_center_text(a,"(c) mjd 2026",y+banner_height+gap,font);
}
#endif
