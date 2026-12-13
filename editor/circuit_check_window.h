/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Check the same routed polylines that are drawn and picked. */
static void check_wire_overlaps(App *a) {
  typedef struct { unsigned count; EdPoint point[ED_WIRE_VERTICES]; } CheckPath;
  if (a->doc.wires > CD_MAX_WIRES || a->doc.nodes > CD_MAX_NODES) return;
  CheckPath *paths = calloc(a->doc.wires ? a->doc.wires : 1, sizeof *paths);
  if (!paths) {
    a->check_report.warnings++;
    if (a->check_report.count < ED_CHECK_MAX) {
      EdCheckFinding *f = &a->check_report.finding[a->check_report.count++];
      *f = (EdCheckFinding){ED_CHECK_WARNING, -1, -1, "Wire overlap check could not allocate memory. Try Check again."};
    } else a->check_report.omitted++;
    return;
  }
  for (unsigned i=0; i<a->doc.wires; i++) {
    const EdWire *w=&a->doc.wire[i];
    if (w->source>=a->doc.nodes || w->target>=a->doc.nodes || w->flags>3 ||
        w->output>=((w->flags&1)?a->doc.node[w->source].inputs:ed_outputs(a->doc.node[w->source].type)) ||
        w->input>=((w->flags&2)?ed_outputs(a->doc.node[w->target].type):a->doc.node[w->target].inputs)) continue;
    float ax,ay,bx,by,px[ED_WIRE_VERTICES],py[ED_WIRE_VERTICES];
    pin(a,w->source,!(w->flags&1),w->output,&ax,&ay);
    pin(a,w->target,(w->flags&2)!=0,w->input,&bx,&by);
    paths[i].count=wire_points(a,ax,ay,bx,by,w,px,py);
    for (unsigned k=0;k<paths[i].count;k++)
      paths[i].point[k]=(EdPoint){wx(a,px[k]),wy(a,py[k])};
  }
  for (unsigned i=0;i<a->doc.wires;i++)
    for (unsigned j=0;j<i;j++) {
      if (ed_check_duplicate_wire(&a->doc.wire[i],&a->doc.wire[j])) continue;
      bool overlap=false;
      for (unsigned u=1;u<paths[i].count && !overlap;u++)
        for (unsigned v=1;v<paths[j].count;v++)
          if (ed_check_segment_overlap(paths[i].point[u-1],paths[i].point[u],
                                       paths[j].point[v-1],paths[j].point[v])) {
            overlap=true; break;
          }
      if (!overlap) continue;
      a->check_report.warnings++;
      if (a->check_report.count==ED_CHECK_MAX) { a->check_report.omitted++; continue; }
      EdCheckFinding *f=&a->check_report.finding[a->check_report.count++];
      f->severity=ED_CHECK_WARNING; f->node=-1; f->wire=(int)i;
      snprintf(f->text,sizeof f->text,
               "Overlapping wire segments: wires %u and %u share a route. Review routing; overlap alone does not prove an electrical connection.",j+1,i+1);
    }
  free(paths);
}
/* Open the check dialog. */
static void check_open(App *a) {
  ed_circuit_check(&a->doc, &a->check_report);
  check_wire_overlaps(a);
  a->check_scroll = 0;
  a->modal = 24;
}
/* Give input focus to the selected check field. */
static void check_focus(App *a, unsigned row) {
  if (row >= a->check_report.count)
    return;
  const EdCheckFinding *f = &a->check_report.finding[row];
  int node = f->node;
  if (node < 0 && f->wire >= 0 && (unsigned)f->wire < a->doc.wires)
    node = (int)a->doc.wire[f->wire].source;
  a->modal = 0;
  if (node >= 0 && (unsigned)node < a->doc.nodes) {
    memset(a->selection, 0, sizeof a->selection);
    memset(a->wire_selection, 0, sizeof a->wire_selection);
    a->selection[node] = true;
    a->selected = node;
    a->selected_wire = f->wire;
    a->tool = a->source = -1;
    a->wire_tool = false;
    a->pan_x = (LEFT + RIGHT) / 2.f - a->doc.node[node].x * a->zoom;
    a->pan_y = (TOP + BOTTOM) / 2.f - a->doc.node[node].y * a->zoom;
  }
  notice(a, f->text);
}
/* Handle input for the check view. */
static bool check_event(App *a, SDL_Event *e) {
  if (a->modal != 24)
    return false;
  float w = fminf(900, WIDTH - 24), h = fminf(600, HEIGHT - 24);
  float x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  int rows = (int)((h - 204) / 80);
  if (rows < 1)
    rows = 1;
  int limit = (int)a->check_report.count - rows;
  if (limit < 0)
    limit = 0;
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE)
      a->modal = 0;
    else if (e->key.key == SDLK_F5)
      check_open(a);
    else if (e->key.key == SDLK_DOWN)
      a->check_scroll++;
    else if (e->key.key == SDLK_UP)
      a->check_scroll--;
    else if (e->key.key == SDLK_PAGEDOWN)
      a->check_scroll += rows;
    else if (e->key.key == SDLK_PAGEUP)
      a->check_scroll -= rows;
  } else if (e->type == SDL_EVENT_MOUSE_WHEEL) {
    a->check_scroll -= (int)e->wheel.y;
  } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
             e->button.button == SDL_BUTTON_LEFT) {
    if (inside(e->button.x, e->button.y, x + 20, y + h - 48, 120, 28))
      check_open(a);
    else if (inside(e->button.x, e->button.y, x + w - 140, y + h - 48, 120, 28))
      a->modal = 0;
    else if (inside(e->button.x, e->button.y, x + 20, y + 136, w - 40,
                    rows * 80))
      check_focus(
          a, (unsigned)(a->check_scroll + (int)((e->button.y - y - 136) / 80)));
  }
  if (a->check_scroll < 0)
    a->check_scroll = 0;
  if (a->check_scroll > limit)
    a->check_scroll = limit;
  return true;
}
/* Draw the check window. */
static void draw_check_window(App *a) {
  float w = fminf(900, WIDTH - 24), h = fminf(600, HEIGHT - 24);
  float x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 20, y + 20, "CIRCUIT CHECK");
  char line[256];
  snprintf(line, sizeof line,
           "Errors: %u   Warnings: %u   Information: %u   Omitted: %u",
           a->check_report.errors, a->check_report.warnings,
           a->check_report.information, a->check_report.omitted);
  text(a, x + 20, y + 44, line);
  EdLimits limits = ed_limits_current();
  snprintf(line, sizeof line, "Nodes used: %u / %u   Wires used: %u / %u",
           a->doc.nodes, limits.nodes, a->doc.wires, limits.wires);
  text(a, x + 20, y + 68, line);
  text(a, x + 20, y + 92,
       "Initial-state check. Click a finding to locate it. Scroll for more.");
  text(a, x + 20, y + 112,
       "Does not advance time or guarantee correct operation. F5: recheck.");
  int rows = (int)((h - 204) / 80);
  if (rows < 1)
    rows = 1;
  if (!a->check_report.count)
    text(a, x + 20, y + 148, "No issues found by these checks.");
  for (int k = 0; k < rows; k++) {
    unsigned row = (unsigned)(a->check_scroll + k);
    if (row >= a->check_report.count)
      break;
    const EdCheckFinding *f = &a->check_report.finding[row];
    float fy = y + 136 + k * 80;
    fill(a, x + 20, fy, w - 40, 76,
         f->severity == ED_CHECK_ERROR     ? 95
         : f->severity == ED_CHECK_WARNING ? 92
                                           : 35,
         f->severity == ED_CHECK_WARNING ? 69 : 44,
         f->severity == ED_CHECK_WARNING ? 32 : 52);
    snprintf(line, sizeof line, "%s  %s%s%d",
             f->severity == ED_CHECK_ERROR     ? "ERROR"
             : f->severity == ED_CHECK_WARNING ? "WARNING"
                                               : "INFO",
             f->node >= 0   ? "Component "
             : f->wire >= 0 ? "Wire "
                            : "Circuit",
             f->node >= 0 || f->wire >= 0 ? "" : " ",
             f->node >= 0   ? f->node
             : f->wire >= 0 ? f->wire
                            : 0);
    if (f->node < 0 && f->wire < 0)
      snprintf(line, sizeof line, "%s  Circuit",
               f->severity == ED_CHECK_ERROR     ? "ERROR"
               : f->severity == ED_CHECK_WARNING ? "WARNING"
                                                 : "INFO");
    text(a, x + 28, fy + 4, line);
    unsigned chars = (unsigned)fmaxf(1, (w - 64) / 8);
    for (unsigned part = 0; part < 3; part++) {
      size_t offset = part * chars;
      if (offset >= strlen(f->text))
        break;
      snprintf(line, sizeof line, "%.*s", (int)chars, f->text + offset);
      text(a, x + 28, fy + 24 + part * 16, line);
    }
    child_control(a, x + 20, fy, w - 40, 76, false);
  }
  button(a, x + 20, y + h - 48, 120, "Recheck", false);
  button(a, x + w - 140, y + h - 48, 120, "Close", false);
}
