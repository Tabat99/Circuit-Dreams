/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Design clipboard, separate from text editing clipboards. Keeps exact model
   snapshots and source rail context for repeated paste between open designs. */
static void design_copy(App *a, bool cut) {
  if (!ed_memory_sync(&a->doc, a->runtime)) {
    notice(a, "Cannot copy EEPROM contents");
    return;
  }
  bool nodes[CD_MAX_NODES] = {0}, wires[CD_MAX_WIRES] = {0};
  bool any = false;
  for (unsigned n = 0; n < a->doc.nodes; n++) {
    nodes[n] = a->selection[n];
    any |= nodes[n];
  }
  for (unsigned w = 0; w < a->doc.wires; w++) {
    wires[w] = a->wire_selection[w];
    any |= wires[w];
  }
  if (!any && a->selected >= 0)
    nodes[a->selected] = any = true;
  if (!any && a->selected_wire >= 0)
    wires[a->selected_wire] = any = true;
  if (!any) {
    notice(a, "Select symbols or wires to copy");
    return;
  }
  if (cut && !confirm_rail_deletion(a, nodes, 3))
    return;
  for (unsigned w = 0; w < a->doc.wires; w++)
    wires[w] |= nodes[a->doc.wire[w].source] && nodes[a->doc.wire[w].target];
  for(unsigned n=0;n<a->doc.nodes;++n)if(nodes[n]&&a->doc.node[n].bus_anchor)
    for(unsigned w=0;w<a->doc.wires;++w)if(a->doc.wire[w].bus&&(a->doc.wire[w].source==n||a->doc.wire[w].target==n))wires[w]=true;
  /* A copied connector carries its trunk; a copied trunk carries its entries. */
  for(unsigned n=0;n<a->doc.nodes;++n)if(nodes[n]&&a->doc.node[n].bus_segment)
    for(unsigned w=0;w<a->doc.wires;++w)if(a->doc.wire[w].bus_segment==a->doc.node[n].bus_segment)wires[w]=true;
  for(unsigned w=0;w<a->doc.wires;++w)if(wires[w]&&a->doc.wire[w].bus) {
    nodes[a->doc.wire[w].source]=nodes[a->doc.wire[w].target]=true;
    for(unsigned n=0;n<a->doc.nodes;++n)if(a->doc.node[n].bus_segment==a->doc.wire[w].bus_segment)nodes[n]=true;
  }
  EdDocument *snapshot = malloc(sizeof *snapshot);
  if (!snapshot) {
    notice(a, "Not enough memory for clipboard");
    return;
  }
  *snapshot = a->doc;
  for (unsigned n = 0; n < snapshot->nodes; n++)
    if (nodes[n] && !ed_memory_clone(&snapshot->node[n])) {
      free(snapshot);
      notice(a, "Cannot snapshot EEPROM contents");
      return;
    }
  free(a->clipboard_doc);
  a->clipboard_doc = snapshot;
  memcpy(a->clipboard_nodes, nodes, sizeof nodes);
  memcpy(a->clipboard_wires, wires, sizeof wires);
  a->clipboard_pastes = 0;
  if (!cut) {
    notice(a,
           "Copied selection; Ctrl+V pastes at the pointer (in-app clipboard)");
    return;
  }
  EdDocument *before = malloc(sizeof *before);
  if (!before) {
    notice(a, "Copied; not enough memory to cut");
    return;
  }
  *before = a->doc;
  for (unsigned w = a->doc.wires; w > 0; w--)
    if (wires[w - 1]) {
      memmove(&a->doc.wire[w - 1], &a->doc.wire[w],
              (a->doc.wires - w) * sizeof a->doc.wire[0]);
      memset(&a->doc.wire[--a->doc.wires], 0, sizeof a->doc.wire[0]);
    }
  bool ok = true;
  for (unsigned n = before->nodes; n > 0; n--)
    if (nodes[n - 1] && !delete_component_keep_wires(a, n - 1)) {
      ok = false;
      break;
    }
  if (ok) {
    prune_unused_junctions(a);
    ok = commit(a, before);
  } else
    a->doc = *before;
  if (ok) {
    memset(a->selection, 0, sizeof a->selection);
    memset(a->wire_selection, 0, sizeof a->wire_selection);
    a->selected = a->selected_wire = a->source = -1;
    notice(a, "Cut selection; other attached wires remain");
  }
  free(before);
}
/* Paste the selected circuitry with remapped endpoints and references. */
static void design_paste(App *a) {
  if (!a->clipboard_doc) {
    notice(a, "The design clipboard is empty");
    return;
  }
  EdDocument *before = malloc(sizeof *before), *next = malloc(sizeof *next);
  if (!before || !next) {
    free(before);
    free(next);
    notice(a, "Not enough memory to paste");
    return;
  }
  *before = a->doc;
  *next = a->doc;
  const EdDocument *clip = a->clipboard_doc;
  int map[CD_MAX_NODES], ends[CD_MAX_NODES * CD_PIN_STRIDE];
  for (unsigned n = 0; n < CD_MAX_NODES; n++)
    map[n] = -1;
  for (unsigned k = 0; k < CD_MAX_NODES * CD_PIN_STRIDE; k++)
    ends[k] = -1;
  unsigned bus_map[ED_MAX_BUSES+1]={0},segments[CD_MAX_WIRES]={0};
  char bus_error[256];
  for(unsigned w=0;w<clip->wires;++w)if(a->clipboard_wires[w]&&clip->wire[w].bus) {
    unsigned old=clip->wire[w].bus;
    if(!bus_map[old]&&!ed_bus_define(next,&bus_map[old],clip->bus[old-1].name,clip->bus[old-1].maximum,NULL,bus_error,sizeof bus_error)) {
      notice(a,bus_error);free(before);free(next);return;
    }
    if(next->next_bus_segment>=~0u-1u){notice(a,"Bus segment id limit reached");free(before);free(next);return;}
    segments[w]=++next->next_bus_segment;
  }
  float minx = INFINITY, miny = INFINITY;
  for (unsigned n = 0; n < clip->nodes; n++)
    if (a->clipboard_nodes[n]) {
      minx = fminf(minx, clip->node[n].x);
      miny = fminf(miny, clip->node[n].y);
    }
  /* Evaluate wire-only endpoints using the same transformed pin geometry. */
  EdPoint positions[CD_MAX_NODES * CD_PIN_STRIDE];
  a->doc = *clip;
  for (unsigned w = 0; w < clip->wires; w++)
    if (a->clipboard_wires[w])
      for (unsigned side = 0; side < 2; side++) {
        const EdWire *wire = &clip->wire[w];
        unsigned n = side ? wire->target : wire->source,
                 p = side ? wire->input : wire->output;
        bool out = side ? (wire->flags & 2) != 0 : !(wire->flags & 1);
        unsigned key = contact_key(a, n, out, p);
        float x, y;
        pin(a, n, out, p, &x, &y);
        positions[key] = (EdPoint){wx(a, x), wy(a, y)};
        minx = fminf(minx, positions[key].x);
        miny = fminf(miny, positions[key].y);
      }
  a->doc = *before;
  float targetx =
      canvas(a, a->mx, a->my) ? wx(a, a->mx) : wx(a, (LEFT + RIGHT) / 2.f);
  float targety =
      canvas(a, a->mx, a->my) ? wy(a, a->my) : wy(a, (TOP + BOTTOM) / 2.f);
  float dx = snap(targetx - minx) + 16 * a->clipboard_pastes,
        dy = snap(targety - miny) + 16 * a->clipboard_pastes;
  bool ok = isfinite(dx) && isfinite(dy);
  char capacity_error[96] = "";
  for (unsigned n = 0; ok && n < clip->nodes; n++)
    if (a->clipboard_nodes[n]) {
      if (!ed_limits_check(next->nodes + 1, next->wires, capacity_error, sizeof capacity_error)) {
        ok = false;
        break;
      }
      map[n] = (int)next->nodes;
      next->node[next->nodes] = clip->node[n];
      EdNode *node = &next->node[next->nodes++];
      if(node->bus_anchor)node->bus_anchor=bus_map[node->bus_anchor];
      if(node->bus_segment)for(unsigned w=0;w<clip->wires;++w)if(clip->wire[w].bus_segment==node->bus_segment){node->bus_segment=segments[w];break;}

      memset(node->designator, 0, sizeof node->designator);
      if (ed_ref_category(node->type) >= 0 && !ed_ref_next(next, next->nodes - 1, NULL, 0)) {
        ok = false;
        break;
      }
      if (!ed_memory_clone(node)) {
        free(next);
        free(before);
        notice(a, "Cannot clone EEPROM contents");
        return;
      }
      node->x += dx;
      node->y += dy;
      if (node->rail_id) {
        node->rail_default = false;
        node->rail_id = next->next_rail_id++;
        if (!node->rail_id)
          node->rail_id = next->next_rail_id++;
        snprintf(node->rail_label, sizeof node->rail_label, "%.30s_copy%u",
                 clip->node[n].rail_label, node->rail_id);
      }
    }
  for (unsigned n = 0; ok && n < clip->nodes; n++)
    if (map[n] >= 0) {
      EdNode *node = &next->node[map[n]];
      if (!node->rail_managed)
        continue;
      unsigned *ids[] = {&node->power_id, &node->ground_id};
      for (unsigned side = 0; side < 2; side++) {
        unsigned old = *ids[side];
        *ids[side] = 0;
        for (unsigned s = 0; s < clip->nodes; s++)
          if (clip->node[s].rail_id == old && old) {
            if (map[s] >= 0)
              *ids[side] = next->node[map[s]].rail_id;
            else
              for (unsigned t = 0; t < before->nodes; t++)
                if (before->node[t].type == clip->node[s].type &&
                    before->node[t].rail_id &&
                    !strcmp(before->node[t].rail_label,
                            clip->node[s].rail_label)) {
                  *ids[side] = before->node[t].rail_id;
                  break;
                }
            break;
          }
      }
      if (cd_needs_rails(node->type) && (!node->power_id || !node->ground_id))
        ed_pick_rails(next, node, &node->power_id, &node->ground_id);
    }
  unsigned firstwire = next->wires;
  for (unsigned w = 0; ok && w < clip->wires; w++)
    if (a->clipboard_wires[w]) {
      if (!ed_limits_check(next->nodes, next->wires + 1, capacity_error, sizeof capacity_error)) {
        ok = false;
        break;
      }
      EdWire wire = clip->wire[w];
      for (unsigned side = 0; side < 2; side++) {
        unsigned old = side ? wire.target : wire.source,
                 p = side ? wire.input : wire.output;
        bool out = side ? (wire.flags & 2) != 0 : !(wire.flags & 1);
        int id = map[old];
        if (id < 0) {
          unsigned key =
              old * CD_PIN_STRIDE +
              (clip->node[old].type == CD_JUNCTION || out ? CD_PIN_OUTPUT : 0) +
              p;
          if (ends[key] < 0) {
            ends[key] = (int)next->nodes;
            if (!ed_limits_check(next->nodes + 1, next->wires, capacity_error, sizeof capacity_error) ||
                !ed_add(next, CD_JUNCTION, positions[key].x + dx,
                        positions[key].y + dy)) {
              ok = false;
              break;
            }
          }
          id = ends[key];
          if (side) {
            wire.input = 0;
            wire.flags |= 2;
          } else {
            wire.output = 0;
            wire.flags &= ~1u;
          }
        }
        if (side)
          wire.target = (unsigned)id;
        else
          wire.source = (unsigned)id;
      }
      if (!ok)
        break;
      if (wire.route_axis)
        wire.route += wire.route_axis == 1 ? dx : dy;
      for (unsigned p = 0; p < wire.points; p++) {
        wire.point[p].x += dx;
        wire.point[p].y += dy;
      }
      if(wire.bus){wire.bus=bus_map[wire.bus];wire.bus_segment=segments[w];}
      next->wire[next->wires++] = wire;
    }
  if (ok) {
    a->doc = *next;
    ok = commit(a, before);
    if (ok) {
      memset(a->selection, 0, sizeof a->selection);
      memset(a->wire_selection, 0, sizeof a->wire_selection);
      for (unsigned n = before->nodes; n < next->nodes; n++)
        a->selection[n] = true;
      for (unsigned w = firstwire; w < next->wires; w++)
        a->wire_selection[w] = true;
      a->selected = a->selected_wire = a->tool = a->source = -1;
      a->clipboard_pastes++;
      notice(a, "Pasted selection; drag to move, Ctrl+Z to undo");
    }
  } else
    notice(a, *capacity_error ? capacity_error : "Cannot paste selection");
  free(before);
  free(next);
}
