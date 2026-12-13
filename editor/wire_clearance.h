/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Wire route geometry and obstacle-aware detour search. */
#include "opamp_layout.h"
#include "lm386_layout.h"
/* World-space obstacle router. The route cache is independent of simulation
   voltage and zoom; drawing, picking and junction insertion share wire_points.
 */
#define WR_AXIS (2 * CD_MAX_NODES + 2)
#define WR_CELLS (WR_AXIS * WR_AXIS)
typedef struct {
  float l, t, r, b;
  unsigned node;
  bool link, sideways;
} WrRect;
typedef struct {
  uint64_t key;
  unsigned count;
  bool blocked, detoured;
  EdPoint p[ED_WIRE_VERTICES];
} WrPath;
typedef struct {
  uint64_t geometry;
  unsigned count;
  WrRect rect[CD_MAX_NODES];
  WrPath path[CD_MAX_WIRES + 1];
  float xs[WR_AXIS], ys[WR_AXIS], dist[WR_CELLS];
  int prev[WR_CELLS], heap[WR_CELLS], position[WR_CELLS];
  unsigned heap_count, nx, ny, goal;
  unsigned searches;
} WireClearance;
static WireClearance wire_clearance;
/* Hash a routing-grid state for lookup. */
static uint64_t wr_hash(uint64_t h, const void *data, size_t size) {
  const unsigned char *p = data;
  for (size_t i = 0; i < size; i++)
    h = (h ^ p[i]) * UINT64_C(1099511628211);
  return h;
}
/* Find the hash-table slot for a wire-routing search state. */
static unsigned wr_slot(const App *a, const EdWire *wire) {
  uintptr_t p = (uintptr_t)wire, base = (uintptr_t)a->doc.wire;
  return p >= base && p < base + sizeof a->doc.wire &&
                 (p - base) % sizeof *wire == 0
             ? (unsigned)((p - base) / sizeof *wire)
             : CD_MAX_WIRES;
}
/* Unboxed passives have no solid body in the blank title/value canvas area.
   Include their real leads, but not the empty 112 x 96 rendering rectangle. */
static void wr_body_bounds(const EdNode *node, float *l, float *t, float *r,
                           float *b) {
  float top = 0, bottom = 0, width = 112, left = 0;
  if (rail_tap(node->type)) {
    /* Only the glyph/lead blocks routing, not its label or empty canvas. */
    left = node->type == CD_SUPPLY_TAP ? 9.6f : 6.4f;
    width = node->type == CD_SUPPLY_TAP ? 22.4f : 25.6f;
    top = node->type == CD_SUPPLY_TAP ? 23.2f : 12;
    bottom = node->type == CD_SUPPLY_TAP ? 44 : 32.8f;
  } else if (node->type == CD_NET_LABEL) {
    top = node->net_tag ? 4 : 24;
    bottom = node->net_tag ? 28 : 40;
    width = ed_node_width(node);
  } else if (cd_is_transistor(node->type)) {
    top = 28;
    bottom = 106;
    width = 80;
  } else if (node->type == CD_INDUCTOR) {
    top = 37;
    bottom = 44;
  } else if (node->type == CD_RESISTOR) {
    top = 30;
    bottom = 58;
  } else if (is_capacitor(node->type)) {
    top = node->type == CD_CAPACITOR_POL ? 25 : 32;
    bottom = 56;
  } else if (cd_is_diode(node->type)) {
    top = 24;
    bottom = 64;
  } else if (node->type == CD_LED2 || is_meter(node->type)) {
    top = 30;
    bottom = 58;
  } else {
    node_bounds(node, l, t, r, b);
    return;
  }
  *l = *t = INFINITY;
  *r = *b = -INFINITY;
  for (unsigned c = 0; c < 4; c++) {
    float x = node->x + ((c & 1) ? width : left),
          y = node->y + ((c & 2) ? bottom : top);
    ed_node_point(node, &x, &y, false);
    *l = fminf(*l, x);
    *r = fmaxf(*r, x);
    *t = fminf(*t, y);
    *b = fmaxf(*b, y);
  }
}
/* Collect routing obstacles and precompute their bounds. */
static void wr_geometry(const App *a) {
  uint64_t hash = UINT64_C(1469598103934665603);
  for (unsigned n = 0; n < a->doc.nodes; n++) {
    const EdNode *node = &a->doc.node[n];
    if (node->type == CD_JUNCTION || node->section_box)
      continue;
    float values[] = {node->x,
                      node->y,
                      ed_node_width(node),
                      ed_node_height(node),
                      (float)node->rotation,
                      (float)node->mirror,
                      (float)node->type,
                      (float)n};
    hash = wr_hash(hash, values, sizeof values);
  }
  if (hash == wire_clearance.geometry)
    return;
  wire_clearance.geometry = hash;
  wire_clearance.count = 0;
  for (unsigned n = 0; n < a->doc.nodes; n++) {
    const EdNode *node = &a->doc.node[n];
    if (node->type == CD_JUNCTION || node->section_box)
      continue;
    WrRect *r = &wire_clearance.rect[wire_clearance.count++];
    wr_body_bounds(node, &r->l, &r->t, &r->r, &r->b);
    r->node = n;
    r->link = rail_tap(node->type) || node->type == CD_NET_LABEL;
    /* A lead-end terminal may turn immediately; only going back through the
       component is forbidden. Boxed devices retain their outward stub. */
    r->sideways = r->link || node->type == CD_RESISTOR ||
                  is_capacitor(node->type) || node->type == CD_INDUCTOR ||
                  cd_is_diode(node->type) || node->type == CD_LED2;
    /* No proximity zone: only the visible object/lead bounds block wires. */
  }
}
/* Test a grid point against a routing obstacle. */
static bool wr_inside(EdPoint p, const WrRect *r) {
  return p.x >= r->l - .001f && p.x <= r->r + .001f && p.y >= r->t - .001f &&
         p.y <= r->b + .001f;
}
/* Test a proposed route segment against the obstacle geometry. */
static bool wr_segment(EdPoint a, EdPoint b, int ignore) {
  for (unsigned i = 0; i < wire_clearance.count; i++) {
    const WrRect *r = &wire_clearance.rect[i];
    if ((int)r->node == ignore)
      continue;
    if (fabsf(a.x - b.x) < .001f) {
      if (a.x >= r->l - .001f && a.x <= r->r + .001f &&
          fmaxf(a.y, b.y) >= r->t - .001f && fminf(a.y, b.y) <= r->b + .001f)
        return false;
    } else if (fabsf(a.y - b.y) < .001f) {
      if (a.y >= r->t - .001f && a.y <= r->b + .001f &&
          fmaxf(a.x, b.x) >= r->l - .001f && fminf(a.x, b.x) <= r->r + .001f)
        return false;
    } else
      return false;
  }
  return true;
}
/* Release temporary records allocated for a route search. */
static bool wr_free(EdPoint p) {
  for (unsigned i = 0; i < wire_clearance.count; i++)
    if (wr_inside(p, &wire_clearance.rect[i]))
      return false;
  return true;
}
/* Compare two wire route values for equality. */
static bool wr_equal(EdPoint a, EdPoint b) {
  return fabsf(a.x - b.x) < .001f && fabsf(a.y - b.y) < .001f;
}
/* Find the obstacle that owns a route endpoint. */
static int wr_owner(const App *a, const EdWire *wire, bool end, EdPoint p,
                    EdPoint *normal) {
  int owner = -1;
  bool output = false;
  unsigned owner_pin=0;
  if (wire) {
    unsigned n = end ? wire->target : wire->source,
             pinno = end ? wire->input : wire->output;
    bool out = end ? (wire->flags & 2) != 0 : !(wire->flags & 1);
    if (n < a->doc.nodes && a->doc.node[n].type != CD_JUNCTION &&
        a->doc.node[n].type != CD_NOTE &&
        pinno <
            (out ? ed_outputs(a->doc.node[n].type) : a->doc.node[n].inputs)) {
      float x, y;
      pin(a, n, out, pinno, &x, &y);
      if (fabsf(wx(a, x) - p.x) < .02f && fabsf(wy(a, y) - p.y) < .02f) {
        owner = (int)n;
        output = out; owner_pin=pinno;
      }
    }
  }
  /* A junction can share a pin's physical location. It needs the same escape
     corridor as a wire addressed directly to that pin. */
  for (unsigned n = 0; owner < 0 && n < a->doc.nodes; n++) {
    const EdNode *node = &a->doc.node[n];
    if (node->type == CD_JUNCTION || node->section_box)
      continue;
    for (unsigned side = 0; owner < 0 && side < 2; side++)
      for (unsigned pinno = 0;
           pinno < (side ? ed_visible_outputs(node) : ed_visible_inputs(node));
           pinno++) {
        float x, y;
        pin(a, n, side != 0, pinno, &x, &y);
        if (fabsf(wx(a, x) - p.x) < .02f && fabsf(wy(a, y) - p.y) < .02f) {
          owner = (int)n;
          output = side != 0; owner_pin=pinno;
          break;
        }
      }
  }
  if (owner < 0)
    return -1;
  const EdNode *node = &a->doc.node[owner];
  if(node->type==CD_TRANSCEIVER245 && owner_pin>=8 && owner_pin<16)output=true;
  if(cd_is_parallel(node->type)&&node->type>=CD_EEPROM64&&owner_pin>=cd_parallel_address_bits(node->type)&&owner_pin<cd_parallel_address_bits(node->type)+8)output=true;
  float ax = node->x, ay = node->y, bx = ax + (output ? 1 : -1), by = ay;
  if (cd_is_opamp_section(node->type) && !output && owner_pin>=2) {
    bx=ax;by=ay+(owner_pin==2?-1:1);
  } else if (node->type == CD_LM386) {
    float dx,dy;ed_lm386_normal(output,owner_pin,&dx,&dy);
    bx=ax+dx;by=ay+dy;
  } else if (node->type == CD_NET_LABEL) {
    bx = ax;
    by = ay + 1;
  } else if (rail_tap(node->type)) {
    bx = ax;
    by = ay + (node->type == CD_SUPPLY_TAP ? 1 : -1);
  }
  ed_node_point(node, &ax, &ay, false);
  ed_node_point(node, &bx, &by, false);
  *normal = (EdPoint){bx - ax, by - ay};
  return owner;
}
/* Calculate an escape position outside an endpoint's obstacle. */
static EdPoint wr_exit(EdPoint p, int owner, EdPoint normal) {
  for (unsigned i = 0; i < wire_clearance.count; i++) {
    const WrRect *r = &wire_clearance.rect[i];
    if ((int)r->node != owner)
      continue;
    if (normal.x < -.5f)
      p.x = floorf((r->l - .001f) / 16) * 16;
    else if (normal.x > .5f)
      p.x = ceilf((r->r + .001f) / 16) * 16;
    else if (normal.y < -.5f)
      p.y = floorf((r->t - 12 - .001f) / 16) * 16 + 12;
    else if (normal.y > .5f)
      p.y = ceilf((r->b - 12 + .001f) / 16) * 16 + 12;
    break;
  }
  return p;
}
/* Unboxed rail symbols allow a sideways lead from their connection point;
   only the direction back through the arrow/ground glyph is forbidden. */
static bool wr_escape_allowed(int owner, EdPoint delta, EdPoint normal) {
  float dot = delta.x * normal.x + delta.y * normal.y;
  for (unsigned i = 0; i < wire_clearance.count; i++)
    if ((int)wire_clearance.rect[i].node == owner &&
        wire_clearance.rect[i].sideways)
      return dot >= -.001f;
  return dot > .001f;
}
/* Test whether an orthogonal segment clears the routing obstacles. */
static bool wr_clear(const EdPoint *p, unsigned count, int source, int target,
                     EdPoint ns, EdPoint nt) {
  if (count < 2) return true;
  unsigned first = 0, last = count - 2;
  while (first + 1 < count && wr_equal(p[first], p[first + 1]))
    first++;
  while (last && wr_equal(p[last], p[last + 1]))
    last--;
  for (unsigned i = 0; i + 1 < count; i++) {
    if (wr_equal(p[i], p[i + 1]))
      continue;
    int ignore = -1;
    if (i == first && source >= 0) {
      if (!wr_escape_allowed(
              source, (EdPoint){p[i + 1].x - p[i].x, p[i + 1].y - p[i].y}, ns))
        return false;
      ignore = source;
    }
    if (i == last && target >= 0) {
      if (!wr_escape_allowed(
              target, (EdPoint){p[i].x - p[i + 1].x, p[i].y - p[i + 1].y}, nt))
        return false;
      /* Single straight lead between two boxes needs both terminal exceptions.
       */
      for (unsigned r = 0; r < wire_clearance.count; r++) {
        if ((int)wire_clearance.rect[r].node == ignore ||
            (int)wire_clearance.rect[r].node == target)
          continue;
        WrRect rect = wire_clearance.rect[r];
        if (fabsf(p[i].x - p[i + 1].x) < .001f) {
          if (p[i].x >= rect.l - .001f && p[i].x <= rect.r + .001f &&
              fmaxf(p[i].y, p[i + 1].y) >= rect.t - .001f &&
              fminf(p[i].y, p[i + 1].y) <= rect.b + .001f)
            return false;
        } else if (p[i].y >= rect.t - .001f && p[i].y <= rect.b + .001f &&
                   fmaxf(p[i].x, p[i + 1].x) >= rect.l - .001f &&
                   fminf(p[i].x, p[i + 1].x) <= rect.r + .001f)
          return false;
      }
      continue;
    }
    if (!wr_segment(p[i], p[i + 1], ignore))
      return false;
  }
  return true;
}
/* Compare two wire route float values for ordering. */
static int wr_float_compare(const void *a, const void *b) {
  float x = *(const float *)a, y = *(const float *)b;
  return (x > y) - (x < y);
}
/* Sort a set of routing coordinates and remove duplicate entries. */
static unsigned wr_unique(float *v, unsigned count) {
  qsort(v, count, sizeof *v, wr_float_compare);
  unsigned used = 0;
  for (unsigned i = 0; i < count; i++)
    if (!used || fabsf(v[i] - v[used - 1]) > .001f)
      v[used++] = v[i];
  return used;
}
/* Convert a routing-grid index to a schematic point. */
static EdPoint wr_point(unsigned index) {
  return (EdPoint){wire_clearance.xs[index % wire_clearance.nx],
                   wire_clearance.ys[index / wire_clearance.nx]};
}
/* Calculate the cost used to order candidate route states. */
static float wr_priority(unsigned index) {
  EdPoint a = wr_point(index), b = wr_point(wire_clearance.goal);
  return wire_clearance.dist[index] + fabsf(a.x - b.x) + fabsf(a.y - b.y);
}
/* Exchange two entries in the routing priority queue. */
static void wr_swap(unsigned a, unsigned b) {
  int x = wire_clearance.heap[a];
  wire_clearance.heap[a] = wire_clearance.heap[b];
  wire_clearance.heap[b] = x;
  wire_clearance.position[wire_clearance.heap[a]] = (int)a;
  wire_clearance.position[x] = (int)b;
}
/* Restore heap order after adding or updating a route candidate. */
static void wr_up(unsigned i) {
  while (i && wr_priority(wire_clearance.heap[i]) <
                  wr_priority(wire_clearance.heap[(i - 1) / 2])) {
    wr_swap(i, (i - 1) / 2);
    i = (i - 1) / 2;
  }
}
/* Add an item to the wire route. */
static void wr_push(unsigned index) {
  int pos = wire_clearance.position[index];
  if (pos >= 0) {
    wr_up((unsigned)pos);
    return;
  }
  unsigned i = wire_clearance.heap_count++;
  wire_clearance.heap[i] = (int)index;
  wire_clearance.position[index] = (int)i;
  wr_up(i);
}
/* Remove the next item from the wire route. */
static unsigned wr_pop(void) {
  unsigned result = (unsigned)wire_clearance.heap[0];
  wire_clearance.position[result] = -2;
  wire_clearance.heap_count--;
  if (wire_clearance.heap_count) {
    wire_clearance.heap[0] = wire_clearance.heap[wire_clearance.heap_count];
    wire_clearance.position[wire_clearance.heap[0]] = 0;
    unsigned i = 0;
    while (2 * i + 1 < wire_clearance.heap_count) {
      unsigned child = 2 * i + 1;
      if (child + 1 < wire_clearance.heap_count &&
          wr_priority(wire_clearance.heap[child + 1]) <
              wr_priority(wire_clearance.heap[child]))
        child++;
      if (wr_priority(wire_clearance.heap[i]) <=
          wr_priority(wire_clearance.heap[child]))
        break;
      wr_swap(i, child);
      i = child;
    }
  }
  return result;
}
/* Append the supplied data to the wire route. */
static bool wr_append(WrPath *path, EdPoint p) {
  /* Stack reduction also handles A-B-A and partial retracing. Repeat after
     each pop so cancelling a spur cannot leave duplicate/collinear corners. */
  while (path->count) {
    if (wr_equal(path->p[path->count - 1], p)) return true;
    if (path->count < 2) break;
    EdPoint a = path->p[path->count - 2], b = path->p[path->count - 1];
    if ((fabsf(a.x - b.x) < .001f && fabsf(b.x - p.x) < .001f) ||
        (fabsf(a.y - b.y) < .001f && fabsf(b.y - p.y) < .001f))
      path->count--;
    else break;
  }
  if (path->count >= ED_WIRE_VERTICES)
    return false;
  path->p[path->count++] = p;
  return true;
}
/* Search the routing grid for an obstacle-free connection. */
static bool wr_search(WrPath *path, EdPoint start, EdPoint end) {
  if (wr_equal(start, end))
    return wr_append(path, end);
  if (!wr_free(start) || !wr_free(end))
    return false;
  if (wr_segment(start, end, -1))
    return wr_append(path, end);
  wire_clearance.searches++;
  unsigned nx = 0, ny = 0;
  wire_clearance.xs[nx++] = start.x;
  wire_clearance.xs[nx++] = end.x;
  wire_clearance.ys[ny++] = start.y;
  wire_clearance.ys[ny++] = end.y;
  for (unsigned i = 0; i < wire_clearance.count; i++) {
    WrRect *r = &wire_clearance.rect[i];
    wire_clearance.xs[nx++] = floorf((r->l - .001f) / 16) * 16;
    wire_clearance.xs[nx++] = ceilf((r->r + .001f) / 16) * 16;
    wire_clearance.ys[ny++] = floorf((r->t - 12 - .001f) / 16) * 16 + 12;
    wire_clearance.ys[ny++] = ceilf((r->b - 12 + .001f) / 16) * 16 + 12;
  }
  nx = wr_unique(wire_clearance.xs, nx);
  ny = wr_unique(wire_clearance.ys, ny);
  wire_clearance.nx = nx;
  wire_clearance.ny = ny;
  unsigned origin = 0, goal = 0;
  for (unsigned i = 0; i < nx * ny; i++) {
    EdPoint p = wr_point(i);
    if (wr_equal(p, start))
      origin = i;
    if (wr_equal(p, end))
      goal = i;
    wire_clearance.dist[i] = INFINITY;
    wire_clearance.prev[i] = -1;
    wire_clearance.position[i] = -1;
  }
  wire_clearance.goal = goal;
  wire_clearance.heap_count = 0;
  wire_clearance.dist[origin] = 0;
  wr_push(origin);
  bool found = false;
  while (wire_clearance.heap_count) {
    unsigned current = wr_pop();
    if (current == goal) {
      found = true;
      break;
    }
    unsigned x = current % nx, y = current / nx;
    int next[4] = {
        x ? (int)current - 1 : -1, x + 1 < nx ? (int)current + 1 : -1,
        y ? (int)(current - nx) : -1, y + 1 < ny ? (int)(current + nx) : -1};
    EdPoint p = wr_point(current);
    for (unsigned k = 0; k < 4; k++)
      if (next[k] >= 0 && wire_clearance.position[next[k]] != -2) {
        EdPoint q = wr_point((unsigned)next[k]);
        if (!wr_segment(p, q, -1))
          continue;
        float distance =
            wire_clearance.dist[current] + fabsf(p.x - q.x) + fabsf(p.y - q.y);
        if (wire_clearance.prev[current] >= 0) {
          EdPoint before = wr_point((unsigned)wire_clearance.prev[current]);
          if ((fabsf(before.x - p.x) < .001f) != (fabsf(p.x - q.x) < .001f))
            distance += .125f;
        }
        if (distance < wire_clearance.dist[next[k]]) {
          wire_clearance.dist[next[k]] = distance;
          wire_clearance.prev[next[k]] = (int)current;
          wr_push((unsigned)next[k]);
        }
      }
  }
  if (!found)
    return false;
  /* Reuse the now-empty search heap as a reverse predecessor list. */
  unsigned used = 0;
  for (int i = (int)goal; i >= 0; i = wire_clearance.prev[i]) {
    wire_clearance.heap[used++] = i;
    if ((unsigned)i == origin)
      break;
  }
  while (used)
    if (!wr_append(path, wr_point((unsigned)wire_clearance.heap[--used])))
      return false;
  return true;
}
/* Links can escape sideways as well as along their normal. A forced normal
   stub must not make a perfectly legal nearby terminal unreachable. */
static unsigned wr_exits(EdPoint p, int owner, EdPoint normal, EdPoint out[5]) {
  unsigned count = 0;
  EdPoint candidates[5] = {wr_exit(p, owner, normal),
                          {p.x-normal.y*16,p.y+normal.x*16},
                          {p.x+normal.y*16,p.y-normal.x*16},
                          {p.x+normal.x,p.y+normal.y}, p};
  /* The one-unit normal stub is a last resort for a narrow, otherwise
     valid gap where the next full grid step reaches the other symbol. */
  for (unsigned i=0;i<5;i++) {
    EdPoint delta={candidates[i].x-p.x,candidates[i].y-p.y};
    if (owner>=0 && !wr_escape_allowed(owner,delta,normal)) continue;
    if (!wr_free(candidates[i]) || !wr_segment(p,candidates[i],owner)) continue;
    bool duplicate=false;
    for(unsigned j=0;j<count;j++) duplicate |= wr_equal(out[j],candidates[i]);
    if(!duplicate) out[count++]=candidates[i];
  }
  return count;
}
/* Try alternate endpoint escape points when the first wire route fails. */
static bool wr_retry(WrPath *path, EdPoint a, EdPoint b, int source, int target,
                     EdPoint ns, EdPoint nt) {
  EdPoint starts[5], ends[5];
  unsigned sc=wr_exits(a,source,ns,starts), tc=wr_exits(b,target,nt,ends);
  for(unsigned i=0;i<sc;i++) for(unsigned j=0;j<tc;j++) {
    path->count=0;
    if(wr_append(path,a) && wr_append(path,starts[i]) &&
       wr_search(path,starts[i],ends[j]) && wr_append(path,b) &&
       wr_clear(path->p,path->count,source,target,ns,nt)) return true;
  }
  return false;
}
/* Build the visible wire path, using a valid detour when available. */
static unsigned wire_points(const App *a, float x, float y, float tx, float ty,
                            const EdWire *wire, float px[ED_WIRE_VERTICES],
                            float py[ED_WIRE_VERTICES]) {
  if(wire&&wire->bus) {
    EdPoint path[ED_WIRE_VERTICES];unsigned n=ed_bus_path(&a->doc,wire,path);
    for(unsigned i=0;i<n;++i){px[i]=sx(a,path[i].x);py[i]=sy(a,path[i].y);}return n;
  }
  float rx[ED_WIRE_VERTICES], ry[ED_WIRE_VERTICES];
  unsigned count = wire_points_raw(a, x, y, tx, ty, wire, rx, ry);
  EdPoint raw[ED_WIRE_VERTICES];
  uint64_t key = UINT64_C(1469598103934665603);
  wr_geometry(a);
  key = wr_hash(key, &wire_clearance.geometry, sizeof wire_clearance.geometry);
  for (unsigned i = 0; i < count; i++) {
    raw[i] = (EdPoint){roundf(wx(a, rx[i]) * 256) / 256,
                       roundf(wy(a, ry[i]) * 256) / 256};
    key = wr_hash(key, &raw[i], sizeof raw[i]);
  }
  WrPath reduced = {0};
  for (unsigned i = 0; i < count; i++) wr_append(&reduced, raw[i]);
  count = reduced.count;
  if (count == 1) reduced.p[count++] = reduced.p[0];
  memcpy(raw, reduced.p, count * sizeof *raw);
  if (wire) {
    unsigned ids[] = {wire->source, wire->target, wire->output, wire->input,
                      wire->flags};
    key = wr_hash(key, ids, sizeof ids);
  }
  WrPath *path = &wire_clearance.path[wr_slot(a, wire)];
  if (path->key != key) {
    path->key = key;
    path->count = 0;
    path->blocked = false;
    path->detoured = false;
    EdPoint ns = {0}, nt = {0};
    int source = wr_owner(a, wire, false, raw[0], &ns),
        target = wr_owner(a, wire, true, raw[count - 1], &nt);
    if (wr_equal(raw[0], raw[count - 1]) ||
        wr_clear(raw, count, source, target, ns, nt)) {
      memcpy(path->p, raw, count * sizeof *raw);
      path->count = count;
    } else {
      path->detoured = true;
      EdPoint start = wr_exit(raw[0], source, ns),
              end = wr_exit(raw[count - 1], target, nt);
      bool ok = wr_append(path, raw[0]) && wr_segment(raw[0], start, source) &&
                wr_append(path, start);
      EdPoint current = start;
      /* Keep valid manual waypoints. Points hidden inside a body cannot be
         honoured; route around it while retaining the electrical endpoints. */
      for (unsigned i = 1; ok && i + 1 < count; i++)
        if (wr_free(raw[i])) {
          ok = wr_search(path, current, raw[i]);
          current = raw[i];
        }
      ok = ok && wr_search(path, current, end) &&
           wr_segment(end, raw[count - 1], target) &&
           wr_append(path, raw[count - 1]);
      if (ok) ok = wr_clear(path->p, path->count, source, target, ns, nt);
      if (!ok) ok = wr_retry(path, raw[0], raw[count-1], source, target, ns, nt);
      if (!ok) {
        memcpy(path->p, raw, count * sizeof *raw);
        path->count = count;
        path->blocked = true;
      }
    }
  }
  for (unsigned i = 0; i < path->count; i++) {
    px[i] = sx(a, path->p[i].x);
    py[i] = sy(a, path->p[i].y);
  }
  return path->count;
}
/* Report whether the displayed route crosses an obstacle. */
static bool wire_route_blocked(const App *a, const EdWire *wire) {
  return wire_clearance.path[wr_slot(a, wire)].blocked;
}

/* Report whether routing selected a detour around a component. */
static bool wire_route_detoured(const App *a, const EdWire *wire) {
  if(wire->bus)return false;
  return wire_clearance.path[wr_slot(a, wire)].detoured;
}
