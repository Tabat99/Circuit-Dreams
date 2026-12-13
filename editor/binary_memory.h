/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Native dialogs and binary file transfers for memory components. */

/* Apply the result of the native memory import or export dialog. */
static bool eeprom_binary_result(App *a, const char *path, bool import) {
  unsigned n = a->binary_node;
  if (n >= a->doc.nodes || (a->doc.node[n].type != CD_EEPROM1026 && !cd_is_parallel(a->doc.node[n].type)) ||
      cd_eeprom_get_identity(a->runtime, n) != a->binary_identity) {
    notice(a, "Memory component changed while dialog was open; operation cancelled");
    return false;
  }
  unsigned capacity=cd_is_parallel(a->doc.node[n].type)?cd_parallel_capacity(a->doc.node[n].type):CD_EEPROM_BYTES;
  if (import) {
    SDL_IOStream *f = SDL_IOFromFile(path, "rb");
    if (!f) {
      notice(a, SDL_GetError());
      return false;
    }
    Sint64 length = SDL_GetIOSize(f);
    if (length <= 0 || length > capacity - a->binary_offset) {
      SDL_CloseIO(f);
      notice(a,
             "Binary image is empty or does not fit at the selected address");
      return false;
    }
    size_t bytes = (size_t)length;
    void *data = malloc(bytes);
    bool loaded = data && SDL_ReadIO(f, data, bytes) == bytes;
    bool closed = SDL_CloseIO(f);
    if (!loaded || !closed) {
      free(data);
      notice(a, "Cannot read binary image");
      return false;
    }
    bool ok =
        cd_eeprom_write_memory(a->runtime, n, a->binary_offset, data, bytes);
    free(data);
    if (!ok) {
      notice(a, cd_error(a->runtime));
      return false;
    }
    if (!ed_memory_sync(&a->doc, a->runtime)) {
      notice(a, "Cannot preserve imported memory");
      return false;
    }
    notice(a, "Binary image imported at highlighted address (or 00000)");
    return true;
  }
  unsigned char *data = malloc(capacity);
  if (!data) {
    notice(a, "Out of memory");
    return false;
  }
  bool ok = cd_eeprom_read_memory(a->runtime, n, 0, data, capacity);
  if(ok&&cd_is_parallel(a->doc.node[n].type)){
    unsigned char *known=malloc(capacity);ok=known&&cd_parallel_known(a->runtime,n,0,known,capacity);
    if(ok)for(unsigned k=0;k<capacity;k++)if(known[k]!=255){ok=false;break;}
    free(known);
    if(!ok){free(data);notice(a,"Memory has unknown bits; initialise it before binary export");return false;}
  }
  if (ok) {
    SDL_IOStream *f = SDL_IOFromFile(path, "wb");
    ok = f && SDL_WriteIO(f, data, capacity) == capacity;
    if (f)
      ok = SDL_CloseIO(f) && ok;
  }
  free(data);
  notice(a, ok ? "Exported full memory binary image"
               : "Cannot export binary image");
  return ok;
}
/* Open the native dialog for importing or exporting memory bytes. */
static void eeprom_binary_dialog(App *a, bool import) {
  if (a->dialog_pending || a->selected < 0 ||
      (a->doc.node[a->selected].type != CD_EEPROM1026 && !cd_is_parallel(a->doc.node[a->selected].type)))
    return;
  a->binary_node = a->selected;
  a->binary_identity = cd_eeprom_get_identity(a->runtime, a->selected);
  a->binary_offset = cd_is_parallel(a->doc.node[a->selected].type)?0:a->memory_marked ? a->memory_highlight : 0;
  if (!file_dialog_event)
    file_dialog_event = SDL_RegisterEvents(1);
  int *request = SDL_malloc(sizeof *request);
  if (!request || file_dialog_event == (Uint32)-1) {
    SDL_free(request);
    notice(a, "Cannot open binary dialog");
    return;
  }
  *request = import ? 30 : 31;
  a->dialog_pending = true;
  SDL_StopTextInput(a->window);
  a->memory_focus = false;
  static const SDL_DialogFileFilter filters[] = {{"Binary images", "bin;rom"},
                                                 {"All files", "*"}};
  if (import)
    SDL_ShowOpenFileDialog(file_dialog_result, request, a->window, filters, 2,
                           NULL, false);
  else
    SDL_ShowSaveFileDialog(file_dialog_result, request, a->window, filters, 2,
                           cd_is_parallel(a->doc.node[a->selected].type)?"memory.bin":"eeprom.bin");
}
