/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Render only the canvas into a dedicated target without advancing simulation
   or changing the user's document, view, history or selection. */
static SDL_Surface *export_capture(App *a, bool entire) {
  float logical_w = RIGHT - LEFT, logical_h = BOTTOM - TOP;
  float px = a->pan_x - LEFT, py = a->pan_y - TOP, zoom = a->zoom,
        density = a->pixel_scale;
  if (entire) {
    if (!a->doc.nodes) {
      SDL_SetError("There is no design to export");
      return NULL;
    }
    float l = INFINITY, t = INFINITY, r = -INFINITY, b = -INFINITY;
    for (unsigned n = 0; n < a->doc.nodes; n++) {
      const EdNode *node = &a->doc.node[n];
      for (unsigned corner = 0; corner < 4; corner++) {
        float x = node->x + ((corner & 1) ? ed_node_visual_width(node) : 0),
              y = node->y + ((corner & 2) ? ed_node_height(node) : 0);
        ed_node_point(node, &x, &y, false);
        l = fminf(l, x);
        r = fmaxf(r, x);
        t = fminf(t, y);
        b = fmaxf(b, y);
      }
    }
    for(unsigned n=0;n<a->doc.nodes;n++) {
      float lx,ly,lw,lh;
      if(ed_designator_label_rect(&a->doc.node[n],&lx,&ly,&lw,&lh)) {
        l=fminf(l,lx);t=fminf(t,ly);r=fmaxf(r,lx+lw);b=fmaxf(b,ly+lh);
      }
    }
    for (unsigned w = 0; w < a->doc.wires; w++) {
      const EdWire *wire = &a->doc.wire[w];
      float ax, ay, bx, by, x[ED_WIRE_VERTICES], y[ED_WIRE_VERTICES];
      pin(a, wire->source, !(wire->flags & 1), wire->output, &ax, &ay);
      pin(a, wire->target, (wire->flags & 2) != 0, wire->input, &bx, &by);
      unsigned count = wire_points(a, ax, ay, bx, by, wire, x, y);
      for (unsigned p = 0; p < count; p++) {
        float xx = wx(a, x[p]), yy = wy(a, y[p]);
        l = fminf(l, xx);
        r = fmaxf(r, xx);
        t = fminf(t, yy);
        b = fmaxf(b, yy);
      }
    }
    logical_w = ceilf(r - l + 64);
    logical_h = ceilf(b - t + 64);
    px = 32 - l;
    py = 32 - t;
    zoom = 1;
    density = fminf(2, fminf(8192 / logical_w, 8192 / logical_h));
    density = fminf(density, sqrtf(16000000.f / (logical_w * logical_h)));
  }
  int width = (int)ceilf(logical_w * density),
      height = (int)ceilf(logical_h * density);
  if (width < 1 || height < 1 || width > 8192 || height > 8192 ||
      (double)width * height > 16100000) {
    SDL_SetError("Export exceeds the image size limit");
    return NULL;
  }
  SDL_Texture *image =
      SDL_CreateTexture(a->renderer, SDL_PIXELFORMAT_RGBA8888,
                        SDL_TEXTUREACCESS_TARGET, width, height);
  if (!image)
    return NULL;
  SDL_Texture *old_target = SDL_GetRenderTarget(a->renderer);
  SDL_Rect viewport, old_clip;
  SDL_GetRenderViewport(a->renderer, &viewport);
  SDL_GetRenderClipRect(a->renderer, &old_clip);
  bool clipped = SDL_RenderClipEnabled(a->renderer);
  float old_scale_x, old_scale_y;
  SDL_GetRenderScale(a->renderer, &old_scale_x, &old_scale_y);
  float old_px = a->pan_x, old_py = a->pan_y, old_zoom = a->zoom,
        old_density = a->pixel_scale;
  bool selection[CD_MAX_NODES], wire_selection[CD_MAX_WIRES];
  memcpy(selection, a->selection, sizeof selection);
  memcpy(wire_selection, a->wire_selection, sizeof wire_selection);
  int selected = a->selected, selected_wire = a->selected_wire;
  bool arrows = a->show_open_ends;
  a->exporting = true;
  a->export_width = (int)ceilf(logical_w);
  a->export_height = (int)ceilf(logical_h);
  a->pan_x = px;
  a->pan_y = py;
  a->zoom = zoom;
  a->pixel_scale = density;
  a->selected = a->selected_wire = -1;
  a->show_open_ends = false;
  memset(a->selection, 0, sizeof a->selection);
  memset(a->wire_selection, 0, sizeof a->wire_selection);
  SDL_SetRenderTarget(a->renderer, image);
  SDL_SetRenderViewport(a->renderer, NULL);
  SDL_SetRenderScale(a->renderer, density, density);
  SDL_SetRenderClipRect(a->renderer, NULL);
  SDL_SetRenderDrawColor(a->renderer, 15, 23, 33, 255);
  SDL_RenderClear(a->renderer);
  SDL_Rect clip = {0, 0, a->export_width, a->export_height};
  SDL_SetRenderClipRect(a->renderer, &clip);
  draw_snap_grid(a);
  for (unsigned w = 0; w < a->doc.wires; w++) {
    const EdWire *wire = &a->doc.wire[w];
    float ax, ay, bx, by;
    pin(a, wire->source, !(wire->flags & 1), wire->output, &ax, &ay);
    pin(a, wire->target, (wire->flags & 2) != 0, wire->input, &bx, &by);
    wire_draw(a, ax, ay, bx, by,
              terminal_high(a, wire->source, !(wire->flags & 1), wire->output),
              terminal_floating(a, wire->source, !(wire->flags & 1), wire->output),
              false, wire);
  }
  draw_nodes(a, clip);
  for (unsigned w = 0; w < a->doc.wires; w++)
    if (wire_route_blocked(a, &a->doc.wire[w])) {
      const WrPath *path = &wire_clearance.path[w];
      color(a, 255, 85, 75);
      for (unsigned p = 0; p + 1 < path->count; p++)
        SDL_RenderLine(a->renderer, sx(a, path->p[p].x), sy(a, path->p[p].y),
                       sx(a, path->p[p + 1].x), sy(a, path->p[p + 1].y));
    }
  SDL_SetRenderClipRect(a->renderer, NULL);
  SDL_Surface *surface = SDL_RenderReadPixels(a->renderer, NULL);
  SDL_SetRenderTarget(a->renderer, old_target);
  SDL_SetRenderViewport(a->renderer, &viewport);
  SDL_SetRenderScale(a->renderer, old_scale_x, old_scale_y);
  SDL_SetRenderClipRect(a->renderer, clipped ? &old_clip : NULL);
  a->exporting = false;
  a->pan_x = old_px;
  a->pan_y = old_py;
  a->zoom = old_zoom;
  a->pixel_scale = old_density;
  a->selected = selected;
  a->selected_wire = selected_wire;
  a->show_open_ends = arrows;
  memcpy(a->selection, selection, sizeof selection);
  memcpy(a->wire_selection, wire_selection, sizeof wire_selection);
  SDL_DestroyTexture(image);
  return surface;
}
/* Save the export pending to disk. */
static bool export_pending_save(App *a, const char *path, int format) {
  if (!a->pending_export) {
    notice(a, "No export image is available");
    return false;
  }
  char file[ED_PATH_MAX];
  if (strlen(path) >= sizeof file) {
    notice(a, "Export path is too long");
    return false;
  }
  SDL_strlcpy(file, path, sizeof file);
  const char *leaf = strrchr(path, '/'), *back = strrchr(path, '\\');
  if (!leaf || (back && back > leaf))
    leaf = back;
  leaf = leaf ? leaf + 1 : path;
  const char *dot = strrchr(leaf, '.');
  bool bitmap = format >= 10;
  if (dot) {
    if (!SDL_strcasecmp(dot, ".bmp"))
      bitmap = true;
    else if (!SDL_strcasecmp(dot, ".jpg") || !SDL_strcasecmp(dot, ".jpeg"))
      bitmap = false;
    else {
      notice(a, "Use .jpg, .jpeg or .bmp for export");
      return false;
    }
  } else if (strlen(file) + 4 >= sizeof file) {
    notice(a, "Export path is too long");
    return false;
  } else {
    SDL_strlcat(file, bitmap ? ".bmp" : ".jpg", sizeof file);
    SDL_PathInfo info;
    if (SDL_GetPathInfo(file, &info)) {
      notice(a, "Export file exists. Choose its full filename in the Save "
                "dialog to replace it.");
      return false;
    }
  }
  bool ok = bitmap ? SDL_SaveBMP(a->pending_export, file)
                   : save_jpeg(a->pending_export, file);
  if (ok)
    notice(a, bitmap ? "Canvas exported as bitmap" : "Canvas exported as JPEG");
  else
    notice(a, SDL_GetError());
  return ok;
}
/* Capture the requested schematic view and start a native export dialog. */
static void export_dialog(App *a, bool entire) {
  if (a->dialog_pending)
    return;
  SDL_DestroySurface(a->pending_export);
  a->pending_export = export_capture(a, entire);
  if (!a->pending_export) {
    notice(a, SDL_GetError());
    return;
  }
  if (!file_dialog_event)
    file_dialog_event = SDL_RegisterEvents(1);
  int *request = SDL_malloc(sizeof *request);
  if (!request || file_dialog_event == (Uint32)-1) {
    SDL_free(request);
    SDL_DestroySurface(a->pending_export);
    a->pending_export = NULL;
    notice(a, "Unable to open export dialog");
    return;
  }
  *request = entire ? 4 : 3;
  a->dialog_pending = true;
  static const SDL_DialogFileFilter filters[] = {{"JPEG image", "jpg;jpeg"},
                                                 {"Bitmap image", "bmp"}};
  SDL_ShowSaveFileDialog(file_dialog_result, request, a->window, filters, 2,
                         "circuit.jpg");
}
