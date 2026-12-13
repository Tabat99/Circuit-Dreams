/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* SDL3 desktop editor with embedded antialiased DejaVu Sans Mono text. */
#include "about_data.h"
#include "defaults.h"
#include "document.h"
#include "scope_scale.h"
#include "designators.h"
#include "geometry.h"
#include "opamp_layout.h"
#include "lm386_layout.h"
#include "standard_parts.h"
#include "circuit_check.h"
#include "guided_examples.h"
#include "font_render.h"
#include "help_file.h"
#include "jpeg_export.h"
#include "note_text.h"
#include "timing.h"
#include "logic_invaders.h"
#include "logic_invaders_session.h"
#include "../src/comparator85.h"
#include "../src/comparator68x.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "recovery_lock.h"
#include "app_icon.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define START_WIDTH 1440
#define START_HEIGHT 900
#define WIDTH (a->width)
#define HEIGHT (a->height)
#define LEFT (a->exporting ? 0 : (a->palette_open ? 280 : 28))
#define RIGHT                                                                  \
  (a->exporting ? a->export_width : WIDTH - (a->inspector_open ? 264 : 28))
#define ED_RECENT_MAX 10
#define TOP (a->exporting ? 0 : 56)
#define PALETTE_TOP (TOP + 88)
#define PALETTE_ROW 26
#define BOTTOM (a->exporting ? a->export_height : HEIGHT - 60)
#define PIN_PITCH ED_PIN_PITCH
#define DEFAULT_UI_SCALE 1.0f
#define ED_TOOL_SECTION CD_TYPES
#define ED_TOOL_BUS (CD_TYPES+1)
#define ED_TOOL_BUS_ENTRY (CD_TYPES+2)
#define ED_TOOL_ANALYSER (CD_TYPES+3)
#define ED_NODE_LABELS (ED_NOTE_TEXT + 128)
/* 27..31 are designator dialogs; 32 is slash/overbar settings. */
enum { ED_MODAL_AC = 33, ED_MODAL_REGULATOR = 34, ED_MODAL_AUDIO = 35, ED_MODAL_SECTION = 36, ED_MODAL_TITLE = 37, ED_MODAL_AUTOSAVE = 38, ED_MODAL_RECOVERY_LOCATION = 39, ED_MODAL_BUS = 40, ED_MODAL_BUS_ENTRY = 41, ED_MODAL_BUS_RANGE = 42, ED_MODAL_ANALYSER_SLOT = 43, ED_MODAL_ANALYSER_SPAN = 44, ED_MODAL_LIMITS = 45 };
#define ED_NODE_LABEL_BYTES (2 * ED_NOTE_TEXT + 8192)
typedef struct {
  float x, y, font;
  bool overbars;
  size_t text_offset;
} NodeLabel;
typedef struct {
  SDL_Window *window;
  SDL_Renderer *renderer;
  CdFont font;
  bool splash_visible, splash_key_pressed, splash_mouse_pressed;
  LiGame invaders;
  LiArcade arcade;
  bool invaders_armed;
  unsigned invaders_word, invaders_release;
  Uint64 invaders_deadline, invaders_last;
  int about_page, about_scroll;
  int child_owner, child_page, child_focus;
  unsigned child_count;
  bool child_collecting, child_activating;
  struct {
    SDL_FRect bounds;
    bool field, dismiss;
  } child_controls[256];
  SDL_Texture *about_cat_texture;
  Uint64 about_cat_started;
  unsigned about_cat_frame;
  SDL_Texture *node_texture[CD_MAX_NODES];
  int texture_w[CD_MAX_NODES], texture_h[CD_MAX_NODES];
  bool drawing_node, text_overbars;
  NodeLabel labels[ED_NODE_LABELS];
  char label_text[ED_NODE_LABEL_BYTES];
  unsigned label_count;
  size_t label_bytes;
  SDL_Texture *label_texture;
  int label_w, label_h;
  bool file_menu, file_export_menu, exporting;
  bool bus_drawing,bus_new;
  float bus_x,bus_y,bus_tx,bus_ty;
  unsigned bus_edit_id,bus_edit_wire,bus_edit_member;
  int bus_entry_node,bus_side;
  double bus_fraction;
  char bus_text[4][64];unsigned bus_field;size_t bus_caret;bool bus_replace;
  bool analyser_open,analyser_drag;
  float analyser_x,analyser_y,analyser_grab_x,analyser_grab_y;
  double analyser_zoom,analyser_pan,analyser_cursor[2];bool analyser_cursor_set[2];
  int analyser_pick;unsigned analyser_slot;
  unsigned menu_root; /* FILE=0, PREFS=1, HELP=2 */
  int file_focus, file_export_choice, export_width, export_height;
  SDL_Surface *pending_export;
  Uint64 power_hint_until;
  int discard_action;
  bool discard_once;
  EdPrefixes designator_draft;
  char designator_settings_path[ED_PATH_MAX], designator_error[160];
  char recent_path[ED_PATH_MAX], recent_files[ED_RECENT_MAX][ED_PATH_MAX];
  unsigned recent_count;
  char designator_text[ED_DESIGNATOR_BYTES];
  unsigned designator_field;
  bool designator_replace, designator_reset;
  int designator_return_modal;
  bool designator_return_text;
  int rail_delete_action;
  bool rail_delete_approved, rail_delete_cancel;
  unsigned rail_delete_rails, rail_delete_components, rail_delete_links, rail_delete_wires;
  char rail_delete_name[64];
  char recovery_path[ED_PATH_MAX], recovery_index_path[ED_PATH_MAX];
  char recovery_directory[ED_PATH_MAX], recovery_directory_draft[ED_PATH_MAX];
  bool recovery_same_original, recovery_same_draft;
  bool recovery_timer_started, recovery_disk_paused;
  EdRecoveryLock recovery_lock;
  Uint64 recovery_due;
  bool recovery_failed, recovered, recovery_name_pending;
  bool autosave_enabled, autosave_draft_enabled;
  unsigned autosave_minutes;
  char autosave_text[3];
  char title_draft[ED_TITLE_MAX + 1];
  size_t design_caret;
  bool design_replace, title_new;
  EdDocument doc, saved, drag_start;
  EdDocument *clipboard_doc;
  EdDocument *rail_placement_before;
  bool clipboard_nodes[CD_MAX_NODES], clipboard_wires[CD_MAX_WIRES];
  unsigned clipboard_pastes;
  unsigned truth_scroll;
  EdDocument increment_before;
  bool increment_active;
  int increment_node;
  int64_t increment_steps;
  SDL_Event increment_deferred;
  unsigned increment_choice;
  unsigned char *history_data, *undo[ED_HISTORY], *redo[ED_HISTORY];
  EdLimits pending_limits;
  char limit_draft[2][5], limit_error[96];
  unsigned limit_field;
  size_t limit_caret;
  bool limit_replace, capacity_notice, zoom_notice;
  unsigned undos, redos;
  cd_circuit *runtime;
  EdTimingPoint timing_point[2];
  EdTimingResult timing_result;
  cd_diode_model diode_draft;
  cd_transistor_model bjt_draft;
  unsigned bjt_choice;
  bool bjt_edit;
  char bjt_beta[16];
  char diode_text[8][32];
  unsigned diode_choice, diode_field;
  bool diodes_open, timers_open, transistors_open;
  unsigned palette_subsections;
  int diode_group;
  int timing_pick, timing_wire[2];
  unsigned timing_segment[2];
  float timing_fraction[2];
  bool timing_manual, timing_edit;
  double timing_voltage;
  int selected, tool, source, source_pin, drag;
  bool selection[CD_MAX_NODES], selection_base[CD_MAX_NODES];
  bool banding, group_drag;
  bool wire_selection[CD_MAX_WIRES], wire_selection_base[CD_MAX_WIRES];
  float band_x, band_y, band_end_x, band_end_y, group_x, group_y;
  int selected_wire, drag_wire;
  unsigned wire_drag_segment;
  bool wire_drag_routed;
  unsigned wire_drag_count;
  EdPoint wire_drag_point[ED_WIRE_VERTICES];
  int wire_slide_node[2];
  float wire_slide_min[2], wire_slide_max[2];
  EdWire wire_draft;
  EdDocument wire_start;
  bool wire_provisional;
  bool wire_tool, show_open_ends, wire_end_drag;
  bool section_resizing;
  unsigned section_corner;
  unsigned wire_drag_axis;
  float wire_drag_origin, wire_grab;
  float zoom, pan_x, pan_y, mx, my, grab_x, grab_y;
  bool running, quit, panning, help, depowered;
  int push_node;
  bool push_keyboard;
  double elapsed;
  double speed, speed_before, actual_speed;
  bool speed_measured;
  bool speed_edit, speed_drag;
  char path[ED_PATH_MAX], message[256], input[1100];
  char last_design_directory[ED_PATH_MAX];
  SDL_AudioStream *circuit_audio;
  bool circuit_audio_initialized,circuit_audio_attempted,circuit_audio_failed;
  bool circuit_audio_buffering;
  unsigned circuit_audio_underruns;
  unsigned audio_dialog_node,audio_dialog_generation,document_generation;
  int scope_node;
  bool scope_edit;
  unsigned scope_field; /* 0 trigger, 1 V/div, 2 centre */
  char scope_text[3][32];
  int modal; /* 1 open path, 2 save path */
  bool replace_text;
  unsigned colour_choice, logic_choice, logic_inputs;
  bool logic_update, logic_inputs_dirty, logic_schmitt, logic_unbuffered;
  unsigned binary_node, binary_identity, binary_offset;
  bool ac_rms_entry;
  unsigned hw_field;
  char hw_text[6][1100], hw_message[160];
  unsigned utility_mode;
  bool utility_log, utility_time_result;
  int utility_scroll;
  unsigned memory_page, memory_highlight;
  bool memory_focus, memory_marked;
  char memory_error[80];
  unsigned header_choice;
  char note_edit[ED_NOTE_LINES][ED_NOTE_BYTES + 1];
  unsigned note_line, note_return;
  char block_text[ED_NOTE_TEXT + 1];
  size_t block_anchor, block_scroll;
  bool block_drag, block_affinity;
  bool note_paste_menu;
  int note_menu_item;
  float note_paste_x, note_paste_y;
  struct {
    char text[ED_NOTE_TEXT + 1];
    size_t caret, anchor;
  } block_undo[16], block_redo[16];
  unsigned block_undos, block_redos;
  unsigned block_size, block_alignment;
  bool block_borderless;
  unsigned rail_power, rail_ground, rail_field;
  char rail_text[2][48];
  bool rail_external, rail_default;
  char led_text[2][32], led_model[48], defaults_message[256],
      defaults_path[ED_PATH_MAX];
  unsigned led_field;
  double led_series;

  size_t caret;
  unsigned value_unit;
  double pot_edit;
  bool unit_focus;
  bool source_out;
  int width, height;
  float dpi, ui_scale, pixel_scale, palette_scroll, inspector_scroll, draw_y;
  bool show_grid;
  int help_topic, help_tab, help_scroll, help_max_scroll;
  int palette_group;
  char palette_search[64];
  bool palette_search_focus, palette_search_replace;
  bool dialog_pending;
  bool net_tag_choice;
  EdCheckReport check_report;
  int check_scroll;
  unsigned example_pending;
  int example_page;
  bool palette_open, inspector_open, focus_mode, restore_palette,
      restore_inspector;
} App;
#include "document_history.h"
/* Called only between events, after temporary document snapshots have expired. */
static void collect_memories(App *a) {
  EdNodeSpan roots[2 * ED_HISTORY + 8];
  size_t count = 0;
  roots[count++] = (EdNodeSpan){a->doc.node, a->doc.nodes};
  roots[count++] = (EdNodeSpan){a->saved.node, a->saved.nodes};
  for (unsigned i=0; i<a->undos; i++) roots[count++] = history_nodes(a->undo[i]);
  for (unsigned i=0; i<a->redos; i++) roots[count++] = history_nodes(a->redo[i]);
  if (a->clipboard_doc) roots[count++] = (EdNodeSpan){a->clipboard_doc->node, a->clipboard_doc->nodes};
  if (a->rail_placement_before) roots[count++] = (EdNodeSpan){a->rail_placement_before->node, a->rail_placement_before->nodes};
  if (a->drag >= 0 || a->group_drag || a->wire_end_drag || a->drag_wire >= 0)
    roots[count++] = (EdNodeSpan){a->drag_start.node, a->drag_start.nodes};
  if (a->wire_provisional || a->source >= 0) roots[count++] = (EdNodeSpan){a->wire_start.node, a->wire_start.nodes};
  if (a->increment_active) roots[count++] = (EdNodeSpan){a->increment_before.node, a->increment_before.nodes};
  ed_memory_collect(roots, count, a->runtime);
  ed_audio_collect(roots,count);
}
static void menu_toggle(App *a,unsigned root);
/* Set the editor status message and update any associated hints. */
static void notice(App *a, const char *s) {
  if (!strncmp(s, "No power rails:", 15) ||
      !strncmp(s, "No supply rail:", 15) ||
      !strncmp(s, "No ground rail:", 15) ||
      !strncmp(s, "Create the matching POWER/GROUND rail",
               strlen("Create the matching POWER/GROUND rail")))
    a->power_hint_until = SDL_GetTicks() + 5500;

  a->zoom_notice = false;
  a->capacity_notice = strstr(s, "Node limit reached") ||
                       strstr(s, "Wire limit reached") ||
                       strstr(s, "Node and wire limit reached");
  snprintf(a->message, sizeof a->message, "%s", s);
}
/* Speed controls occupy the right half of the footer, not canvas space. */
static float speed_left(const App *a) { return a->width - 400.0f; }
/* Clamp the requested simulation speed to the supported range. */
static void speed_set(App *a, double speed) {
  a->speed = fmax(.1, fmin(10, round(speed * 100) / 100));
}
/* Convert a slider position to a simulation speed. */
static void speed_slide(App *a, float x) {
  double position = fmax(0, fmin(1, (x - speed_left(a) - 60) / 140));
  speed_set(a, pow(10, position * 2 - 1));
}
/* Test whether the speed field can contain the proposed text. */
static bool speed_number(const char *s) {
  unsigned digits = 0, decimals = 0;
  bool dot = false;
  if (strlen(s) > 6)
    return false;
  for (; *s; s++) {
    if (*s >= '0' && *s <= '9') {
      digits++;
      if (dot && ++decimals > 2)
        return false;
    } else if (*s == '.' && !dot)
      dot = true;
    else
      return false;
  }
  return digits <= 5;
}
/* Prepare display text for the speed apply. */
static bool speed_apply_text(App *a) {
  char *end;
  double value = strtod(a->input, &end);
  if (!*a->input || *end || !isfinite(value) || value < .1 || value > 10)
    return false;
  speed_set(a, value);
  return true;
}
/* Finish editing the simulation speed, restoring the old value on cancel. */
static void speed_finish(App *a, bool cancel) {
  if (!a->speed_edit)
    return;
  if (cancel)
    a->speed = a->speed_before;
  else if (!speed_apply_text(a))
    notice(a, "Speed: enter 0.1 to 10 (up to two decimal places)");
  a->speed_edit = false;
  SDL_StopTextInput(a->window);
}
/* Handle navigation and editing keys in the simulation speed field. */
static void speed_key(App *a, SDL_Keycode key, bool ctrl) {
  size_t length = strlen(a->input);
  if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_TAB) {
    speed_finish(a, false);
    return;
  }
  if (key == SDLK_ESCAPE) {
    speed_finish(a, true);
    return;
  }
  if (ctrl && key == SDLK_A) {
    a->replace_text = true;
    a->caret = length;
    return;
  }
  if (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_HOME ||
      key == SDLK_END) {
    if (key == SDLK_HOME)
      a->caret = 0;
    else if (key == SDLK_END)
      a->caret = length;
    else if (key == SDLK_LEFT && a->caret)
      a->caret--;
    else if (key == SDLK_RIGHT && a->caret < length)
      a->caret++;
    a->replace_text = false;
    return;
  }
  if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
    if (a->replace_text)
      a->input[a->caret = 0] = 0;
    else if (key == SDLK_BACKSPACE && a->caret) {
      memmove(a->input + a->caret - 1, a->input + a->caret,
              length - a->caret + 1);
      a->caret--;
    } else if (key == SDLK_DELETE && a->caret < length)
      memmove(a->input + a->caret, a->input + a->caret + 1, length - a->caret);
    a->replace_text = false;
    speed_apply_text(a);
  }
}
/* The transformer properties can observe the running simulation. */
static bool transformer_window(const App *a) {
  return a->modal == ED_MODAL_AC && a->selected >= 0 &&
         (unsigned)a->selected < a->doc.nodes &&
         a->doc.node[a->selected].type == CD_TRANSFORMER;
}
/* Keep hit testing and the designator strip aligned with the AC dialog. */
static float ac_window_height(const App *a) {
  return transformer_window(a) ? 500 : 440;
}
/* Paused windows sleep until input or scheduled UI activity. */
static bool simulation_active(const App *a) {
  return !a->invaders.active && !a->splash_visible && a->running && a->doc.nodes && !a->help &&
         (!a->modal || transformer_window(a) || a->modal == ED_MODAL_SECTION || a->modal == 16 || a->modal == 14 || a->modal == 12 ||
          a->modal == 6 || a->modal == 7 || a->modal == 18 || a->modal == 20 ||
          a->modal == 21 || (a->modal >= 27 && a->modal <= 32) ||
          (a->modal == 3 && a->selected >= 0 &&
           (a->doc.node[a->selected].type == CD_CLOCK ||
            cd_is_resistor(a->doc.node[a->selected].type) ||
            a->doc.node[a->selected].type == CD_CAPACITOR ||
            a->doc.node[a->selected].type == CD_CAPACITOR_POL)));
}
/* Return the event wait time until the next redraw or cursor blink. */
static int redraw_wait(bool active, bool dirty, bool blink, Uint64 now,
                       Uint64 last_frame) {
  Uint64 due = UINT64_MAX;
  if (active || dirty)
    due = last_frame + 17;
  if (blink)
    due = SDL_min(due, (now / 500 + 1) * 500);
  if (due == UINT64_MAX)
    return -1;
  return due <= now ? 0 : (int)SDL_min(due - now, (Uint64)1000);
}
/* All clocks, delays, scopes and R/C integration receive simulated seconds.
   Limit work per frame so a demanding circuit at 10x still processes UI
   events. No backlog is replayed after a speed change; under load actual speed
   is lower. */
static void advance_frame(App *a, double wall_seconds) {
  if (!simulation_active(a))
    return;
  double remaining = fmax(0, fmin(.1, wall_seconds)) * a->speed;
  double simulated_before = a->elapsed;
  Uint64 started = SDL_GetPerformanceCounter();
  bool audio_output=false;
  for(unsigned n=0;n<a->doc.nodes;n++)
    audio_output |= (a->doc.node[n].type==CD_SPEAKER || a->doc.node[n].type==CD_AUDIO_OUTPUT) &&
                    !a->doc.node[n].audio_mute;
  if(audio_output && a->circuit_audio && fabs(a->speed-1)<1e-9) {
    int queued=SDL_GetAudioStreamQueued(a->circuit_audio);
    if(queued>=0) {
      double buffered=(double)queued/(CD_AUDIO_RATE*sizeof(float));
      /* Recover a small missed slice on subsequent frames, rather than
         permanently draining the playback buffer after one slow frame. */
      remaining+=fmin(.01,fmax(0,.12-buffered-remaining));
    }
  }
  /* Audio needs sustained throughput, with a bounded slice for UI events. */
  double budget = audio_output ? .015 : a->speed > 1 ? .012 : .008;
  double frequency = (double)SDL_GetPerformanceFrequency();
  while (remaining > 0) {
    double step = fmin(remaining, audio_output ? .001 : cd_step_quantum(a->runtime));
    if (!cd_step(a->runtime, step)) {
      a->running = false;
      ed_memory_sync(&a->doc, a->runtime);
      notice(a, cd_error(a->runtime));
      return;
    }
    a->elapsed += step;
    remaining -= step;
    if ((SDL_GetPerformanceCounter() - started) / frequency >= budget)
      break;
  }
  if (!ed_memory_sync(&a->doc, a->runtime)) {
    a->running = false;
    notice(a, "Cannot preserve EEPROM contents: out of memory");
    return;
  }
  if (wall_seconds > 0) {
    double rate = (a->elapsed - simulated_before) / wall_seconds;
    double weight = 1 - exp(-wall_seconds / .5);
    a->actual_speed = a->speed_measured
                          ? a->actual_speed + weight * (rate - a->actual_speed)
                          : rate;
    a->speed_measured = true;
  }
}
/* Check whether a directory contains the editor's model configuration. */
static bool config_directory(const char *directory) {
  const char *files[] = {"defaults_passives.txt", "defaults_logic.txt",
                         "defaults_diodes.txt", "help.txt"};
  for (unsigned i = 0; i < sizeof files / sizeof files[0]; i++) {
    char path[ED_PATH_MAX + 64];
    snprintf(path, sizeof path, "%s/%s", directory, files[i]);
    FILE *f = fopen(path, "r");
    if (f) {
      fclose(f);
      return true;
    }
  }
  return false;
}
/* Locate the configuration directory and load the component model defaults. */
static void load_defaults(App *a) {
  ed_defaults_reset();
  const char *explicit_path = getenv("CIRCUIT_DREAMS_CONFIG_DIR");
  char chosen[ED_PATH_MAX] = "";
  if (explicit_path && *explicit_path)
    snprintf(chosen, sizeof chosen, "%s", explicit_path);
  else {
    char *preference = SDL_GetPrefPath("CircuitDreams", "CircuitDreams");
    if (preference) {
      snprintf(chosen, sizeof chosen, "%sconfig", preference);
      SDL_free(preference);
      if (!config_directory(chosen))
        *chosen = 0;
    }
    const char *base = SDL_GetBasePath();
    const char *suffixes[] = {"config", "../config",
                              "../share/circuit-dreams/config"};
    for (unsigned i = 0; base && !*chosen && i < 3; i++) {
      char candidate[ED_PATH_MAX];
      snprintf(candidate, sizeof candidate, "%s%s", base, suffixes[i]);
      if (config_directory(candidate))
        snprintf(chosen, sizeof chosen, "%s", candidate);
    }
#ifdef CD_DEFAULT_CONFIG_DIR
    if (!*chosen)
      snprintf(chosen, sizeof chosen, "%s", CD_DEFAULT_CONFIG_DIR);
#endif
  }
  if (!*chosen) {
    snprintf(a->defaults_message, sizeof a->defaults_message,
             "Config folder not found; using built-in generic models");
  } else
    ed_defaults_load(chosen, a->defaults_message, sizeof a->defaults_message);
  snprintf(a->defaults_path, sizeof a->defaults_path, "%s", chosen);
  notice(a, a->defaults_message);
}
static void designators_open(App *a, int kind);
static void overbar_open(App *a);
static void designators_review_open(App *a);
static bool panel_preferences_save(App *a);
static void checkpoint(App *a, const EdDocument *before);
/* SDL display scale is already expressed relative to output pixels. Do not
   multiply it by pixel density again (that would double-scale Retina displays).
 */
static void view_metrics(int w, int h, float dpi, float user, float *scale,
                         int *lw, int *lh) {
  if (!isfinite(dpi) || dpi <= 0)
    dpi = 1;
  float value = dpi * user;
  value = fminf(value, fminf((float)w / 768, (float)h / 420));
  if (value < .1f)
    value = .1f;
  *scale = value;
  *lw = (int)floorf(w / value + 1e-4f);
  *lh = (int)floorf(h / value + 1e-4f);
}
static const char *palette_groups[] = {"POWER", "PASSIVES", "LOGIC",
                                       "ICs",   "MISC",     "MEASUREMENTS"};
/* Choose the palette group for this component type. */
static int component_group(int t) {
  if(cd_is_regulator((cd_type)t)||cd_is_marker((cd_type)t))return 0;
  if((t>=CD_BUFFER244 && t<=CD_LM319))return 3;
  if(cd_is_opamp(t)||t==CD_LM386||t==CD_SN76489||t==CD_PSG_PLAYER||t==CD_SPEAKER)return 3;
  if(t==CD_AUDIO_OUTPUT)return 5;
  switch (t) {
  case CD_AC_SOURCE:
  case CD_BATTERY:
  case CD_PWR:
  case CD_GND:
  case CD_SUPPLY_TAP:
  case CD_GROUND_TAP:
    return 0;
  case CD_PNP:
  case CD_BC557:
  case CD_2N3906:
  case CD_TRANSFORMER:
  case CD_INDUCTOR:
  case CD_1N4148:
  case CD_NPN:
  case CD_BC547:
  case CD_CRYSTAL:
  case CD_RISO4:
  case CD_RISO5:
  case CD_RISO6:
  case CD_RISO7:
  case CD_RISO8:
  case CD_RNET4:
  case CD_RNET5:
  case CD_RNET6:
  case CD_RNET7:
  case CD_RNET8:
  case CD_RESISTOR:
  case CD_CAPACITOR:
  case CD_CAPACITOR_POL:
  case CD_DIODE:
  case CD_RECTIFIER:
  case CD_SCHOTTKY:
  case CD_ZENER:
  case CD_LED2:
  case CD_LED8:
  case CD_POTENTIOMETER:
  case CD_DISPLAY7:
  case CD_DISPLAY7_CA:
    return 1;
  case CD_AND:
  case CD_OR:
  case CD_NOT:
  case CD_XOR:
  case CD_NAND:
  case CD_NOR:
  case CD_XNOR:
    return 2;
  case CD_MCP7940N:
  case CD_EEPROM1026:
  case CD_CLOCK:
  case CD_HCT573:
  case CD_DECODER138:
  case CD_DECODER42:
  case CD_COMPARATOR85:
  case CD_COMPARATOR684:
  case CD_COMPARATOR686:
  case CD_COMPARATOR688:
  case CD_COUNTER16X:
  case CD_COUNTER19X:
  case CD_SHIFT595: case CD_SHIFT165: case CD_ENCODER148: case CD_DECODER139:
  case CD_TRANSCEIVER245: case CD_SCHMITT14: case CD_DRIVER4511:
  case CD_MUX2:
  case CD_NE555:
  case CD_LATCH:
  case CD_TFF:
  case CD_DFF:
  case CD_DFFA:
  case CD_JK:
  case CD_JKA:
    return 3;
  case CD_I2CMASTER:
  case CD_SCOPE:
  case CD_VOLTMETER:
  case CD_AMMETER:
    return 5;
  default:
    return 4;
  }
}
/* Negative rows are accordion headers; nonnegative rows are device types. */
static const char *diode_sections[] = {"Switching", "Rectifiers", "Schottky",
                                       "Zener", "LEDs"};
static const cd_type diode_types[] = {CD_DIODE, CD_RECTIFIER, CD_SCHOTTKY,
                                      CD_ZENER, CD_LED2};
/* Classify a diode for display in its palette subsection. */
static bool diode_family(int t) {
  return cd_is_diode((cd_type)t) || t == CD_LED2 || t == CD_LED8 || cd_is_display7(t);
}
static const char *palette_subsection_names[] = {
    "FLIP FLOPS",          "LATCHES", "SWITCHES",
    "PIN HEADER",          "MEMORY",  "RESISTORS (BUS)",
    "RESISTORS (ISOLATED)", "COMPARATORS", "ENCODERS/DECODERS", "COUNTERS", "SHIFT REGISTERS", "VOLTAGE REGULATORS", "OP-AMPS", "AUDIO AMPLIFIERS", "AUDIO", "BUFFERS / LINE DRIVERS", "ARITHMETIC"};
/* Identify a palette row as a subsection heading. */
static bool palette_subsection_row(int row) {
  return row <= -32 && row > -32 - (int)(sizeof palette_subsection_names / sizeof palette_subsection_names[0]);
}
/* Resolve the subsection represented by a palette row. */
static int palette_subsection(int t) {
  if(cd_is_parallel((cd_type)t))return 4;
  if(t==CD_LM319)return 7;
  if(t==CD_LATCH259)return 1;
  if(t==CD_ADDER283)return 16;
  if(t==CD_BUFFER244||t==CD_BUFFER240||t==CD_BUFFER541||t==CD_BUFFER95||t==CD_TRANSCEIVER245||t==CD_DRIVER75159)return 15;
  if(cd_is_opamp(t))return 12;
  if(t==CD_LM386)return 12;
  if(t==CD_SN76489||t==CD_PSG_PLAYER||t==CD_SPEAKER)return 14;
  if(cd_is_regulator((cd_type)t))return 11;
  if(t==CD_COMPARATOR686 || t==CD_COMPARATOR85 || t==CD_COMPARATOR684 || t==CD_COMPARATOR688)return 7;
  if(t==CD_COUNTER16X || t==CD_COUNTER19X || t==CD_MUX2)return 9;
  if(t==CD_SHIFT595 || t==CD_SHIFT165)return 10;
  if(t==CD_ENCODER148 || t==CD_DECODER139 || t==CD_DRIVER4511)return 8;
  if(t==CD_DECODER138 || t==CD_DECODER42)return 8;
  if (cd_isolated_resistors((cd_type)t))
    return 6;
  if (cd_resistor_elements((cd_type)t))
    return 5;
  if (t == CD_EEPROM1026 || t == CD_MCP7940N)
    return 4;
  if (cd_is_flipflop((cd_type)t))
    return 0;
  if (t == CD_LATCH || t == CD_HCT573)
    return 1;
  if (cd_is_push_button((cd_type)t) || t == CD_SWITCH || t == CD_SWITCH2 ||
      t == CD_SWITCH3 || t == CD_SPDT || cd_dip_positions((cd_type)t))
    return 2;
  if (cd_header_pins((cd_type)t))
    return 3;
  return -1;
}
/* Expand or collapse the selected palette subsection. */
static void palette_toggle_section(App *a, int row) {
  bool open = palette_subsection_row(row)
                  ? (a->palette_subsections & (1u << (-row - 32))) != 0
              : row == -31 ? a->transistors_open
              : row == -30 ? a->timers_open
                           : a->diodes_open;
  a->palette_subsections = 0;
  a->transistors_open = a->timers_open = a->diodes_open = false;
  a->diode_group = -1;
  if (open)
    return;
  if (palette_subsection_row(row))
    a->palette_subsections = 1u << (-row - 32);
  else if (row == -31)
    a->transistors_open = true;
  else if (row == -30)
    a->timers_open = true;
  else if (row == -20)
    a->diodes_open = true;
}
static const char *component_full(cd_type t);
/* Match a palette label against the search query. */
static bool palette_contains(const char *name,const char *query) {
  if(!*query) return true;
  for(;*name;name++) {
    const unsigned char *a=(const unsigned char *)name,*b=(const unsigned char *)query;
    while(*a && *b) {
      unsigned ca=*a>='A' && *a<='Z'?*a+('a'-'A'):*a;
      unsigned cb=*b>='A' && *b<='Z'?*b+('a'-'A'):*b;
      if(ca!=cb) break;
      a++;b++;
    }
    if(!*b) return true;
  }
  return false;
}
/* Check a component's names against the active palette search. */
static bool palette_type_matches(cd_type t,const char*query){
  if(palette_contains(component_full(t),query)||palette_contains(cd_type_name(t),query))return true;
  if(cd_is_logic(t))for(unsigned k=0;k<ed_model_count(t);k++){const EdModel*m=ed_model_at(t,k);if(m&&palette_contains(m->logic.part,query))return true;}
  return false;
}
/* Report whether the palette search is active. */
static bool palette_searching(const App *a) { return strlen(a->palette_search)>=3; }
/* Count the entries in a palette group after filtering. */
static int palette_rows(const App *a, int *rows) {
  int used = 0;
  if(palette_searching(a)) {
    for(int t=0;t<CD_TYPES;t++)
      if(ed_available((cd_type)t) && t!=CD_LM358 && t!=CD_MCP6002 && t!=CD_LED && t!=CD_JUNCTION &&
         palette_type_matches((cd_type)t,a->palette_search)) rows[used++]=t;
    if(palette_contains("SECTION BOX",a->palette_search))rows[used++]=ED_TOOL_SECTION;
    if(palette_contains("BUS LINE",a->palette_search))rows[used++]=ED_TOOL_BUS;
    if(palette_contains("BUS CONNECTOR",a->palette_search))rows[used++]=ED_TOOL_BUS_ENTRY;
    if(palette_contains("LOGIC ANALYSER",a->palette_search))rows[used++]=ED_TOOL_ANALYSER;
    return used;
  }
  for (int g = 0; g < 6; g++) {
    rows[used++] = -g - 2;
    if (a->palette_group != g)
      continue;
    for (int t = 0; t < CD_TYPES; t++)
      if (ed_available((cd_type)t) && t != CD_LED && t != CD_JUNCTION &&
          component_group(t) == g && !cd_is_transistor((cd_type)t) &&
          t != CD_NE555 && t != CD_CLOCK && palette_subsection(t) < 0 &&
          !diode_family(t))
        rows[used++] = t;
    if(g==4){rows[used++]=ED_TOOL_SECTION;rows[used++]=ED_TOOL_BUS;rows[used++]=ED_TOOL_BUS_ENTRY;}
    if(g==5)rows[used++]=ED_TOOL_ANALYSER;
    if(g==0) {
      rows[used++]=-43;
      if(a->palette_subsections&(1u<<11))for(int t=CD_REG7805;t<=CD_REG7912;t++)rows[used++]=t;
    }
    if (g == 3 || g == 4) {
      unsigned first = g == 3 ? 0 : 2, last = first + 2;
      for (unsigned section = first; section < last; section++) {
        rows[used++] = -32 - (int)section;
        if (a->palette_subsections & (1u << section))
          for (int t = 0; t < CD_TYPES; t++)
            if (ed_available((cd_type)t) &&
                palette_subsection(t) == (int)section)
              rows[used++] = t;
      }
    }
    if (g == 3) {
      for(unsigned section=7;section<=16;section++) {
        if(section==11 || section==13)continue;
        rows[used++]=-32-(int)section;
        if(a->palette_subsections & (1u<<section))
          for(int t=0;t<CD_TYPES;t++)
            if(ed_available((cd_type)t) && t!=CD_LM358 && t!=CD_MCP6002 && (!cd_is_opamp_section((cd_type)t)||t==CD_OPAMP_LM358) && palette_subsection(t)==(int)section)rows[used++]=t;
      }
      rows[used++] = -36;
      if (a->palette_subsections & (1u << 4)) {
        rows[used++] = CD_EEPROM1026;
        rows[used++] = CD_MCP7940N;
        for(int t=CD_ROM23128;t<=CD_SRAM1008;t++)rows[used++]=t;
      }
      rows[used++] = -30;
      if (a->timers_open) {
        rows[used++] = CD_NE555;
        rows[used++] = CD_CLOCK;
      }
    }
    if (g == 1) {
      for (unsigned order = 0; order < 2; order++) {
        unsigned section = 6 - order;
        rows[used++] = -32 - (int)section;
        if (a->palette_subsections & (1u << section))
          for (int t = 0; t < CD_TYPES; t++)
            if (palette_subsection(t) == (int)section)
              rows[used++] = t;
      }
      rows[used++] = -31;
      if (a->transistors_open) {
        rows[used++] = CD_NPN;
        rows[used++] = CD_BC547;
        rows[used++] = CD_PNP;
        rows[used++] = CD_BC557;
        rows[used++] = CD_2N3906;
      }
      rows[used++] = -20;
      if (a->diodes_open)
        for (int k = 0; k < 5; k++) {
          rows[used++] = -21 - k;
          if (a->diode_group == k) {
            rows[used++] = diode_types[k];
            if (k == 0)
              rows[used++] = CD_1N4148;
            if (k == 4) {
              rows[used++] = CD_LED8;
              rows[used++] = CD_DISPLAY7;
              rows[used++] = CD_DISPLAY7_CA;
            }
          }
        }
    }
  }
  return used;
}
/* Resolve a palette row to the component it represents. */
static int palette_type(const App *a, int index) {
  int rows[CD_TYPES + 48], count = palette_rows(a, rows);
  return index >= 0 && index < count ? rows[index] : -1;
}
/* Count the matching components in the palette. */
static int palette_count(const App *a) {
  int rows[CD_TYPES + 48];
  return palette_rows(a, rows);
}

/* Return the descriptive name displayed for a component type. */
static const char *component_full(cd_type t) {
  if((int)t==ED_TOOL_SECTION)return "SECTION BOX";
  if((int)t==ED_TOOL_BUS)return "BUS LINE";
  if((int)t==ED_TOOL_BUS_ENTRY)return "BUS CONNECTOR";
  if((int)t==ED_TOOL_ANALYSER)return "LOGIC ANALYSER";
  if(t>=CD_BUFFER244 && t<=CD_LM319)return cd_type_description(t);
  if(t==CD_OPAMP_LM358)return "OP-AMP";
  if(t==CD_LM358)return "LM358";
  if(t==CD_MCP6002)return "MCP6002";
  if(t==CD_LM386)return "LM386N-1";
  if(t==CD_SN76489)return "SN76489AN";
  if(t==CD_PSG_PLAYER)return "PSG PLAYER";
  if(t==CD_AUDIO_OUTPUT)return "AUDIO OUTPUT";
  if(cd_is_regulator(t)) { static const char *names[]={"7805 (+5V)","7809 (+9V)","7812 (+12V)","7905 (-5V)","7909 (-9V)","7912 (-12V)"};return names[t-CD_REG7805]; }
  if(t==CD_POWER_MARKER)return "POWER MARKER";
  if(t==CD_GROUND_MARKER)return "GROUND MARKER";
  switch(t) {
  case CD_SHIFT595:return "SHIFT REGISTER 595"; case CD_SHIFT165:return "SHIFT REGISTER 165";
  case CD_ENCODER148:return "PRIORITY ENCODER 148";case CD_DECODER139:return "DUAL DECODER 139";
  case CD_TRANSCEIVER245:return "BUS TRANSCEIVER 245";case CD_SCHMITT14:return "HEX SCHMITT 14";
  case CD_DRIVER4511:return "BCD DRIVER 4511";case CD_DISPLAY7:return "7 SEGMENT (CATHODE)";case CD_DISPLAY7_CA:return "7 SEGMENT (ANODE)";
  case CD_AC_SOURCE:return "AC SINE SOURCE";case CD_TRANSFORMER:return "TRANSFORMER";
  case CD_POTENTIOMETER:return "POTENTIOMETER";case CD_SPDT:return "SPDT SWITCH";default:break;
  }
  if (t == CD_NET_LABEL)
    return "NET LABEL";
  if (t == CD_PWR)
    return "POWER";
  if (t == CD_GND)
    return "GROUND";
  if (cd_isolated_resistors(t)) {
    static const char *names[] = {"4 RESISTOR NETWORK", "5 RESISTOR NETWORK",
                                  "6 RESISTOR NETWORK", "7 RESISTOR NETWORK",
                                  "8 RESISTOR NETWORK"};
    return names[cd_isolated_resistors(t) - 4];
  }
  if (t == CD_PUSH_NO)
    return "PUSH BUTTON (NO)";
  if (t == CD_PUSH_NC)
    return "PUSH BUTTON (NC)";
  if (t == CD_SUPPLY_TAP)
    return "POWER LINK";
  if (t == CD_GROUND_TAP)
    return "GROUND LINK";
  switch (t) {
  case CD_CLOCK:
    return "OSCILLATOR";
  case CD_BATTERY:
    return "BATTERY";
  case CD_CRYSTAL:
    return "CRYSTAL";
  case CD_MCP7940N:
    return "MCP7940N RTCC";
  case CD_I2CMASTER:
    return "I2C UTILITY";
  case CD_EEPROM1026:
    return "I2C EEPROM 1026";
  case CD_COUNTER19X:
    return "COUNTER 192-193";
  case CD_COUNTER16X:
    return "COUNTER 160-163";
  case CD_COMPARATOR684:
    return "COMPARATOR 682/684/685";
  case CD_COMPARATOR686:
    return "COMPARATOR 686/687";
  case CD_COMPARATOR688:
    return "COMPARATOR 688";
  case CD_COMPARATOR85:
    return "COMPARATOR 85";
  case CD_DECODER42:
    return "DECODER 42";
  case CD_DECODER138:
    return "DECODER 138";
  case CD_HCT573:
    return "74HCT573";
  case CD_HEADER1:
    return "HEADER 1 pin";
  case CD_HEADER2:
    return "HEADER 2 pins";
  case CD_HEADER3:
    return "HEADER 3 pins";
  case CD_HEADER4:
    return "HEADER 4 pins";
  case CD_HEADER8:
    return "HEADER 8 pins";
  case CD_RNET4:
    return "4 RESISTOR BUS";
  case CD_RNET5:
    return "5 RESISTOR BUS";
  case CD_RNET6:
    return "6 RESISTOR BUS";
  case CD_RNET7:
    return "7 RESISTOR BUS";
  case CD_RNET8:
    return "8 RESISTOR BUS";
  case CD_DIP2:
    return "DIP SWITCH (2 POS)";
  case CD_DIP4:
    return "DIP SWITCH (4 POS)";
  case CD_DIP8:
    return "DIP SWITCH (8 POS)";
  case CD_LED2:
    return "LED";
  case CD_VOLTMETER:
    return "VOLT METER";
  case CD_AMMETER:
    return "AMP METER";
  case CD_CAPACITOR:
    return "CAP NON-POLARISED";
  case CD_CAPACITOR_POL:
    return "CAP POLARISED";
  case CD_TFF:
    return "Flipflop (T)";
  case CD_DFF:
    return "Flipflop (D)";
  case CD_DFFA:
    return "Flipflop (D Adv)";
  case CD_JK:
    return "Flipflop (JK)";
  case CD_JKA:
    return "Flipflip (JK Adv)";
  case CD_SWITCH2:
    return "2 POLE SWITCH";
  case CD_SWITCH3:
    return "3 POLE SWITCH";
  case CD_LED8:
    return "8 LED ARRAY";
  default:
    return cd_type_name(t);
  }
}
/* Test whether the component is a logic gate. */
static bool is_logic_gate(cd_type t) { return t >= CD_AND && t <= CD_XNOR; }
/* Test whether the component is a capacitor. */
static bool is_capacitor(cd_type t) {
  return t == CD_CAPACITOR || t == CD_CAPACITOR_POL;
}
/* Test whether the component is a value. */
static bool is_value(cd_type t) {
  return cd_is_resistor(t) || is_capacitor(t) || t == CD_INDUCTOR;
}
/* Test whether the component is a meter. */
static bool is_meter(cd_type t) { return t == CD_VOLTMETER || t == CD_AMMETER; }
/* Test whether the component is a symbol. */
static bool is_symbol(cd_type t) {
  if(t==CD_POTENTIOMETER)return false;
  return t==CD_SPEAKER || t==CD_LM386 || cd_is_opamp_section(t) || t == CD_NET_LABEL || t == CD_INDUCTOR || cd_is_transistor(t) ||
         (is_value(t) && !cd_resistor_elements(t)) || t == CD_LED2 ||
         is_meter(t) || cd_is_diode(t);
}
static const char *led_colours[] = {"Red",          "Green",      "Yellow",
                                    "Ultra violet", "Warm white", "White",
                                    "Orange",       "Blue"};
static const unsigned char led_rgb[8][3] = {
    {255, 55, 45},   {65, 235, 100},  {255, 225, 40}, {190, 80, 255},
    {255, 219, 160}, {245, 250, 255}, {255, 145, 35}, {55, 135, 255}};
/* Calculate the largest palette scroll offset. */
static float max_palette_scroll(const App *a) {
  return fmaxf(0, palette_count(a) * PALETTE_ROW - (BOTTOM - 72 - PALETTE_TOP));
}
/* Calculate the largest inspector scroll offset. */
static float max_inspector_scroll(const App *a) {
  return fmaxf(0, TOP - 104 + 730 - (BOTTOM - 72));
}
#include "toolbar_layout.h"
/* Change panel visibility and keep focus and viewport state in sync. */
static void panels(App *a, int which) {
  float old_center = (LEFT + RIGHT) / 2.0f;
  if (which == 2) {
    if (!a->focus_mode) {
      a->restore_palette = a->palette_open;
      a->restore_inspector = a->inspector_open;
      a->palette_open = a->inspector_open = false;
      a->focus_mode = true;
    } else {
      a->palette_open = a->restore_palette;
      a->inspector_open = a->restore_inspector;
      a->focus_mode = false;
    }
  } else {
    if (which == 0)
      a->palette_open = !a->palette_open;
    else
      a->inspector_open = !a->inspector_open;
    a->focus_mode = false;
  }
  a->pan_x += (LEFT + RIGHT) / 2.0f - old_center;
  a->panning = false;
  if (a->drag >= 0) {
    if (memcmp(&a->doc, &a->drag_start, sizeof a->doc))
      checkpoint(a, &a->drag_start);
    a->drag = -1;
    a->section_resizing=false;
  }
  if (!panel_preferences_save(a))
    notice(a, a->designator_error);
  else
    notice(a, "G: gates | I: inspector | Tab: canvas focus / restore panels");
}
/* Recalculate viewport and renderer scaling while preserving the canvas centre. */
static void update_view(App *a) {
  int w, h;
  if (!SDL_GetRenderOutputSize(a->renderer, &w, &h) || w <= 0 || h <= 0)
    return;
  float old_x = (LEFT + RIGHT) / 2.0f, old_y = (TOP + BOTTOM) / 2.0f;
  float world_x = (old_x - a->pan_x) / a->zoom,
        world_y = (old_y - a->pan_y) / a->zoom;
  bool first = a->width == 0;
  a->dpi = SDL_GetWindowDisplayScale(a->window);
  if (!isfinite(a->dpi) || a->dpi <= 0)
    a->dpi = 1;
  view_metrics(w, h, a->dpi, a->ui_scale, &a->pixel_scale, &a->width,
               &a->height);
  SDL_SetRenderLogicalPresentation(a->renderer, 0, 0,
                                   SDL_LOGICAL_PRESENTATION_DISABLED);
  SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
  if (!first) {
    a->pan_x = (LEFT + RIGHT) / 2.0f - world_x * a->zoom;
    a->pan_y = (TOP + BOTTOM) / 2.0f - world_y * a->zoom;
  }
  a->palette_scroll = fminf(a->palette_scroll, max_palette_scroll(a));
  a->inspector_scroll = fminf(a->inspector_scroll, max_inspector_scroll(a));
}
/* Parse the persisted UI zoom value. */
static float preference_scale(const char *line) {
  float value;
  /* Start this revision at the requested 100%, regardless of an earlier
     default/preference. Future explicit choices use the UI3 format. */
  if (sscanf(line, "UI3 %f", &value) != 1 || !isfinite(value) || value < .75f ||
      value > 2.5f)
    return DEFAULT_UI_SCALE;
  return value;
}
/* Load or save the editor's UI scale setting. */
static void scale_preferences(App *a, bool write) {
  char *dir = SDL_GetPrefPath("CircuitDreams", "CircuitDreams");
  if (!dir)
    return;
  char path[2048];
  int len = snprintf(path, sizeof path, "%sui-scale.txt", dir);
  SDL_free(dir);
  if (len < 0 || len >= (int)sizeof path)
    return;
  FILE *file = fopen(path, write ? "w" : "r");
  if (!file)
    return;
  if (write)
    fprintf(file, "UI3 %.2f\n", a->ui_scale);
  else {
    char line[128];
    if (fgets(line, sizeof line, file))
      a->ui_scale = preference_scale(line);
  }
  fclose(file);
}
/* Shared design-dialog folder, independent of the current document filename. */
static const char *design_path_leaf(const char *path) {
  const char *leaf = path;
  for (const char *p = path; *p; p++) {
    if (*p == '/'
#ifdef _WIN32
        || *p == '\\'
#endif
    ) leaf = p + 1;
  }
  return leaf;
}
/* Show the current design and unsaved state in the window caption. */
static void update_window_title(App *a) {
  if (!a->window) return;
  char title[ED_PATH_MAX + ED_TITLE_MAX + 48];
  const char *leaf = design_path_leaf(a->path);
  snprintf(title,sizeof title,"Circuit Dreams - %s%s%s",*a->doc.title?a->doc.title:"(empty title)",
           *leaf?" - ":"",leaf);
  const char *current = SDL_GetWindowTitle(a->window);
  if (!current || strcmp(current, title)) SDL_SetWindowTitle(a->window, title);
}
/* Check that the path identifies an accessible design directory. */
static bool design_directory_exists(const char *path) {
  SDL_PathInfo info;
  return *path && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY;
}
/* Read or write the remembered native-dialog directory. */
static void design_directory_preferences(App *a, bool write) {
  char *directory = SDL_GetPrefPath("CircuitDreams", "CircuitDreams");
  if (!directory) return;
  char filename[2048];
  int count = snprintf(filename, sizeof filename, "%slast-design-directory.dat", directory);
  SDL_free(directory);
  if (count < 0 || count >= (int)sizeof filename) return;
  SDL_IOStream *file = SDL_IOFromFile(filename, write ? "wb" : "rb");
  if (!file) return;
  if (write) {
    /* NUL-framed UTF-8 also preserves spaces and newline characters in paths. */
    if (SDL_WriteIO(file, "DIR1", 4) == 4)
      SDL_WriteIO(file, a->last_design_directory, strlen(a->last_design_directory) + 1);
  } else {
    char magic[4], value[ED_PATH_MAX];
    size_t used = 0;
    if (SDL_ReadIO(file, magic, 4) == 4 && !memcmp(magic, "DIR1", 4))
      used = SDL_ReadIO(file, value, sizeof value);
    char extra;
    if (used && value[used - 1] == 0 && !memchr(value, 0, used - 1) &&
        SDL_ReadIO(file, &extra, 1) == 0 && SDL_GetIOStatus(file) == SDL_IO_STATUS_EOF &&
        design_directory_exists(value))
      SDL_strlcpy(a->last_design_directory, value, sizeof a->last_design_directory);
  }
  SDL_CloseIO(file);
}
#include "../src/atomic_save.h"
#include "recent_files.h"
/* Record a successful design path and its parent directory for later use. */
static void remember_design_directory(App *a, const char *path) {
  if (!path || !*path) return;
  char absolute[2 * ED_PATH_MAX + 2];
  bool rooted = *path == '/';
#ifdef _WIN32
  rooted |= *path == '\\' || (strlen(path) >= 3 && path[1] == ':' &&
                                      (path[2] == '/' || path[2] == '\\'));
  if (!rooted && strlen(path) >= 2 && path[1] == ':') return;
#endif
  int count;
  if (rooted) count = snprintf(absolute, sizeof absolute, "%s", path);
  else {
    char *cwd = SDL_GetCurrentDirectory();
    if (!cwd) return;
    size_t len = strlen(cwd);
    count = snprintf(absolute, sizeof absolute, "%s%s%s", cwd,
                     len && !*design_path_leaf(cwd) ? "" : "/", path);
    SDL_free(cwd);
  }
  if (count < 0 || count >= (int)sizeof absolute) return;
  const char *leaf = design_path_leaf(absolute);
  size_t length = (size_t)(leaf - absolute);
  if (!length || !*leaf) return;
  recent_remember(a, absolute);
  if (length >= sizeof a->last_design_directory) return;
  absolute[length] = 0; /* Keep the final separator, including drive/filesystem roots. */
  if (!design_directory_exists(absolute)) return;
  SDL_strlcpy(a->last_design_directory, absolute, sizeof a->last_design_directory);
  design_directory_preferences(a, true);
}
/* Choose the initial directory or file name for a native design dialog. */
static const char *design_dialog_location(App *a, int kind, char *value, size_t capacity) {
  const char *leaf = *a->path ? design_path_leaf(a->path) : "circuit.lg";
  if (!*leaf) leaf = "circuit.lg";
  if (!design_directory_exists(a->last_design_directory))
    return kind == 2 ? leaf : NULL;
  if (kind == 1) return a->last_design_directory;
  size_t len = strlen(a->last_design_directory);
  bool separator = a->last_design_directory[len - 1] == '/';
#ifdef _WIN32
  separator |= a->last_design_directory[len - 1] == '\\';
#endif
  int count = snprintf(value, capacity, "%s%s%s", a->last_design_directory,
                       separator ? "" : "/", leaf);
  return count >= 0 && (size_t)count < capacity ? value : leaf;
}

/* Try to give the window enough space for the requested UI scale. */
static void ensure_scale_window(App *a) {
  if (SDL_GetWindowFlags(a->window) & SDL_WINDOW_MAXIMIZED)
    return;
  int w, h;
  if (!SDL_GetWindowSize(a->window, &w, &h))
    return;
  float density = SDL_GetWindowPixelDensity(a->window),
        dpi = SDL_GetWindowDisplayScale(a->window);
  if (density <= 0 || dpi <= 0)
    return;
  int need_w = (int)ceilf(768 * dpi * a->ui_scale / density),
      need_h = (int)ceilf(420 * dpi * a->ui_scale / density);
  SDL_Rect usable;
  if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(a->window), &usable)) {
    need_w = (int)fminf(need_w, usable.w * .98f);
    need_h = (int)fminf(need_h, usable.h * .96f);
  }
  if (need_w > w || need_h > h)
    SDL_SetWindowSize(a->window, need_w > w ? need_w : w,
                      need_h > h ? need_h : h);
}
/* Apply and persist the requested UI zoom. */
static void change_ui_scale(App *a, float value) {
  a->ui_scale = fmaxf(.75f, fminf(2.5f, roundf(value * 4) / 4));
  ensure_scale_window(a);
  update_view(a);
  scale_preferences(a, true);
  a->panning = false;
  if (a->drag >= 0) {
    if (memcmp(&a->doc, &a->drag_start, sizeof a->doc))
      checkpoint(a, &a->drag_start);
    a->drag = -1;
    a->section_resizing=false;
  }
  a->capacity_notice = false;
  a->zoom_notice = true;
  a->message[0] = 0;
}
/* Cancel provisional routing and restore any modified wire state. */
static void wire_abort(App *a) {
  if (a->wire_provisional)
    a->doc = a->wire_start;
  a->wire_provisional = false;
  a->source = -1;
  memset(&a->wire_draft, 0, sizeof a->wire_draft);
}
/* Check whether the current document differs from the last saved state. */
static bool dirty(const App *a) {
  return a->recovered || memcmp(&a->doc, &a->saved, sizeof a->doc) != 0;
}

/* Store a snapshot in a bounded undo or redo stack. */
static void push(unsigned char **stack, unsigned *count, const EdDocument *d) {
  if (!stack[0]) return;
  if (*count == ED_HISTORY) {
    unsigned char *oldest = stack[0];
    memmove(stack, stack + 1, (ED_HISTORY - 1) * sizeof *stack);
    stack[--*count] = oldest;
  }
  history_store(stack[(*count)++], d);
}
/* Record the previous document and invalidate redo history. */
static void checkpoint(App *a, const EdDocument *before) {
  ed_bus_prune(&a->doc);ed_bus_sync(&a->doc);
  push(a->undo, &a->undos, before);
  a->redos = 0;
}
/* Translate editor probe selections into simulator analyser channels. */
static bool analyser_configure(App *a) {
 a->analyser_cursor_set[0]=a->analyser_cursor_set[1]=false;a->analyser_pan=0;
 cd_analyser_channel channels[8];ed_analyser_channels(&a->doc,channels);
 return cd_analyser_configure(a->runtime,channels,a->doc.analyser.mode,a->doc.analyser.trigger,a->doc.analyser.span>0?a->doc.analyser.span:.01);
}
/* Build a replacement simulator circuit from the current schematic. */
static bool rebuild(App *a) {
  ed_bus_prune(&a->doc);ed_bus_sync(&a->doc);
  a->document_generation++;
  if(a->circuit_audio)SDL_ClearAudioStream(a->circuit_audio);
  if (a->push_node >= 0)
    SDL_CaptureMouse(false);
  a->push_node = -1;
  if (!ed_memory_sync(&a->doc, a->runtime)) {
    notice(a, "Cannot preserve EEPROM contents: out of memory");
    return false;
  }
  memset(a->timing_point, 0, sizeof a->timing_point);
  memset(&a->timing_result, 0, sizeof a->timing_result);
  a->timing_pick = 0;
  memset(a->selection, 0, sizeof a->selection);
  memset(a->wire_selection, 0, sizeof a->wire_selection);
  a->banding = a->group_drag = false;
  char error[256];
  cd_circuit *c = ed_build_powered(&a->doc, !a->depowered, error, sizeof error);
  if (!c) {
    notice(a, error);
    return false;
  }
  cd_require_ground(c, true);
  if (!cd_reset(c)) {
    snprintf(a->message, sizeof a->message, "%s", cd_error(c));
    if (!ed_editable_fault(c)) {
      cd_destroy(c);
      return false;
    }
  }
  cd_destroy(a->runtime);
  a->runtime = c;
  if(a->analyser_open)analyser_configure(a);
  a->selected_wire = a->drag_wire = -1;
  a->running = false;
  a->elapsed = 0;
  a->speed_measured = false;
  return true;
}
/* Apply power and prepare the circuit to run. */
static bool power_up(App *a) {
  if (!a->depowered)
    return true;
  a->depowered = false;
  if (!rebuild(a)) {
    a->depowered = true;
    return false;
  }
  if (*cd_error(a->runtime)) {
    notice(a, cd_error(a->runtime));
    return false;
  }
  return true;
}
/* Toggle simulation without discarding the active circuit. */
static void run_pause(App *a) {
  if (!a->running && !power_up(a))
    return;
  a->running = !a->running;
  notice(a, a->running ? "Simulation running"
                       : "Simulation paused (power/state retained)");
}
/* Rebuild after an edit and record it in undo history if successful. */
static bool commit(App *a, const EdDocument *before) {
  bool resume = a->running;
  if (!rebuild(a)) {
    a->doc = *before;
    return false;
  }
  a->running = resume && !*cd_error(a->runtime);
  checkpoint(a, before);
  return true;
}
/* Apply a history change directly when the edit only affects live values. */
static bool live_value_history(App *a, const EdDocument *before,
                               const EdDocument *after) {
  if (before->nodes != after->nodes)
    return false;
  EdDocument compare = *before;
  bool changed = false;
  for (unsigned n = 0; n < before->nodes; n++)
    if (before->node[n].type == CD_CLOCK || is_value(before->node[n].type)) {
      changed |= before->node[n].rate != after->node[n].rate;
      compare.node[n].rate = after->node[n].rate;
      if (before->node[n].type == CD_POTENTIOMETER) {
        changed |= before->node[n].pot_position != after->node[n].pot_position;
        compare.node[n].pot_position = after->node[n].pot_position;
      }
      if (is_value(before->node[n].type)) {
        changed |=
            before->node[n].increment_unit != after->node[n].increment_unit;
        compare.node[n].increment_unit = after->node[n].increment_unit;
      }
    }
  for (unsigned n = 0; n < before->nodes; n++) {
    changed |= memcmp(before->node[n].notes, after->node[n].notes,
                      sizeof before->node[n].notes) != 0;
    changed |= strcmp(before->node[n].designator, after->node[n].designator) != 0;
    memcpy(compare.node[n].designator, after->node[n].designator,
           sizeof compare.node[n].designator);
    changed |= before->node[n].text_overbars != after->node[n].text_overbars;
    compare.node[n].text_overbars = after->node[n].text_overbars;
    changed |= before->node[n].note_alignment != after->node[n].note_alignment;
    compare.node[n].note_alignment = after->node[n].note_alignment;
    changed |=
        before->node[n].note_borderless != after->node[n].note_borderless;
    compare.node[n].note_borderless = after->node[n].note_borderless;
    changed |= before->node[n].section_box != after->node[n].section_box ||
        before->node[n].section_width != after->node[n].section_width ||
        before->node[n].section_height != after->node[n].section_height ||
        before->node[n].section_style != after->node[n].section_style ||
        before->node[n].section_colour != after->node[n].section_colour;
    compare.node[n].section_box=after->node[n].section_box;
    compare.node[n].section_width=after->node[n].section_width;
    compare.node[n].section_height=after->node[n].section_height;
    compare.node[n].section_style=after->node[n].section_style;
    compare.node[n].section_colour=after->node[n].section_colour;
    changed |= before->node[n].note_size != after->node[n].note_size;
    compare.node[n].note_size = after->node[n].note_size;
    changed |= strcmp(before->node[n].note_text, after->node[n].note_text) != 0;
    memcpy(compare.node[n].note_text, after->node[n].note_text,
           sizeof compare.node[n].note_text);
    memcpy(compare.node[n].notes, after->node[n].notes,
           sizeof compare.node[n].notes);
  }
  if (!changed || memcmp(&compare, after, sizeof compare))
    return false;
  for (unsigned n = 0; n < before->nodes; n++)
    if (before->node[n].rate != after->node[n].rate) {
      bool ok = before->node[n].type == CD_CLOCK
                    ? cd_clock_frequency(a->runtime, n, after->node[n].rate)
                    : cd_passive_value(a->runtime, n, after->node[n].rate);
      if (!ok)
        return false;
    }
  for (unsigned n = 0; n < before->nodes; n++)
    if (before->node[n].type == CD_POTENTIOMETER &&
        before->node[n].pot_position != after->node[n].pot_position &&
        !cd_potentiometer_position(a->runtime, n, after->node[n].pot_position))
      return false;
  return true;
}
/* Restore an undo or redo snapshot and transfer the previous state to the other stack. */
static void history(App *a, bool redo) {
  unsigned char **stack = redo ? a->redo : a->undo;
  unsigned *count = redo ? &a->redos : &a->undos;
  if (!*count) {
    notice(a, redo ? "Nothing to redo" : "Nothing to undo");
    return;
  }
  EdDocument *old = malloc(sizeof *old);
  if (!old) {
    notice(a, "Not enough memory to restore history");
    return;
  }
  *old = a->doc;
  history_restore(&a->doc, stack[*count - 1]);
  if (!live_value_history(a, old, &a->doc) && !rebuild(a)) {
    a->doc = *old;
    free(old);
    return;
  }
  (*count)--;
  push(redo ? a->undo : a->redo, redo ? &a->undos : &a->redos, old);
  free(old);
  a->selected = -1;
  a->source = -1;
  notice(a, redo ? "Redone" : "Undone");
}
/* Test whether the component is a switch. */
static bool is_switch(cd_type t) {
  return t == CD_SPDT || t == CD_SWITCH || t == CD_SWITCH2 || t == CD_SWITCH3;
}
/* Identify a component that connects to a named rail. */
static bool rail_tap(cd_type t) {
  return t == CD_SUPPLY_TAP || t == CD_GROUND_TAP;
}
/* Return the displayed component title. */
static const char *component_title(cd_type t) {
  if(cd_is_audio_device(t)||cd_is_regulator(t)||cd_is_marker(t)||t==CD_AC_SOURCE||t==CD_TRANSFORMER)return component_full(t);
  if(cd_is_display7(t)) return t==CD_DISPLAY7_CA?"7 SEGMENT (CA)":"7 SEGMENT (CC)";
  if(ed_standard_ic(t) || t==CD_POTENTIOMETER || t==CD_SPDT || cd_is_display7(t))return component_full(t);
  if (t == CD_NET_LABEL)
    return "NET LABEL";
  if (t == CD_PWR || t == CD_GND)
    return component_full(t);
  if (t == CD_BATTERY || t == CD_CRYSTAL || t == CD_MCP7940N ||
      t == CD_I2CMASTER || t == CD_EEPROM1026 || t == CD_CLOCK ||
      t == CD_HCT573 || t == CD_DECODER138 || t == CD_DECODER42 || t == CD_COMPARATOR85 || t == CD_COMPARATOR684 || t == CD_COMPARATOR686 || t == CD_COMPARATOR688 || t == CD_COUNTER16X || t == CD_COUNTER19X || t == CD_HEADER1 || t == CD_HEADER2 || t == CD_HEADER4 ||
      t == CD_HEADER8)
    return component_full(t);
  if (t == CD_DIP2)
    return "DIP SWITCH 2";
  if (t == CD_DIP4)
    return "DIP SWITCH 4";
  if (t == CD_DIP8)
    return "DIP SWITCH 8";
  static const char *nets[] = {"4 RESISTOR BUS", "5 RESISTOR BUS",
                               "6 RESISTOR BUS", "7 RESISTOR BUS",
                               "8 RESISTOR BUS"};
  if (cd_isolated_resistors(t)) {
    static const char *names[] = {"4 RESISTOR NETWORK", "5 RESISTOR NETWORK",
                                  "6 RESISTOR NETWORK", "7 RESISTOR NETWORK",
                                  "8 RESISTOR NETWORK"};
    return names[cd_isolated_resistors(t) - 4];
  }
  if (cd_resistor_elements(t))
    return nets[cd_resistor_elements(t) - 4];
  if (t == CD_PUSH_NO)
    return "BUTTON NO";
  if (t == CD_PUSH_NC)
    return "BUTTON NC";
  if (t == CD_SUPPLY_TAP)
    return "POWER LINK";
  if (t == CD_GROUND_TAP)
    return "GROUND LINK";
  switch (t) {
  case CD_HCT573:
    return "OCTAL LATCH 573";
  case CD_MUX2:
    return "QUAD MUX 2:1";
  case CD_NOTE:
    return "NOTE";
  case CD_HEADER1:
    return "1 PIN HEADER";
  case CD_HEADER2:
    return "2 PIN HEADER";
  case CD_HEADER3:
    return "HEADER 3 pins";
  case CD_HEADER4:
    return "4 PIN HEADER";
  case CD_HEADER8:
    return "8 PIN HEADER";
  case CD_TFF:
    return "Flipflop(T)";
  case CD_DFF:
    return "Flipflop(D)";
  case CD_DFFA:
    return "Flipflop(D+)";
  case CD_JK:
    return "Flipflop(JK)";
  case CD_JKA:
    return "Flipflip(JK+)";
  case CD_SWITCH2:
    return "2P SW";
  case CD_SWITCH3:
    return "3P SW";
  case CD_LED8:
    return "8 LED ARRAY";
  default:
    return cd_type_name(t);
  }
}





/* Annotation bounds extend beyond header geometry without moving terminals. */

static float sx(const App *a, float x) { return a->pan_x + x * a->zoom; }
/* Convert a world Y coordinate to a screen Y coordinate. */
static float sy(const App *a, float y) { return a->pan_y + y * a->zoom; }
/* Convert a screen X coordinate to a world X coordinate. */
static float wx(const App *a, float x) { return (x - a->pan_x) / a->zoom; }
/* Convert a screen Y coordinate to a world Y coordinate. */
static float wy(const App *a, float y) { return (y - a->pan_y) / a->zoom; }
/* Round a world coordinate to the schematic grid. */
static float snap(float x) { return roundf(x / 16) * 16; }
/* Restore the initial canvas zoom state. */
static void reset_canvas_zoom(App *a, float x, float y) {
  float vx = wx(a, x), vy = wy(a, y);
  a->zoom = 1;
  a->pan_x = x - vx;
  a->pan_y = y - vy;
  notice(a, "Canvas zoom 100%");
}
/* Test whether a point falls inside the specified rectangle. */
static bool inside(float x, float y, float rx, float ry, float w, float h) {
  return x >= rx && y >= ry && x < rx + w && y < ry + h;
}
/* Test whether a screen point lies within the schematic canvas. */
static bool canvas(const App *a, float x, float y) {
  return inside(x, y, LEFT, TOP, RIGHT - LEFT, BOTTOM - TOP);
}
/* Every pivot lies on the terminal lattice, so rotations and mirrors preserve
 * it. */

/* Use the same pivot for painting, terminal positions and inverse picking. */

static void rotate_node(App *a, int index) {
  if (index < 0 || (unsigned)index >= a->doc.nodes || a->drag >= 0 || a->doc.node[index].section_box)
    return;
  EdDocument before = a->doc;
  a->doc.node[index].rotation =
      (a->doc.node[index].rotation +
       ((a->doc.node[index].mirror == 1 || a->doc.node[index].mirror == 2)
            ? 3
            : 1)) %
      4;
  checkpoint(
      a,
      &before); /* layout only: preserve live simulation and capacitor charge */
  a->selected = index;
  notice(a, "Rotated 90 degrees clockwise");
}
/* Mirror the node. */
static void mirror_node(App *a, unsigned axis) {
  if (a->selected < 0 || a->drag >= 0 || a->doc.node[a->selected].section_box)
    return;
  EdDocument before = a->doc;
  a->doc.node[a->selected].mirror ^= axis;
  checkpoint(a, &before);
  notice(a, axis == 1 ? "Flipped horizontally" : "Flipped vertically");
}
/* Resolve a component terminal to a screen position. */
static void pin(const App *a, unsigned n, bool out, unsigned p, float *x, float *y) {
  ed_node_pin(&a->doc.node[n], out, p, !a->drawing_node, x, y);
  *x = sx(a, *x);
  *y = sy(a, *y);
}
/* Find the visible terminal under the pointer. */
static bool hit_pin(const App *a, float x, float y, int *node, int *p,
                    bool *out) {
  for (int i = (int)a->doc.nodes - 1; i >= 0; i--)
    for (int side = 0; side < 2; side++) {
      if (a->doc.node[i].type == CD_JUNCTION)
        continue;
      unsigned count = side ? ed_visible_outputs(&a->doc.node[i])
                            : ed_visible_inputs(&a->doc.node[i]);
      for (unsigned j = 0; j < count; j++) {
        float px, py;
        pin(a, (unsigned)i, side != 0, j, &px, &py);
        if (fabsf(x - px) <= 9 && fabsf(y - py) <= 9) {
          *node = i;
          *p = (int)j;
          *out = side != 0;
          return true;
        }
      }
    }
  return false;
}
/* Coincident terminals still need an explicit net connection in the document.
 */
static bool attach_rail(App *a, unsigned rail, unsigned target, bool out,
                        unsigned p) {
  float rx, ry, tx, ty;
  pin(a, rail, true, 0, &rx, &ry);
  pin(a, target, out, p, &tx, &ty);
  EdNode *n = &a->doc.node[rail];
  float old_x = n->x, old_y = n->y;
  n->x += (tx - rx) / a->zoom;
  n->y += (ty - ry) / a->zoom;
  for (unsigned w = 0; w < a->doc.wires; w++) {
    const EdWire *wire = &a->doc.wire[w];
    if ((wire->source == rail && !(wire->flags & 1) && wire->output == 0 &&
         wire->target == target && ((wire->flags & 2) != 0) == out &&
         wire->input == p) ||
        (wire->target == rail && (wire->flags & 2) && wire->input == 0 &&
         wire->source == target && !(wire->flags & 1) == out &&
         wire->output == p))
      return true;
  }
  char error[256];
  if (ed_join(&a->doc, rail, true, 0, target, out, p, error, sizeof error))
    return true;
  n->x = old_x;
  n->y = old_y;
  notice(a, error);
  return false;
}
/* Complete a rail placement or connection gesture. */
static bool drop_rail(App *a, unsigned rail) {
  float rx, ry;
  int best_node = -1;
  unsigned best_pin = 0;
  bool best_out = false;
  float best = INFINITY;
  pin(a, rail, true, 0, &rx, &ry);
  for (unsigned target = 0; target < a->doc.nodes; target++) {
    if (target == rail)
      continue;
    const EdNode *n = &a->doc.node[target];
    for (unsigned side = 0; side < 2; side++) {
      unsigned count = side ? ed_visible_outputs(n) : ed_visible_inputs(n);
      for (unsigned p = 0; p < count; p++) {
        float x, y;
        pin(a, target, side != 0, p, &x, &y);
        float distance = (rx - x) * (rx - x) + (ry - y) * (ry - y);
        if (fabsf(rx - x) <= 9 && fabsf(ry - y) <= 9 && distance < best) {
          best = distance;
          best_node = (int)target;
          best_pin = p;
          best_out = side != 0;
        }
      }
    }
  }
  return best_node >= 0 &&
         attach_rail(a, rail, (unsigned)best_node, best_out, best_pin);
}

/* Encode a component terminal so contacts can be compared consistently. */
static unsigned contact_key(const App *a, unsigned node, bool out,
                            unsigned pinno) {
  /* Junction I/O terminals are aliases of one physical contact. */
  return node * CD_PIN_STRIDE +
         (a->doc.node[node].type == CD_JUNCTION || out ? CD_PIN_OUTPUT : 0) +
         pinno;
}
static bool attach_net_wire(App *a, unsigned node);
/* Connect compatible terminals that meet after an edit. */
static bool attach_contacts(App *a, unsigned node) {
  if (node >= a->doc.nodes)
    return false;
  bool added = false;
  for (unsigned side = 0; side < 2; side++) {
    unsigned count = a->doc.node[node].type == CD_JUNCTION ? (side ? 1 : 0)
                     : side ? ed_visible_outputs(&a->doc.node[node])
                            : ed_visible_inputs(&a->doc.node[node]);
    for (unsigned pinno = 0; pinno < count; pinno++) {
      float x, y;
      pin(a, node, side != 0, pinno, &x, &y);
      for (unsigned other = 0; other < a->doc.nodes; other++)
        if (other != node)
          for (unsigned os = 0; os < 2; os++) {
            unsigned pc = a->doc.node[other].type == CD_JUNCTION ? (os ? 1 : 0)
                          : os ? ed_visible_outputs(&a->doc.node[other])
                               : ed_visible_inputs(&a->doc.node[other]);
            for (unsigned op = 0; op < pc; op++) {
              float ox, oy;
              pin(a, other, os != 0, op, &ox, &oy);
              if (fabsf(ox - x) > .01f || fabsf(oy - y) > .01f)
                continue;
              unsigned key = contact_key(a, node, side != 0, pinno),
                       okey = contact_key(a, other, os != 0, op);
              bool exists = false;
              for (unsigned w = 0; w < a->doc.wires; w++) {
                const EdWire *wire = &a->doc.wire[w];
                unsigned ka = contact_key(a, wire->source, !(wire->flags & 1),
                                          wire->output);
                unsigned kb = contact_key(a, wire->target,
                                          (wire->flags & 2) != 0, wire->input);
                exists |=
                    (ka == key && kb == okey) || (ka == okey && kb == key);
              }
              if (!exists) {
                char error[256];
                if (ed_join(&a->doc, node, side != 0, pinno, other, os != 0, op,
                            error, sizeof error))
                  added = true;
                else
                  notice(a, error);
              }
            }
          }
    }
  }
  if (a->doc.node[node].type == CD_NET_LABEL)
    added |= attach_net_wire(a, node);
  return added;
}
/* Count the wires incident on a junction. */
static unsigned junction_connections(const App *a, unsigned node) {
  unsigned degree = 0;
  for (unsigned w = 0; w < a->doc.wires; w++)
    degree += (a->doc.wire[w].source == node) + (a->doc.wire[w].target == node);
  return degree;
}
/* Decide whether a junction should be drawn as a filled dot. */
static bool junction_blob(const App *a, unsigned node) {
  if (a->doc.node[node].type != CD_JUNCTION)
    return false;
  unsigned degree = junction_connections(a, node);
  for (unsigned k = 0; k < a->doc.wires; k++) {
    const EdWire *wire = &a->doc.wire[k];
    unsigned other = wire->source == node   ? wire->target
                     : wire->target == node ? wire->source
                                            : a->doc.nodes;
    if (other >= a->doc.nodes || a->doc.node[other].type != CD_NET_LABEL ||
        a->doc.node[other].net_tag)
      continue;
    float x, y;
    pin(a, other, false, 0, &x, &y);
    if (fabsf(wx(a, x) - a->doc.node[node].x) < .01f &&
        fabsf(wy(a, y) - a->doc.node[node].y) < .01f)
      degree--;
  }
  return degree >= 3;
}
/* Identify a junction that serves as an open wire endpoint. */
static bool wire_end(const App *a, unsigned node) {
  return a->doc.node[node].type == CD_JUNCTION &&
         junction_connections(a, node) == 1;
}
/* Find the component under the pointer. */
static int hit_node(const App *a, float x, float y) {
  for (int i = (int)a->doc.nodes - 1; i >= 0; i--) {
    if (a->doc.node[i].section_box) continue;
    if (a->doc.node[i].type == CD_JUNCTION &&
        hypotf(x - sx(a, a->doc.node[i].x), y - sy(a, a->doc.node[i].y)) < 8)
      return i;
    if(a->doc.node[i].bus_segment) {
      float ax,ay,dx,dy;ed_bus_connection(&a->doc,(unsigned)i,&ax,&ay,&dx,&dy);
      float bx=sx(a,a->doc.node[i].x),by=sy(a,a->doc.node[i].y+44);ax=sx(a,ax);ay=sy(a,ay);dx=ax-bx;dy=ay-by;
      float length=dx*dx+dy*dy,t=length?fmaxf(0,fminf(1,((x-bx)*dx+(y-by)*dy)/length)):0;
      if(hypotf(x-bx-t*dx,y-by-t*dy)<7)return i;
    }
    float px = wx(a, x), py = wy(a, y);
    ed_node_point(&a->doc.node[i], &px, &py, true);
    if (a->doc.node[i].type == CD_NET_LABEL && !a->doc.node[i].net_tag) {
      if (inside(px, py, a->doc.node[i].x, a->doc.node[i].y + 24,
                 ed_node_width(&a->doc.node[i]), 16))
        return i;
      continue;
    }
    if (inside(px, py, a->doc.node[i].x, a->doc.node[i].y,
               ed_node_width(&a->doc.node[i]), ed_node_height(&a->doc.node[i])))
      return i;
  }
  /* Empty interiors stay click-through, even when the box was added last. */
  for(int i=(int)a->doc.nodes-1;i>=0;i--)if(a->doc.node[i].section_box) {
    const EdNode*n=&a->doc.node[i];float px=wx(a,x),py=wy(a,y),tol=6/a->zoom;
    if(px>=n->x-tol && px<=n->x+n->section_width+tol && py>=n->y-tol && py<=n->y+n->section_height+tol &&
       (fabsf(px-n->x)<tol || fabsf(px-n->x-n->section_width)<tol || fabsf(py-n->y)<tol || fabsf(py-n->y-n->section_height)<tol))return i;
  }
  return -1;
}
/* Set the current SDL drawing colour. */
static void color(App *a, int r, int g, int b) {
  SDL_SetRenderDrawColor(a->renderer, (Uint8)r, (Uint8)g, (Uint8)b, 255);
}
/* Draw a filled rectangle in editor coordinates. */
static void fill(App *a, float x, float y, float w, float h, int r, int g,
                 int b) {
  SDL_FRect rect = {x, y + a->draw_y, w, h};
  color(a, r, g, b);
  SDL_RenderFillRect(a->renderer, &rect);
}
/* Draw a rectangular outline in editor coordinates. */
static void border(App *a, float x, float y, float w, float h, int r, int g,
                   int b) {
  SDL_FRect rect = {x, y + a->draw_y, w, h};
  color(a, r, g, b);
  SDL_RenderRect(a->renderer, &rect);
}
/* Prepare display text for the main. */
static void text(App *a, float x, float y, const char *s) {
  color(a, 213, 224, 238);
  if (a->drawing_node) {
    size_t length=strlen(s)+1;
    if (a->label_count < ED_NODE_LABELS && length<=sizeof a->label_text-a->label_bytes) {
      float scale_x, scale_y;
      SDL_GetRenderScale(a->renderer, &scale_x, &scale_y);
      NodeLabel *label = &a->labels[a->label_count++];
      label->font = scale_x / a->pixel_scale;
      label->overbars = a->text_overbars;
      label->x = x * label->font;
      label->y = (y + a->draw_y) * scale_y / a->pixel_scale;
      label->text_offset=a->label_bytes;
      memcpy(a->label_text+a->label_bytes,s,length);a->label_bytes+=length;
    }
    return;
  }
  /* Font scaling must not scale the canvas scissor with it. */
  SDL_Rect saved_clip;
  float scale_x, scale_y;
  SDL_GetRenderScale(a->renderer, &scale_x, &scale_y);
  bool adjust = SDL_RenderClipEnabled(a->renderer) &&
                (fabsf(scale_x - a->pixel_scale) > .0001f ||
                 fabsf(scale_y - a->pixel_scale) > .0001f);
  if (adjust) {
    SDL_GetRenderClipRect(a->renderer, &saved_clip);
    float fx = scale_x / a->pixel_scale, fy = scale_y / a->pixel_scale;
    int left = (int)floorf(saved_clip.x / fx),
        top = (int)floorf(saved_clip.y / fy);
    SDL_Rect clip = {left, top,
                     (int)ceilf((saved_clip.x + saved_clip.w) / fx) - left,
                     (int)ceilf((saved_clip.y + saved_clip.h) / fy) - top};
    SDL_SetRenderClipRect(a->renderer, &clip);
  }
  if (!cd_font_markup_text(&a->font, a->renderer, x, y + a->draw_y, s, 0, a->text_overbars))
    SDL_RenderDebugText(a->renderer, x, y + a->draw_y, s);
  if (adjust)
    SDL_SetRenderClipRect(a->renderer, &saved_clip);
}
/* Glyphs get only 0 or 90 degrees, never reflected or upside down. Their
   positions still follow the exact component transform used by its terminals.
 */
static void draw_node_labels(App *a, const EdNode *node, const SDL_Rect *clip) {
  SDL_Texture *parent_target = SDL_GetRenderTarget(a->renderer);
  for (unsigned i = 0; i < a->label_count; i++) {
    NodeLabel *label = &a->labels[i];
    const char *value=a->label_text+label->text_offset;
    float width = 8 * (float)ed_text_columns(value,label->overbars) * label->font,
          height = 16 * label->font;
    if (width <= 0 || height <= 0)
      continue;
    int tw = (int)ceilf(width * a->pixel_scale),
        th = (int)ceilf(height * a->pixel_scale);
    if (!a->label_texture || tw > a->label_w || th > a->label_h) {
      SDL_DestroyTexture(a->label_texture);
      a->label_w = tw > a->label_w ? tw : a->label_w;
      a->label_h = th > a->label_h ? th : a->label_h;
      a->label_texture =
          SDL_CreateTexture(a->renderer, SDL_PIXELFORMAT_RGBA8888,
                            SDL_TEXTUREACCESS_TARGET, a->label_w, a->label_h);
      if (!a->label_texture)
        continue;
      SDL_SetTextureBlendMode(a->label_texture, SDL_BLENDMODE_BLEND);
    }
    SDL_SetRenderTarget(a->renderer, a->label_texture);
    SDL_SetRenderViewport(a->renderer, NULL);
    SDL_SetRenderClipRect(a->renderer, NULL);
    SDL_SetRenderScale(a->renderer, a->pixel_scale * label->font,
                       a->pixel_scale * label->font);
    SDL_SetRenderDrawColor(a->renderer, 0, 0, 0, 0);
    SDL_RenderClear(a->renderer);
    color(a, 213, 224, 238);
    if (!cd_font_markup_text(&a->font, a->renderer, 0, 4, value, 0, label->overbars))
      SDL_RenderDebugText(a->renderer, 0, 4, value);
    SDL_SetRenderTarget(a->renderer, parent_target);
    SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
    SDL_SetRenderClipRect(a->renderer, clip);
    float cx = node->x + (label->x + width / 2 - 8) / a->zoom;
    float cy = node->y + (label->y + 4 * label->font - 8) / a->zoom;
    ed_node_point(node, &cx, &cy, false);
    SDL_FRect source = {0, 0, (float)tw, (float)th};
    SDL_FRect dest = {sx(a, cx) - width / 2, sy(a, cy) - height / 2, width,
                      height};
    SDL_RenderTextureRotated(a->renderer, a->label_texture, &source, &dest,
                             node->rotation % 2 ? 90 : 0, NULL, SDL_FLIP_NONE);
  }
}
/* Draw a string with the requested editor text formatting. */
static void formatted_text(App *a,float x,float y,const char *value,bool enabled) {
  bool previous=a->text_overbars;a->text_overbars=enabled;text(a,x,y,value);a->text_overbars=previous;
}
/* Draw text using the editor's heading style. */
static void title(App *a, float x, float y, const char *s) {
  SDL_SetRenderScale(a->renderer, 2 * a->pixel_scale, 2 * a->pixel_scale);
  text(a, x / 2, y / 2, s);
  SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
}
/* Register a visible child-window control and draw its keyboard focus. */
static void child_control(App *a, float x, float y, float w, float h,
                          bool field) {
  if (!a->child_collecting || a->child_count == SDL_arraysize(a->child_controls) ||
      w <= 0 || h <= 0 || x + w / 2 < 0 || x + w / 2 >= WIDTH ||
      y + h / 2 < 0 || y + h / 2 >= HEIGHT)
    return;
  unsigned index = a->child_count++;
  a->child_controls[index].bounds = (SDL_FRect){x, y, w, h};
  a->child_controls[index].field = field;
  a->child_controls[index].dismiss = false;
  if ((int)index == a->child_focus) {
    border(a, x, y, w, h, 255, 225, 137);
    if (w > 4 && h > 4)
      border(a, x + 1, y + 1, w - 2, h - 2, 255, 225, 137);
  }
}
/* Draw a toolbar or dialog button with its selected state. */
static void button(App *a, float x, float y, float w, const char *label,
                   bool active) {
  bool hover = inside(a->mx, a->my, x, y + a->draw_y, w, 28);
  fill(a, x, y, w, 28,
       active  ? 29
       : hover ? 48
               : 34,
       active  ? 105
       : hover ? 66
               : 45,
       active  ? 110
       : hover ? 86
               : 61);
  border(a, x, y, w, 28, active ? 68 : 63, active ? 208 : 79,
         active ? 185 : 100);
  text(a, x + 9, y + 10, label);
  unsigned count = a->child_count;
  child_control(a, x, y, w, 28, false);
  if (a->child_count > count)
    a->child_controls[count].dismiss =
        !strcmp(label, "Close") || !strcmp(label, "Back");
}

/* Reuse the button appearance for editable fields. */
static void child_field(App *a, float x, float y, float w, const char *value,
                        bool active) {
  bool collecting = a->child_collecting;
  a->child_collecting = false;
  button(a, x, y, w, value, active);
  a->child_collecting = collecting;
  child_control(a, x, y, w, 28, true);
}
/* I/O is descriptive text in built-in pin captions, not an active-LOW O. */
static const char *pin_markup(const char *source,bool enabled,char out[128]) {
  if(!enabled)return source;
  size_t used=0;
  for(size_t i=0;source[i]&&used+1<128;i++) {
    if(source[i]=='/'&&i&&source[i-1]=='I'&&source[i+1]=='O'&&used+2<128)out[used++]='/';
    out[used++]=source[i];
  }
  out[used]=0;return out;
}
/* Resolve the display name for a terminal index. */
static const char *pin_name(cd_type t, unsigned p) {
  if(cd_is_opamp_section(t)){static const char*names[]={"+","-","V+","V-"};return p<4?names[p]:"";}
  if(cd_is_opamp(t)){static const char*names[]={"A + (3)","A - (2)","B + (5)","B - (6)","V+ (8)","V- (4)"};return p<6?names[p]:"";}
  if(t==CD_LM386){static const char*names[]={"IN + (3)","IN - (2)","GAIN (1)","GAIN (8)","BYPASS (7)","VS (6)","GND (4)"};return p<7?names[p]:"";}
  if(t==CD_SN76489){static const char*names[]={"D0 (3)","D1 (2)","D2 (1)","D3 (15)","D4 (13)","D5 (12)","D6 (11)","D7 (10)","/CE (6)","/WE (5)","CLK (14)","VCC (16)","GND (8)"};return p<13?names[p]:"";}
  if(t==CD_PSG_PLAYER)return p==0?"READY":p==1?"VCC":"GND";
  if(t==CD_AUDIO_OUTPUT||t==CD_SPEAKER)return p?"RETURN -":"SIGNAL +";
  if(cd_is_regulator(t))return p?(t>=CD_REG7905?"GND (1)":"GND (2)"):(t>=CD_REG7905?"IN (2)":"IN (1)");
  if(t==CD_TRANSFORMER)return p?"P2":"P1";
  if(t==CD_AC_SOURCE)return "-";
  if(t==CD_SCOPE)return p?"REF -":"SIG +";
  if(ed_standard_ic(t) && (p<cd_type_signal_inputs(t)||t==CD_LM319))return ed_standard_pin(t,false,p);
  if(cd_is_display7(t)) {static const char *names[]={"a","b","c","d","e","f","g","dp","COMMON -"};return p==8 && t==CD_DISPLAY7_CA?"COMMON +":names[p];}
  if(t==CD_POTENTIOMETER)return p?"B":"A";
  if(t==CD_SPDT)return "COM";
  if (t == CD_MCP7940N) {
    static const char *pins[] = {"SCL (6)", "SDA (5) I/O", "X1 (1)", "X2 (2)",
                                 "VBAT (3)"};
    return p < 5 ? pins[p] : NULL;
  }
  if (t == CD_I2CMASTER)
    return p == 0 ? "SCL I/O" : "SDA I/O";
  if (t == CD_BATTERY)
    return "-";
  if (t == CD_CRYSTAL)
    return "X1";
  if (t == CD_EEPROM1026) {
    static const char *pins[] = {"SCL (6)", "SDA (5) I/O", "A1 (2)",
                                 "A2 (3)",  "WP (7)",      "NC (1)"};
    return p < 6 ? pins[p] : NULL;
  }
  if (t == CD_COUNTER19X) {
    static const char *pins[]={"UP (5)","DOWN (4)","D0 (15)","D1 (1)","D2 (10)","D3 (9)","/LOAD (11)","CLR (14)"};
    return p<8?pins[p]:NULL;
  }
  if (t == CD_COUNTER16X) {
    static const char *pins[]={"CLK (2)","D0 (3)","D1 (4)","D2 (5)","D3 (6)","/LOAD (9)","ENP (7)","ENT (10)","/CLR (1)"};
    return p<9?pins[p]:NULL;
  }
  if(t==CD_COMPARATOR686) {
    static const char *pins[]={"P0 (3)","P1 (5)","P2 (8)","P3 (10)","P4 (13)","P5 (15)","P6 (17)","P7 (20)",
      "Q0 (4)","Q1 (6)","Q2 (9)","Q3 (11)","Q4 (14)","Q5 (16)","Q6 (19)","Q7 (21)","/G1 (2)","/G2 (23)","NC (7)","NC (18)"};
    return p<20?pins[p]:NULL;
  }
  if (t == CD_COMPARATOR684 || t == CD_COMPARATOR688) {
    static const char *pins[]={"P0 (2)","P1 (4)","P2 (6)","P3 (8)","P4 (11)","P5 (13)","P6 (15)","P7 (17)",
      "Q0 (3)","Q1 (5)","Q2 (7)","Q3 (9)","Q4 (12)","Q5 (14)","Q6 (16)","Q7 (18)","/G (1)"};
    return p<(t==CD_COMPARATOR688?17u:16u)?pins[p]:NULL;
  }
  if (t == CD_COMPARATOR85) {
    static const char *pins[] = {"A0 (10)", "A1 (12)", "A2 (13)", "A3 (15)",
      "B0 (9)", "B1 (11)", "B2 (14)", "B3 (1)", "I_GT (4)", "I_EQ (3)", "I_LT (2)"};
    return p < 11 ? pins[p] : NULL;
  }
  if (t == CD_DECODER42) {
    static const char *pins[] = {"A0 (15)", "A1 (14)", "A2 (13)", "A3 (12)"};
    return p < 4 ? pins[p] : NULL;
  }
  if (t == CD_DECODER138) {
    static const char *pins[] = {"A (1)", "B (2)", "C (3)", "/G2A (4)", "/G2B (5)", "G1 (6)"};
    return p < 6 ? pins[p] : NULL;
  }
  if (t == CD_HCT573) {
    static const char *pins[] = {"1D (2)",  "2D (3)", "3D (4)", "4D (5)",
                                 "5D (6)",  "6D (7)", "7D (8)", "8D (9)",
                                 "LE (11)", "/OE (1)"};
    return p < 10 ? pins[p] : NULL;
  }
  if (cd_is_transistor(t))
    return p ? NULL : "B";
  static const char *const dff[] = {"CLK", "D", "SET", "CLR"}, *const jk[] = {
                                                                   "CLK", "J",
                                                                   "K", "SET",
                                                                   "CLR"};
  if (cd_is_push_button(t))
    return "1";
  if (is_switch(t)) {
    static const char *names[] = {"I1", "I2", "I3"};
    return names[p];
  }
  if (t == CD_CAPACITOR_POL || t == CD_LED2 || is_meter(t))
    return "+";
  if (cd_isolated_resistors(t)) {
    static const char *pins[] = {"5",  "6",  "7",  "8",  "9",  "10",
                                 "11", "12", "13", "14", "15", "16"};
    return pins[cd_isolated_resistors(t) - 4 + p];
  }
  if (cd_resistor_elements(t))
    return "1";
  if (is_value(t))
    return "A";
  if (t == CD_LED8) {
    static const char *names[] = {"D0", "D1", "D2", "D3",
                                  "D4", "D5", "D6", "D7", "COMMON -"};
    return names[p];
  }
  if (t == CD_LED)
    return "IN";
  if (t == CD_TFF) {
    static const char *names[] = {"CLK", "T"};
    return names[p];
  }
  if (t == CD_DFF || t == CD_DFFA)
    return dff[p];
  if (t == CD_JK || t == CD_JKA)
    return jk[p];
  if (t == CD_LATCH)
    return p ? "EN" : "D";
  if (t == CD_NE555) {
    static const char *pins[] = {"TRIG 2", "RESET 4", "THRES 6",
                                 "CONT 5", "VCC 8",   "GND 1"};
    return p < 6 ? pins[p] : NULL;
  }
  if (t == CD_CLOCK) {
    static const char *clock_pins[] = {"EN", "V+", "GND"};
    return p < 3 ? clock_pins[p] : NULL;
  }
  return NULL;
}
/* Resolve the terminal label for this component instance. */
static const char *node_pin_name(const EdNode *n, unsigned p) {
  if (n->type == CD_NET_LABEL)
    return "";
  if (cd_dip_positions(n->type)) {
    static const char *names[] = {"1", "2", "3", "4", "5", "6", "7", "8"};
    return p < 8 ? names[p] : NULL;
  }
  if (n->type == CD_COUNTER19X)
    return p<8?pin_name(n->type,p):p==8?"VCC (16)":"GND (8)";
  if (n->type == CD_COUNTER16X)
    return p<9?pin_name(n->type,p):p==9?"VCC (16)":"GND (8)";
  if (n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688) {
    unsigned signals=n->type==CD_COMPARATOR686?20:n->type==CD_COMPARATOR684?16:17;
    return p < signals ? pin_name(n->type,p) : p == signals ? (n->type==CD_COMPARATOR686?"VCC (24)":"VCC (20)") : (n->type==CD_COMPARATOR686?"GND (12)":"GND (10)");
  }
  if (n->type == CD_COMPARATOR85)
    return p < 11 ? pin_name(n->type,p) : p == 11 ? "VCC (16)" : "GND (8)";
  if (n->type == CD_DECODER42)
    return p < 4 ? pin_name(n->type, p) : p == 4 ? "VCC (16)" : "GND (8)";
  if (n->type == CD_DECODER138)
    return p < 6 ? pin_name(n->type, p) : p == 6 ? "VCC (16)" : "GND (8)";
  if (n->type == CD_HCT573)
    return p < 10 ? pin_name(n->type, p) : p == 10 ? "VCC (20)" : "GND (10)";
  if (n->type == CD_MUX2) {
    static const char *names[] = {
        "1I0 (2)",  "1I1 (3)",  "2I0 (5)", "2I1 (6)", "3I0 (11)", "3I1 (10)",
        "4I0 (14)", "4I1 (13)", "S (1)",   "/E (15)", "VCC (16)", "GND (8)"};
    return p < 12 ? names[p] : NULL;
  }
  if (cd_header_pins(n->type)) {
    static const char *names[] = {"1", "2", "3", "4", "5", "6", "7", "8"};
    return p < 8 ? names[p] : NULL;
  }
  if (cd_is_logic(n->type)) {
    static const char *names[] = {"A", "B", "C", "D", "E", "F", "G",
                                  "H", "I", "J", "K", "L", "M", "N",
                                  "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "I26", "I27", "I28", "I29"};
    return p == n->inputs - 2 ? "VCC" : p == n->inputs - 1 ? "GND" : names[p];
  }
  if (cd_is_flipflop(n->type)) {
    if (p == 2 && (n->type == CD_JK || n->type == CD_JKA) && n->ff.k_inverted)
      return "/K";
    unsigned ap = n->type == CD_DFFA ? 2 : 3;
    if ((n->type == CD_DFFA || n->type == CD_JKA) && n->ff.async_active_low) {
      if (p == ap)
        return "/PRE";
      if (p == ap + 1)
        return "/CLR";
    }
  }
  return pin_name(n->type, p);
}
/* Return the displayed signal state of a terminal. */
static bool level(App *a, unsigned n, unsigned p) {
  bool v = false;
  cd_get_output(a->runtime, n, p, &v);
  return v;
}
/* Colour means voltage present (>50 mV), not a digital HIGH threshold. */
static bool terminal_high(App *a, unsigned n, bool out, unsigned p) {
  double v = 0;
  return cd_get_voltage(a->runtime, n, out, p, &v) &&
         !cd_is_floating(a->runtime, n, out, p) && fabs(v) > .05;
}
/* Floating is a resolved net state, not merely a released output. A pull
   resistor or another driver can still establish its voltage. Pause preserves
   this indication; a depowered/reset design retains its normal idle colours. */
static bool terminal_floating(App *a, unsigned n, bool out, unsigned p) {
  double volts;
  return !a->depowered && cd_get_voltage(a->runtime,n,out,p,&volts) &&
         cd_is_floating(a->runtime,n,out,p);
}
/* A midpoint exactly between grid lines must choose the same corner at all
   zooms. Stabilize half-grid ties after the screen/world float round-trip. */
static float route_midpoint(float a, float b) {
  double grid = ((double)a + (double)b) / 32.0;
  double half = round(grid * 2) / 2;
  if (fabs(grid - half) < .001)
    grid = half;
  return (float)(round(grid) * 16);
}
/* Expand a saved wire route into points before obstacle handling. */
static unsigned wire_points_raw(const App *a, float x, float y, float tx,
                                float ty, const EdWire *wire,
                                float px[ED_WIRE_VERTICES],
                                float py[ED_WIRE_VERTICES]) {
  if (wire && wire->points) {
    unsigned count = 1;
    px[0] = x;
    py[0] = y;
    for (unsigned i = 0; i <= wire->points; i++) {
      float nx = i < wire->points ? sx(a, wire->point[i].x) : tx;
      float ny = i < wire->points ? sy(a, wire->point[i].y) : ty;
      if (fabsf(nx - px[count - 1]) > .01f &&
          fabsf(ny - py[count - 1]) > .01f) {
        px[count] = nx;
        py[count] = py[count - 1];
        count++;
      }
      if (fabsf(nx - px[count - 1]) > .01f ||
          fabsf(ny - py[count - 1]) > .01f) {
        px[count] = nx;
        py[count] = ny;
        count++;
      }
    }
    if (count == 1) {
      px[1] = tx;
      py[1] = ty;
      count = 2;
    }
    return count;
  }
  px[0] = x;
  py[0] = y;
  px[3] = tx;
  py[3] = ty;
  if (wire && !wire->route_axis && wire->source == wire->target &&
      (!(wire->flags & 1) == ((wire->flags & 2) != 0)) &&
      (fabsf(x - tx) > .01f || fabsf(y - ty) > .01f)) {
    const EdNode *n = &a->doc.node[wire->source];
    bool out = !(wire->flags & 1);
    float ax = n->x, ay = n->y, bx = n->x + (out ? 32 : -32), by = n->y;
    ed_node_point(n, &ax, &ay, false);
    ed_node_point(n, &bx, &by, false);
    float dx = (bx - ax) * a->zoom, dy = (by - ay) * a->zoom;
    px[1] = x + dx;
    py[1] = y + dy;
    px[2] = tx + dx;
    py[2] = ty + dy;
    return 4;
  }
  if (!wire || wire->route_axis == 0) {
    if (fabsf(x - tx) < .01f) {
      px[1] = px[2] = x;
      py[1] = y;
      py[2] = ty;
      return 4;
    }
    if (fabsf(y - ty) < .01f) {
      px[1] = x;
      py[1] = y;
      px[2] = tx;
      py[2] = ty;
      return 4;
    }
  }
  if (wire && wire->route_axis == 2) {
    px[1] = x;
    px[2] = tx;
    py[1] = py[2] = sy(a, wire->route);
  } else {
    px[1] = px[2] = wire && wire->route_axis == 1
                        ? sx(a, wire->route)
                        : sx(a, route_midpoint(wx(a, x), wx(a, tx)));
    py[1] = y;
    py[2] = ty;
  }
  return 4;
}
static void node_bounds(const EdNode *, float *, float *, float *, float *);
#include "wire_clearance.h"
/* Snap the wire axis. */
static float snap_wire_axis(const App *a, unsigned axis, float desired) {
  float snapped = axis == 1 ? snap(desired) : snap(desired - 12) + 12;
  float best = 8 / a->zoom;
  for (unsigned n = 0; n < a->doc.nodes; n++)
    for (unsigned side = 0; side < 2; side++)
      for (unsigned p = 0; p < (side ? ed_visible_outputs(&a->doc.node[n])
                                     : a->doc.node[n].inputs);
           p++) {
        float x, y;
        pin(a, n, side != 0, p, &x, &y);
        float candidate = axis == 1 ? wx(a, x) : wy(a, y),
              distance = fabsf(candidate - desired);
        if (distance < best) {
          best = distance;
          snapped = candidate;
        }
      }
  return snapped;
}
/* Snap the node position. */
static void snap_node_position(EdNode *node) {
  node->x = snap(node->x);
  node->y = node->type == CD_JUNCTION ? snap(node->y - 12) + 12 : snap(node->y);
}
/* Draw a routed wire, including its selection and signal state. */
static void wire_draw(App *a, float x, float y, float tx, float ty, bool high,
                      bool floating, bool selected, const EdWire *wire) {
  float px[ED_WIRE_VERTICES], py[ED_WIRE_VERTICES];
  unsigned vertices = wire_points(a, x, y, tx, ty, wire, px, py);
  if(wire&&wire->bus) {
    color(a,selected?250:124,selected?199:140,selected?87:244);
    for(unsigned i=1;i<vertices;++i){bool vertical=fabsf(px[i]-px[i-1])<.01f;
      for(int offset=-2;offset<=2;++offset)SDL_RenderLine(a->renderer,px[i-1]+(vertical?offset:0),py[i-1]+(vertical?0:offset),px[i]+(vertical?offset:0),py[i]+(vertical?0:offset));}
    char label[64];snprintf(label,sizeof label,"%s0..%u",a->doc.bus[wire->bus-1].name,a->doc.bus[wire->bus-1].maximum);
    text(a,px[0]+8,py[0]-18,label);return;
  }
  color(a,
        selected ? 250
        : floating ? 238
        : high   ? 72
                 : 93,
        selected ? 199
        : floating ? 151
        : high   ? 222
                 : 110,
        selected ? 87
        : floating ? 45
        : high   ? 168
                 : 135);
  for (unsigned i = 0; i + 1 < vertices; i++) {
    SDL_RenderLine(a->renderer, px[i], py[i], px[i + 1], py[i + 1]);
    if (selected) {
      bool vertical = fabsf(px[i + 1] - px[i]) < .01f;
      for (int offset = -1; offset <= 1; offset += 2)
        SDL_RenderLine(a->renderer, px[i] + (vertical ? offset : 0),
                       py[i] + (vertical ? 0 : offset),
                       px[i + 1] + (vertical ? offset : 0),
                       py[i + 1] + (vertical ? 0 : offset));
    }
  }
}
/* Draw the blocked routes. */
static void draw_blocked_routes(App *a) {
  bool blocked = false;
  for (unsigned w = 0; w < a->doc.wires; w++)
    if (!a->doc.wire[w].bus && wire_route_blocked(a, &a->doc.wire[w])) {
      const WrPath *path = &wire_clearance.path[w];
      blocked = true;
      color(a, 255, 85, 75);
      for (unsigned p = 0; p + 1 < path->count; p++)
        SDL_RenderLine(a->renderer, sx(a, path->p[p].x), sy(a, path->p[p].y),
                       sx(a, path->p[p + 1].x), sy(a, path->p[p + 1].y));
    }
  if (blocked) {
    fill(a, LEFT + 8, BOTTOM - 32, RIGHT - LEFT - 16, 24, 100, 30, 35);
    text(a, LEFT + 16, BOTTOM - 24,
         "Wire clearance blocked: move overlapping components or endpoints.");
  }
}
/* Fit the current schematic bounds inside the canvas. */
static void fit(App *a) {
  if (!a->doc.nodes) {
    a->zoom = 1;
    a->pan_x = LEFT + 48;
    a->pan_y = TOP + 56;
    return;
  }
  float x = INFINITY, y = INFINITY, x2 = -INFINITY, y2 = -INFINITY;
  for (unsigned i = 0; i < a->doc.nodes; i++) {
    EdNode *n = &a->doc.node[i];
    for (unsigned corner = 0; corner < 4; corner++) {
      float px = n->x + (corner & 1 ? ed_node_visual_width(n) : 0);
      float py = n->y + (corner & 2 ? ed_node_height(n) : 0);
      ed_node_point(n, &px, &py, false);
      x = fminf(x, px);
      y = fminf(y, py);
      x2 = fmaxf(x2, px);
      y2 = fmaxf(y2, py);
    }
  }
  for(unsigned i=0;i<a->doc.nodes;i++) {
    float lx,ly,lw,lh;
    if(ed_designator_label_rect(&a->doc.node[i],&lx,&ly,&lw,&lh)) {
      x=fminf(x,lx);y=fminf(y,ly);x2=fmaxf(x2,lx+lw);y2=fmaxf(y2,ly+lh);
    }
  }
  for (unsigned i = 0; i < a->doc.wires; i++)
    for (unsigned k = 0; k < a->doc.wire[i].points; k++) {
      EdPoint pt = a->doc.wire[i].point[k];
      x = fminf(x, pt.x);
      x2 = fmaxf(x2, pt.x);
      y = fminf(y, pt.y);
      y2 = fmaxf(y2, pt.y);
    }
  a->zoom =
      fminf((RIGHT - LEFT - 96) / (x2 - x), (BOTTOM - TOP - 96) / (y2 - y));
  a->zoom = fmaxf(.35f, fminf(1.5f, a->zoom));
  a->pan_x = LEFT + (RIGHT - LEFT - (x2 - x) * a->zoom) / 2 - x * a->zoom;
  a->pan_y = TOP + (BOTTOM - TOP - (y2 - y) * a->zoom) / 2 - y * a->zoom;
}
/* Prompt before replacing a modified design or quitting. */
static bool confirm_discard(App *a, int operation) {
  if (a->discard_once) {
    a->discard_once = false;
    return true;
  }
  if (!dirty(a))
    return true;
  a->discard_action = operation;
  a->modal = 17;
  SDL_StopTextInput(a->window);
  return false;
}
static Uint32 file_dialog_event;
static SDL_AtomicInt file_dialog_delivery_failed;
/* Transfer the native dialog result to the editor event thread. */
static void SDLCALL file_dialog_result(void *userdata, const char *const *files,
                                       int filter) {
  SDL_Event event;
  SDL_zero(event);
  event.type = file_dialog_event;
  event.user.code = *(int *)userdata;
  if (event.user.code >= 3 && event.user.code < 20 && filter == 1)
    event.user.code += 10;
  SDL_free(userdata);
  event.user.data1 = files && files[0] ? SDL_strdup(files[0]) : NULL;
  event.user.data2 = !files ? SDL_strdup(SDL_GetError()) : NULL;
  if (!SDL_PushEvent(&event)) {
    SDL_free(event.user.data1);
    SDL_free(event.user.data2);
    SDL_SetAtomicInt(&file_dialog_delivery_failed, 1);
  }
}
/* Open the native file dialog for the requested design operation. */
static void open_modal(App *a, int kind) {
  if (a->dialog_pending)
    return;
  if (!file_dialog_event)
    file_dialog_event = SDL_RegisterEvents(1);
  int *request = SDL_malloc(sizeof *request);
  if (!request || file_dialog_event == (Uint32)-1) {
    SDL_free(request);
    notice(a, "Unable to open file dialog");
    return;
  }
  *request = kind;
  a->dialog_pending = true;
  static const SDL_DialogFileFilter filters[] = {{"Circuit Dreams circuits", "lg"},
                                                 {"All files", "*"}};
  char default_path[2 * ED_PATH_MAX + 2];
  const char *location = design_dialog_location(a, kind, default_path, sizeof default_path);
  if (kind == 1)
    SDL_ShowOpenFileDialog(file_dialog_result, request, a->window, filters, 2,
                           location, false);
  else
    SDL_ShowSaveFileDialog(file_dialog_result, request, a->window, filters, 2,
                           location);
}
#include "recovery.h"
/* Write the design and update its saved snapshot after success. */
static bool save_to(App *a, const char *path) {
  ed_bus_sync(&a->doc);
  if (!ed_memory_sync(&a->doc, a->runtime)) {
    notice(a, "Cannot save EEPROM contents: out of memory");
    return false;
  }
  char error[256];
  if (!ed_save(&a->doc, path, error, sizeof error)) {
    if (ed_ref_issues(&a->doc).duplicates) designators_review_open(a);
    notice(a, error);
    return false;
  }
  if (path != a->path)
    snprintf(a->path, sizeof a->path, "%s", path);
  a->saved = a->doc;
  a->recovered = false;
  recovery_clear(a);
  remember_design_directory(a, path);
  notice(a, "Saved circuit and layout");
  return true;
}
/* Save to the current path or open Save As when needed. */
static void save(App *a, bool as) {
  if (as || !*a->path)
    open_modal(a, 2);
  else
    save_to(a, a->path);
}
static float modal_width(const App *a);
#include "designator_ui.h"
/* Toggle the selected grid. */
static void toggle_grid(App *a) {
  a->show_grid=!a->show_grid;
  if(!panel_preferences_save(a)) notice(a,a->designator_error);
  else notice(a,a->show_grid?"Snap grid on":"Snap grid off");
}

static const char *value_units[] = {"R",  "K",   "M",   "F", "uF", "nF", "pF",
                                    "Hz", "kHz", "MHz", "H", "mH", "uH", "nH"};
/* Parse the numeric frequency and apply its engineering unit. */
static bool frequency_value(const App *a) {
  return a->modal == 3 && a->selected >= 0 &&
         a->doc.node[a->selected].type == CD_CLOCK;
}
/* Separate a component's numeric value from its display unit. */
static bool split_value(const App *a) {
  return a->modal == 3 && a->selected >= 0 &&
         (is_value(a->doc.node[a->selected].type) || frequency_value(a));
}
/* Return the first selectable unit for the component property. */
static unsigned unit_first(const App *a) {
  return a->doc.node[a->selected].type == CD_INDUCTOR    ? 10
         : frequency_value(a)                            ? 7
         : cd_is_resistor(a->doc.node[a->selected].type) ? 0
                                                         : 3;
}
/* Return the number of units supported by the value field. */
static unsigned unit_count(const App *a) {
  return unit_first(a) == 3 || unit_first(a) == 10 ? 4 : 3;
}
/* Prepare display text for the frequency. */
static bool frequency_text(const char *text) {
  unsigned before = 0, after = 0;
  bool dot = false;
  for (; *text; text++) {
    if (*text >= '0' && *text <= '9') {
      if (dot)
        after++;
      else
        before++;
    } else if (*text == '.' && !dot)
      dot = true;
    else
      return false;
  }
  return before <= 3 && after <= 4;
}
/* Parse the value entered in a power setting field. */
static bool power_value(const App *a) {
  return a->selected >= 0 &&
         ((a->modal == 3 && a->doc.node[a->selected].type == CD_PWR) ||
          (a->modal == 5 &&
           (a->doc.node[a->selected].type == CD_CLOCK ||
            cd_is_resistor(a->doc.node[a->selected].type) ||
            a->doc.node[a->selected].type == CD_CAPACITOR ||
            a->doc.node[a->selected].type == CD_CAPACITOR_POL)));
}
/* Prepare display text for the power number. */
static bool power_number_text(const char *s) {
  return strlen(s) <= 6 && speed_number((*s == '-' || *s == '+') ? s + 1 : s);
}
/* Choose a property-dialog width suitable for the current viewport. */
static float modal_width(const App *a) {
  return fminf(power_value(a) ? 360 : split_value(a) ? 480 : 840, WIDTH - 32);
}
/* Check whether the numeric editor can accept the proposed text. */
static bool valid_number_text(const char *s) {
  unsigned digits = 0, dots = 0;
  for (; *s; s++) {
    if (*s >= '0' && *s <= '9')
      digits++;
    else if (*s == '.')
      dots++;
    else
      return false;
  }
  return digits <= 5 && dots <= 1;
}
static bool led_number_text(const char *text);
/* Insert validated text into the active editor field. */
static void insert_text(App *a, const char *value) {
  size_t len = strlen(value), used = strlen(a->input);
  size_t caret = a->replace_text ? 0 : a->caret;
  if (a->replace_text)
    used = 0;
  if (used + len >= sizeof a->input)
    return;
  char candidate[ED_PATH_MAX];
  memcpy(candidate, a->input, caret);
  memcpy(candidate + caret, value, len);
  memcpy(candidate + caret + len,
         a->input + (a->replace_text ? strlen(a->input) : caret),
         used - caret + 1);
  if (a->speed_edit && !speed_number(candidate)) {
    notice(a, "Speed: digits and one decimal point, up to two decimal places");
    return;
  }
  if (a->modal == 4 &&
      (!led_number_text(candidate) || strlen(candidate) > 15)) {
    notice(a, "LED fields accept digits and one decimal point");
    return;
  }
  if (power_value(a) && !power_number_text(candidate)) {
    notice(a, "Use an optional +/- sign and up to two decimal places");
    return;
  }
  if (frequency_value(a) && !frequency_text(candidate)) {
    notice(a, "Frequency: up to 3 digits and 4 decimal places; select unit");
    return;
  }
  if (split_value(a) && !frequency_value(a) && !valid_number_text(candidate)) {
    notice(a, "Max 5 digits + one decimal; select unit.");
    return;
  }
  memcpy(a->input, candidate, used + len + 1);
  a->caret = caret;
  a->caret += len;
  a->replace_text = false;
  a->unit_focus = false;
  if (a->speed_edit)
    speed_apply_text(a);
}
/* Check whether a field contains an editable decimal value. */
static void decimal_text(char *text, size_t cap, double value) {
  snprintf(text, cap, "%.8f", value);
  size_t length = strlen(text);
  while (length && text[length - 1] == '0')
    text[--length] = 0;
  if (length && text[length - 1] == '.')
    text[--length] = 0;
}
/* Copy the current text into the selected LED property field. */
static void led_store_field(App *a) {
  if (a->led_field < 2)
    snprintf(a->led_text[a->led_field], sizeof a->led_text[0], "%.31s",
             a->input);
}
/* Focus a LED property field and load its text for editing. */
static void led_focus_field(App *a, unsigned field) {
  led_store_field(a);
  a->led_field = field;
  if (field < 2) {
    snprintf(a->input, sizeof a->input, "%s", a->led_text[field]);
    a->caret = strlen(a->input);
    a->replace_text = true;
  }
}
/* Set the selected LED colour and update its draft model. */
static void led_choose_colour(App *a, unsigned colour) {
  led_store_field(a);
  a->colour_choice = colour;
  const EdModel *m = ed_model_find(CD_LED2, a->led_model);
  if (!m)
    m = ed_model_find(CD_LED2, "generic");
  decimal_text(a->led_text[0], sizeof a->led_text[0], m->led_vf[colour]);
  if (a->led_field == 0) {
    snprintf(a->input, sizeof a->input, "%s", a->led_text[0]);
    a->caret = strlen(a->input);
    a->replace_text = true;
  }
}
/* Advance the LED properties to the next available model. */
static void led_cycle_model(App *a, int direction) {
  led_store_field(a);
  unsigned count = ed_model_count(CD_LED2), current = 0;
  for (unsigned i = 0; i < count; i++)
    if (!strcmp(ed_model_at(CD_LED2, i)->name, a->led_model))
      current = i;
  const EdModel *m = ed_model_at(
      CD_LED2, (current + count + (direction > 0 ? 1 : count - 1)) % count);
  snprintf(a->led_model, sizeof a->led_model, "%s", m->name);
  a->led_series = m->led_rs;
  decimal_text(a->led_text[0], sizeof a->led_text[0],
               m->led_vf[a->colour_choice]);
  decimal_text(a->led_text[1], sizeof a->led_text[1], m->led_max * 1000);
  if (a->led_field < 2) {
    snprintf(a->input, sizeof a->input, "%s", a->led_text[a->led_field]);
    a->caret = strlen(a->input);
    a->replace_text = true;
  }
}
static void bjt_open(App *a);
static void logic_open(App *a);
static void header_open(App *a);
static void note_open(App *a);
#include "section_box.h"
static void open_rate(App *a);
#include "../src/rtcc.h"
#include "binary_memory.h"
#include "eeprom_window.h"
#include "hardware_windows.h"
#include "ac_window.h"
#include "regulator_window.h"
static void rail_open(App*);
#include "audio_window.h"
#include "net_label_window.h"
#include "circuit_check_window.h"
#include "guided_examples_window.h"
#include "i2c_utility_window.h"
/* Open the selected component's properties or cycle its available models. */
static void cycle_model(App *a) {
  if (a->selected >= 0) {
    cd_type t = a->doc.node[a->selected].type;
    if(cd_is_audio_device(t)){a->modal=ED_MODAL_AUDIO;return;}
    if(cd_is_regulator(t)){a->modal=ED_MODAL_REGULATOR;return;}
    if(t==CD_AC_SOURCE||t==CD_TRANSFORMER||is_meter(t)){ac_open(a);return;}
    if (t == CD_NET_LABEL && !a->doc.node[a->selected].bus_segment) {
      net_label_open(a);
      return;
    }
    if (t == CD_INDUCTOR) {
      open_rate(a);
      return;
    }
    if (t == CD_BATTERY || t == CD_CRYSTAL || t == CD_MCP7940N) {
      hardware_open(a);
      return;
    }
    if (t == CD_I2CMASTER) {
      utility_open(a);
      return;
    }
  }

  if (a->selected >= 0 && (a->doc.node[a->selected].type == CD_EEPROM1026 || cd_is_parallel(a->doc.node[a->selected].type))) {
    eeprom_open(a);
    return;
  }
  if(a->selected>=0 && a->doc.node[a->selected].section_box) {
    a->modal=ED_MODAL_SECTION;return;
  }
  if (a->selected >= 0 && a->doc.node[a->selected].type == CD_NOTE) {
    note_open(a);
    return;
  }
  if (a->selected >= 0 && cd_header_pins(a->doc.node[a->selected].type)) {
    header_open(a);
    return;
  }
  if (a->selected >= 0 && cd_is_transistor(a->doc.node[a->selected].type)) {
    bjt_open(a);
    return;
  }
  if (a->selected >= 0 && (cd_is_logic(a->doc.node[a->selected].type) ||
                           cd_is_flipflop(a->doc.node[a->selected].type))) {
    logic_open(a);
    return;
  }
  if (a->selected < 0)
    return;
  EdNode *n = &a->doc.node[a->selected];
  unsigned count = ed_model_count(n->type), current = 0;
  if (count == 1 && cd_is_flipflop(n->type)) {
    EdDocument before = a->doc;
    ed_model_apply(n, ed_model_at(n->type, 0), true);
    if (commit(a, &before))
      notice(a, "Flip-flop defaults reapplied; timing snapshot saved");
    return;
  }
  if (count < 2) {
    notice(a,
           "Only the generic model is available; add named models in config/");
    return;
  }
  for (unsigned i = 0; i < count; i++)
    if (!strcmp(ed_model_at(n->type, i)->name, n->model))
      current = i;
  EdDocument before = a->doc;
  ed_model_apply(n, ed_model_at(n->type, (current + 1) % count), true);
  if (commit(a, &before))
    notice(a, "Device model applied; values saved in circuit");
}
/* Prepare display text for the LED number. */
static bool led_number_text(const char *text) {
  unsigned digits = 0, dots = 0;
  for (; *text; text++) {
    if (*text >= '0' && *text <= '9')
      digits++;
    else if (*text == '.')
      dots++;
    else
      return false;
  }
  return digits <= 9 && dots <= 1;
}
/* Open the rate dialog. */
static void open_rate(App *a) {
  if (a->selected < 0)
    return;
  EdNode *n = &a->doc.node[a->selected];
  if (n->type == CD_LED2) {
    a->running = false;
    a->modal = 4;
    a->colour_choice = (unsigned)n->rate % 8;
    snprintf(a->led_model, sizeof a->led_model, "%s",
             *n->model ? n->model : "generic");
    a->led_series = n->led_rs;
    decimal_text(a->led_text[0], sizeof a->led_text[0], n->led_vf);
    decimal_text(a->led_text[1], sizeof a->led_text[1], n->led_max * 1000);
    a->led_field = 2;
    led_focus_field(a, 0);
    SDL_StartTextInput(a->window);
    notice(a,
           "Edit forward volts and rated mA; colour fills its model voltage");
    return;
  }
  if (n->type != CD_PWR && n->type != CD_CLOCK &&
      !is_value(n->type))
    return;
  if (n->type != CD_CLOCK && !is_value(n->type))
    a->running = false;
  a->pot_edit=n->pot_position;
  a->modal = 3;
  a->replace_text = true;
  if (n->type == CD_PWR)
    snprintf(a->input, sizeof a->input, "%+.2f", n->supply);
  else
    ed_format_value(n->type, n->rate, a->input, sizeof a->input);
  a->unit_focus = false;
  a->value_unit = n->type == CD_CLOCK ? 7 : cd_is_resistor(n->type) ? 0 : 3;
  if (is_value(n->type) || n->type == CD_CLOCK) {
    char *end;
    strtod(a->input, &end);
    while (*end == ' ')
      end++;
    for (unsigned u = 0; u < 14; u++)
      if (!strcmp(end, value_units[u]))
        a->value_unit = u;
    *end = 0;
    size_t len = strlen(a->input);
    while (len && a->input[len - 1] == ' ')
      a->input[--len] = 0;
  }
  if (is_value(n->type) && ed_increment_supported(n->type)) {
    a->value_unit = n->increment_unit;
    const double scale[] = {1, 1e3, 1e6, 1, 1e-6, 1e-9, 1e-12,
                            1, 1e3, 1e6, 1, 1e-3, 1e-6, 1e-9};
    decimal_text(a->input, sizeof a->input, n->rate / scale[a->value_unit]);
  }
  a->caret = strlen(a->input);
  notice(a, n->type == CD_PWR ? "Supply voltage: -20.00 to +20.00 V"
            : cd_is_resistor(n->type)
                ? "Up to 5 digits + decimal. Select R, K or M."
            : is_capacitor(n->type)
                ? "Up to 5 digits + decimal. Select F, uF, nF or pF."
            : n->type == CD_CLOCK
                ? "Frequency: 0.0000 to 999.0000; Hz / kHz / MHz"
            : n->type == CD_INDUCTOR
                ? "Up to 5 digits + decimal. Select H, mH, uH or nH."
                : "Enter a component value");
  a->caret = strlen(a->input);
  SDL_StartTextInput(a->window);
}
/* Open the clock voltage dialog. */
static void open_clock_voltage(App *a) {
  if (a->selected < 0 || a->doc.node[a->selected].type != CD_CLOCK)
    return;
  if (a->doc.node[a->selected].inputs == 3) {
    notice(a, "OSCILLATOR output follows its V+ / GND wires; edit the "
              "connected POWER "
              "voltage");
    return;
  }
  a->running = false;
  a->modal = 5;
  a->replace_text = true;
  a->unit_focus = false;
  snprintf(a->input, sizeof a->input, "%+.2f", a->doc.node[a->selected].supply);
  a->caret = strlen(a->input);
  SDL_StartTextInput(a->window);
  notice(a, "HIGH output: -20 to +20 V. LOW: 0 V.");
}
/* Validate and apply the current modal dialog operation. */
static void modal_accept(App *a) {
  if (a->modal == 4) {
    led_store_field(a);
    char *end, *end_current;
    double vf = strtod(a->led_text[0], &end),
           maximum = strtod(a->led_text[1], &end_current) / 1000;
    if (end == a->led_text[0] || *end || end_current == a->led_text[1] ||
        *end_current || !isfinite(vf) || vf <= 0 || vf > 1000 ||
        !isfinite(maximum) || maximum <= 0 || maximum > 10) {
      notice(
          a,
          "Enter valid forward voltage and a positive rating up to 10000 mA");
      return;
    }
    EdDocument before = a->doc;
    EdNode *n = &a->doc.node[a->selected];
    n->rate = a->colour_choice;
    n->led_vf = vf;
    n->led_max = maximum;
    n->led_rs = a->led_series;
    snprintf(n->model, sizeof n->model, "%s", a->led_model);
    if (commit(a, &before)) {
      a->modal = 0;
      SDL_StopTextInput(a->window);
      notice(a, *cd_error(a->runtime) ? cd_error(a->runtime)
                                      : "LED model properties changed");
    }
    return;
  }
  if (!*a->input) {
    notice(a, (a->modal == 3 || a->modal == 5) ? "Enter a component value"
                                               : "Enter a file path");
    return;
  }
  if (a->modal == 3 || a->modal == 5) {
    bool voltage = power_value(a);
    char *end;
    double value;
    cd_type type = a->doc.node[a->selected].type;
    bool valid;
    if (is_value(type) && !valid_number_text(a->input)) {
      notice(a, "Max 5 digits + one decimal; select unit.");
      return;
    }
    if (voltage) {
      value = strtod(a->input, &end);
      valid = power_number_text(a->input) && end != a->input && !*end &&
              isfinite(value) && value >= -20 && value <= 20;
    } else if (type == CD_CLOCK) {
      char *tail;
      double number = strtod(a->input, &tail);
      char combined[ED_PATH_MAX + 8];
      snprintf(combined, sizeof combined, "%s%s", a->input,
               value_units[a->value_unit]);
      valid = frequency_text(a->input) && tail != a->input && !*tail &&
              number <= 999 && ed_parse_value(CD_CLOCK, combined, &value);
    } else if (is_value(type)) {
      char combined[ED_PATH_MAX + 8], *end;
      strtod(a->input, &end);
      while (*end == ' ')
        end++;
      snprintf(combined, sizeof combined, "%s%s", a->input,
               *end ? "" : value_units[a->value_unit]);
      valid = ed_parse_value(type, combined, &value);
    } else {
      value = 0;
      valid = false;
    }
    if (!valid) {
      notice(a, voltage            ? "Use -20.00 to +20.00 V"
                : type == CD_CLOCK ? "Use 0.0000 to 999.0000 and Hz/kHz/MHz"
                : is_value(type) ? "Use a valid value with R/K/M or F/uF/nF/pF"
                                 : "Unsupported component value");
      return;
    }
    EdDocument before = a->doc;
    if (type == CD_CLOCK && !voltage) {
      if (!cd_clock_frequency(a->runtime, (unsigned)a->selected, value)) {
        notice(a, cd_error(a->runtime));
        return;
      }
      a->doc.node[a->selected].rate = value;
      if (memcmp(&before, &a->doc, sizeof before))
        checkpoint(a, &before);
      a->modal = 0;
      SDL_StopTextInput(a->window);
      notice(a, "Clock frequency changed live");
      return;
    }
    if (is_value(type)) {
      if (!cd_passive_value(a->runtime, (unsigned)a->selected, value)) {
        notice(a, cd_error(a->runtime));
        return;
      }
      if(type==CD_POTENTIOMETER) {
        if(!cd_potentiometer_position(a->runtime,(unsigned)a->selected,a->pot_edit))return;
        a->doc.node[a->selected].pot_position=a->pot_edit;
      }
      a->doc.node[a->selected].rate = value;
      a->doc.node[a->selected].increment_unit = a->value_unit;
      /* Applying passive properties completes placement/selects this component.
       */
      if (a->source < 0) {
        a->tool = -1;
        a->wire_tool = false;
        a->selected_wire = -1;
      }
      if (memcmp(&before, &a->doc, sizeof before))
        checkpoint(a, &before);
      a->modal = 0;
      SDL_StopTextInput(a->window);
      notice(a, "Value changed live; capacitor voltage and simulation state "
                "retained");
      return;
    }
    if (voltage)
      a->doc.node[a->selected].supply = value;
    else
      a->doc.node[a->selected].rate = value;
    if (!commit(a, &before))
      return;
    a->modal = 0;
    SDL_StopTextInput(a->window);
    notice(a, "Value changed; simulation reset");
    return;
  }
  if (a->modal == 1) {
    if (!confirm_discard(a, 1))
      return;
    EdDocument *next = malloc(sizeof *next), *before = malloc(sizeof *before);
    char error[256] = "Not enough memory to open circuit";
    if (!next || !before || !ed_load(next, a->input, error, sizeof error) ||
        !ed_property_power(next, error, sizeof error)) {
      free(next);
      free(before);
      notice(a, error);
      return;
    }
    *before = a->doc;
    bool previous_power = a->depowered;
    a->doc = *next;
    free(next);
    a->depowered = true;
    if (!rebuild(a)) {
      a->doc = *before;
      free(before);
      a->depowered = previous_power;
      return;
    }
    free(before);
    a->saved = a->doc;
    a->recovered = false;
    recovery_clear(a);
    a->undos = a->redos = 0;
    a->selected = a->source = -1;
    snprintf(a->path, sizeof a->path, "%s", a->input);
    remember_design_directory(a, a->input);
    fit(a);
    notice(a, "Opened circuit, unpowered. Click Run to apply power");
    designators_review_open(a);
  } else {
    if (strcmp(a->path, a->input)) {
      FILE *f = fopen(a->input, "rb");
      if (f) {
        fclose(f);
        const SDL_MessageBoxButtonData b[] = {
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"},
            {0, 1, "Replace"}};
        SDL_MessageBoxData d = {SDL_MESSAGEBOX_WARNING,
                                a->window,
                                "Replace file?",
                                a->input,
                                2,
                                b,
                                NULL};
        int r = 0;
        if (!SDL_ShowMessageBox(&d, &r) || r != 1)
          return;
      }
    }
    if (!save_to(a, a->input))
      return;
  }
  if (a->modal != 30) a->modal = 0;
  SDL_StopTextInput(a->window);
}
/* Return the sole selected component, if there is one. */
static int single_selected_node(const App *a) {
  int only = -1;
  for (unsigned n = 0; n < a->doc.nodes; n++)
    if (a->selection[n]) {
      if (only >= 0)
        return -1;
      only = (int)n;
    }
  return a->selected >= 0 && (unsigned)a->selected < a->doc.nodes ? a->selected
                                                                  : only;
}
/* Find the selected component that supports value increments. */
static bool increment_selected(const App *a) {
  if (a->selected < 0 || (unsigned)a->selected >= a->doc.nodes ||
      !is_value(a->doc.node[a->selected].type) ||
      !ed_increment_supported(a->doc.node[a->selected].type) ||
      a->selected_wire >= 0 || a->source >= 0 || a->tool >= 0 || a->wire_tool ||
      a->banding || a->group_drag || a->drag >= 0 || a->drag_wire >= 0)
    return false;
  unsigned count = 0;
  for (unsigned i = 0; i < a->doc.nodes; i++)
    count += a->selection[i];
  return count <= 1;
}
/* Show the current increment settings in the status area. */
static void increment_message(App *a) {
  char current[64], original[64], message[256];
  EdNode *n = &a->doc.node[a->increment_node];
  if (n->type == CD_POTENTIOMETER) {
    snprintf(message, sizeof message,
             "Space: apply | Home: restore | Wiper preview %.2f%% (original %.2f%%) | step 1%%",
             n->pot_position * 100,
             a->increment_before.node[a->increment_node].pot_position * 100);
    notice(a, message);
    return;
  }
  ed_format_value(n->type, n->rate, current, sizeof current);
  ed_format_value(n->type, a->increment_before.node[a->increment_node].rate,
                  original, sizeof original);
  snprintf(message, sizeof message,
           "Space: apply | Home: restore | Preview %s (original %s) | step 1%s",
           current, original, value_units[n->increment_unit]);
  notice(a, message);
}
/* Change the selected value by one configured increment. */
static void increment_adjust(App *a, int delta) {
  if (!increment_selected(a))
    return;
  EdNode *n = &a->doc.node[a->selected];
  if (n->type == CD_POTENTIOMETER) {
    double original = a->increment_active
                          ? a->increment_before.node[a->increment_node].pot_position
                          : n->pot_position;
    double position = fmax(0, fmin(1, n->pot_position + delta / 100.0));
    if (fabs(position - original) < 1e-12)
      position = original;
    if (position == n->pot_position) {
      if (a->increment_active) increment_message(a);
      else notice(a, "Wiper is at its limit (0..100%)");
      return;
    }
    if (!cd_potentiometer_position(a->runtime, (unsigned)a->selected, position)) {
      notice(a, cd_error(a->runtime));
      return;
    }
    if (!a->increment_active) {
      a->increment_before = a->doc;
      a->increment_node = a->selected;
    }
    n->pot_position = position;
    a->increment_steps = 0;
    a->increment_active = position != original;
    if (a->increment_active) increment_message(a);
    else notice(a, "Original wiper position restored");
    return;
  }
  const double scale[] = {1, 1e3, 1e6, 1, 1e-6, 1e-9, 1e-12,
                          1, 1e3, 1e6, 1, 1e-3, 1e-6, 1e-9};
  unsigned unit = n->increment_unit;
  if (n->type == CD_INDUCTOR
          ? (unit < 10 || unit > 13)
          : (unit > 6 || (cd_is_resistor(n->type) ? unit > 2 : unit < 3)))
    return;
  double original = a->increment_active
                        ? a->increment_before.node[a->increment_node].rate
                        : n->rate;
  int64_t steps = (a->increment_active ? a->increment_steps : 0) + delta;
  double value =
      (double)((long double)original + (long double)steps * scale[unit]);
  double low = n->type == CD_INDUCTOR  ? 1e-9
               : is_capacitor(n->type) ? 1e-15
                                       : 0,
         high = is_capacitor(n->type) || n->type == CD_INDUCTOR ? 1000 : 1e12;
  if (!isfinite(value) || value < low || value > high) {
    notice(a, "Increment would exceed the component value range");
    return;
  }
  if (!cd_passive_value(a->runtime, (unsigned)a->selected, value)) {
    notice(a, cd_error(a->runtime));
    return;
  }
  if (!a->increment_active) {
    a->increment_before = a->doc;
    a->increment_node = a->selected;
  }
  a->increment_steps = steps;
  n->rate = value;
  a->increment_active = steps != 0;
  if (a->increment_active)
    increment_message(a);
  else
    notice(a, "Original value restored");
}
/* Restore the previous value when an incremental edit is cancelled. */
static void increment_restore(App *a) {
  if (!a->increment_active)
    return;
  EdNode *n = &a->doc.node[a->increment_node];
  if (n->type == CD_POTENTIOMETER) {
    double original = a->increment_before.node[a->increment_node].pot_position;
    cd_potentiometer_position(a->runtime, (unsigned)a->increment_node, original);
    n->pot_position = original;
  } else {
    double original = a->increment_before.node[a->increment_node].rate;
    cd_passive_value(a->runtime, (unsigned)a->increment_node, original);
    n->rate = original;
  }
  a->increment_active = false;
  a->increment_steps = 0;
  notice(a, "Original value restored; simulation state retained");
}
/* Set the increment used for repeated changes to the selected value. */
static void increment_set(App *a) {
  if (!a->increment_active)
    return;
  checkpoint(a, &a->increment_before);
  a->increment_active = false;
  a->increment_steps = 0;
  notice(a, "Adjusted value set; Enter opens properties");
}
/* Apply a property adjustment to the active selection. */
static void change_property(App *a, int which, int delta) {
  if (a->selected < 0)
    return;
  EdDocument before = a->doc;
  EdNode *n = &a->doc.node[a->selected];
  if (which == 0) {
    if (!ed_variable(n->type))
      return;
    if (strcmp(n->model, "generic")) {
      notice(a, "Choose Generic before changing signal input count");
      return;
    }
    int count = (int)n->inputs - 2 + delta;
    if (count < 2 || count > 8)
      return;
    char error[256];
    if (!ed_gate_inputs(&a->doc, a->selected, (unsigned)count, error,
                        sizeof error)) {
      notice(a, error);
      return;
    }
  } else if (which == 1) {
    if (n->type == CD_PWR) {
      n->supply = fmax(-20, fmin(20, (round(n->supply * 100) + delta) / 100));
      if (memcmp(&before, &a->doc, sizeof before) && commit(a, &before))
        notice(a, "Supply voltage changed; simulation reset");
      return;
    }
    if (n->type == CD_LED2) {
      n->rate = ((int)n->rate + (delta > 0 ? 1 : 7)) % 8;
      const EdModel *m = ed_model_find(CD_LED2, n->model);
      if (!m)
        m = ed_model_find(CD_LED2, "generic");
      n->led_vf = m->led_vf[(unsigned)n->rate];
      if (commit(a, &before))
        notice(a, "LED colour changed");
      return;
    }
    if (n->type != CD_CLOCK && !is_value(n->type))
      return;
    if (is_value(n->type)) {
      if (ed_increment_supported(n->type))
        increment_adjust(a, delta);
      else
        notice(a, "Increment control is disabled for this type in "
                  "config/defaults_passives.txt");
      return;
    }
    if (n->type == CD_CLOCK) {
      double factor = n->rate >= 1e6 ? 1e6 : n->rate >= 1000 ? 1000 : 1;
      n->rate = fmax(0, fmin(999e6, n->rate + delta * .0001 * factor));
      if (memcmp(&before, &a->doc, sizeof before)) {
        if (cd_clock_frequency(a->runtime, (unsigned)a->selected, n->rate)) {
          checkpoint(a, &before);
          notice(a, "Clock frequency changed live");
        } else {
          a->doc = before;
          notice(a, cd_error(a->runtime));
        }
      }
      return;
    }
    return;
  } else {
    if (n->type != CD_UNUSED7 && !is_switch(n->type) && n->type != CD_LATCH &&
        n->type != CD_TFF && n->type != CD_DFF && n->type != CD_DFFA &&
        n->type != CD_JK && n->type != CD_JKA)
      return;
    n->initial = !n->initial;
  }
  if (memcmp(&before, &a->doc, sizeof before) && commit(a, &before))
    notice(a, "Property changed; simulation reset");
}
/* Toggle the selected dip. */
static void dip_toggle(App *a, unsigned node, unsigned position) {
  if (node >= a->doc.nodes ||
      position >= cd_dip_positions(a->doc.node[node].type))
    return;
  EdDocument before = a->doc;
  unsigned mask = (unsigned)a->doc.node[node].rate ^ (1u << position);
  if (!cd_dip_configure(a->runtime, node, mask)) {
    notice(a, cd_error(a->runtime));
    return;
  }
  a->doc.node[node].rate = mask;
  checkpoint(a, &before);
  if (!cd_step(a->runtime, 0)) {
    a->running = false;
    notice(a, cd_error(a->runtime));
  } else
    notice(a, "DIP contact toggled; other positions unchanged");
}
/* Release the simulated push-button and clear the active press. */
static void push_release(App *a) {
  int n = a->push_node;
  a->push_node = -1;
  SDL_CaptureMouse(false);
  if (n >= 0 && (unsigned)n < a->doc.nodes &&
      cd_is_push_button(a->doc.node[n].type)) {
    if (!cd_set_input(a->runtime, (unsigned)n, false) ||
        !cd_step(a->runtime, 0)) {
      a->running = false;
      notice(a, cd_error(a->runtime));
    }
  }
}
/* Apply a temporary push-button press to the live circuit. */
static void push_press(App *a, int n, bool keyboard) {
  if (n < 0 || (unsigned)n >= a->doc.nodes ||
      !cd_is_push_button(a->doc.node[n].type))
    return;
  if (a->push_node == n)
    return;
  push_release(a);
  a->push_node = n;
  a->push_keyboard = keyboard;
  if (!keyboard)
    SDL_CaptureMouse(true);
  if (!cd_set_input(a->runtime, (unsigned)n, true) || !cd_step(a->runtime, 0)) {
    a->running = false;
    notice(a, cd_error(a->runtime));
  }
}
/* Toggle the selected interactive component input. */
static void toggle(App *a, int n) {
  if (n < 0 ||
      (a->doc.node[n].type != CD_UNUSED7 && !is_switch(a->doc.node[n].type)))
    return;
  EdDocument before = a->doc;
  bool v = is_switch(a->doc.node[n].type) ? !a->doc.node[n].initial
                                          : !level(a, (unsigned)n, 0);
  a->doc.node[n].initial = v;
  checkpoint(a, &before);
  if (!cd_set_input(a->runtime, (unsigned)n, v) || !cd_step(a->runtime, 0)) {
    a->running = false;
    notice(a, cd_error(a->runtime));
  } else
    notice(a, "Input / switch toggled (also saved as initial state)");
}
#include "design_settings_ui.h"
/* Dispatch a toolbar command to its editor operation. */
static void action(App *a, int id) {
  if (a->source >= 0)
    wire_abort(a);
  if (a->dialog_pending)
    return;
  switch (id) {
  case 0:
    title_open(a,true);
    break;
  case 1:
    open_modal(a, 1);
    break;
  case 2:
    save(a, false);
    break;
  case 3:
    save(a, true);
    break;
  case 4:
    run_pause(a);
    break;
  case 5:
    if (!power_up(a))
      break;
    a->running = false;
    {
      double step = cd_step_quantum(a->runtime);
      if (!cd_step(a->runtime, step))
        notice(a, cd_error(a->runtime));
      else
        a->elapsed += step;
      if (!ed_memory_sync(&a->doc, a->runtime))
        notice(a, "Cannot preserve EEPROM contents");
    }
    break;
  case 6:
    a->source = -1;
    a->running = false;
    a->depowered = true;
    if (rebuild(a))
      notice(a, "Reset: circuit depowered, state cleared. Run powers it on");
    break;
  case 7:
    history(a, false);
    break;
  case 8:
    history(a, true);
    break;
  case 9:
    fit(a);
    break;
  case 10:
    a->help = !a->help;
    break;
  }
}
/* Calculate the distance from a point to a wire segment. */
static float segment_distance(float x, float y, float ax, float ay, float bx,
                              float by) {
  float dx = bx - ax, dy = by - ay, len = dx * dx + dy * dy,
        t = len ? ((x - ax) * dx + (y - ay) * dy) / len : 0;
  t = fmaxf(0, fminf(1, t));
  return hypotf(x - ax - t * dx, y - ay - t * dy);
}
/* Find a routed wire and segment under the pointer. */
static int hit_wire(App *a, float x, float y, unsigned *segment) {
  for (int i = (int)a->doc.wires - 1; i >= 0; i--) {
    EdWire *w = &a->doc.wire[i];
    float ax, ay, bx, by, px[ED_WIRE_VERTICES], py[ED_WIRE_VERTICES];
    pin(a, w->source, !(w->flags & 1), w->output, &ax, &ay);
    pin(a, w->target, (w->flags & 2) != 0, w->input, &bx, &by);
    unsigned vertices = wire_points(a, ax, ay, bx, by, w, px, py);
    float best = 7;
    int found = -1;
    for (unsigned j = 0; j + 1 < vertices; j++) {
      if (hypotf(px[j + 1] - px[j], py[j + 1] - py[j]) < .01f)
        continue;
      float distance =
          segment_distance(x, y, px[j], py[j], px[j + 1], py[j + 1]);
      if (distance < best) {
        best = distance;
        found = j;
      }
    }
    if (found >= 0) {
      if (segment)
        *segment = (unsigned)found;
      return i;
    }
  }
  return -1;
}
/* Insert a junction into the selected routed segment. */
static bool split_wire_at(App *a, unsigned index, unsigned segment, float x,
                          float y, unsigned *junction) {
  EdWire *wire = &a->doc.wire[index];
  float ax, ay, bx, by, px[ED_WIRE_VERTICES], py[ED_WIRE_VERTICES];
  pin(a, wire->source, !(wire->flags & 1), wire->output, &ax, &ay);
  pin(a, wire->target, (wire->flags & 2) != 0, wire->input, &bx, &by);
  unsigned vertices = wire_points(a, ax, ay, bx, by, wire, px, py);
  segment = SDL_min(segment, vertices - 2);
  bool vertical = fabsf(px[segment + 1] - px[segment]) < .01f;
  float jx, jy;
  if (vertical) {
    jx = wx(a, px[segment]);
    jy = snap(wy(a, y) - 12) + 12;
    jy = fmaxf(fminf(wy(a, py[segment]), wy(a, py[segment + 1])),
               fminf(fmaxf(wy(a, py[segment]), wy(a, py[segment + 1])), jy));
  } else {
    jy = wy(a, py[segment]);
    jx = snap(wx(a, x));
    jx = fmaxf(fminf(wx(a, px[segment]), wx(a, px[segment + 1])),
               fminf(fmaxf(wx(a, px[segment]), wx(a, px[segment + 1])), jx));
  }
  unsigned axis =
      wire->route_axis == 2 || (wire->route_axis == 0 && fabsf(ay - by) < .01f)
          ? 2
          : 1;
  float trunk = axis == 1 ? wx(a, px[1]) : wy(a, py[1]);
  char error[256];
  bool explicit_path = wire->points || (wire->source == wire->target) ||
                       wire_route_detoured(a, wire);
  bool ok;
  if (explicit_path) {
    EdPoint path[ED_WIRE_VERTICES];
    for (unsigned k = 0; k < vertices; k++)
      path[k] = (EdPoint){wx(a, px[k]), wy(a, py[k])};
    ok = ed_split_wire_path(&a->doc, index, jx, jy, segment, path, vertices,
                            junction, error, sizeof error);
  } else
    ok = ed_split_wire(&a->doc, index, jx, jy, segment, axis, trunk, junction,
                       error, sizeof error);
  if (!ok) {
    notice(a, error);
    return false;
  }
  return true;
}
/* Attach a net label to a matching wire segment. */
static bool attach_net_wire(App *a, unsigned node) {
  for (unsigned k = 0; k < a->doc.wires; k++)
    if (a->doc.wire[k].source == node || a->doc.wire[k].target == node)
      return false;
  float x, y;
  pin(a, node, false, 0, &x, &y);
  for (unsigned k = 0; k < a->doc.wires; k++) {
    EdWire *wire = &a->doc.wire[k];
    float ax, ay, bx, by, px[ED_WIRE_VERTICES], py[ED_WIRE_VERTICES];
    pin(a, wire->source, !(wire->flags & 1), wire->output, &ax, &ay);
    pin(a, wire->target, (wire->flags & 2) != 0, wire->input, &bx, &by);
    unsigned points = wire_points(a, ax, ay, bx, by, wire, px, py);
    for (unsigned segment = 0; segment + 1 < points; segment++) {
      if (hypotf(px[segment + 1] - px[segment], py[segment + 1] - py[segment]) <
              .01f ||
          segment_distance(x, y, px[segment], py[segment], px[segment + 1],
                           py[segment + 1]) > .01f)
        continue;
      EdDocument before = a->doc;
      unsigned junction;
      char error[256];
      if (!ed_limits_check(a->doc.nodes + 1, a->doc.wires + 2, error, sizeof error)) {
        notice(a, error);
        return false;
      }
      if (!split_wire_at(a, k, segment, x, y, &junction))
        return false;
      if (!ed_join(&a->doc, node, false, 0, junction, true, 0, error,
                   sizeof error)) {
        a->doc = before;
        notice(a, error);
        return false;
      }
      return true;
    }
  }
  return false;
}
/* Confirm once for the entire operation, before wires, history or clipboard change. */
static bool confirm_rail_deletion(App *a, const bool *nodes, int operation) {
  if (a->rail_delete_approved && a->rail_delete_action == operation) {
    a->rail_delete_approved = false;
    return true;
  }
  bool rails[CD_MAX_NODES] = {0};
  unsigned count = 0, components = 0, links = 0, wires = 0;
  const EdNode *first = NULL;
  for (unsigned i = 0; i < a->doc.nodes; i++) {
    const EdNode *n = &a->doc.node[i];
    rails[i] = nodes[i] && (cd_is_power_rail(n->type) || cd_is_ground_rail(n->type));
    if (rails[i]) { if (!first) first = n; count++; }
  }
  if (!count) return true;
  for (unsigned i = 0; i < a->doc.nodes; i++) {
    const EdNode *n = &a->doc.node[i];
    bool used = false;
    if (n->rail_managed && (rail_tap(n->type) || cd_needs_rails(n->type)))
      for (unsigned r = 0; r < a->doc.nodes; r++) if (rails[r]) {
        const EdNode *rail = &a->doc.node[r];
        used |= rail->rail_id &&
            (cd_is_power_rail(rail->type) ? n->type != CD_GROUND_TAP && n->power_id == rail->rail_id
                                  : n->type != CD_SUPPLY_TAP && n->ground_id == rail->rail_id);
      }
    if (used) {
      if (rail_tap(n->type)) links++;
      else components++;
    }
  }
  for (unsigned w = 0; w < a->doc.wires; w++) {
    const EdWire *wire = &a->doc.wire[w];
    wires += (wire->source < a->doc.nodes && rails[wire->source]) ||
             (wire->target < a->doc.nodes && rails[wire->target]);
  }
  if (!components && !links && !wires) return true;
  a->rail_delete_action = operation;
  a->rail_delete_approved = false;
  a->rail_delete_cancel = true;
  a->rail_delete_rails = count;
  a->rail_delete_components = components;
  a->rail_delete_links = links;
  a->rail_delete_wires = wires;
  snprintf(a->rail_delete_name, sizeof a->rail_delete_name, "%s",
           first && *first->rail_label ? first->rail_label : "unnamed rail");
  a->modal = 26;
  return false;
}

/* Remove a component and preserve its connections as open wire ends. */
static bool delete_component_keep_wires(App *a, unsigned node) {
  if (a->doc.node[node].type == CD_JUNCTION) {
    ed_delete(&a->doc, node);
    return true;
  }
  unsigned ends[CD_PIN_STRIDE];
  for (unsigned k = 0; k < CD_PIN_STRIDE; k++)
    ends[k] = ~0u;
  for (unsigned w = 0; w < a->doc.wires; w++)
    for (unsigned side = 0; side < 2; side++) {
      EdWire *wire = &a->doc.wire[w];
      unsigned id = side ? wire->target : wire->source;
      if (id != node)
        continue;
      bool out = side ? (wire->flags & 2) != 0 : !(wire->flags & 1);
      unsigned pinno = side ? wire->input : wire->output;
      unsigned key = (out ? CD_PIN_OUTPUT : 0) + pinno;
      if (ends[key] == ~0u) {
        float x, y;
        pin(a, node, out, pinno, &x, &y);
        ends[key] = a->doc.nodes;
        if (a->doc.nodes >= ed_limits_current().nodes ||
        !ed_add(&a->doc, CD_JUNCTION, wx(a, x), wy(a, y))) {
          notice(a, "Node limit reached while preserving wire ends");
          return false;
        }
      }
      wire = &a->doc.wire[w];
      if (side) {
        wire->target = ends[key];
        wire->input = 0;
        wire->flags |= 2;
      } else {
        wire->source = ends[key];
        wire->output = 0;
        wire->flags &= ~1u;
      }
    }
  ed_delete(&a->doc, node);
  return true;
}
/* Remove unused unused junctions entries. */
static void prune_unused_junctions(App *a) {
  for (int n = (int)a->doc.nodes - 1; n >= 0; n--) {
    if (a->doc.node[n].type != CD_JUNCTION)
      continue;
    bool used = false;
    for (unsigned w = 0; w < a->doc.wires; w++)
      used |= a->doc.wire[w].source == (unsigned)n ||
              a->doc.wire[w].target == (unsigned)n;
    if (!used)
      ed_delete(&a->doc, (unsigned)n);
  }
}
/* Delete the wire. */
static void delete_wire(App *a, unsigned index) {
  if (index >= a->doc.wires)
    return;
  EdDocument before = a->doc;
  memmove(&a->doc.wire[index], &a->doc.wire[index + 1],
          (a->doc.wires - index - 1) * sizeof a->doc.wire[0]);
  memset(&a->doc.wire[--a->doc.wires], 0, sizeof a->doc.wire[0]);
  prune_unused_junctions(a);
  a->selected = -1;
  if (commit(a, &before))
    notice(a, "Wire deleted");
  a->selected_wire = a->drag_wire = -1;
}
/* Delete the items. */
static void delete_items(App *a, bool group) {
  bool nodes[CD_MAX_NODES] = {0};
  if (group) memcpy(nodes, a->selection, sizeof nodes);
  else if (a->selected >= 0 && (unsigned)a->selected < a->doc.nodes)
    nodes[a->selected] = true;
  else return;
  if (!confirm_rail_deletion(a, nodes, group ? 2 : 1)) return;
  EdDocument before = a->doc;
  if (group)
    for (unsigned w = a->doc.wires; w > 0; w--) if (a->wire_selection[w - 1]) {
      memmove(&a->doc.wire[w - 1], &a->doc.wire[w],
              (a->doc.wires - w) * sizeof a->doc.wire[0]);
      memset(&a->doc.wire[--a->doc.wires], 0, sizeof a->doc.wire[0]);
    }
  for (unsigned n = before.nodes; n > 0; n--)
    if (nodes[n - 1] && !delete_component_keep_wires(a, n - 1)) {
      a->doc = before;
      return;
    }
  if (group) prune_unused_junctions(a);
  a->selected = a->selected_wire = a->source = -1;
  if (commit(a, &before)) {
    memset(a->selection, 0, sizeof a->selection);
    memset(a->wire_selection, 0, sizeof a->wire_selection);
    notice(a, "Deleted selected items; unselected wires retained");
  }
}

#include "wire_fusion.h"

/* Commit only edited manual routes; junctions and wire endpoints remain
   separate document objects and are never pruned by route simplification. */
static void finish_wire_routes(App *a) {
  if (a->doc.nodes != a->drag_start.nodes || a->doc.wires != a->drag_start.wires) return;
  for (unsigned i=0;i<a->doc.wires;i++) {
    EdWire *w=&a->doc.wire[i];
    if (!w->points && !w->route_axis) continue;
    const EdWire *old=&a->drag_start.wire[i];
    if (!memcmp(w,old,sizeof *w) &&
        !memcmp(&a->doc.node[w->source],&a->drag_start.node[w->source],sizeof(EdNode)) &&
        !memcmp(&a->doc.node[w->target],&a->drag_start.node[w->target],sizeof(EdNode))) continue;
    float ax,ay,bx,by,px[ED_WIRE_VERTICES],py[ED_WIRE_VERTICES];
    pin(a,w->source,!(w->flags&1),w->output,&ax,&ay);
    pin(a,w->target,(w->flags&2)!=0,w->input,&bx,&by);
    unsigned count=wire_points(a,ax,ay,bx,by,w,px,py);
    if (wire_route_blocked(a,w) || count<2 || count-2>ED_WIRE_POINTS) continue;
    w->points=count-2; w->route_axis=0; w->route=0;
    memset(w->point,0,sizeof w->point);
    for(unsigned k=1;k+1<count;k++)
      w->point[k-1]=(EdPoint){wx(a,px[k]),wy(a,py[k])};
  }
}
/* Free ends and ordinary bends follow their dragged segment. A branch
   junction slides on its own connected trunk. Geometric crossings are not
   connections, and component terminals remain anchored. */
static void wire_drag_prepare(App *a, unsigned index, const float *px,
                              const float *py, unsigned count) {
  a->wire_drag_count=count;
  for(unsigned k=0;k<count;k++)
    a->wire_drag_point[k]=(EdPoint){wx(a,px[k]),wy(a,py[k])};
  const EdWire *branch=&a->doc.wire[index];
  unsigned axis=a->wire_drag_axis;
  for(unsigned end=0;end<2;end++) {
    a->wire_slide_node[end]=-1;
    unsigned node=end?branch->target:branch->source;
    if(a->doc.node[node].type!=CD_JUNCTION) continue;
    EdPoint origin={a->doc.node[node].x,a->doc.node[node].y};
    /* The dragged segment must meet this endpoint, possibly through a
       pre-existing stub running along the trunk. */
    bool reaches=true;
    unsigned corner=end?a->wire_drag_segment+1:a->wire_drag_segment;
    for(unsigned k=end?corner:0;k<(end?count:corner+1);k++)
      if(fabsf((axis==1?a->wire_drag_point[k].y:a->wire_drag_point[k].x)-
               (axis==1?origin.y:origin.x))>.01f) reaches=false;
    if(!reaches) continue;
    bool pinned=false;
    for(unsigned n=0;n<a->doc.nodes && !pinned;n++) {
      const EdNode *part=&a->doc.node[n];
      if(part->type==CD_JUNCTION || part->type==CD_NOTE) continue;
      for(unsigned side=0;side<2 && !pinned;side++)
        for(unsigned pinno=0;pinno<(side?ed_visible_outputs(part):ed_visible_inputs(part));pinno++) {
          float x,y;ed_node_pin(part,side!=0,pinno,true,&x,&y);
          if(fabsf(x-origin.x)<.01f && fabsf(y-origin.y)<.01f) {pinned=true;break;}
        }
    }
    if(pinned) continue;
    unsigned other_arms=0;
    for(unsigned i=0;i<a->doc.wires;i++) if(i!=index) {
      const EdWire *w=&a->doc.wire[i];
      other_arms+=(w->source==node)+(w->target==node);
    }
    /* A dangling end or two-wire bend is part of the moved route, not a
       fixed branch on a trunk. Leaving it behind creates a return stub. */
    if(other_arms<2) {
      a->wire_slide_node[end]=(int)node;
      a->wire_slide_min[end]=-100000; a->wire_slide_max[end]=100000;
      continue;
    }
    float at=axis==1?origin.x:origin.y, lo=at, hi=at;
    for(unsigned i=0;i<a->doc.wires;i++) {
      const EdWire *w=&a->doc.wire[i];
      if(i==index || (w->source!=node && w->target!=node) || w->source==w->target) continue;
      float ax,ay,bx,by,x[ED_WIRE_VERTICES],y[ED_WIRE_VERTICES];
      pin(a,w->source,!(w->flags&1),w->output,&ax,&ay);
      pin(a,w->target,(w->flags&2)!=0,w->input,&bx,&by);
      unsigned vertices=wire_points(a,ax,ay,bx,by,w,x,y);
      bool reverse=w->target==node;
      for(unsigned k=1;k<vertices;k++) {
        unsigned j=reverse?vertices-1-k:k;
        float cross=axis==1?wy(a,y[j]):wx(a,x[j]);
        if(fabsf(cross-(axis==1?origin.y:origin.x))>.01f) break;
        float value=axis==1?wx(a,x[j]):wy(a,y[j]);
        lo=fminf(lo,value); hi=fmaxf(hi,value);
      }
    }
    /* Require connected trunk sections in both directions. Stop before
       their ends/bends; never merge junctions or jump across a crossing. */
    if(lo<at-.01f && hi>at+.01f) {
      a->wire_slide_node[end]=(int)node;
      a->wire_slide_min[end]=lo; a->wire_slide_max[end]=hi;
    }
  }
}
/* Update the route geometry as the pointer moves. */
static void wire_drag_move(App *a, float desired) {
  EdWire *w=&a->doc.wire[a->drag_wire];
  const EdWire *old=&a->drag_start.wire[a->drag_wire];
  unsigned count=a->wire_drag_count;
  if(count<2) return;
  EdPoint previous[2];
  for(unsigned end=0;end<2;end++) {
    int n=a->wire_slide_node[end];
    if(n>=0) previous[end]=(EdPoint){a->doc.node[n].x,a->doc.node[n].y};
  }
  for(unsigned end=0;end<2;end++) {
    int n=a->wire_slide_node[end];
    if(n<0) continue;
    EdNode *node=&a->doc.node[n];
    const EdNode *before=&a->drag_start.node[n];
    node->x=before->x;node->y=before->y;
    /* Keep the joint at the nearest trunk limit when the drag reaches or
       passes a neighbouring joint/bend. Do not restore its starting point. */
    float position=fmaxf(a->wire_slide_min[end],
                         fminf(a->wire_slide_max[end],desired));
    if(a->wire_drag_axis==1) node->x=position; else node->y=position;
  }
  /* Move both ends of the selected segment in the captured polyline, then
     join it to the actual terminals. This preserves the segment direction
     even when an endpoint must stay fixed and needs an extra corner. */
  float ax,ay,bx,by;
  pin(a,w->source,!(w->flags&1),w->output,&ax,&ay);
  pin(a,w->target,(w->flags&2)!=0,w->input,&bx,&by);
  WrPath path={0};
  bool ok=wr_append(&path,(EdPoint){wx(a,ax),wy(a,ay)});
  for(unsigned k=0;ok && k<count;k++) {
    EdPoint point=a->wire_drag_point[k];
    if(k==a->wire_drag_segment || k==a->wire_drag_segment+1) {
      if(a->wire_drag_axis==1) point.x=desired;else point.y=desired;
    }
    ok=wr_append(&path,point);
  }
  ok=ok && wr_append(&path,(EdPoint){wx(a,bx),wy(a,by)});
  if(!ok || path.count<2 || path.count-2>ED_WIRE_POINTS) {
    for(unsigned end=0;end<2;end++) if(a->wire_slide_node[end]>=0) {
      EdNode *node=&a->doc.node[a->wire_slide_node[end]];
      node->x=previous[end].x;node->y=previous[end].y;
    }
    notice(a,"Too many corners to drag this segment; simplify the route first");return;
  }
  *w=*old;w->points=path.count-2;w->route_axis=0;w->route=0;
  memset(w->point,0,sizeof w->point);
  for(unsigned k=1;k+1<path.count;k++) w->point[k-1]=path.p[k];
}
/* Complete the route drag and record the original state for undo. */
static void finish_wire_drag(App *a) {
  if (a->drag_wire >= 0) {
    finish_wire_routes(a);
    if (memcmp(&a->drag_start, &a->doc, sizeof a->doc))
      checkpoint(a, &a->drag_start);
    a->drag_wire = -1;
  }
}
/* Open the appropriate properties for a rail selection. */
static bool rail_properties(cd_type t) {
  return cd_needs_rails(t) || rail_tap(t) || cd_is_power_rail(t) || cd_is_ground_rail(t);
}
/* Open the rail dialog. */
static void rail_open(App *a) {
  if (a->selected < 0 || !rail_properties(a->doc.node[a->selected].type))
    return;
  EdNode *n = &a->doc.node[a->selected];
  a->rail_power = n->power_id;
  a->rail_ground = n->ground_id;
  if (!n->rail_managed && cd_needs_rails(n->type))
    ed_pick_rails(&a->doc, n, &a->rail_power, &a->rail_ground);
  snprintf(a->rail_text[0], 48, "%s", n->rail_label);
  snprintf(a->rail_text[1], 48, "%.6g", n->supply);
  a->rail_external = n->rail_external;
  a->rail_default = n->rail_default;
  a->rail_field = 0;
  a->replace_text = true;
  a->modal = 9;
  if (n->rail_id)
    SDL_StartTextInput(a->window);
}
/* Select the next compatible rail assignment. */
static void rail_cycle(App *a, bool ground) {
  unsigned current = ground ? a->rail_ground : a->rail_power, next = 0;
  bool found = false;
  for (unsigned k = 0; k < a->doc.nodes; k++) {
    EdNode *n = &a->doc.node[k];
    if (!(ground ? cd_is_ground_rail(n->type) : cd_is_power_rail(n->type)) || !n->rail_id)
      continue;
    if (!next)
      next = n->rail_id;
    if (found) {
      next = n->rail_id;
      break;
    }
    if (n->rail_id == current)
      found = true;
  }
  if (ground)
    a->rail_ground = next;
  else
    a->rail_power = next;
}
/* Cancel the pending rail operation. */
static void rail_cancel(App *a) {
  if (a->rail_placement_before) {
    a->doc = *a->rail_placement_before;
    free(a->rail_placement_before);
    a->rail_placement_before = NULL;
    a->selected = a->selected_wire = a->tool = a->source = -1;
    a->wire_tool = false;
    notice(a, "Rail placement cancelled");
  }
  a->modal = 0;
  SDL_StopTextInput(a->window);
}
/* Validate and apply rail settings. */
static void rail_apply(App *a) {
  EdDocument before = a->doc;
  EdNode *n = &a->doc.node[a->selected];
  if (n->rail_id) {
    char *end;
    double voltage = strtod(a->rail_text[1], &end);
    if (n->type == CD_PWR && (!*a->rail_text[1] || *end || !isfinite(voltage) ||
                              voltage < -20 || voltage > 20)) {
      notice(a, "Supply voltage must be -20 to +20 V");
      return;
    }
    if (a->rail_default)
      for (unsigned k = 0; k < a->doc.nodes; k++)
        if (cd_is_power_rail(n->type) ? cd_is_power_rail(a->doc.node[k].type) : cd_is_ground_rail(a->doc.node[k].type))
          a->doc.node[k].rail_default = false;
    n->rail_default = a->rail_default;
    memset(n->rail_label, 0, 48);
    snprintf(n->rail_label, 48, "%s", a->rail_text[0]);
    if (n->type == CD_PWR) {
      n->supply = voltage;
      n->rail_external = a->rail_external;
    }
  } else {
    const EdNode *power = ed_rail_find(&a->doc, a->rail_power),
                 *ground = ed_rail_find(&a->doc, a->rail_ground);
    if ((n->type != CD_GROUND_TAP && (!power || !cd_is_power_rail(power->type))) ||
        (n->type != CD_SUPPLY_TAP && (!ground || !cd_is_ground_rail(ground->type)))) {
      notice(a, "Choose existing supply and ground rails");
      return;
    }
    ed_assign_rails(&a->doc, a->selected, a->rail_power, a->rail_ground);
  }
  if (!commit(a, &before))
    return;
  a->modal = 0;
  SDL_StopTextInput(a->window);
  if (a->rail_placement_before) {
    /* Replace the provisional properties snapshot with the pre-placement one:
       one Undo removes the whole accepted rail, and Cancel creates no history.
     */
    if (a->undos)
      history_store(a->undo[a->undos - 1], a->rail_placement_before);
    free(a->rail_placement_before);
    a->rail_placement_before = NULL;
    a->tool = a->source = -1;
    a->wire_tool = false;
  }
  notice(a, "Rail properties saved; simulation reset");
}
/* Handle input for the rail view. */
static bool rail_event(App *a, SDL_Event *e) {
  if (a->modal != 9)
    return false;
  EdNode *n = &a->doc.node[a->selected];
  if (e->type == SDL_EVENT_TEXT_INPUT && n->rail_id) {
    char *value = a->rail_text[a->rail_field];
    for (const char *p = e->text.text; *p; p++) {
      bool allowed = (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
                     (*p >= '0' && *p <= '9') || *p == '+' || *p == '-' ||
                     *p == '_' || *p == '.';
      if (a->rail_field)
        allowed =
            (*p >= '0' && *p <= '9') || *p == '+' || *p == '-' || *p == '.';
      if (!allowed)
        continue;
      if (a->replace_text) {
        value[0] = 0;
        a->replace_text = false;
      }
      size_t len = strlen(value);
      if (len < (a->rail_field ? 10u : 47u)) {
        value[len] = *p;
        value[len + 1] = 0;
      }
    }
  }
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE) {
      rail_cancel(a);
    } else if (e->key.key == SDLK_RETURN)
      rail_apply(a);
    else if (e->key.key == SDLK_TAB) {
      a->rail_field = n->type == CD_PWR ? 1 - a->rail_field : 0;
      a->replace_text = true;
    } else if (e->key.key == SDLK_BACKSPACE && n->rail_id) {
      char *value = a->rail_text[a->rail_field];
      if (a->replace_text)
        value[0] = 0;
      else if (*value)
        value[strlen(value) - 1] = 0;
      a->replace_text = false;
    }
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
      e->button.button == SDL_BUTTON_LEFT) {
    float w = fminf(640, WIDTH - 24), h = 320, x = (WIDTH - w) / 2,
          y = (HEIGHT - h) / 2, px = e->button.x, py = e->button.y;
    if (inside(px, py, x + 20, y + 68, w - 40, 32)) {
      if (n->rail_id) {
        a->rail_field = 0;
        a->replace_text = true;
      } else
        rail_cycle(a, false);
    }
    if (inside(px, py, x + 20, y + 124, w - 40, 32)) {
      if (n->type == CD_PWR) {
        a->rail_field = 1;
        a->replace_text = true;
      } else if (!n->rail_id)
        rail_cycle(a, true);
    }
    if (n->type == CD_PWR && inside(px, py, x + 20, y + 164, w - 40, 28))
      a->rail_external = !a->rail_external;
    if (n->rail_id && inside(px, py, x + 284, y + 204, 300, 28))
      a->rail_default = !a->rail_default;
    if (inside(px, py, x + 20, y + 204, 120, 28))
      rail_apply(a);
    if (inside(px, py, x + 152, y + 204, 120, 28)) {
      rail_cancel(a);
    }
    if (inside(px, py, x + 284, y + 204, 120, 28) && !n->rail_id) {
      if (rail_tap(n->type)) {
        a->rail_power = a->rail_ground = 0;
        rail_cycle(a, n->type == CD_GROUND_TAP);
      } else if (!ed_pick_rails(&a->doc, n, &a->rail_power, &a->rail_ground))
        notice(a, "No compatible rail pair found");
    }
    if (n->type == CD_CLOCK && inside(px, py, x + 416, y + 204, 180, 28)) {
      a->modal = 0;
      open_rate(a);
    }
  }
  return e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
         e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
         e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_WHEEL;
}
/* Prepare a logic device model for property editing or application. */
static const EdModel *logic_candidate(App *a) {
  EdNode *n = &a->doc.node[a->selected];
  const EdModel *m = ed_model_at(n->type, a->logic_choice);
  if (!m)
    return NULL;
  if (!cd_is_logic(n->type))
    return m->inputs == n->inputs ? m : NULL;
  unsigned old_signals = n->inputs - 2, new_signals = m->inputs - 2;
  if (new_signals < old_signals)
    for (unsigned w = 0; w < a->doc.wires; w++) {
      const EdWire *wire = &a->doc.wire[w];
      if (wire->source == (unsigned)a->selected && (wire->flags & 1) &&
          wire->output >= new_signals && wire->output < old_signals)
        return NULL;
      if (wire->target == (unsigned)a->selected && !(wire->flags & 2) &&
          wire->input >= new_signals && wire->input < old_signals)
        return NULL;
    }
  return m;
}
/* Open the logic dialog. */
static void logic_open(App *a) {
  if (a->selected < 0 || (!cd_is_logic(a->doc.node[a->selected].type) &&
                          !cd_is_flipflop(a->doc.node[a->selected].type)))
    return;
  a->logic_choice = ed_model_count(a->doc.node[a->selected].type);
  a->logic_update = false;
  a->logic_inputs_dirty = false;
  a->logic_inputs = ed_visible_inputs(&a->doc.node[a->selected]);
  a->logic_schmitt = a->doc.node[a->selected].logic.schmitt_trigger;
  a->logic_unbuffered = a->doc.node[a->selected].logic.analogue_unbuffered;
  a->modal = 8;
}
/* Advance to the next configuration field in the logic properties window. */
static void logic_next(App *a, int direction) {
  EdNode *n = &a->doc.node[a->selected];
  unsigned count = ed_model_count(n->type);
  for (unsigned k = 0; k < count; k++) {
    a->logic_choice =
        (a->logic_choice + count + (direction > 0 ? 1 : count - 1)) % count;
    if (logic_candidate(a)) {
      a->logic_update = true;
      a->logic_inputs = ed_model_at(n->type, a->logic_choice)->inputs - 2;
      a->logic_inputs_dirty = false;
      return;
    }
  }
}
/* Validate and apply logic settings. */
static void logic_apply(App *a) {
  const EdModel *m = logic_candidate(a);
  EdDocument before = a->doc;
  EdNode *n = &a->doc.node[a->selected];
  if (a->logic_update && m) {
    if (cd_is_logic(m->type)) {
      unsigned old_signals = n->inputs - 2, new_signals = m->inputs - 2;
      for (unsigned w = 0; w < a->doc.wires; w++) {
        EdWire *wire = &a->doc.wire[w];
        if (wire->source == (unsigned)a->selected && (wire->flags & 1) &&
            wire->output >= old_signals)
          wire->output = new_signals + wire->output - old_signals;
        if (wire->target == (unsigned)a->selected && !(wire->flags & 2) &&
            wire->input >= old_signals)
          wire->input = new_signals + wire->input - old_signals;
      }
    }
    ed_model_apply(n, m, false);
  }
  if (ed_variable(n->type) && !strcmp(n->model, "generic")) {
    char error[256];
    unsigned signals = a->logic_update && m && !a->logic_inputs_dirty
                           ? m->inputs - 2
                           : a->logic_inputs;
    if (!ed_gate_inputs(&a->doc, a->selected, signals, error, sizeof error)) {
      a->doc = before;
      notice(a, error);
      return;
    }
  }
  if(n->type==CD_NOT)n->logic.analogue_unbuffered=a->logic_unbuffered;
  if (cd_schmitt_supported(n->type))
    n->logic.schmitt_trigger = a->logic_schmitt;
  if (memcmp(&before, &a->doc, sizeof before) && !commit(a, &before))
    return;
  a->modal = 0;
}
/* Open the header dialog. */
static void header_open(App *a) {
  if (a->selected < 0 || !cd_header_pins(a->doc.node[a->selected].type))
    return;
  a->header_choice = a->doc.node[a->selected].jumpers;
  a->modal = 15;
}
/* Validate and apply header settings. */
static void header_apply(App *a) {
  EdDocument before = a->doc;
  a->doc.node[a->selected].jumpers = a->header_choice;
  if (commit(a, &before))
    a->modal = 0;
}
/* Toggle the jumper at the selected header position. */
static void header_toggle(App *a, unsigned p) {
  unsigned mask = a->header_choice ^ (1u << p);
  if (mask & (mask << 1))
    notice(a, "Remove the existing jumper first: one jumper per pin");
  else
    a->header_choice = mask;
}
/* Handle input for the header view. */
static bool header_event(App *a, SDL_Event *e) {
  if (a->modal != 15)
    return false;
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE)
      a->modal = 0;
    else if (e->key.key == SDLK_RETURN)
      header_apply(a);
    else if (e->key.key >= SDLK_1 && e->key.key <= SDLK_7) {
      unsigned p = (unsigned)(e->key.key - SDLK_1);
      if (p + 1 < cd_header_pins(a->doc.node[a->selected].type))
        header_toggle(a, p);
    }
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
      e->button.button == SDL_BUTTON_LEFT) {
    float w = fminf(640, WIDTH - 24), h = 420, x = (WIDTH - w) / 2,
          y = (HEIGHT - h) / 2;
    unsigned pins = cd_header_pins(a->doc.node[a->selected].type);
    for (unsigned p = 0; p + 1 < pins; p++)
      if (inside(e->button.x, e->button.y, x + 24, y + 82 + 32 * p, w - 48, 28))
        header_toggle(a, p);
    if (inside(e->button.x, e->button.y, x + 280, y + h - 48, w - 304, 28)) {
      note_open(a);
      return true;
    }
    if (inside(e->button.x, e->button.y, x + 24, y + h - 48, 112, 28))
      header_apply(a);
    else if (inside(e->button.x, e->button.y, x + 152, y + h - 48, 112, 28))
      a->modal = 0;
  }
  return e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
         e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
         e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_WHEEL;
}
/* Draw the header window. */
static void draw_header_window(App *a) {
  float w = fminf(640, WIDTH - 24), h = 420, x = (WIDTH - w) / 2,
        y = (HEIGHT - h) / 2;
  unsigned pins = cd_header_pins(a->doc.node[a->selected].type);
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 24, y + 24, "PIN HEADER - JUMPERS");
  text(a, x + 24, y + 52, "Adjacent pins only. One jumper per pin.");
  for (unsigned p = 0; p + 1 < pins; p++) {
    char b[80];
    unsigned bit = 1u << p;
    bool fitted = (a->header_choice & bit) != 0;
    bool blocked =
        !fitted && ((a->header_choice | bit) & ((a->header_choice | bit) << 1));
    snprintf(b, sizeof b, "%u - %u: %s", p + 1, p + 2,
             fitted    ? "JUMPER FITTED"
             : blocked ? "Pin already in use"
                       : "Open (click to fit)");
    button(a, x + 24, y + 82 + 32 * p, w - 48, b, fitted);
  }
  if (pins == 1)
    text(a, x + 24, y + 90, "Single terminal: no jumper pairs available.");
  text(a, x + 24, y + 324, "Keys 1-7 toggle the corresponding pin pair.");
  button(a, x + 24, y + h - 48, 112, "Apply", false);
  button(a, x + 152, y + h - 48, 112, "Cancel", false);
  button(a, x + 280, y + h - 48, w - 304, "Pin notes...", false);
}
static bool block_event(App *a, SDL_Event *e);
static void draw_block_note(App *a);
static bool note_clipboard_event(App *a, SDL_Event *e);
static void draw_note_paste_menu(App *a);
/* Give input focus to the selected note field. */
static void note_focus(App *a, unsigned row) {
  a->note_line = row;
  a->caret = strlen(a->note_edit[row]);
  a->replace_text = false;
}
/* Open the note dialog. */
static void note_open(App *a) {
  if (a->selected < 0)
    return;
  EdNode *n = &a->doc.node[a->selected];
  if (n->type != CD_NOTE && !cd_header_pins(n->type))
    return;
  a->note_return = a->modal == 15 ? 15 : 0;
  a->note_paste_menu = false;
  memcpy(a->note_edit, n->notes, sizeof a->note_edit);
  note_focus(a, 0);
  if (n->type == CD_NOTE) {
    a->block_alignment = n->note_alignment;
    a->block_borderless = n->note_borderless;
    a->block_size = n->note_size;
    ed_note_text(n, a->block_text);
    a->caret = strlen(a->block_text);
    a->block_anchor = a->caret;
    a->block_scroll = 0;
    a->block_drag = a->block_affinity = false;
    a->block_undos = a->block_redos = 0;
  }
  a->modal = 16;
  SDL_StartTextInput(a->window);
}
/* Validate and apply note settings. */
static void note_apply(App *a) {
  if(a->doc.node[a->selected].type==CD_NOTE&&
     !nt_text_length(a->block_text,sizeof a->block_text,true,NULL)) {
    notice(a,"Cannot apply invalid or oversized note text");return;
  }
  EdDocument before = a->doc;
  EdNode *n = &a->doc.node[a->selected];
  if (n->type == CD_NOTE) {
    n->note_alignment = a->block_alignment;
    n->note_borderless = a->block_borderless;
    n->note_size = a->block_size;
    memset(n->notes, 0, sizeof n->notes);
    snprintf(n->note_text, sizeof n->note_text, "%s", a->block_text);
  } else
    memcpy(n->notes, a->note_edit, sizeof n->notes);
  bool jumpers = a->note_return == 15 && n->jumpers != a->header_choice;
  if (jumpers) {
    n->jumpers = a->header_choice;
    if (!commit(a, &before))
      return;
  } else if (memcmp(&before, &a->doc, sizeof before))
    checkpoint(a, &before);
  a->modal = 0;
  SDL_StopTextInput(a->window);
  notice(a, "Notes saved");
}
/* Move from the current byte offset to the preceding UTF-8 character. */
static size_t note_prev(const char *s, size_t pos) {
  if (pos) {
    pos--;
    while (pos && ((unsigned char)s[pos] & 0xc0) == 0x80)
      pos--;
  }
  return pos;
}
/* Move from the current byte offset to the next UTF-8 character. */
static size_t note_next(const char *s, size_t pos) {
  if (s[pos]) {
    pos++;
    while (s[pos] && ((unsigned char)s[pos] & 0xc0) == 0x80)
      pos++;
  }
  return pos;
}
/* Wrap the current note into rows for display and editing. */
static unsigned note_rows(App *a) {
  unsigned pins = cd_header_pins(a->doc.node[a->selected].type);
  return pins ? pins : ED_NOTE_LINES;
}
/* Insert validated text into the note. */
static void note_insert(App *a, const char *value) {
  for (size_t i = 0; value[i];) {
    if (value[i] == '\r') {
      i++;
      continue;
    }
    if (value[i] == '\n') {
      if (a->doc.node[a->selected].type == CD_NOTE &&
          a->note_line + 1 < note_rows(a))
        note_focus(a, a->note_line + 1);
      i++;
      continue;
    }
    if ((unsigned char)value[i] < 32 || (unsigned char)value[i] == 127) {
      i++;
      continue;
    }
    size_t next = note_next(value, i), bytes = next - i;
    char *s = a->note_edit[a->note_line];
    if (a->replace_text) {
      memset(s, 0, ED_NOTE_BYTES + 1);
      a->caret = 0;
      a->replace_text = false;
    }
    size_t len = strlen(s);
    if (len + bytes <= ED_NOTE_BYTES) {
      memmove(s + a->caret + bytes, s + a->caret, len - a->caret + 1);
      memcpy(s + a->caret, value + i, bytes);
      a->caret += bytes;
    }
    i = next;
  }
}
/* Handle input for the note view. */
static bool note_event(App *a, SDL_Event *e) {
  if (a->modal != 16)
    return false;
  if (a->doc.node[a->selected].type == CD_NOTE)
    return note_clipboard_event(a, e);
  if (e->type == SDL_EVENT_TEXT_INPUT)
    note_insert(a, e->text.text);
  if (e->type == SDL_EVENT_KEY_DOWN) {
    SDL_Keycode key = e->key.key;
    bool ctrl = (e->key.mod & SDL_KMOD_CTRL) != 0;
    char *s = a->note_edit[a->note_line];
    size_t len = strlen(s);
    if (key == SDLK_ESCAPE) {
      a->modal = a->note_return;
      SDL_StopTextInput(a->window);
    } else if ((key == SDLK_RETURN || key == SDLK_KP_ENTER) && ctrl)
      note_apply(a);
    else if (key == SDLK_TAB || key == SDLK_UP || key == SDLK_DOWN ||
             key == SDLK_RETURN || key == SDLK_KP_ENTER) {
      unsigned count = note_rows(a);
      bool back =
          key == SDLK_UP || (key == SDLK_TAB && (e->key.mod & SDL_KMOD_SHIFT));
      note_focus(a, (a->note_line + count + (back ? count - 1 : 1)) % count);
    } else if (ctrl && key == SDLK_A) {
      a->replace_text = true;
      a->caret = len;
    } else if (ctrl && key == SDLK_V) {
      char *value = SDL_GetClipboardText();
      if (value) {
        note_insert(a, value);
        SDL_free(value);
      }
    } else if (key == SDLK_HOME || key == SDLK_END || key == SDLK_LEFT ||
               key == SDLK_RIGHT) {
      a->caret = key == SDLK_HOME   ? 0
                 : key == SDLK_END  ? len
                 : key == SDLK_LEFT ? note_prev(s, a->caret)
                                    : note_next(s, a->caret);
      a->replace_text = false;
    } else if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
      if (a->replace_text) {
        memset(s, 0, ED_NOTE_BYTES + 1);
        a->caret = 0;
      } else if (key == SDLK_BACKSPACE && a->caret) {
        size_t prev = note_prev(s, a->caret);
        memmove(s + prev, s + a->caret, len - a->caret + 1);
        a->caret = prev;
      } else if (key == SDLK_DELETE && a->caret < len) {
        size_t next = note_next(s, a->caret);
        memmove(s + a->caret, s + next, len - next + 1);
      }
      a->replace_text = false;
    }
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
      e->button.button == SDL_BUTTON_LEFT) {
    float w = fminf(800, WIDTH - 24), h = 440, x = (WIDTH - w) / 2,
          y = (HEIGHT - h) / 2;
    for (unsigned row = 0; row < note_rows(a); row++)
      if (inside(e->button.x, e->button.y, x + 80, y + 74 + 32 * row, w - 104,
                 28))
        note_focus(a, row);
    if (inside(e->button.x, e->button.y, x + 24, y + h - 48, 112, 28))
      note_apply(a);
    else if (inside(e->button.x, e->button.y, x + 152, y + h - 48, 112, 28)) {
      a->modal = a->note_return;
      SDL_StopTextInput(a->window);
    }
  }
  return e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
         e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
         e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_WHEEL;
}
/* Draw the note window. */
static void draw_note_window(App *a) {
  if (a->doc.node[a->selected].type == CD_NOTE) {
    draw_block_note(a);
    draw_note_paste_menu(a);
    return;
  }
  float w = fminf(800, WIDTH - 24), h = 440, x = (WIDTH - w) / 2,
        y = (HEIGHT - h) / 2;
  bool header = cd_header_pins(a->doc.node[a->selected].type) != 0;
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 24, y + 24, header ? "PIN HEADER NOTES" : "NOTE BLOCK");
  text(a, x + 24, y + 50,
       "Tab: move focus. Enter in a field: next line. Ctrl+Enter: apply.");
  for (unsigned row = 0; row < note_rows(a); row++) {
    char label[24];
    snprintf(label, sizeof label, header ? "Pin %u" : "Line %u", row + 1);
    text(a, x + 24, y + 84 + 32 * row, label);
    size_t start = 0, visible = (size_t)fmaxf(1, (w - 126) / 8);
    const char *s = a->note_edit[row];
    if (row == a->note_line)
      while (a->caret - start > visible && start < a->caret)
        start = note_next(s, start);
    size_t end = start;
    unsigned columns = 0;
    while (s[end] && columns < visible) {
      end = note_next(s, end);
      columns++;
    }
    char b[ED_NOTE_BYTES + 1];
    snprintf(b, sizeof b, "%.*s", (int)(end - start), s + start);
    child_field(a, x + 80, y + 74 + 32 * row, w - 104, b, row == a->note_line);
    if (row == a->note_line && (SDL_GetTicks() / 500) % 2 == 0) {
      color(a, 240, 240, 240);
      unsigned caret_columns = 0;
      for (size_t pos = start; pos < a->caret; pos = note_next(s, pos))
        caret_columns++;
      float cx = x + 89 + 8 * (float)caret_columns;
      SDL_RenderLine(a->renderer, cx, y + 81 + 32 * row, cx, y + 99 + 32 * row);
    }
  }
  text(
      a, x + 24, y + 346,
      header
          ? "Notes appear outside the header. Apply also saves pending jumpers."
          : "Up to 8 lines, 96 UTF-8 bytes per line. Block sizes to fit.");
  button(a, x + 24, y + h - 48, 112, "Apply", false);
  button(a, x + 152, y + h - 48, 112, "Cancel", false);
}
#include "block_note.h"
#include "note_clipboard.h"
/* Calculate the output shown for the requested truth-table row. */
static unsigned truth_result(cd_type type, unsigned inputs, unsigned row) {
  unsigned ones = 0;
  for (unsigned p = 0; p < inputs; p++)
    ones += (row >> p) & 1;
  switch (type) {
  case CD_COMPARATOR85: {
    unsigned word = 0;
    for (unsigned p=0;p<11;p++) word |= ((row >> (10-p)) & 1u) << p;
    return lc85_binary(word & 15, (word >> 4) & 15, (word >> 8) & 7);
  }
  case CD_DECODER42: {
    unsigned value = 0;
    for (unsigned p=0;p<4;p++) value |= ((row >> (3-p)) & 1u) << p;
    return value;
  }
  case CD_DECODER138:
    return (row & 1) && !(row & 6) ? ((row >> 5) & 1) | (((row >> 4) & 1) << 1) | (((row >> 3) & 1) << 2) : 8;
  case CD_NOT:
    return !ones;
  case CD_AND:
    return ones == inputs;
  case CD_NAND:
    return ones != inputs;
  case CD_OR:
    return ones != 0;
  case CD_NOR:
    return ones == 0;
  case CD_XOR:
    return ones % 2;
  case CD_XNOR:
    return !(ones % 2);
  default:
    return 0;
  }
}
/* Handle input for the truth view. */
static bool truth_event(App *a, SDL_Event *e) {
  if (a->modal != 22)
    return false;
  unsigned total = 1u << a->logic_inputs;
  int page = (int)fmaxf(1, (fminf(620, HEIGHT - 24) - 150) / 22);
  int offset = (int)a->truth_scroll;
  if (e->type == SDL_EVENT_MOUSE_WHEEL)
    offset -= (int)e->wheel.y * 3;
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE || e->key.key == SDLK_RETURN)
      a->modal = 8;
    if (e->key.key == SDLK_DOWN)
      offset++;
    if (e->key.key == SDLK_UP)
      offset--;
    if (e->key.key == SDLK_PAGEDOWN)
      offset += page;
    if (e->key.key == SDLK_PAGEUP)
      offset -= page;
    if (e->key.key == SDLK_HOME)
      offset = 0;
    if (e->key.key == SDLK_END)
      offset = (int)total;
  }
  a->truth_scroll = (unsigned)fmaxf(0, fminf(offset, (int)total - page));
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
      e->button.button == SDL_BUTTON_LEFT) {
    float w = fminf(640, WIDTH - 24), h = fminf(620, HEIGHT - 24);
    if (inside(e->button.x, e->button.y, (WIDTH - w) / 2 + 20,
               (HEIGHT - h) / 2 + h - 48, 120, 28))
      a->modal = 8;
  }
  return true;
}
/* Return the explanatory text for the selected logic function. */
static bool extended_function(cd_type t){return (t>=CD_BUFFER244&&t<=CD_DRIVER75159)||t==CD_BUFFER95||t==CD_LM319||t==CD_DECODER139||t==CD_TRANSCEIVER245;}
/* Draw the truth window. */
static void draw_truth_window(App *a) {
  EdNode *n = &a->doc.node[a->selected];
  unsigned inputs = a->logic_inputs, total = 1u << inputs;
  float w = fminf(640, WIDTH - 24), h = fminf(620, HEIGHT - 24),
        x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  if(extended_function(n->type)){
    const char*lines[10]={0};
    text(a,x+20,y+22,component_title(n->type));
    if(n->type==CD_LATCH259){lines[0]="/CLR  /G     Selected Q       Other Q";lines[1]="HIGH  LOW    follows D        holds";lines[2]="HIGH  HIGH   holds            holds";lines[3]="LOW   LOW    follows D        LOW";lines[4]="LOW   HIGH   LOW              LOW";lines[6]="S2 S1 S0 select bit 0..7. /G rising stores D.";lines[7]="Address/data setup and /G,/CLR pulse widths apply.";}
    else if(n->type==CD_ADDER283){lines[0]="S4..S1 = low four bits of A + B + C0.";lines[1]="C4 is the carry out (fifth bit of the result).";lines[2]="A1/B1 are the least significant bits (weight 1).";lines[4]="Carry and sum paths have different delays.";lines[5]="Connect C4 to the next chip's C0 for wider addition.";}
    else if(n->type==CD_DRIVER75159){lines[0]="EN LOW: both outputs in that channel are high-Z.";lines[1]="EN HIGH: Y = A AND B; Z is the complement of Y.";lines[3]="Two independent channels; TTL inputs, 5V supply.";lines[4]="Timed logic model; no transmission-line simulation.";}
    else if(n->type==CD_LM319){lines[0]="IN+ > IN-: collector releases (external pull-up).";lines[1]="IN+ < IN-: collector sinks to that channel's GND.";lines[3]="Connect V+, V-, GND1 and GND2 explicitly.";lines[4]="5V input range: 1..3V. +/-15V: -12..+12V.";lines[5]="Nominal offset is zero; equal inputs are uncertain.";lines[6]="80ns typical is specified at +/-15V only.";lines[7]="5V response is an estimate; see ADDED-PARTS.md.";}
    else if(n->type==CD_DECODER139){lines[0]="Each half is an independent 2-to-4 decoder.";lines[1]="/E HIGH: all four outputs HIGH.";lines[2]="/E LOW: address A1:A0 selects one LOW output.";lines[3]="00 selects Y0; 01 Y1; 10 Y2; 11 Y3.";}
    else if(n->type==CD_TRANSCEIVER245){lines[0]="/OE HIGH: both buses released (high-Z).";lines[1]="/OE LOW, DIR HIGH: A drives B.";lines[2]="/OE LOW, DIR LOW: B drives A.";lines[4]="Release external drivers before reversing direction.";}
    else{bool split=n->type==CD_BUFFER244||n->type==CD_BUFFER240;lines[0]=split?"/1OE controls channels 1..4; /2OE controls 5..8.":"Both /G1 and /G2 must be LOW to enable all outputs.";lines[1]="Enable HIGH: corresponding outputs are high-Z.";lines[2]=n->type==CD_BUFFER240?"Enabled: Y is the inversion of A.":"Enabled: Y follows A (non-inverting).";lines[4]="DM81LS95A and 541 are functionally similar.";lines[5]="Their physical pinouts are different.";}
    for(unsigned k=0;k<10;k++)if(lines[k])text(a,x+20,y+66+32*k,lines[k]);
    button(a,x+20,y+h-48,120,"Back",false);return;
  }
  if (n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688) {
    bool magnitude=n->type==CD_COMPARATOR684 || n->type==CD_COMPARATOR686;
    bool enabled=n->type==CD_COMPARATOR686;
    text(a,x+20,y+22,enabled?"686/687 - TWO INDEPENDENT ACTIVE-LOW ENABLES":magnitude?"682/684/685 - FUNCTION TABLE":"688 EQUALITY COMPARATOR - FUNCTION TABLE");
    text(a,x+20,y+54,enabled?"P versus Q            /EQ (22)       /GT (1)":magnitude?"P versus Q            /EQ (19)       /GT (1)":"/G (enable)    P versus Q         /EQ (19)");
    text(a,x+20,y+90,magnitude?"Equal                  LOW            HIGH":"HIGH           Any                HIGH");
    text(a,x+20,y+122,magnitude?"Greater                HIGH           LOW":"LOW            Equal              LOW");
    text(a,x+20,y+154,magnitude?"Less                   HIGH           HIGH":"LOW            Different          HIGH");
    text(a,x+20,y+202,"P and Q are unsigned 8-bit words; bit 0 has weight 1.");
    text(a,x+20,y+234,enabled?"Table assumes /G1 and /G2 LOW (both enabled).":magnitude?"Both outputs are active LOW. There is no enable pin.":"Only LOW means a match. /G HIGH disables comparison.");
    text(a,x+20,y+266,n->logic.open_collector?"HIGH = released; external pull-ups are required.":"Outputs are driven HIGH or LOW (totem-pole).");
    if(enabled) {
      text(a,x+20,y+310,"/G1 HIGH disables only /EQ; /G2 HIGH disables only /GT.");
      text(a,x+20,y+334,"Disabled = HIGH, or released on open-collector models.");
    } else {
    text(a,x+20,y+310,"Known decisive bits take priority over irrelevant");
    text(a,x+20,y+334,"indeterminate bits. Otherwise uncertainty is preserved.");
    }
    button(a,x+20,y+h-48,120,"Back",false);
    return;
  }
  char b[128];
  snprintf(b, sizeof b, "%s - %u input%s - %u rows", component_title(n->type),
           inputs, inputs == 1 ? "" : "s", total);
  text(a, x + 20, y + 22, b);
  text(a, x + 20, y + 48,
       n->type == CD_COMPARATOR85 ? "Ideal table: I=cascade inputs, O=outputs; powered device." : "Ideal binary table; powered device, settled inputs.");
  for (unsigned p = 0; p < inputs; p++) {
    const char *names[] = {"A", "B", "C", "/G2A", "/G2B", "G1"};
    const char *compare_names[] = {"A0","A1","A2","A3","B0","B1","B2","B3","IGT","IEQ","ILT"};
    if (n->type == CD_COMPARATOR85) snprintf(b,sizeof b,"%s",compare_names[p]);
    else if (n->type == CD_DECODER42) snprintf(b, sizeof b, "A%u", p);
    else if (n->type == CD_DECODER138) snprintf(b, sizeof b, "%s", names[p]);
    else snprintf(b, sizeof b, "%c", 'A' + p);
    text(a, x + 30 + 36 * p, y + 78, b);
  }
  text(a, x + 30 + 36 * inputs, y + 78, n->type == CD_COMPARATOR85 ? "OGT OEQ OLT" : (n->type == CD_DECODER138 || n->type == CD_DECODER42) ? "Selected LOW" : "Y");
  unsigned page = (unsigned)fmaxf(1, (h - 150) / 22);
  a->truth_scroll =
      (unsigned)fmaxf(0, fminf(a->truth_scroll, (int)total - (int)page));
  for (unsigned k = 0; k < page && a->truth_scroll + k < total; k++) {
    unsigned row = a->truth_scroll + k;
    float yy = y + 104 + 22 * k;
    if (k % 2 == 0)
      fill(a, x + 20, yy - 4, w - 40, 22, 22, 33, 46);
    for (unsigned p = 0; p < inputs; p++) {
      snprintf(b, sizeof b, "%u", (row >> (inputs - 1 - p)) & 1);
      text(a, x + 30 + 36 * p, yy, b);
    }
    unsigned result = truth_result(n->type, inputs, row);
    if (n->type == CD_COMPARATOR85) snprintf(b,sizeof b,"%u  %u  %u",result&1,(result>>1)&1,(result>>2)&1);
    else if (n->type == CD_DECODER138 || n->type == CD_DECODER42) {
      if (result < (n->type == CD_DECODER42 ? 10u : 8u)) snprintf(b, sizeof b, "/Y%u LOW", result);
      else snprintf(b, sizeof b, "ALL HIGH");
    } else snprintf(b, sizeof b, "%u", result);
    text(a, x + 30 + 36 * inputs, yy, b);
  }
  button(a, x + 20, y + h - 48, 120, "Back", false);
  snprintf(b, sizeof b, "%u-%u / %u  Wheel / PgUp / PgDn", a->truth_scroll + 1,
           (unsigned)fminf(total, a->truth_scroll + page), total);
  text(a, x + 156, y + h - 38, b);
}
/* Handle input for the logic view. */
static bool logic_event(App *a, SDL_Event *e) {
  if (a->modal != 8)
    return false;
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE)
      a->modal = 0;
    else if (e->key.key == SDLK_RETURN)
      logic_apply(a);
    else if (e->key.key == SDLK_RIGHT)
      logic_next(a, 1);
    else if (e->key.key == SDLK_LEFT)
      logic_next(a, -1);
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
      e->button.button == SDL_BUTTON_LEFT) {
    float w = fminf(720, WIDTH - 24), h = 520, x = (WIDTH - w) / 2,
          y = (HEIGHT - h) / 2;
    float px = e->button.x, py = e->button.y;
    EdNode *gate = &a->doc.node[a->selected];
    if (cd_schmitt_supported(gate->type) &&
        inside(px, py, x + 352, y + h - 154, 300, 28)) {
      a->logic_schmitt = !a->logic_schmitt;
      if(a->logic_schmitt)a->logic_unbuffered=false;
    }
    if(gate->type==CD_NOT && inside(px,py,x+352,y+h-118,300,28)) {
      a->logic_unbuffered=!a->logic_unbuffered;
      if(a->logic_unbuffered)a->logic_schmitt=false;
    }
    const EdModel *model = logic_candidate(a);
    const char *name = a->logic_update && model ? model->name : gate->model;
    if (ed_variable(gate->type) && !strcmp(name, "generic")) {
      if (inside(px, py, x + 196, y + h - 154, 36, 28) && a->logic_inputs > 2) {
        a->logic_inputs--;
        a->logic_inputs_dirty = true;
      }
      if (inside(px, py, x + 284, y + h - 154, 36, 28) && a->logic_inputs < 8) {
        a->logic_inputs++;
        a->logic_inputs_dirty = true;
      }
    }

    if ((extended_function(a->doc.node[a->selected].type) || is_logic_gate(a->doc.node[a->selected].type) || a->doc.node[a->selected].type == CD_DECODER138 || a->doc.node[a->selected].type == CD_DECODER42 || a->doc.node[a->selected].type == CD_COMPARATOR85 || a->doc.node[a->selected].type == CD_COMPARATOR684 || a->doc.node[a->selected].type == CD_COMPARATOR686 || a->doc.node[a->selected].type == CD_COMPARATOR688) &&
        inside(px, py, x + 474, y + h - 86, 180, 28)) {
      a->modal = 22;
      a->truth_scroll = 0;
      return true;
    }
    if (inside(px, py, x + 20, y + 62, w - 40, 28))
      logic_next(a, 1);
    if (inside(px, py, x + 20, y + h - 48, 120, 28))
      logic_apply(a);
    if (inside(px, py, x + 152, y + h - 48, 120, 28))
      a->modal = 0;
    if (inside(px, py, x + 474, y + h - 48, 180, 28)) {
      rail_open(a);
      return true;
    }
    if (inside(px, py, x + 284, y + h - 48, 180, 28)) {
      EdNode *n = &a->doc.node[a->selected];
      for (unsigned k = 0; k < ed_model_count(n->type); k++) {
        const EdModel *m = ed_model_at(n->type, k);
        if (m->inputs == n->inputs && !strcmp(m->name, n->model)) {
          a->logic_choice = k;
          a->logic_update = true;
          break;
        }
      }
    }
  }
  return e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
         e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
         e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_WHEEL;
}
/* Scope windows are overlays; acquisition and circuit time continue underneath.
 */
static void scope_open(App *a, int n, bool large) {
  cd_scope_info info = {0};
  cd_scope_read(a->runtime, n, NULL, 0, &info);
  a->scope_node = n;
  a->scope_edit = false;
  a->scope_field = 0;
  EdNode *node=&a->doc.node[n];
  snprintf(a->scope_text[0],32,"%.9g",info.level);
  snprintf(a->scope_text[1],32,"%.9g",node->scope_volts_per_div);
  snprintf(a->scope_text[2],32,"%.9g",node->scope_centre);
  a->modal = large ? 7 : 6;
  snprintf(a->input, sizeof a->input, "%s",a->scope_text[0]);
}
/* Keep the current scope-setting text before changing fields. */
static void scope_store_field(App *a) {
  snprintf(a->scope_text[a->scope_field],32,"%.31s",a->input);
}
/* Select a scope-setting field and copy its value into the input box. */
static void scope_focus_field(App*a,unsigned field) {
  scope_store_field(a);a->scope_field=field;
  snprintf(a->input,sizeof a->input,"%s",a->scope_text[field]);
  a->scope_edit=true;a->replace_text=true;SDL_StartTextInput(a->window);
}
/* Return the display text for the requested scope field. */
static const char *scope_field_text(const App*a,unsigned field) {
  return a->scope_field==field?a->input:a->scope_text[field];
}
/* Validate and apply scope scale settings. */
static bool scope_scale_apply(App*a,bool manual) {
  EdNode*n=&a->doc.node[a->scope_node];double division=n->scope_volts_per_div,centre=n->scope_centre;
  if(manual) {
    char *end;const char *s=scope_field_text(a,1);division=strtod(s,&end);
    if(!*s||*end)division=NAN;
    s=scope_field_text(a,2);centre=strtod(s,&end);if(!*s||*end)centre=NAN;
    if(!ed_scope_scale_valid(division,centre)) {
      notice(a,"Scale: V/div 0.000001..1000000; centre -1000000..+1000000 V");return false;
    }
  }
  if(n->scope_manual!=manual||n->scope_volts_per_div!=division||n->scope_centre!=centre) {
    EdDocument before=a->doc;n->scope_manual=manual;n->scope_volts_per_div=division;n->scope_centre=centre;
    checkpoint(a,&before); /* Display only: no reconfiguration or acquisition reset. */
  }
  scope_store_field(a);a->scope_edit=false;SDL_StopTextInput(a->window);
  notice(a,manual?"Manual voltage scale applied":"Automatic voltage scale enabled");return true;
}
/* Validate and apply oscilloscope settings. */
static bool scope_apply(App *a, cd_scope_mode mode, bool falling, double span) {
  if (a->scope_node < 0 || (unsigned)a->scope_node >= a->doc.nodes ||
      a->doc.node[a->scope_node].type != CD_SCOPE)
    return false;
  char *end;
  const char *trigger=scope_field_text(a,0);
  double level = strtod(trigger, &end);
  if (!*trigger || *end || !isfinite(level) || fabs(level) > 1000000) {
    notice(a, "Enter a trigger voltage between -1000000 and +1000000 V");
    return false;
  }
  bool ok =
      cd_scope_configure(a->runtime, a->scope_node, mode, level, falling, span);
  if (ok) {
    EdNode *n = &a->doc.node[a->scope_node];
    if (n->scope_mode != mode || n->scope_level != level ||
        n->scope_falling != falling || n->scope_span != span) {
      EdDocument before = a->doc;
      n->scope_mode = mode;
      n->scope_level = level;
      n->scope_falling = falling;
      n->scope_span = span;
      checkpoint(a, &before); /* Settings edit: retain live circuit state and Run/Pause. */
    }
    scope_store_field(a);
    a->scope_edit = false;
    SDL_StopTextInput(a->window);
  }
  return ok;
}
/* Handle input for the oscilloscope view. */
static bool scope_event(App *a, SDL_Event *e) {
  if (a->modal != 6 && a->modal != 7)
    return false;
  cd_scope_info info = {0};
  cd_scope_read(a->runtime, a->scope_node, NULL, 0, &info);
  if (e->type == SDL_EVENT_TEXT_INPUT && a->scope_edit) {
    for (const char *p = e->text.text; *p; p++) {
      size_t len = strlen(a->input);
      if (len < 24 &&
          ((*p >= '0' && *p <= '9') || *p == '.' || *p == '-' || *p == '+' || *p=='e' || *p=='E')) {
        if(a->replace_text){a->input[0]=0;len=0;a->replace_text=false;}
        a->input[len] = *p;
        a->input[len + 1] = 0;
      }
    }
  }
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE) {
      a->modal = 0;
      a->scope_edit = false;
      SDL_StopTextInput(a->window);
    } else if (e->key.key == SDLK_SPACE && !a->scope_edit)
      action(a, 4);
    else if (e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER) {
      if(a->scope_field)scope_scale_apply(a,true);else scope_apply(a, info.mode, info.falling, info.span);
    } else if(e->key.key==SDLK_TAB)scope_focus_field(a,(a->scope_field+1)%3);
    else if (e->key.key == SDLK_BACKSPACE && a->scope_edit && *a->input) {
      if(a->replace_text)a->input[0]=0;else a->input[strlen(a->input)-1]=0;
      a->replace_text=false;
    }
    else if (e->key.key == SDLK_A &&
             (e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) && a->scope_edit)
      a->input[0] = 0;
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
      e->button.button == SDL_BUTTON_LEFT) {
    float w = fminf(a->modal == 7 ? 900 : 620, WIDTH - 24);
    float h = a->modal == 7 ? fminf(660, HEIGHT - 24) : fminf(380,HEIGHT-24);
    float x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2, px = e->button.x,
          py = e->button.y;
    float run_width, run_x = toolbar_rect(a, 4, &run_width);
    if (inside(px, py, run_x, 10, run_width * toolbar_scale(a), 28)) {
      action(a, 4);
      return true;
    }
    for (int m = 0; m < 3; m++)
      if (inside(px, py, x + 20 + 100 * m, y + 56, 92, 28))
        scope_apply(a, (cd_scope_mode)m, info.falling, info.span);
    if (inside(px, py, x + 20, y + 108, 160, 28)) {
      scope_focus_field(a,0);
    }
    if (inside(px, py, x + 192, y + 108, 76, 28))
      scope_apply(a, info.mode, info.falling, info.span);
    if (inside(px, py, x + 282, y + 108, 130, 28))
      scope_apply(a, info.mode, !info.falling, info.span);
    if (inside(px, py, x + 20, y + 158, 120, 28))
      cd_scope_hold(a->runtime, a->scope_node, !info.held);
    if (inside(px, py, x + 152, y + 158, 120, 28))
      cd_scope_arm(a->runtime, a->scope_node);
    if (inside(px, py, x + w - 100, y + 20, 80, 28)) {
      a->modal = 0;
      a->scope_edit = false;
      SDL_StopTextInput(a->window);
    }
    if (inside(px, py, x + 284, y + 158, 130, 28))
      a->modal = a->modal == 6 ? 7 : 6;
    if(inside(px,py,x+20,y+264,80,28))scope_scale_apply(a,false);
    if(inside(px,py,x+108,y+264,80,28))scope_scale_apply(a,true);
    if(inside(px,py,x+204,y+264,120,28))scope_focus_field(a,1);
    if(inside(px,py,x+340,y+264,120,28))scope_focus_field(a,2);
    if(inside(px,py,x+480,y+264,100,28))scope_scale_apply(a,true);
    const double spans[] = {1e-8, 1e-7, 1e-6, 1e-5, .0001,
                            .001, .01,  .1,   1,    10};
    for (int k = 0; k < 10; k++)
      if (inside(px, py, x + 12 + 59 * k, y + 210, 58, 28))
        scope_apply(a, info.mode, info.falling, spans[k]);
  }
  /* Window lifecycle events still belong to the main handler. */
  return e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
         e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
         e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_WHEEL;
}
#include "diode_ui.h"
/* Refresh the timing estimate for the selected source and destination. */
static void timing_update(App *a) {
  ed_timing_analyse(&a->doc, a->runtime, a->timing_point[0], a->timing_point[1],
                    a->timing_manual ? a->timing_voltage : NAN,
                    &a->timing_result);
}
/* Open the timing dialog. */
static void timing_open(App *a) {
  a->modal = 10;
  a->timing_pick = 0;
  a->timing_edit = false;
  a->source = a->tool = -1;
  timing_update(a);
}
/* Calculate the rectangle occupied by the timing. */
static void timing_rect(App *a, float *x, float *y) {
  *x = (WIDTH - 760) / 2.0f;
  *y = (HEIGHT - 500) / 2.0f;
}
/* Handle input for the timing view. */
static bool timing_event(App *a, SDL_Event *e) {
  if (a->modal != 10)
    return false;
  float x, y;
  timing_rect(a, &x, &y);
  if (e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_ESCAPE) {
    a->modal = 0;
    a->timing_edit = false;
    SDL_StopTextInput(a->window);
  } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
             e->button.button == SDL_BUTTON_LEFT) {
    float px = e->button.x, py = e->button.y;
    for (unsigned i = 0; i < 2; i++)
      if (inside(px, py, x + 24 + 180 * i, y + 62, 168, 28)) {
        a->timing_pick = i + 1;
        a->modal = 0;
        a->timing_edit = false;
        SDL_StopTextInput(a->window);
        notice(a, i ? "Timing TO: click a signal pin or wire"
                    : "Timing FROM: click a signal pin or wire");
      }
    if (inside(px, py, x + 400, y + 62, 152, 28)) {
      memset(a->timing_point, 0, sizeof a->timing_point);
      timing_update(a);
    }
    if (inside(px, py, x + 568, y + 62, 168, 28)) {
      a->modal = 0;
      SDL_StopTextInput(a->window);
    }
    if (inside(px, py, x + 24, y + 168, 144, 28)) {
      a->timing_manual = false;
      a->timing_edit = false;
      SDL_StopTextInput(a->window);
      timing_update(a);
    }
    if (inside(px, py, x + 184, y + 168, 144, 28)) {
      a->timing_edit = true;
      a->replace_text = true;
      double hi = NAN;
      EdTimingPoint p = a->timing_point[0];
      if (p.valid)
        cd_get_voltage(a->runtime, p.node, p.out, p.pin, &hi);
      double suggested = isfinite(a->timing_result.supply_min)
                             ? a->timing_result.supply_min
                             : hi;
      snprintf(a->input, sizeof a->input, "%.4g",
               a->timing_manual      ? a->timing_voltage
               : isfinite(suggested) ? suggested
                                     : 5);
      SDL_StartTextInput(a->window);
    }
  } else if (a->timing_edit && e->type == SDL_EVENT_TEXT_INPUT) {
    const char *t = e->text.text;
    for (; *t; t++)
      if ((*t >= '0' && *t <= '9') || *t == '.' || *t == '-') {
        if (a->replace_text) {
          a->input[0] = 0;
          a->replace_text = false;
        }
        size_t len = strlen(a->input);
        if (len < 8) {
          a->input[len] = *t;
          a->input[len + 1] = 0;
        }
      }
  } else if (a->timing_edit && e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_BACKSPACE) {
      size_t len = strlen(a->input);
      if (a->replace_text)
        a->input[0] = 0;
      else if (len)
        a->input[len - 1] = 0;
      a->replace_text = false;
    } else if (e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER) {
      char *end;
      double v = strtod(a->input, &end);
      if (*a->input && !*end && isfinite(v) && v >= -40 && v <= 40) {
        a->timing_manual = true;
        a->timing_voltage = v;
        a->timing_edit = false;
        SDL_StopTextInput(a->window);
        timing_update(a);
      } else
        notice(a, "Enter a supply voltage between -40 and +40 V");
    }
  }
  return true;
}
/* Draw the timing window. */
static void draw_timing_window(App *a) {
  float x, y;
  timing_rect(a, &x, &y);
  char line[180];
  fill(a, x, y, 760, 500, 27, 40, 55);
  border(a, x, y, 760, 500, 69, 192, 167);
  title(a, x + 24, y + 24, "PATH TIMING ESTIMATE");
  button(a, x + 24, y + 62, 168, "Set FROM", false);
  button(a, x + 204, y + 62, 168, "Set TO", false);
  button(a, x + 400, y + 62, 152, "Clear markers", false);
  button(a, x + 568, y + 62, 168, "Close", false);
  for (unsigned i = 0; i < 2; i++) {
    EdTimingPoint p = a->timing_point[i];
    if (p.valid)
      snprintf(line, sizeof line, "%s: node %u %s %u", i ? "TO" : "FROM",
               p.node, p.out ? "output" : "input", p.pin);
    else
      snprintf(line, sizeof line, "%s: not set", i ? "TO" : "FROM");
    text(a, x + 24 + 360 * i, y + 108, line);
  }
  double voltage;
  EdTimingPoint p = a->timing_point[0];
  if (p.valid && cd_get_voltage(a->runtime, p.node, p.out, p.pin, &voltage) &&
      !cd_is_floating(a->runtime, p.node, p.out, p.pin))
    snprintf(line, sizeof line,
             "FROM line now: %+.4g V (instantaneous signal level)", voltage);
  else
    snprintf(line, sizeof line, "FROM line voltage: floating / unavailable");
  text(a, x + 24, y + 136, line);
  button(a, x + 24, y + 168, 144, "Auto supply", !a->timing_manual);
  child_field(a, x + 184, y + 168, 144, "Override V",
         a->timing_manual || a->timing_edit);
  EdTimingResult *r = &a->timing_result;
  if (a->timing_edit)
    snprintf(line, sizeof line, "%.16s_ V  [Enter applies]", a->input);
  else if (a->timing_manual)
    snprintf(line, sizeof line, "Hypothetical supply: %+.4g V",
             a->timing_voltage);
  else if (isfinite(r->supply_min))
    snprintf(line, sizeof line, "Detected supplies: %.4g to %.4g V",
             r->supply_min, r->supply_max);
  else
    snprintf(line, sizeof line, "Supply: no timed gate / unavailable");
  text(a, x + 344, y + 178, line);
  bool valid = a->timing_point[0].valid && a->timing_point[1].valid;
  for (unsigned e = 0; e < 2; e++) {
    if (!valid)
      snprintf(line, sizeof line, "%s FROM edge: set both markers",
               e ? "Falling" : "Rising");
    else if (!r->paths[e])
      snprintf(line, sizeof line, "%s FROM edge: no supported timing path",
               e ? "Falling" : "Rising");
    else
      snprintf(line, sizeof line, "%s FROM edge: %.4g .. %.4g ns  (%u paths)%s",
               e ? "Falling" : "Rising", r->earliest[e], r->latest[e],
               r->paths[e], r->rc_unsupported ? " [incomplete]" : "");
    text(a, x + 24, y + 224 + 48 * e, line);
    if (r->paths[e]) {
      if (r->resistive || r->rc_present || r->diode_path)
        snprintf(
            line, sizeof line, "Gates %.3g..%.3g ns + RC(50%%) %.3g..%.3g ns%s",
            r->gate_earliest[e], r->gate_latest[e], r->rc_earliest[e],
            r->rc_latest[e], r->rc_unsupported ? " [partial]" : " [approx]");
      else if (r->maxima_missing[e])
        snprintf(line, sizeof line,
                 "Model maximum: unavailable on at least one path");
      else
        snprintf(line, sizeof line, "Largest sum of model maxima: %.4g ns",
                 r->max_delay[e]);
      text(a, x + 40, y + 244 + 48 * e, line);
    }
  }
  text(a, x + 24, y + 330,
       r->voltage_mismatch || r->voltage_unknown
           ? "VOLTAGE NOT CHARACTERISED: numbers above are nominal model sums."
           : "Nominal model sums; not a measured waveform or a guaranteed "
             "bound.");
  text(a, x + 24, y + 354,
       r->generic ? "Includes generic timing assumptions."
                  : "Timing comes from saved device-model snapshots.");
  text(a, x + 24, y + 378,
       r->cycle || r->limited
           ? "Feedback / search limit: result is incomplete."
           : "Assumes sensitised paths; side inputs can block a transition.");
  if (r->diode_path)
    snprintf(line, sizeof line,
             "Diode transfer conditional; recovery data is not a fixed delay.");
  else if (r->rc_unsupported)
    snprintf(
        line, sizeof line,
        "RC incomplete: mesh, coupling capacitor or loaded/nonlinear network.");
  else if (r->blocked_node >= 0)
    snprintf(line, sizeof line,
             "Stops at node %d %s; series caps/storage need waveform analysis.",
             r->blocked_node,
             component_full(a->doc.node[r->blocked_node].type));
  else if (r->rc_present)
    snprintf(
        line, sizeof line,
        "RC-tree estimate: ln(2) x Elmore time constant; 50%% step threshold.");
  else
    snprintf(
        line, sizeof line,
        "Meters ignored; resistors alone add no delay without capacitance.");
  text(a, x + 24, y + 402, line);
  text(a, x + 24, y + 426,
       r->diode_cj_reference ? "Diode Cj uses its saved datasheet bias point; "
                               "voltage dependence omitted."
       : r->conditional
           ? "XOR/XNOR: both side-input-dependent edge polarities included."
           : "Inverting gates swap rising/falling delays along each path.");
  text(a, x + 24, y + 462,
       "Session-only markers; circuit edits clear them. Ctrl+T reopens.");
}
/* Finish routing and commit the before-and-after document state. */
static bool route_finish(App *a, const EdDocument *before) {
  EdWire *wire = &a->doc.wire[a->doc.wires - 1];
  wire->points = a->wire_draft.points;
  memcpy(wire->point, a->wire_draft.point, sizeof wire->point);
  merge_wire_ends(a,wire->source,wire->target);
  const EdDocument *undo = a->wire_provisional ? &a->wire_start : before;
  if (!commit(a, undo)) {
    a->doc = *before;
    return false;
  }
  a->wire_provisional = false;
  a->source = -1;
  memset(&a->wire_draft, 0, sizeof a->wire_draft);
  return true;
}
/* Add a provisional corner to the route being drawn. */
static void route_corner(App *a, float x, float y) {
  float px, py;
  pin(a, (unsigned)a->source, a->source_out, (unsigned)a->source_pin, &px, &py);
  EdPoint last = {wx(a, px), wy(a, py)};
  if (a->wire_draft.points)
    last = a->wire_draft.point[a->wire_draft.points - 1];
  EdPoint point = {snap(wx(a, x)), snap(wy(a, y) - 12) + 12};
  bool diagonal =
      fabsf(last.x - point.x) > .01f && fabsf(last.y - point.y) > .01f;
  if (a->wire_draft.points + (diagonal ? 2u : 1u) > ED_WIRE_POINTS) {
    notice(a, "Wire corner limit reached; Backspace removes a corner");
    return;
  }
  if (fabsf(last.x - point.x) < .01f && fabsf(last.y - point.y) < .01f)
    return;
  if (diagonal)
    a->wire_draft.point[a->wire_draft.points++] = (EdPoint){point.x, last.y};
  a->wire_draft.point[a->wire_draft.points++] = point;
  notice(a, "Corner set. Click another point, finish on a terminal/wire, or "
            "Esc to cancel");
}
/* Finish the route at an unconnected endpoint. */
static bool route_open_end(App *a, float x, float y) {
  if (a->source < 0 || !canvas(a, x, y) || hit_node(a, x, y) >= 0)
    return false;
  EdDocument before = a->doc;
  char error[256];
  unsigned end = a->doc.nodes;
  float ex = snap(wx(a, x)), ey = snap(wy(a, y) - 12) + 12;
  if (!ed_limits_check(a->doc.nodes + 1, a->doc.wires + 1, error, sizeof error)) {
    notice(a, error);
    return false;
  }
  if (!ed_add(&a->doc, CD_JUNCTION, ex, ey))
    return false;
  if (!ed_join(&a->doc, (unsigned)a->source, a->source_out,
               (unsigned)a->source_pin, end, true, 0, error, sizeof error)) {
    a->doc = before;
    notice(a, error);
    return false;
  }
  a->selected = (int)end;
  if (!route_finish(a, &before)) {
    a->selected = -1;
    return false;
  }
  notice(a,
         "Open wire saved. Drag its end to reconnect; double-click to extend");
  return true;
}
/* Reconnect the dragged wire end to a nearby terminal or route. */
static bool drop_wire_end(App *a, unsigned end) {
  if (!wire_end(a, end))
    return false;
  float x = sx(a, a->doc.node[end].x), y = sy(a, a->doc.node[end].y);
  int target = -1, p = 0;
  bool out = false;
  char error[256];
  float best = INFINITY;
  for (unsigned n = 0; n < a->doc.nodes; n++)
    if (n != end)
      for (unsigned side = 0; side < 2; side++)
        for (unsigned pinno = 0;
             pinno < (side ? ed_visible_outputs(&a->doc.node[n])
                           : ed_visible_inputs(&a->doc.node[n]));
             pinno++) {
          float px, py;
          pin(a, n, side != 0, pinno, &px, &py);
          float d = (px - x) * (px - x) + (py - y) * (py - y);
          if (fabsf(px - x) <= 9 && fabsf(py - y) <= 9 && d < best) {
            best = d;
            target = (int)n;
            p = (int)pinno;
            out = side != 0;
          }
        }
  if (target >= 0) {
    if (!ed_join(&a->doc, end, true, 0, (unsigned)target, out, (unsigned)p,
                 error, sizeof error)) {
      notice(a, error);
      return false;
    }
    float px, py;
    pin(a, (unsigned)target, out, (unsigned)p, &px, &py);
    a->doc.node[end].x = wx(a, px);
    a->doc.node[end].y = wy(a, py);
    return true;
  }
  /* Ignore the wire containing this end when looking for a branch target. */
  for (unsigned w = 0; w < a->doc.wires; w++) {
    const EdWire *wire = &a->doc.wire[w];
    if (wire->source == end || wire->target == end)
      continue;
    float ax, ay, bx, by, px[ED_WIRE_VERTICES], py[ED_WIRE_VERTICES];
    pin(a, wire->source, !(wire->flags & 1), wire->output, &ax, &ay);
    pin(a, wire->target, (wire->flags & 2) != 0, wire->input, &bx, &by);
    unsigned count = wire_points(a, ax, ay, bx, by, wire, px, py);
    for (unsigned segment = 0; segment + 1 < count; segment++) {
      float dx = px[segment + 1] - px[segment],
            dy = py[segment + 1] - py[segment];
      float length = dx * dx + dy * dy;
      float t =
          length ? SDL_clamp(((x - px[segment]) * dx + (y - py[segment]) * dy) /
                                 length,
                             0, 1)
                 : 0;
      float qx = px[segment] + t * dx, qy = py[segment] + t * dy;
      if (hypotf(qx - x, qy - y) > 6)
        continue;
      EdDocument before = a->doc;
      unsigned junction;
      if (!ed_limits_check(a->doc.nodes + 1, a->doc.wires + 2, error, sizeof error)) {
        notice(a, error);
        return false;
      }
      if (!split_wire_at(a, w, segment, qx, qy, &junction))
        return false;
      if (!ed_join(&a->doc, end, true, 0, junction, true, 0, error,
                   sizeof error)) {
        a->doc = before;
        notice(a, error);
        return false;
      }
      a->doc.node[end].x = a->doc.node[junction].x;
      a->doc.node[end].y = a->doc.node[junction].y;
      return true;
    }
  }
  return false;
}
/* Detach a wired terminal so its endpoint can be moved. */
static bool detach_wire_end(App *a, int node, bool out, int p) {
  for (int order = -1; order < (int)a->doc.wires; order++) {
    int w = order < 0 ? a->selected_wire : (int)a->doc.wires - 1 - order;
    if (w < 0 || (unsigned)w >= a->doc.wires ||
        (order >= 0 && w == a->selected_wire))
      continue;
    EdWire *wire = &a->doc.wire[w];
    bool first = wire->source == (unsigned)node && !(wire->flags & 1) == out &&
                 wire->output == (unsigned)p;
    bool last = wire->target == (unsigned)node &&
                ((wire->flags & 2) != 0) == out && wire->input == (unsigned)p;
    if (!first && !last)
      continue;
    EdDocument before = a->doc;
    float x, y;
    pin(a, (unsigned)node, out, (unsigned)p, &x, &y);
    unsigned end = a->doc.nodes;
    if (a->doc.nodes >= ed_limits_current().nodes ||
        !ed_add(&a->doc, CD_JUNCTION, wx(a, x), wy(a, y))) {
      notice(a, "Node limit reached");
      return true;
    }
    wire = &a->doc.wire[w];
    if (first) {
      wire->source = end;
      wire->output = 0;
      wire->flags &= ~1u;
    } else {
      wire->target = end;
      wire->input = 0;
      wire->flags |= 2;
    }
    a->drag_start = before;
    a->selected = a->drag = (int)end;
    a->grab_x = a->grab_y = 0;
    a->wire_end_drag = true;
    memset(a->selection, 0, sizeof a->selection);
    memset(a->wire_selection, 0, sizeof a->wire_selection);
    SDL_CaptureMouse(true);
    notice(a, "Drag wire end to a pin/wire, or leave open. Esc cancels");
    return true;
  }
  return false;
}
/* Selection is editor state; group movement changes only layout. */
static unsigned selection_count(const App *a) {
  unsigned count = 0;
  for (unsigned i = 0; i < a->doc.nodes; i++)
    count += a->selection[i];
  return count;
}
/* Count the wires in the current selection. */
static unsigned wire_selection_count(const App *a) {
  unsigned count = 0;
  for (unsigned w = 0; w < a->doc.wires; w++)
    count += a->wire_selection[w];
  return count;
}
/* Check whether a wire segment intersects the selection rectangle. */
static bool band_segment(float ax, float ay, float bx, float by, float left,
                         float top, float right, float bottom) {
  float lo = 0, hi = 1, d[2] = {bx - ax, by - ay}, a[2] = {ax, ay},
        min[2] = {left, top}, max[2] = {right, bottom};
  for (unsigned k = 0; k < 2; k++) {
    if (fabsf(d[k]) < 1e-7f) {
      if (a[k] < min[k] || a[k] > max[k])
        return false;
    } else {
      float t0 = (min[k] - a[k]) / d[k], t1 = (max[k] - a[k]) / d[k];
      if (t0 > t1) {
        float swap = t0;
        t0 = t1;
        t1 = swap;
      }
      lo = fmaxf(lo, t0);
      hi = fminf(hi, t1);
      if (lo > hi)
        return false;
    }
  }
  return true;
}
/* Calculate the bounds of the node. */
static void node_bounds(const EdNode *n, float *left, float *top, float *right,
                        float *bottom) {
  *left = *top = INFINITY;
  *right = *bottom = -INFINITY;
  for (unsigned c = 0; c < 4; c++) {
    float x = n->x + ((c & 1) ? ed_node_width(n) : 0);
    float y = n->y + ((c & 2) ? ed_node_height(n) : 0);
    ed_node_point(n, &x, &y, false);
    *left = fminf(*left, x);
    *right = fmaxf(*right, x);
    *top = fminf(*top, y);
    *bottom = fmaxf(*bottom, y);
  }
}
/* Update the selection while a rectangle is being drawn. */
static void band_update(App *a, float x, float y) {
  a->band_end_x = x;
  a->band_end_y = y;
  float left = fminf(a->band_x, x), right = fmaxf(a->band_x, x);
  float top = fminf(a->band_y, y), bottom = fmaxf(a->band_y, y);
  bool crossing = x < a->band_x;
  for (unsigned i = 0; i < a->doc.nodes; i++) {
    float l, t, r, b;
    node_bounds(&a->doc.node[i], &l, &t, &r, &b);
    bool touched = crossing ? l <= right && r >= left && t <= bottom && b >= top
                            : l >= left && r <= right && t >= top && b <= bottom;
    if(a->doc.node[i].section_box && crossing && left>l && right<r && top>t && bottom<b)
      touched=false; /* Selecting circuitry inside does not select its frame. */
    a->selection[i] = a->selection_base[i] || touched;
  }
  for (unsigned i = 0; i < a->doc.wires; i++) {
    const EdWire *w = &a->doc.wire[i];
    float ax, ay, bx, by, px[ED_WIRE_VERTICES], py[ED_WIRE_VERTICES];
    pin(a, w->source, !(w->flags & 1), w->output, &ax, &ay);
    pin(a, w->target, (w->flags & 2) != 0, w->input, &bx, &by);
    unsigned count = wire_points(a, ax, ay, bx, by, w, px, py);
    bool enclosed = true, touched = false;
    for (unsigned p = 0; p < count; p++) {
      float vx = wx(a, px[p]), vy = wy(a, py[p]);
      enclosed &= vx >= left && vx <= right && vy >= top && vy <= bottom;
      if (p)
        touched |= band_segment(wx(a, px[p - 1]), wy(a, py[p - 1]), vx, vy,
                                left, top, right, bottom);
    }
    a->wire_selection[i] =
        a->wire_selection_base[i] || (crossing ? touched : enclosed);
  }
}
/* Move selected components and their associated routes. */
static void group_move(App *a, float x, float y) {
  float dx = snap(x - a->group_x), dy = snap(y - a->group_y);
  for(unsigned w=0;w<a->doc.wires;++w)if(a->wire_selection[w]&&a->doc.wire[w].bus)
    a->selection[a->doc.wire[w].source]=a->selection[a->doc.wire[w].target]=true;
  /* Clamp the common delta, preserving spacing even near document limits. */
  for (unsigned i = 0; i < a->doc.nodes; i++)
    if (a->selection[i]) {
      const EdNode *n = &a->drag_start.node[i];
      dx = fmaxf(-100000 - n->x, fminf(100000 - n->x, dx));
      dy = fmaxf(-100000 - n->y, fminf(100000 - n->y, dy));
    }
  for (unsigned i = 0; i < a->doc.nodes; i++)
    if (a->selection[i]) {
      a->doc.node[i].x = a->drag_start.node[i].x + dx;
      a->doc.node[i].y = a->drag_start.node[i].y + dy;
    }
  for (unsigned i = 0; i < a->doc.wires; i++) {
    EdWire *w = &a->doc.wire[i];
    const EdWire *old = &a->drag_start.wire[i];
    bool move = a->wire_selection[i] ||
                (a->selection[w->source] && a->selection[w->target]);
    if (move)
      for (unsigned k = 0; k < old->points; k++)
        w->point[k] = (EdPoint){old->point[k].x + dx, old->point[k].y + dy};
    w->route_axis = old->route_axis;
    w->route = old->route;
    if (move && old->route_axis)
      w->route = old->route + (old->route_axis == 1 ? dx : dy);
    if ((dx != 0 || dy != 0) && a->wire_selection[i] && !old->points &&
        !old->route_axis &&
        !(a->selection[w->source] && a->selection[w->target])) {
      float ax, ay, bx, by;
      pin(a, w->source, !(w->flags & 1), w->output, &ax, &ay);
      pin(a, w->target, (w->flags & 2) != 0, w->input, &bx, &by);
      if (a->selection[w->source]) {
        ax -= dx * a->zoom;
        ay -= dy * a->zoom;
      }
      if (a->selection[w->target]) {
        bx -= dx * a->zoom;
        by -= dy * a->zoom;
      }
      w->route_axis = fabsf(ax - bx) < fabsf(ay - by) ? 1 : 2;
      w->route = (w->route_axis == 1 ? (wx(a, ax) + wx(a, bx)) / 2 + dx
                                     : (wy(a, ay) + wy(a, by)) / 2 + dy);
    }
  }
}
/* Finish or cancel the selection or move gesture. */
static void selection_finish(App *a, bool cancel) {
  if (a->group_drag) {
    if (cancel)
      a->doc = a->drag_start;
    else {
      finish_wire_routes(a);
      /* A lone selected component follows the ordinary contact-attachment
         path. Multi-component groups retain their topology. */
      if (selection_count(a) == 1)
        for (unsigned n = 0; n < a->doc.nodes; n++)
          if (a->selection[n]) {
            if (rail_tap(a->doc.node[n].type))
              drop_rail(a, n);
            attach_contacts(a, n);
            break;
          }
      if (a->doc.wires != a->drag_start.wires ||
          a->doc.nodes != a->drag_start.nodes) {
        if (commit(a, &a->drag_start))
          notice(a, "Coincident terminals connected");
      } else if (memcmp(&a->doc, &a->drag_start, sizeof a->doc))
        checkpoint(a, &a->drag_start);
    }
  }
  a->banding = a->group_drag = false;
  SDL_CaptureMouse(false);
}
/* Choose the generic transistor model for the selected polarity. */
static bool bjt_generic(const App *a) {
  return !strcmp(a->bjt_draft.id, "generic");
}
/* Open the transistor dialog. */
static void bjt_open(App *a) {
  if (a->selected < 0 || !cd_is_transistor(a->doc.node[a->selected].type))
    return;
  EdNode *n = &a->doc.node[a->selected];
  a->bjt_draft = n->transistor;
  a->bjt_choice = 0;
  a->bjt_edit = false;
  for (unsigned i = 0; i < ed_model_count(n->type); i++)
    if (!strcmp(ed_model_at(n->type, i)->name, n->model))
      a->bjt_choice = i;
  snprintf(a->bjt_beta, sizeof a->bjt_beta, "%.0f", a->bjt_draft.beta);
  a->modal = 13;
  SDL_StartTextInput(a->window);
}
/* Cycle the transistor model shown in the properties dialog. */
static void bjt_cycle(App *a, int direction) {
  cd_type t = a->doc.node[a->selected].type;
  unsigned count = ed_model_count(t);
  if (!count)
    return;
  a->bjt_choice =
      (a->bjt_choice + count + (direction > 0 ? 1 : count - 1)) % count;
  const EdModel *m = ed_model_at(t, a->bjt_choice);
  a->bjt_draft = m->transistor;
  snprintf(a->bjt_draft.id, sizeof a->bjt_draft.id, "%s", m->name);
  snprintf(a->bjt_beta, sizeof a->bjt_beta, "%.0f", a->bjt_draft.beta);
  a->bjt_edit = false;
}
/* Validate and apply transistor settings. */
static void bjt_apply(App *a) {
  cd_transistor_model m = a->bjt_draft;
  if (bjt_generic(a)) {
    char *end;
    m.beta = strtod(a->bjt_beta, &end);
    if (end == a->bjt_beta || *end)
      m.beta = 0;
  }
  if (!lb_valid(&m)) {
    notice(a, "Gain must be within the model's displayed range");
    return;
  }
  EdDocument before = a->doc;
  EdNode *n = &a->doc.node[a->selected];
  n->transistor = m;
  snprintf(n->model, sizeof n->model, "%s", m.id);
  if (commit(a, &before)) {
    a->modal = 0;
    SDL_StopTextInput(a->window);
    notice(a, "Transistor model applied; snapshot saved in circuit");
  }
}
/* Handle input for the transistor view. */
static bool bjt_event(App *a, SDL_Event *e) {
  if (a->modal != 13)
    return false;
  float w = fminf(740, WIDTH - 24), h = fminf(440, HEIGHT - 24),
        x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  if (e->type == SDL_EVENT_TEXT_INPUT) {
    if (a->bjt_edit && bjt_generic(a)) {
      for (const char *c = e->text.text; *c; c++)
        if (*c < '0' || *c > '9')
          return true;
      if (a->replace_text) {
        a->bjt_beta[0] = 0;
        a->replace_text = false;
      }
      if (strlen(a->bjt_beta) + strlen(e->text.text) <= 4)
        SDL_strlcat(a->bjt_beta, e->text.text, sizeof a->bjt_beta);
    }
    return true;
  }
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE) {
      a->modal = 0;
      SDL_StopTextInput(a->window);
    } else if (e->key.key == SDLK_RETURN)
      bjt_apply(a);
    else if (e->key.key == SDLK_LEFT)
      bjt_cycle(a, -1);
    else if (e->key.key == SDLK_RIGHT)
      bjt_cycle(a, 1);
    else if (e->key.key == SDLK_BACKSPACE && a->bjt_edit) {
      size_t length = strlen(a->bjt_beta);
      if (a->replace_text) {
        a->bjt_beta[0] = 0;
        a->replace_text = false;
      } else if (length)
        a->bjt_beta[length - 1] = 0;
    } else if (e->key.key == SDLK_A &&
               (e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)))
      a->replace_text = true;
    return true;
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
    float mx = e->button.x, my = e->button.y;
    if (inside(mx, my, x + 20, y + 64, 90, 28))
      bjt_cycle(a, -1);
    else if (inside(mx, my, x + w - 110, y + 64, 90, 28))
      bjt_cycle(a, 1);
    else if (inside(mx, my, x + 224, y + 112, 90, 28) && bjt_generic(a)) {
      a->bjt_edit = true;
      a->replace_text = true;
    } else if (inside(mx, my, x + 20, y + h - 48, 100, 28))
      bjt_apply(a);
    else if (inside(mx, my, x + 132, y + h - 48, 100, 28)) {
      a->modal = 0;
      SDL_StopTextInput(a->window);
    }
    return true;
  }
  return e->type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e->type == SDL_EVENT_MOUSE_WHEEL;
}
/* Draw the transistor window. */
static void draw_bjt_window(App *a) {
  float w = fminf(740, WIDTH - 24), h = fminf(440, HEIGHT - 24),
        x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 20, y + 24,
       cd_is_pnp(a->doc.node[a->selected].type) ? "PNP TRANSISTOR MODEL"
                                                : "NPN TRANSISTOR MODEL");
  button(a, x + 20, y + 64, 90, "Previous", false);
  button(a, x + w - 110, y + 64, 90, "Next", false);
  char line[192];
  snprintf(line, sizeof line, "%.28s / %.30s", a->bjt_draft.manufacturer,
           a->bjt_draft.part);
  text(a, x + w / 2 - 4 * strlen(line), y + 74, line);
  snprintf(line, sizeof line, "Nominal gain (hFE):");
  text(a, x + 20, y + 122, line);
  if (bjt_generic(a))
    child_field(a, x + 224, y + 112, 90, a->bjt_beta, a->bjt_edit);
  else
    text(a, x + 233, y + 122, a->bjt_beta);
  if (a->bjt_edit && (SDL_GetTicks() / 500) % 2 == 0) {
    float cx = x + 233 + 8 * strlen(a->bjt_beta);
    color(a, 240, 240, 240);
    SDL_RenderLine(a->renderer, cx, y + 117, cx, y + 135);
  }
  text(a, x + 332, y + 122,
       bjt_generic(a) ? "Generic: click gain to edit"
                      : "Named model (read-only)");
  const cd_transistor_model *m = &a->bjt_draft;
  snprintf(line, sizeof line,
           "Gain range %.0f..%.0f.  Reverse gain %.3g (assumed).", m->gain_min,
           m->gain_max, m->reverse_beta);
  text(a, x + 20, y + 162, line);
  snprintf(line, sizeof line,
           "Limits: VCE %.3g V, VCB %.3g V, VEB %.3g V, IC %.3g mA, P %.3g W",
           m->vce_max, m->vcb_max, m->veb_max, m->ic_max * 1000, m->power_max);
  text(a, x + 20, y + 190, line);
  double ib, ic, ie;
  if (cd_transistor_currents(a->runtime, (unsigned)a->selected, &ib, &ic, &ie))
    snprintf(line, sizeof line,
             "Present circuit: IB %.4g uA, IC %.4g mA, IE %.4g mA", ib * 1e6,
             ic * 1000, ie * 1000);
  else
    snprintf(line, sizeof line,
             "Present circuit: currents unavailable (check circuit fault)");
  text(a, x + 20, y + 218, line);
  snprintf(line, sizeof line, "Source: %.80s", m->url);
  text(a, x + 20, y + 246, line);
  text(a, x + 20, y + 274, "Supports cutoff, amplification and saturation.");
  text(a, x + 20, y + 298,
       "No RF, junction capacitance, storage delay or temperature sweep.");
  text(a, x + 20, y + 322,
       "B = base, C = collector, E = emitter. No power-rail properties.");
  snprintf(line, sizeof line, "%.84s", a->message);
  text(a, x + 20, y + 350, line);
  button(a, x + 20, y + h - 48, 100, "Apply", false);
  button(a, x + 132, y + h - 48, 100, "Cancel", false);
  text(a, x + 256, y + h - 38, "Arrows: model. Enter: apply. Esc: cancel.");
}
/* Find the rail body at the supplied pointer position. */
static int hit_rail_body(const App *a, float x, float y) {
  for (int i = (int)a->doc.nodes - 1; i >= 0; i--) {
    const EdNode *n = &a->doc.node[i];
    if (!rail_tap(n->type))
      continue;
    float px, py;
    pin(a, (unsigned)i, true, 0, &px, &py);
    if (fabsf(x - px) <= 5 && fabsf(y - py) <= 5)
      continue;
    float lx = wx(a, x), ly = wy(a, y);
    ed_node_point(n, &lx, &ly, true);
    if (inside(lx, ly, n->x, n->y, ed_node_width(n), ed_node_height(n)))
      return i;
  }
  return -1;
}
/* Empty-canvas guidance. Layout is shared by drawing and hit testing so
   resized windows and different panel states keep the buttons aligned. */
typedef struct {
  float x, y, width, examples_y, help_y, examples_w, help_w, height;
  unsigned variant;
} NewCanvasLayout;
/* Check whether the empty-design welcome content should be visible. */
static bool new_canvas_visible(const App *a) {
  return !a->doc.nodes && !a->exporting && !a->modal && !a->help &&
         a->tool<0 && a->source<0 && !a->wire_tool;
}
/* Measure or draw one paragraph in the empty canvas. */
static float new_canvas_paragraph(App *a,float x,float y,float width,
                                  const char *value,bool draw) {
  EdTextRow rows[128];
  size_t columns=(size_t)fmaxf(8,floorf(width/8));
  size_t count=nt_wrap(value,columns,rows,128);
  if(draw) for(size_t i=0;i<count;i++) {
    char line[256];
    snprintf(line,sizeof line,"%.*s",(int)(rows[i].end-rows[i].start),value+rows[i].start);
    text(a,x,y+18*(float)i,line);
  }
  return y+18*(float)count;
}
/* Lay out the welcome text and actions on an empty design. */
static float new_canvas_flow(App *a,NewCanvasLayout *layout,bool draw) {
  float x=layout->x,y=layout->y,w=layout->width;
  unsigned variant=layout->variant;
  y=new_canvas_paragraph(a,x,y,w,variant==3?"GET STARTED":"START YOUR FIRST CIRCUIT",draw)+16;
  if(variant<3) {
    if(!variant) {
      y=new_canvas_paragraph(a,x,y,w,"Try a working example",draw)+6;
      y=new_canvas_paragraph(a,x,y,w,
          "Open HELP > Guided examples and choose Your first LED. Each example includes instructions and experiments to try.",draw)+12;
    } else
      y=new_canvas_paragraph(a,x,y,w,
          "Open a guided example to try a working circuit, or use Help (F1) for instructions.",draw)+12;
  }
  bool stacked=w<388;
  layout->examples_y=y;layout->examples_w=stacked?fminf(240,w):216;
  layout->help_y=stacked?y+38:y;layout->help_w=stacked?layout->examples_w:160;
  if(draw) {
    button(a,x,layout->examples_y,layout->examples_w,"Open guided examples",false);
    button(a,stacked?x:x+228,layout->help_y,layout->help_w,"Open Help (F1)",false);
  }
  y+=stacked?84:46;
  if(variant<2) {
    y=new_canvas_paragraph(a,x,y,w,"Build your own",draw)+6;
    static const char *full_steps[]={
      "1. Place a POWER and a GROUND component from the POWER section.",
      "2. Choose components from the left-hand menu, or use Search.",
      "3. Connect their terminals with wires. Use POWER and GROUND links to connect to your rails.",
      "4. Click Check, then Run (F9) to power the circuit and simulate it."
    };
    static const char *short_steps[]={
      "1. Place POWER and GROUND from POWER.",
      "2. Choose components from the menu or Search.",
      "3. Wire their terminals; use POWER and GROUND links for the rails.",
      "4. Click Check, then Run (F9)."
    };
    for(unsigned i=0;i<4;i++)
      y=new_canvas_paragraph(a,x,y,w,variant?short_steps[i]:full_steps[i],draw)+6;
    y+=10;
    if(!variant) y=new_canvas_paragraph(a,x,y,w,"Need help?",draw)+6;
    y=new_canvas_paragraph(a,x,y,w,
        "Help (F1) has step-by-step guidance, component explanations and controls.",draw);
  }
  layout->height=y-layout->y;
  return layout->height;
}
/* Calculate placement for the new canvas. */
static bool new_canvas_layout(App *a,NewCanvasLayout *layout) {
  if(!new_canvas_visible(a)) return false;
  float width=RIGHT-LEFT,height=BOTTOM-TOP;
  float margin=width<360?16:32;
  if(width<212 || height<140) return false;
  layout->x=LEFT+margin;layout->y=TOP+16;
  layout->width=fminf(740,width-2*margin);
  for(layout->variant=0;layout->variant<3;layout->variant++)
    if(new_canvas_flow(a,layout,false)<=height-32) break;
  new_canvas_flow(a,layout,false);
  return true;
}
/* Draw the new canvas. */
static void draw_new_canvas(App *a) {
  NewCanvasLayout layout;
  if(new_canvas_layout(a,&layout)) new_canvas_flow(a,&layout,true);
}
/* Dispatch a click on an empty-design action. */
static bool new_canvas_click(App *a,float x,float y) {
  NewCanvasLayout layout;
  if(!new_canvas_layout(a,&layout)) return false;
  if(inside(x,y,layout.x,layout.examples_y,layout.examples_w,28)) {
    examples_open(a);return true;
  }
  float help_x=layout.width<388?layout.x:layout.x+228;
  if(inside(x,y,help_x,layout.help_y,layout.help_w,28)) {
    a->help=true;return true;
  }
  return false;
}
#include "bus_analyser_ui.h"
/* Dispatch a canvas or toolbar click according to the active editor tool. */
static void click(App *a, float x, float y, Uint8 button, Uint8 clicks) {
  if (a->modal)
    return;
  if (a->help) {
    a->help = false;
    return;
  }
  if(button==SDL_BUTTON_LEFT &&
     !(SDL_GetModState()&(SDL_KMOD_CTRL|SDL_KMOD_ALT|SDL_KMOD_GUI)) &&
     new_canvas_click(a,x,y)) return;
  float speed_x = speed_left(a), speed_y = BOTTOM + 30;
  if (button == SDL_BUTTON_LEFT &&
      inside(x, y, speed_x + 216, speed_y, 72, 26)) {
    if (!a->speed_edit) {
      a->speed_edit = true;
      a->speed_before = a->speed;
      snprintf(a->input, sizeof a->input, "%.2f", a->speed);
      a->replace_text = true;
      a->caret = strlen(a->input);
      SDL_StartTextInput(a->window);
    } else {
      a->caret = (size_t)fmaxf(
          0, fminf((float)strlen(a->input), (x - speed_x - 224) / 8));
      a->replace_text = false;
    }
    return;
  }
  speed_finish(a, false);
  if (button == SDL_BUTTON_LEFT &&
      inside(x, y, speed_x + 52, speed_y, 156, 26)) {
    a->speed_drag = true;
    speed_slide(a, x);
    SDL_CaptureMouse(true);
    return;
  }
  if (button == SDL_BUTTON_LEFT &&
      inside(x, y, speed_x + 320, speed_y - 3, 48, 32)) {
    speed_set(a, 1);
    return;
  }
  if (button == SDL_BUTTON_MIDDLE && canvas(a, x, y)) {
    reset_canvas_zoom(a, x, y);
    notice(a, "Canvas zoom: 100%");
    return;
  }
  if (button == SDL_BUTTON_RIGHT) {
    if (!canvas(a, x, y))
      return;
    if (a->timing_pick)
      a->timing_pick = 0;
    if (a->source >= 0)
      wire_abort(a);
    a->tool = -1;
    int selected = single_selected_node(a);
    if (selected >= 0) {
      a->selected = selected;
      rotate_node(a, selected);
    } else
      notice(a, "Select a component, then right-click to rotate it");
    return;
  }
  if (button != SDL_BUTTON_LEFT)
    return;
  if (a->tool >= 0)
    a->wire_tool = false;
  if (a->source >= 0 && !canvas(a, x, y))
    wire_abort(a);
  if (y >= 10 && y < 38) {
    for (unsigned control = 0; control < 3; control++)
      if (inside(x, y, toolbar_ui_x(a, control), 10, toolbar_ui_width(control), 28)) {
        float scale = control == 2 ? DEFAULT_UI_SCALE
                                  : a->ui_scale + (control == 0 ? -.25f : .25f);
        change_ui_scale(a, scale);
        return;
      }
  }
  if (y >= 10 && y < 38) {
    for (unsigned i = 0; i < 14; i++) {
      if (i > 0 && i < 4)
        continue;
      float width, tx = toolbar_rect(a, i, &width);
      if (inside(x, y, tx, 10, width * toolbar_scale(a), 28)) {
        if(i==0||i==11||i==12)menu_toggle(a,i==0?0:i==11?1:2);
        else if(i==13)check_open(a);
        else if(i==10)toggle_grid(a);
        else action(a,(int)i);
        return;
      }
    }
  }
  if (x < LEFT) {
    if (inside(x, y, a->palette_open ? LEFT - 28 : 4, TOP + 8, 20, 28)) {
      panels(a, 0);
      return;
    }
    if (!a->palette_open)
      return;
    if (inside(x, y, 16, BOTTOM - 60, 184, 28)) {
      timing_open(a);
      return;
    }
    if (inside(x, y, 16, TOP + 8, 164, 28)) {
      a->wire_tool = false;
      a->timing_pick = 0;
      a->tool = -1;
      a->source = -1;
      return;
    }
    int t = (int)((y - PALETTE_TOP + a->palette_scroll) / PALETTE_ROW);
    if (y >= PALETTE_TOP && y < BOTTOM - 72 && t >= 0 && t < palette_count(a)) {
      int row = palette_type(a, t);
      if (row <= -20) {
        if ((palette_subsection_row(row)) || row == -31 || row == -30 ||
            row == -20)
          palette_toggle_section(a, row);
        else {
          int group = -row - 21;
          a->diode_group = a->diode_group == group ? -1 : group;
        }
        a->palette_scroll = fminf(a->palette_scroll, max_palette_scroll(a));
        return;
      }
      if (row < -1) {
        int group = -row - 2;
        a->palette_group = a->palette_group == group ? -1 : group;
        a->palette_scroll = fminf(a->palette_scroll, max_palette_scroll(a));
        return;
      }
      a->timing_pick = 0;
      wire_abort(a);
      a->tool = row;
      a->source = -1;
      a->bus_drawing=false;
      if(row==ED_TOOL_ANALYSER){analyser_show(a);return;}
      notice(a, "Click empty canvas to place; Escape returns to Select");
    }
    return;
  }
  if (x >= RIGHT) {
    if (inside(x, y, WIDTH - 24, TOP + 8, 20, 28)) {
      panels(a, 1);
      return;
    }
    if (!a->inspector_open)
      return;
    if (y < TOP || y >= BOTTOM - 72)
      return;
    y += a->inspector_scroll + 104 - TOP;
    if (a->selected >= 0) {
      if (ed_ref_category(a->doc.node[a->selected].type) >= 0 &&
          inside(x,y,RIGHT+24,148,208,28)) {
        designators_open(a,27);
        return;
      }
      if (y >= 278 && y < 306) {
        if (x >= (RIGHT + 144) && x < (RIGHT + 182))
          change_property(a, 0, -1);
        if (x >= (RIGHT + 194) && x < (RIGHT + 232))
          change_property(a, 0, 1);
      }
      if (y >= 342 && y < 370) {
        if (x >= (RIGHT + 24) && x < (RIGHT + 134))
          open_rate(a);
        if (x >= (RIGHT + 144) && x < (RIGHT + 182))
          change_property(a, 1, -1);
        if (x >= (RIGHT + 194) && x < (RIGHT + 232))
          change_property(a, 1, 1);
      }
      if (y >= 380 && y < 408 && x >= (RIGHT + 24) && x < (RIGHT + 232))
        change_property(a, 2, 1);
      if (y >= 422 && y < 450 && x >= (RIGHT + 24) && x < (RIGHT + 232)) {
        if(a->doc.node[a->selected].section_box){a->modal=ED_MODAL_SECTION;return;}
        if (rail_properties(a->doc.node[a->selected].type))
          rail_open(a);
        else if (a->doc.node[a->selected].type == CD_CLOCK)
          open_clock_voltage(a);
        else
          toggle(a, a->selected);
      }
      if (y >= 464 && y < 492 && x >= (RIGHT + 24) && x < (RIGHT + 232)) {
        delete_items(a, false);
      }
    }
    return;
  }
  if (!canvas(a, x, y))
    return;
  if (button == SDL_BUTTON_LEFT && (SDL_GetModState() & SDL_KMOD_CTRL)) {
    a->panning = true;
    a->mx = x;
    a->my = y;
    SDL_CaptureMouse(true);
    notice(a, "Ctrl+left drag: pan view");
    return;
  }
  int n, p;
  bool out;
  if (a->timing_pick) {
    unsigned which = (unsigned)a->timing_pick - 1, segment = 0;
    int wire = -1;
    if (!hit_pin(a, x, y, &n, &p, &out)) {
      wire = hit_wire(a, x, y, &segment);
      if (wire < 0) {
        notice(a, "Choose a signal terminal or wire");
        return;
      }
      const EdWire *w = &a->doc.wire[wire];
      n = (int)w->source;
      p = (int)w->output;
      out = !(w->flags & 1);
      float ax, ay, bx, by, px[ED_WIRE_VERTICES], py[ED_WIRE_VERTICES];
      pin(a, w->source, !(w->flags & 1), w->output, &ax, &ay);
      pin(a, w->target, (w->flags & 2) != 0, w->input, &bx, &by);
      unsigned vertices = wire_points(a, ax, ay, bx, by, w, px, py);
      segment = SDL_min(segment, vertices - 2);
      float dx = px[segment + 1] - px[segment],
            dy = py[segment + 1] - py[segment];
      float length = dx * dx + dy * dy;
      a->timing_fraction[which] =
          length ? fmaxf(0, fminf(1, ((x - px[segment]) * dx +
                                      (y - py[segment]) * dy) /
                                         length))
                 : 0;
    }
    a->timing_point[which] =
        (EdTimingPoint){(unsigned)n, (unsigned)p, out, true};
    a->timing_wire[which] = wire;
    a->timing_segment[which] = segment;
    timing_update(a);
    if (which == 0 && !a->timing_point[1].valid) {
      a->timing_pick = 2;
      notice(a, "FROM set. Click a TO signal pin or wire");
    } else
      timing_open(a);
    return;
  }
  if(bus_canvas_click(a,x,y,button,clicks))return;
  int rail_body = a->source < 0 && a->tool < 0 ? hit_rail_body(a, x, y) : -1;
  if (rail_body < 0 && hit_pin(a, x, y, &n, &p, &out)) {
    if (a->source < 0 && a->tool < 0 && (SDL_GetModState() & SDL_KMOD_ALT) &&
        detach_wire_end(a, n, out, p))
      return;
    if (a->source == n && a->source_pin == p && a->source_out == out) {
      bool found = false;
      for (int other = (int)a->doc.nodes - 1; other >= 0 && !found; other--)
        for (unsigned side = 0; side < 2 && !found; side++) {
          unsigned count = side ? ed_visible_outputs(&a->doc.node[other])
                                : ed_visible_inputs(&a->doc.node[other]);
          for (unsigned pinno = 0; pinno < count; pinno++) {
            if (other == a->source && (int)pinno == a->source_pin &&
                (side != 0) == a->source_out)
              continue;
            float px, py;
            pin(a, (unsigned)other, side != 0, pinno, &px, &py);
            if (fabsf(px - x) <= 9 && fabsf(py - y) <= 9) {
              n = other;
              p = (int)pinno;
              out = side != 0;
              found = true;
              break;
            }
          }
        }
    }
    if (a->source < 0 && a->tool >= 0 && rail_tap((cd_type)a->tool)) {
      EdDocument before = a->doc;
      char error[256];
      if (!ed_place(&a->doc, (cd_type)a->tool, 0, 0, error, sizeof error)) {
        notice(a, error);
        return;
      }
      unsigned rail = a->doc.nodes - 1;
      if (!attach_rail(a, rail, (unsigned)n, out, (unsigned)p)) {
        a->doc = before;
        return;
      }
      a->selected = (int)rail;
      if (commit(a, &before))
        notice(a, "Rail link attached to terminal");
      return;
    }
    if (a->source < 0) {
      memset(a->selection, 0, sizeof a->selection);
      memset(a->wire_selection, 0, sizeof a->wire_selection);
      memset(&a->wire_draft, 0, sizeof a->wire_draft);
      a->source = n;
      a->source_pin = p;
      a->source_out = out;
      a->tool = -1;
      notice(a, "Click bend points, then a terminal/wire. Backspace: last "
                "bend. Esc: cancel");
    } else {
      EdDocument before = a->doc;
      char error[256];
      if (ed_join(&a->doc, (unsigned)a->source, a->source_out,
                  (unsigned)a->source_pin, (unsigned)n, out, (unsigned)p, error,
                  sizeof error)) {
        if (route_finish(a, &before))
          notice(a, "Electrical terminals connected");
      } else
        notice(a, error);
    }
    return;
  }
  if (a->source >= 0) {
    int target = hit_node(a, x, y);
    unsigned segment = 0;
    int wire = target >= 0 && a->doc.node[target].type == CD_JUNCTION
                   ? -1
                   : hit_wire(a, x, y, &segment);
    if ((target >= 0 && a->doc.node[target].type == CD_JUNCTION) || wire >= 0) {
      EdDocument before = a->doc;
      unsigned junction;
      if (wire >= 0) {
        const EdWire *target_wire = &a->doc.wire[wire];
        bool same_start = target_wire->source == (unsigned)a->source &&
                          !(target_wire->flags & 1) == a->source_out &&
                          target_wire->output == (unsigned)a->source_pin;
        bool same_end = target_wire->target == (unsigned)a->source &&
                        ((target_wire->flags & 2) != 0) == a->source_out &&
                        target_wire->input == (unsigned)a->source_pin;
        if (same_start || same_end) {
          wire_abort(a);
          notice(a, "Already connected to this wire");
          return;
        }
        char error[96];
        if (!ed_limits_check(a->doc.nodes + 1, a->doc.wires + 2, error, sizeof error)) {
          notice(a, error);
          return;
        }
        if (!split_wire_at(a, (unsigned)wire, segment, x, y, &junction))
          return;
      } else
        junction = (unsigned)target;
      char error[256];
      if (!ed_join(&a->doc, (unsigned)a->source, a->source_out,
                   (unsigned)a->source_pin, junction, false, 0, error,
                   sizeof error)) {
        a->doc = before;
        notice(a, error);
        return;
      }
      if (route_finish(a, &before)) {
        notice(a, "Branch connected at junction");
      }
      return;
    }
  }
  if (a->source >= 0) {
    if (hit_node(a, x, y) < 0) {
      if (clicks >= 2)
        route_open_end(a, x, y);
      else
        route_corner(a, x, y);
    } else
      notice(a, "Finish on a terminal, not the component body");
    return;
  }
  if (rail_body < 0 && a->source < 0 && hit_node(a, x, y) < 0) {
    unsigned segment;
    int index = hit_wire(a, x, y, &segment);
    if (index >= 0 && a->wire_selection[index] && clicks == 1 &&
        a->source < 0) {
      a->group_drag = true;
      a->drag_start = a->doc;
      a->group_x = wx(a, x);
      a->group_y = wy(a, y);
      a->selected = a->selected_wire = a->drag_wire = a->tool = -1;
      SDL_CaptureMouse(true);
      return;
    }
    if (index >= 0) {
      /* Visible wires remain interactive after placing a component. */
      memset(a->selection, 0, sizeof a->selection);
      memset(a->wire_selection, 0, sizeof a->wire_selection);
      a->tool = -1;
      if (clicks >= 2) {
        a->wire_start = a->doc;
        unsigned junction;
        if (split_wire_at(a, (unsigned)index, segment, x, y, &junction)) {
          a->wire_provisional = true;
          memset(&a->wire_draft, 0, sizeof a->wire_draft);
          a->source = (int)junction;
          a->source_pin = 0;
          a->source_out = true;
          a->selected = -1;
          a->drag_wire = -1;
          notice(
              a,
              "Branch draft: click bends, then a terminal/wire. Esc cancels");
        }
        return;
      }
      EdWire *wire = &a->doc.wire[index];
      float ax, ay, bx, by, px[ED_WIRE_VERTICES], py[ED_WIRE_VERTICES];
      pin(a, wire->source, !(wire->flags & 1), wire->output, &ax, &ay);
      pin(a, wire->target, (wire->flags & 2) != 0, wire->input, &bx, &by);
      unsigned vertices = wire_points(a, ax, ay, bx, by, wire, px, py);
      segment = SDL_min(segment, vertices - 2);
      a->wire_drag_segment = segment;
      a->wire_drag_routed = wire_route_detoured(a, &a->doc.wire[index]);
      a->selected = -1;
      a->selected_wire = a->drag_wire = index;
      a->wire_drag_axis = fabsf(px[segment + 1] - px[segment]) < .01f ? 1 : 2;
      a->wire_drag_origin =
          a->wire_drag_axis == 1 ? wx(a, px[segment]) : wy(a, py[segment]);
      a->wire_grab = a->wire_drag_axis == 1 ? wx(a, x) : wy(a, y);
      a->drag_start = a->doc;
      wire_drag_prepare(a, (unsigned)index, px, py, vertices);
      notice(a, "Wire selected: drag, Delete, or double-click to branch");
      return;
    }
  }
  a->selected_wire = -1;
  if (a->wire_tool && a->source < 0 && canvas(a, x, y) &&
      hit_node(a, x, y) < 0 && hit_wire(a, x, y, NULL) < 0) {
    a->wire_start = a->doc;
    if (a->doc.nodes >= ed_limits_current().nodes ||
        !ed_add(&a->doc, CD_JUNCTION, snap(wx(a, x)),
                snap(wy(a, y) - 12) + 12)) {
      notice(a, "Node limit reached");
      return;
    }
    a->wire_provisional = true;
    a->source = (int)a->doc.nodes - 1;
    a->source_pin = 0;
    a->source_out = true;
    memset(&a->wire_draft, 0, sizeof a->wire_draft);
    notice(a, "Wire started. Click bends; double-click or Enter to leave an "
              "open end");
    return;
  }
  n = rail_body >= 0 ? rail_body : hit_node(a, x, y);
  if (n >= 0) {
    if (clicks == 1 && a->source < 0 && (SDL_GetModState() & SDL_KMOD_SHIFT)) {
      if (!selection_count(a) && a->selected >= 0)
        a->selection[a->selected] = true;
      a->selection[n] = !a->selection[n];
      a->selected = -1;
      a->tool = -1;
      notice(a,
             "Selection updated; drag a selected component to move the group");
      return;
    }
    if (clicks == 1 && a->selection[n] && a->source < 0 &&
        (!wire_end(a, (unsigned)n) || selection_count(a) > 1)) {
      a->group_drag = true;
      a->drag_start = a->doc;
      a->group_x = wx(a, x);
      a->group_y = wy(a, y);
      a->tool = a->selected = -1;
      SDL_CaptureMouse(true);
      return;
    }
    memset(a->selection, 0, sizeof a->selection);
    memset(a->wire_selection, 0, sizeof a->wire_selection);
    a->selected = n;
    a->tool = -1;
    if (a->doc.node[n].type == CD_JUNCTION && clicks >= 2) {
      memset(&a->wire_draft, 0, sizeof a->wire_draft);
      a->source = n;
      a->source_pin = 0;
      a->source_out = true;
      notice(a, "Branch started: click a terminal or wire");
      return;
    }
    EdNode *node = &a->doc.node[n];
    float control_x = wx(a, x), control_y = wy(a, y);
    ed_node_point(node, &control_x, &control_y, true);
    if (clicks >= 2 && node->type == CD_NET_LABEL) {
      net_label_open(a);
      return;
    }
    if (clicks >= 2 && node->section_box) {
      a->modal=ED_MODAL_SECTION;return;
    }
    if (clicks >= 2 && node->type == CD_NOTE) {
      note_open(a);
      return;
    }
    if (clicks >= 2 && cd_header_pins(node->type)) {
      header_open(a);
      return;
    }
    if(clicks>=2&&cd_is_audio_device(node->type)){a->modal=ED_MODAL_AUDIO;return;}
    if(clicks>=2&&cd_is_regulator(node->type)){a->modal=ED_MODAL_REGULATOR;return;}
    if(clicks>=2&&(node->type==CD_AC_SOURCE||node->type==CD_TRANSFORMER||is_meter(node->type))){ac_open(a);return;}
    if (clicks >= 2 && (node->type == CD_BATTERY || node->type == CD_CRYSTAL ||
                        node->type == CD_MCP7940N)) {
      hardware_open(a);
      return;
    }
    if (clicks >= 2 && node->type == CD_I2CMASTER) {
      utility_open(a);
      return;
    }
    if (clicks >= 2 && (node->type == CD_EEPROM1026 || cd_is_parallel(node->type))) {
      eeprom_open(a);
      return;
    }
    if (clicks >= 2 && cd_is_transistor(node->type)) {
      bjt_open(a);
      return;
    }
    if (clicks >= 2 && cd_is_diode(node->type)) {
      diode_open(a);
      return;
    }
    if (clicks >= 2 &&
        (cd_is_logic(node->type) || cd_is_flipflop(node->type))) {
      logic_open(a);
      return;
    }
    if (node->type == CD_SCOPE &&
        (clicks >= 2 ||
         inside(control_x, control_y, node->x + 8, node->y + 102, 128, 22))) {
      scope_open(a, n, clicks >= 2);
      return;
    }
    if (clicks >= 2 && rail_properties(node->type) &&
        !cd_is_logic(node->type)) {
      rail_open(a);
      return;
    }
    if (clicks >= 2 && node->type == CD_CLOCK) {
      open_rate(a);
      return;
    }
    if (clicks >= 2 && (is_value(node->type) || node->type == CD_LED2 ||
                        node->type == CD_PWR)) {
      open_rate(a);
      return;
    }
    if (cd_dip_positions(node->type)) {
      int position = (int)floorf((control_y - node->y - 28) / 32);
      if (position >= 0 && (unsigned)position < cd_dip_positions(node->type) &&
          inside(control_x, control_y, node->x + 32,
                 node->y + 36 + 32 * position, 48, 16)) {
        dip_toggle(a, (unsigned)n, (unsigned)position);
        return;
      }
    }
    if (cd_is_push_button(node->type) &&
        inside(control_x, control_y, node->x + 20,
               node->y + ed_node_height(node) - 26, 72, 20)) {
      push_press(a, n, false);
      return;
    }
    bool hit_control =
        node->type == CD_UNUSED7
            ? inside(control_x, control_y, node->x + 28, node->y + 40, 56,
                     28 / a->zoom)
            : is_switch(node->type) &&
                  inside(control_x, control_y, node->x + 20,
                         node->y + ed_node_height(node) - 26, 72, 20);
    if ((node->type == CD_UNUSED7 || is_switch(node->type)) &&
        (clicks >= 2 || hit_control)) {
      toggle(a, n);
      return;
    }
    a->drag = n;
    a->drag_start = a->doc;
    a->grab_x = wx(a, x) - a->doc.node[n].x;
    a->grab_y = wy(a, y) - a->doc.node[n].y;
    return;
  }
  if (a->tool >= 0) {
    EdDocument before = a->doc;
    char placement_error[256];
    bool section = a->tool==ED_TOOL_SECTION;
    if (!ed_place(&a->doc, section?CD_NOTE:(cd_type)a->tool, snap(wx(a, x)), snap(wy(a, y)),
                  placement_error, sizeof placement_error)) {
      notice(a, placement_error);
      return;
    }
    a->selected = (int)a->doc.nodes - 1;
    if(section) {
      EdNode*box=&a->doc.node[a->selected];box->section_box=true;box->section_width=320;box->section_height=192;
      box->note_borderless=true;box->note_text[0]=0;memset(box->notes,0,sizeof box->notes);
      if(commit(a,&before)) {
        a->tool=-1;a->drag_start=a->doc;a->drag=a->selected;a->section_resizing=true;a->section_corner=3;
        SDL_CaptureMouse(true);notice(a,"Drag to size the section box; double-click its border for style and colour");
      }
      return;
    }
    if (rail_tap(a->doc.node[a->selected].type)) {
      EdNode *n = &a->doc.node[a->selected];
      n->x = snap(wx(a, x)) - 16;
      n->y = snap(wy(a, y) - 12) + 12 - (n->type == CD_SUPPLY_TAP ? 44 : 12);
    }
    if (a->doc.node[a->selected].type == CD_NET_LABEL) {
      a->doc.node[a->selected].x = snap(wx(a, x));
      a->doc.node[a->selected].y = snap(wy(a, y) - 12) - 32;
    }
    attach_contacts(a, (unsigned)a->selected);
    if (cd_is_power_rail(a->doc.node[a->selected].type) ||
        cd_is_ground_rail(a->doc.node[a->selected].type)) {
      a->rail_placement_before = malloc(sizeof *a->rail_placement_before);
      if (!a->rail_placement_before) {
        a->doc = before;
        a->selected = -1;
        notice(a, "Not enough memory to place rail");
        return;
      }
      *a->rail_placement_before = before;
      rail_open(a);
      return;
    }
    if (commit(a, &before)) {
      /* Placement is complete: the new object is the active selection, not
         a second placement tool waiting for another click. */
      a->tool = a->source = a->drag = -1;
      a->wire_tool = false;
      a->section_resizing = false;
      SDL_CaptureMouse(false);
      notice(a, "Placed and selected. R / right-click: rotate | Enter: properties");
      EdNode *placed = &a->doc.node[a->selected];
      if(placed->type==CD_AC_SOURCE||placed->type==CD_TRANSFORMER){a->tool=-1;ac_open(a);}
      else if (placed->type == CD_NET_LABEL) {
        a->tool = -1;
        net_label_open(a);
      } else if (placed->type == CD_NOTE) {
        a->tool = -1;
        note_open(a);
      } else if (placed->rail_id)
        rail_open(a);
      else if (placed->rail_managed &&
               !ed_rails_compatible(&a->doc, placed, placed->power_id,
                                    placed->ground_id)) {
        notice(a, "Selected rail voltage is outside the device range; choose "
                  "rails/model");
        rail_open(a);
      }
      if (rail_tap(placed->type)) {
        a->tool = a->source = -1;
        a->wire_tool = false;
        notice(a, "Link placed. Select / move");
      }
    }
  } else {
    if (SDL_GetModState() & SDL_KMOD_SHIFT) {
      memcpy(a->selection_base, a->selection, sizeof a->selection);
      memcpy(a->wire_selection_base, a->wire_selection,
             sizeof a->wire_selection);
      if (a->selected >= 0)
        a->selection_base[a->selected] = true;
    } else {
      memset(a->selection_base, 0, sizeof a->selection_base);
      memset(a->wire_selection_base, 0, sizeof a->wire_selection_base);
    }
    a->selected = a->source = -1;
    a->banding = true;
    a->band_x = wx(a, x);
    a->band_y = wy(a, y);
    band_update(a, a->band_x, a->band_y);
    SDL_CaptureMouse(true);
    notice(a, "Left-to-right: fully enclosed. Right-to-left: touched items and "
              "wires");
  }
}
#include "about_cat_frames.h"

/* Open the about dialog. */
static void about_open(App *a) {
  a->modal = 12;
  a->about_page = a->about_scroll = 0;
  a->about_cat_started = SDL_GetTicks();
  a->about_cat_frame = ABOUT_CAT_FRAMES;
}
/* Check whether the animated cat is on the visible About page. */
static bool about_cat_visible(const App *a) {
  return a->modal == 12 && !a->about_page &&
         !(SDL_GetWindowFlags(a->window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN));
}
/* Map elapsed About-window time to a looping frame index. */
static unsigned about_cat_frame_at(const App *a, Uint64 ticks) {
  return (unsigned)((ticks - a->about_cat_started) / ABOUT_CAT_FRAME_MS % ABOUT_CAT_FRAMES);
}
/* Upload the current animation frame and draw the cat texture. */
static void draw_about_cat(App *a, float x, float y) {
  unsigned frame = about_cat_frame_at(a, SDL_GetTicks());
  if (!a->about_cat_texture) {
    a->about_cat_texture = SDL_CreateTexture(a->renderer, SDL_PIXELFORMAT_RGBA8888,
                                              SDL_TEXTUREACCESS_STREAMING,
                                              ABOUT_CAT_WIDTH, ABOUT_CAT_HEIGHT);
    if (!a->about_cat_texture) {
      a->about_cat_frame = frame;
      return;
    }
    SDL_SetTextureBlendMode(a->about_cat_texture, SDL_BLENDMODE_BLEND);
    a->about_cat_frame = ABOUT_CAT_FRAMES;
  }
  if (a->about_cat_frame != frame) {
    Uint8 indices[ABOUT_CAT_WIDTH * ABOUT_CAT_HEIGHT];
    size_t used = 0;
    for (size_t i = 0; i < sizeof about_cat_base; i += 2) {
      unsigned count = about_cat_base[i];
      memset(indices + used, about_cat_base[i + 1], count);
      used += count;
    }
    size_t offset = about_cat_offsets[frame], end = about_cat_offsets[frame + 1];
    while (offset < end) {
      unsigned start = about_cat_changes[offset] | (unsigned)about_cat_changes[offset + 1] << 8;
      unsigned count = about_cat_changes[offset + 2];
      offset += 3;
      memcpy(indices + start, about_cat_changes + offset, count);
      offset += count;
    }
    void *pixels;
    int pitch;
    if (!SDL_LockTexture(a->about_cat_texture, NULL, &pixels, &pitch)) {
      SDL_DestroyTexture(a->about_cat_texture);
      a->about_cat_texture = NULL;
      a->about_cat_frame = frame;
      return;
    }
    for (unsigned row = 0; row < ABOUT_CAT_HEIGHT; row++) {
      Uint32 *dest = (Uint32 *)((Uint8 *)pixels + row * (size_t)pitch);
      for (unsigned col = 0; col < ABOUT_CAT_WIDTH; col++)
        dest[col] = about_cat_palette[indices[row * ABOUT_CAT_WIDTH + col]];
    }
    SDL_UnlockTexture(a->about_cat_texture);
    a->about_cat_frame = frame;
  }
  SDL_FRect image = {x, y, ABOUT_CAT_WIDTH / 2.f, ABOUT_CAT_HEIGHT / 2.f};
  SDL_RenderTexture(a->renderer, a->about_cat_texture, NULL, &image);
}

/* Fixed-width font advances are eight logical pixels. Share button geometry
   between drawing and hit testing so resizing and DPI scaling stay aligned. */
static void about_buttons(float x, float w, float *start, float *licence,
                          float *notices) {
  *licence = (float)strlen("Licence") * 8 + 18;
  *notices = (float)strlen("Third-party notices") * 8 + 18;
  *start = x + (w - *licence - 20 - *notices) / 2;
}
/* Draw a centred line in the About window. */
static void about_centered(App *a, float center, float y, const char *line) {
  text(a, center - (float)strlen(line) * 4, y, line);
}
/* Wrap and draw the About window's introduction. */
static void about_message(App *a, float x, float y, float w) {
  const char *message =
      "This project is intended to aid people of all ages in putting "
      "together basic electronic projects and experiments without having to "
      "purchase components "
      "just to get started. It's not a substitute for practical experience "
      "though. Enjoy!";
  unsigned limit = (unsigned)((w - 64) / 8);
  while (*message) {
    size_t length = strlen(message), take = length;
    if (take > limit) {
      take = limit;
      while (take && message[take] != ' ')
        take--;
      if (!take)
        take = limit;
    }
    char line[128];
    take = SDL_min(take, sizeof line - 1);
    memcpy(line, message, take);
    line[take] = 0;
    about_centered(a, x + w / 2, y, line);
    message += take;
    while (*message == ' ')
      message++;
    y += 20;
  }
}
/* Handle input for the about view. */
static bool about_event(App *a, SDL_Event *e) {
  if (a->modal != 12)
    return false;
  float w = fminf(760, WIDTH - 24), h = fminf(560, HEIGHT - 24);
  float x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  float start, licence, notices;
  about_buttons(x, w, &start, &licence, &notices);
  if (e->type == SDL_EVENT_KEY_DOWN) {
    if (e->key.key == SDLK_ESCAPE || e->key.key == SDLK_RETURN) {
      if (a->about_page)
        a->about_page = a->about_scroll = 0;
      else
        a->modal = 0;
    } else if (e->key.key == SDLK_DOWN || e->key.key == SDLK_PAGEDOWN)
      a->about_scroll += e->key.key == SDLK_DOWN ? 1 : 10;
    else if (e->key.key == SDLK_UP || e->key.key == SDLK_PAGEUP)
      a->about_scroll =
          SDL_max(0, a->about_scroll - (e->key.key == SDLK_UP ? 1 : 10));
    return true;
  }
  if (e->type == SDL_EVENT_MOUSE_WHEEL) {
    a->about_scroll = SDL_max(0, a->about_scroll - (int)(e->wheel.y * 3));
    return true;
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
    float mx = e->button.x, my = e->button.y;
    if (inside(mx, my, x + w - 44, y + 12, 32, 28))
      a->modal = 0;
    else if (inside(mx, my, x + w / 2 - 45, y + h - 52, 90, 28)) {
      if (a->about_page)
        a->about_page = a->about_scroll = 0;
      else
        a->modal = 0;
    } else if (!a->about_page &&
               inside(mx, my, start, y + h - 130, licence, 28)) {
      a->about_page = 1;
      a->about_scroll = 0;
    } else if (!a->about_page &&
               inside(mx, my, start + licence + 20, y + h - 130, notices, 28)) {
      a->about_page = 2;
      a->about_scroll = 0;
    }
    return true;
  }
  return e->type == SDL_EVENT_TEXT_INPUT ||
         e->type == SDL_EVENT_MOUSE_BUTTON_UP;
}
/* Draw the about. */
static void draw_about(App *a) {
  float w = fminf(760, WIDTH - 24), h = fminf(560, HEIGHT - 24),
        x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  title(a, x + 24, y + 20,
        a->about_page == 1   ? "Licence"
        : a->about_page == 2 ? "Third-party notices"
                             : "About");
  button(a, x + w - 44, y + 12, 32, "X", false);
  if (!a->about_page) {
    title(a, x + w / 2 - (float)strlen("Circuit Dreams") * 8, y + h * .18f,
          "Circuit Dreams");
    about_centered(a, x + w / 2, y + h * .28f, "Circuit editor and simulator");
    about_centered(a, x + w / 2, y + h * .35f, CD_APP_VERSION);
    about_centered(a, x + w / 2, y + h * .41f, "Original project by mjd");
    about_message(a, x, y + h * .50f, w);
    draw_about_cat(a, x + w - 157, y + 86);
    float start, licence, notices;
    about_buttons(x, w, &start, &licence, &notices);
    button(a, start, y + h - 130, licence, "Licence", false);
    button(a, start + licence + 20, y + h - 130, notices, "Third-party notices",
           false);
  } else {
    const char *const *lines =
        a->about_page == 1 ? about_notice_0 : about_notice_1;
    int count = a->about_page == 1
                    ? (int)(sizeof about_notice_0 / sizeof *about_notice_0)
                    : (int)(sizeof about_notice_1 / sizeof *about_notice_1);
    int visible = (int)((h - 150) / 20);
    a->about_scroll =
        SDL_clamp(a->about_scroll, 0, SDL_max(0, count - visible));
    SDL_Rect clip = {(int)x + 20, (int)y + 60, (int)w - 40, (int)h - 140};
    SDL_SetRenderClipRect(a->renderer, &clip);
    for (int i = 0; i < visible && i + a->about_scroll < count; i++)
      text(a, x + 24, y + 64 + i * 20, lines[i + a->about_scroll]);
    SDL_SetRenderClipRect(a->renderer, NULL);
    text(a, x + 24, y + h - 80, "Scroll: wheel / arrows / Page Up / Page Down");
  }
  /* The shared button helper left-aligns labels; centre this action label. */
  const char *action = a->about_page ? "Back" : "OK";
  button(a, x + w / 2 - 45, y + h - 52, 90, "", false);
  about_centered(a, x + w / 2, y + h - 42, action);
}
#include "help_view.h"
#include "increment_control.h"

#include "design_clipboard.h"
/* Cancel or resume the action waiting for discard confirmation. */
static void discard_finish(App *a, bool discard) {
  int operation = a->discard_action;
  a->modal = 0;
  if (!discard) {
    if (operation==4) { a->modal=ED_MODAL_TITLE;SDL_StartTextInput(a->window); }
    return;
  }
  if (operation == 2) {
    a->quit = true;
    return;
  }
  a->discard_once = true;
  if (operation == 4) title_accept(a);
  else if (operation == 3)
    examples_load(a, a->example_pending);
  else if (operation == 0)
    action(a, 0);
  else {
    a->modal = 1;
    modal_accept(a);
  }
}
static void export_dialog(App *, bool);
static bool export_pending_save(App *, const char *, int);
#include "limits_window.h"
/* Open a recent file through the normal document-replacement workflow. */
static void recent_open(App *a, unsigned index) {
  if (index >= a->recent_count) return;
  wire_abort(a);
  SDL_strlcpy(a->input, a->recent_files[index], sizeof a->input);
  a->modal = 1;
  modal_accept(a);
  if (a->modal == 1) a->modal = 0;
}
#include "file_menu.h"
/* Apply or cancel the pending rail deletion. */
static void rail_delete_finish(App *a, bool remove) {
  int operation = a->rail_delete_action;
  a->modal = 0;
  if (remove) {
    a->rail_delete_approved = true;
    if (operation == 3) design_copy(a, true);
    else delete_items(a, operation == 2);
  }
  a->rail_delete_action = 0;
  a->rail_delete_approved = false;
}
/* Handle input for the rail delete view. */
static bool rail_delete_event(App *a, SDL_Event *e) {
  if (a->modal != 26) return false;
  if (e->type == SDL_EVENT_QUIT) {
    rail_delete_finish(a, false);
    return false;
  }
  if (e->type == SDL_EVENT_WINDOW_RESIZED ||
      e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
      e->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
    update_view(a);
    return true;
  }
  if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
    if (e->key.key == SDLK_ESCAPE || e->key.key == SDLK_N)
      rail_delete_finish(a, false);
    else if (e->key.key == SDLK_TAB || e->key.key == SDLK_LEFT || e->key.key == SDLK_RIGHT)
      a->rail_delete_cancel = !a->rail_delete_cancel;
    else if (e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER)
      rail_delete_finish(a, !a->rail_delete_cancel);
    else if (e->key.key == SDLK_Y)
      rail_delete_finish(a, true);
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT) {
    float w = fminf(640, WIDTH - 24), x = (WIDTH - w) / 2, y = (HEIGHT - 248) / 2;
    if (inside(e->button.x,e->button.y,x+20,y+176,120,28))
      rail_delete_finish(a,true);
    else if (inside(e->button.x,e->button.y,x+w-140,y+176,120,28))
      rail_delete_finish(a,false);
  }
  return true;
}

#include "overbar_ui.h"
#include "logic_invaders_ui.h"

#include "palette_search.h"
/* Route an SDL event to the active dialog, tool, or canvas handler. */
/* Identify the child window that owns keyboard navigation. */
static int child_window(const App *a) {
  if (a->modal)
    return a->modal;
  if (a->help)
    return -1;
  if (a->analyser_open)
    return -2;
  return 0;
}

/* Distinguish pages whose visible controls can be replaced. */
static int child_window_page(const App *a, int owner) {
  switch (owner) {
  case -1: return a->help_tab;
  case 24: return a->check_scroll;
  case 12: return a->about_page;
  case 25: return a->example_page;
  default: return 0;
  }
}

/* These windows already manage their own highlighted control. */
static bool child_uses_local_focus(const App *a) {
  return a->modal == 14 || a->modal == 26 ||
         (a->modal == 16 && a->note_paste_menu);
}

static void event(App *a, SDL_Event *e);

/* Route keyboard button activation through the same hit tests as a click. */
static void child_activate(App *a, const SDL_Event *key, int index) {
  SDL_FRect control = a->child_controls[index].bounds;
  SDL_Event pointer = {0};
  pointer.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  pointer.button.windowID = key->key.windowID;
  pointer.button.button = SDL_BUTTON_LEFT;
  pointer.button.down = true;
  pointer.button.clicks = 1;
  pointer.button.x = control.x + control.w / 2;
  pointer.button.y = control.y + control.h / 2;
  float mx = a->mx, my = a->my;
  a->child_activating = true;
  event(a, &pointer);
  pointer.type = SDL_EVENT_MOUSE_BUTTON_UP;
  pointer.button.down = false;
  /* Text fields can start selection on mouse-down. Finish only if still open. */
  if (a->child_owner == 16 && a->block_drag &&
      a->child_controls[index].field && child_window(a) == a->child_owner)
    event(a, &pointer);
  a->child_activating = false;
  a->mx = mx;
  a->my = my;
  a->child_focus = child_window(a) == a->child_owner &&
                           child_window_page(a, a->child_owner) == a->child_page
                       ? index : -1;
  if (a->child_focus < 0)
    a->child_count = 0;
}

/* Handle child-window traversal before any canvas shortcuts. */
static bool child_keys(App *a, SDL_Event *e) {
  if (a->child_activating)
    return false;
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
      e->type == SDL_EVENT_MOUSE_WHEEL) {
    a->child_focus = -1;
    a->child_count = 0;
    return false;
  }
  if (a->dialog_pending || a->file_menu || a->speed_edit)
    return false;
  int owner = child_window(a);
  if (!owner || owner != a->child_owner ||
      child_window_page(a, owner) != a->child_page || !a->child_count)
    return false;
  int focus = a->child_focus;
  int count = (int)a->child_count;
  if (e->type == SDL_EVENT_TEXT_INPUT)
    return focus >= 0 && focus < count && !a->child_controls[focus].field;
  if (e->type != SDL_EVENT_KEY_DOWN || child_uses_local_focus(a))
    return false;
  SDL_Keycode key = e->key.key;
  SDL_Keymod mod = e->key.mod;
  if (mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI))
    return false;
  if (key == SDLK_TAB) {
    focus = (mod & SDL_KMOD_SHIFT)
                ? (focus <= 0 ? count - 1 : focus - 1)
                : (focus + 1) % count;
    if (a->child_controls[focus].field)
      child_activate(a, e, focus);
    else
      a->child_focus = focus;
    return true;
  }
  if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
    if (focus < 0 && count == 1 && a->child_controls[0].dismiss)
      focus = 0;
    if (focus >= 0 && focus < count && !a->child_controls[focus].field) {
      if (!e->key.repeat)
        child_activate(a, e, focus);
      return true;
    }
  }
  return false;
}

static void event(App *a, SDL_Event *e) {
  if(e->type==SDL_EVENT_MOUSE_MOTION){a->mx=e->motion.x;a->my=e->motion.y;}
  if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN||e->type==SDL_EVENT_MOUSE_BUTTON_UP){a->mx=e->button.x;a->my=e->button.y;}
  ed_bus_sync(&a->doc);
  if(e->type==SDL_EVENT_KEY_DOWN&&e->key.key==SDLK_ESCAPE&&a->bus_drawing&&!a->modal){a->bus_drawing=false;a->tool=-1;return;}
  if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat &&
      (e->key.scancode == SDL_SCANCODE_KP_0 || e->key.key == SDLK_KP_0) &&
      (e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) &&
      !a->modal && !a->help && !a->dialog_pending && !a->splash_visible &&
      !a->invaders.active) {
    change_ui_scale(a, DEFAULT_UI_SCALE);
    return;
  }
  if (!a->child_activating && palette_search_event(a,e)) return;
  if (invaders_event(a,e)) return;
  if (a->splash_visible) {
    /* Consume a complete gesture, including repeats/text and release. An up
       event left over from launching the app must not dismiss the splash. */
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat)
      a->splash_key_pressed = true;
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
      a->splash_mouse_pressed = true;
    if ((e->type == SDL_EVENT_KEY_UP && a->splash_key_pressed) ||
        (e->type == SDL_EVENT_MOUSE_BUTTON_UP && a->splash_mouse_pressed)) {
      a->splash_visible = false;
      a->splash_key_pressed = a->splash_mouse_pressed = false;
      return;
    }
    if (e->type == SDL_EVENT_QUIT)
      a->splash_visible = false;
    if (e->type != SDL_EVENT_QUIT &&
        !(e->type >= SDL_EVENT_WINDOW_FIRST && e->type <= SDL_EVENT_WINDOW_LAST))
      return;
  }
  if (a->push_node >= 0) {
    bool mouse_up = e->type == SDL_EVENT_MOUSE_BUTTON_UP &&
                    e->button.button == SDL_BUTTON_LEFT && !a->push_keyboard;
    bool key_up =
        e->type == SDL_EVENT_KEY_UP && e->key.key == SDLK_T && a->push_keyboard;
    if (mouse_up || key_up || e->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
        e->type == SDL_EVENT_QUIT ||
        (e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_ESCAPE)) {
      push_release(a);
      if (mouse_up || key_up)
        return;
    }
  }
  if (child_keys(a, e)) return;
  if (limits_event(a, e)) return;
  if (overbar_event(a,e)) return;
  if (rail_delete_event(a, e)) return;
  if (designator_property_event(a, e)) return;
  if (designators_event(a, e)) return;
  if (!a->modal && !a->help && !a->dialog_pending &&
      e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_F2 &&
      (e->key.mod & SDL_KMOD_CTRL)) {
    designators_open(a, 27);
    return;
  }
  if (!a->modal && !a->help && !a->dialog_pending &&
      e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_T &&
      !(e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) &&
      !a->wire_tool && a->source < 0 && a->tool < 0 && !a->speed_edit &&
      a->selected >= 0 && cd_is_push_button(a->doc.node[a->selected].type)) {
    push_press(a, a->selected, true);
    return;
  }

  if(file_dialog_event&&e->type==file_dialog_event&&e->user.code==50) {
    a->dialog_pending=false;char *path=e->user.data1,*error=e->user.data2;
    if(error)notice(a,error);
    else if(path&&a->modal==ED_MODAL_RECOVERY_LOCATION&&!a->recovery_same_draft) {
      if(strlen(path)>=ED_PATH_MAX||!recovery_path_text(path))notice(a,"Folder path is too long or invalid.");
      else {SDL_strlcpy(a->recovery_directory_draft,path,sizeof a->recovery_directory_draft);a->design_caret=strlen(path);a->design_replace=false;}
    }
    SDL_free(path);SDL_free(error);return;
  }
  if(bus_form_event(a,e))return;
  if(analyser_event(a,e))return;
  if (design_settings_event(a,e)) return;
  if (file_menu_event(a, e))
    return;
  if (a->modal == 17) {
    if (e->type == SDL_EVENT_KEY_DOWN) {
      if (e->key.key == SDLK_ESCAPE || e->key.key == SDLK_RETURN ||
          e->key.key == SDLK_N)
        discard_finish(a, false);
      else if (e->key.key == SDLK_Y || e->key.key == SDLK_D)
        discard_finish(a, true);
      return;
    }
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
      float w = fminf(600, WIDTH - 24), x = (WIDTH - w) / 2,
            y = (HEIGHT - 180) / 2;
      if (e->button.button == SDL_BUTTON_LEFT) {
        if (inside(e->button.x, e->button.y, x + 20, y + 104, 168, 28))
          discard_finish(a, true);
        else if (inside(e->button.x, e->button.y, x + w - 132, y + 104, 112,
                        28))
          discard_finish(a, false);
      }
      return;
    }
    if (e->type == SDL_EVENT_QUIT || e->type == SDL_EVENT_TEXT_INPUT ||
        e->type == SDL_EVENT_MOUSE_WHEEL || e->type == SDL_EVENT_MOUSE_MOTION ||
        e->type == SDL_EVENT_MOUSE_BUTTON_UP || e->type == SDL_EVENT_KEY_UP)
      return;
  }

  if (increment_event(a, e))
    return;
  if (a->wire_end_drag &&
      (e->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
       e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
       e->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
       e->type == SDL_EVENT_WINDOW_RESIZED ||
       (e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_ESCAPE))) {
    a->doc = a->drag_start;
    a->drag = -1;
    a->section_resizing=false;
    a->wire_end_drag = false;
    SDL_CaptureMouse(false);
    notice(a, "Wire end move cancelled");
    return;
  }
  if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && !a->dialog_pending) {
    if(e->key.key==SDLK_F4&&!a->modal){analyser_show(a);return;}
    if (e->key.key == SDLK_F9) {
      run_pause(a);
      return;
    }
    if (e->key.key == SDLK_F8) {
      toggle_grid(a);
      return;
    }
    if (e->key.key == SDLK_F10) {
      a->show_open_ends = !a->show_open_ends;
      notice(a, a->show_open_ends ? "Open wire arrows on"
                                  : "Open wire arrows off");
      return;
    }
    if (!a->modal && !a->help && a->source >= 0 && e->key.key == SDLK_RETURN) {
      route_open_end(a, a->mx, a->my);
      return;
    }
  }
  if (help_event(a, e))
    return;
  if (section_event(a,e) || audio_event(a,e) || regulator_event(a,e) || ac_event(a,e) || examples_event(a, e) || check_event(a, e) || net_label_event(a, e) || truth_event(a, e) || hardware_event(a, e) ||
      utility_event(a, e))
    return;
  if (eeprom_event(a, e))
    return;
  if (note_event(a, e))
    return;
  if (header_event(a, e))
    return;
  if (bjt_event(a, e))
    return;
  if (about_event(a, e))
    return;
  if (!a->modal && e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_F3) {
    a->help = false;
    about_open(a);
    return;
  }
  if (diode_event(a, e))
    return;
  if (timing_event(a, e))
    return;
  if (rail_event(a, e))
    return;
  if (logic_event(a, e))
    return;
  if (scope_event(a, e))
    return;
  if (e->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
      e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
      e->type == SDL_EVENT_WINDOW_RESIZED) {
    selection_finish(a, false);
    if (a->drag >= 0) {
      EdNode *node = &a->doc.node[a->drag];
      snap_node_position(node);
      if (memcmp(&a->doc, &a->drag_start, sizeof a->doc))
        checkpoint(a, &a->drag_start);
      a->drag = -1;
    a->section_resizing=false;
    }
    a->panning = false;
    a->speed_drag = false;
    SDL_CaptureMouse(false);
    update_view(a);
    a->child_count = 0;
    a->child_focus = -1;
    return;
  }
  if(file_dialog_event&&e->type==file_dialog_event&&e->user.code==40){
    a->dialog_pending=false;char*path=e->user.data1,*error=e->user.data2;
    if(error)notice(a,error);else if(path)audio_import_result(a,path);
    SDL_free(path);SDL_free(error);return;
  }
  if (file_dialog_event && e->type == file_dialog_event && e->user.code >= 30) {
    a->dialog_pending = false;
    char *path = e->user.data1, *error = e->user.data2;
    if (error)
      notice(a, *error ? error : "Binary dialog unavailable");
    else if (path)
      eeprom_binary_result(a, path, e->user.code == 30);
    SDL_free(path);
    SDL_free(error);
    return;
  }
  if (file_dialog_event && e->type == file_dialog_event && e->user.code >= 3) {
    a->dialog_pending = false;
    char *path = e->user.data1, *error = e->user.data2;
    if (error)
      notice(a, *error ? error : "Export dialog unavailable");
    else if (path)
      export_pending_save(a, path, e->user.code);
    SDL_DestroySurface(a->pending_export);
    a->pending_export = NULL;
    SDL_free(path);
    SDL_free(error);
    return;
  }
  if (file_dialog_event && e->type == file_dialog_event) {
    a->dialog_pending = false;
    char *path = e->user.data1, *error = e->user.data2;
    if (error)
      notice(a, *error ? error : "Native file dialog unavailable");
    else if (path) {
      if (strlen(path) >= sizeof a->input)
        notice(a, "Selected path is too long");
      else {
        const char *leaf = strrchr(path, '/');
        const char *back = strrchr(path, '\\');
        if (!leaf || (back && back > leaf))
          leaf = back;
        leaf = leaf ? leaf + 1 : path;
        bool extension = e->user.code == 2 && !strchr(leaf, '.');
        if (strlen(path) + (extension ? 3 : 0) >= sizeof a->input) {
          notice(a, "Selected path is too long");
          SDL_free(path);
          SDL_free(error);
          return;
        }
        SDL_strlcpy(a->input, path, sizeof a->input);
        if (extension)
          SDL_strlcat(a->input, ".lg", sizeof a->input);
        a->modal = e->user.code;
        modal_accept(a);
        /* Keep post-load designator review and discard prompts visible. */
        if (a->modal != 17 && a->modal != 30)
          a->modal = 0;
      }
    }
    SDL_free(path);
    SDL_free(error);
    return;
  }
  if (a->dialog_pending)
    return;
  if (e->type == SDL_EVENT_QUIT) {
    wire_abort(a);
    if (confirm_discard(a, 2))
      a->quit = true;
    return;
  }
  if (e->type == SDL_EVENT_KEY_DOWN && a->speed_drag) {
    a->speed_drag = false;
    SDL_CaptureMouse(false);
  }
  if (a->speed_edit && e->type == SDL_EVENT_TEXT_INPUT) {
    insert_text(a, e->text.text);
    return;
  }
  if (a->speed_edit && e->type == SDL_EVENT_KEY_DOWN) {
    bool ctrl = (e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
    if (ctrl && e->key.key == SDLK_V) {
      char *value = SDL_GetClipboardText();
      if (value) {
        insert_text(a, value);
        SDL_free(value);
      }
    } else
      speed_key(a, e->key.key, ctrl);
    return;
  }
  if (e->type == SDL_EVENT_TEXT_INPUT && a->modal &&
      (a->modal != 4 || a->led_field < 2)) {
    insert_text(a, e->text.text);
    return;
  }
  if (e->type == SDL_EVENT_KEY_DOWN) {
    finish_wire_drag(a);
    SDL_Keycode k = e->key.key;
    bool ctrl = (e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
    if (ctrl && !a->modal && k == SDLK_0) {
      float x = canvas(a, a->mx, a->my) ? a->mx : (LEFT + RIGHT) / 2.f;
      float y = canvas(a, a->mx, a->my) ? a->my : (TOP + BOTTOM) / 2.f;
      reset_canvas_zoom(a, x, y);
      return;
    }
    if (ctrl && !a->modal &&
        (k == SDLK_EQUALS || k == SDLK_PLUS || k == SDLK_KP_PLUS ||
         k == SDLK_MINUS || k == SDLK_KP_MINUS)) {
      if (!e->key.repeat)
        change_ui_scale(a, a->ui_scale + ((k == SDLK_MINUS || k == SDLK_KP_MINUS)
                                             ? -.25f : .25f));
      return;
    }
    if (k == SDLK_F2) {
      load_defaults(a);
      return;
    }
    if (a->modal) {
      if (k == SDLK_ESCAPE) {
        a->modal = 0;
        SDL_StopTextInput(a->window);
      } else if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
        modal_accept(a);
      else if (a->modal == 4 && k == SDLK_TAB)
        led_focus_field(a, (a->led_field + 1) % 4);
      else if (a->modal == 4 && a->led_field >= 2 &&
               (k == SDLK_LEFT || k == SDLK_RIGHT)) {
        if (a->led_field == 2)
          led_choose_colour(a,
                            (a->colour_choice + (k == SDLK_LEFT ? 7 : 1)) % 8);
        else
          led_cycle_model(a, k == SDLK_LEFT ? -1 : 1);
      } else if (a->modal == 4 && a->led_field >= 2)
        return;
      else if (k == SDLK_TAB && split_value(a))
        a->unit_focus = !a->unit_focus;
      else if (a->unit_focus && split_value(a) &&
               (k == SDLK_LEFT || k == SDLK_RIGHT)) {
        unsigned first = unit_first(a);
        unsigned count = unit_count(a);
        a->value_unit =
            first +
            (a->value_unit - first + (k == SDLK_LEFT ? count - 1 : 1)) % count;
      } else if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_HOME ||
                 k == SDLK_END) {
        size_t len = strlen(a->input);
        if (k == SDLK_HOME)
          a->caret = 0;
        else if (k == SDLK_END)
          a->caret = len;
        else if (k == SDLK_LEFT && a->caret) {
          do {
            a->caret--;
          } while (a->caret &&
                   ((unsigned char)a->input[a->caret] & 0xc0) == 0x80);
        } else if (k == SDLK_RIGHT && a->caret < len) {
          do {
            a->caret++;
          } while (a->caret < len &&
                   ((unsigned char)a->input[a->caret] & 0xc0) == 0x80);
        }
        a->replace_text = false;
      } else if (k == SDLK_BACKSPACE || k == SDLK_DELETE) {
        size_t len = strlen(a->input);
        if (a->replace_text) {
          a->input[0] = 0;
          a->caret = 0;
        } else if (k == SDLK_BACKSPACE && a->caret) {
          size_t start = a->caret - 1;
          while (start && ((unsigned char)a->input[start] & 0xc0) == 0x80)
            start--;
          memmove(a->input + start, a->input + a->caret, len - a->caret + 1);
          a->caret = start;
        } else if (k == SDLK_DELETE && a->caret < len) {
          size_t end = a->caret + 1;
          while (end < len && ((unsigned char)a->input[end] & 0xc0) == 0x80)
            end++;
          memmove(a->input + a->caret, a->input + end, len - end + 1);
        }
        a->replace_text = false;
      } else if (ctrl && k == SDLK_A) {
        a->replace_text = true;
        a->caret = strlen(a->input);
      } else if (ctrl && k == SDLK_V) {
        char *value = SDL_GetClipboardText();
        if (value) {
          insert_text(a, value);
          SDL_free(value);
        }
      }
      return;
    }
    if (e->key.repeat)
      return;
    if (a->wire_end_drag) {
      commit(a, &a->drag_start);
      a->drag = -1;
    a->section_resizing=false;
      a->wire_end_drag = false;
      SDL_CaptureMouse(false);
    }
    if (a->drag >= 0) {
      if (memcmp(&a->drag_start, &a->doc, sizeof a->doc))
        checkpoint(a, &a->drag_start);
      a->drag = -1;
    a->section_resizing=false;
    }
    if (a->source >= 0 && (k == SDLK_BACKSPACE || (ctrl && k == SDLK_Z))) {
      if (a->wire_draft.points) {
        a->wire_draft.point[--a->wire_draft.points] = (EdPoint){0, 0};
        notice(a, "Last wire corner removed");
      } else
        wire_abort(a);
      return;
    }
    if (a->source >= 0)
      wire_abort(a);
    if (k == SDLK_W && !ctrl) {
      a->wire_tool = !a->wire_tool;
      a->tool = -1;
      notice(a, a->wire_tool
                    ? "Wire mode: click origin; double-click or Enter to finish"
                    : "Select / move mode");
      return;
    }
    if (k == SDLK_ESCAPE) {
      a->wire_tool = false;
      selection_finish(a, true);
      memset(a->selection, 0, sizeof a->selection);
      memset(a->wire_selection, 0, sizeof a->wire_selection);
      a->selected = a->selected_wire = -1;
      a->timing_pick = 0;
      a->tool = a->source = -1;
      a->help = false;
      return;
    }
    if (a->help) {
      a->help = false;
      return;
    }
    if (a->banding || a->group_drag)
      return;
    if (ctrl) {
      if (k == SDLK_C || k == SDLK_X) {
        design_copy(a, k == SDLK_X);
      } else if (k == SDLK_V) {
        design_paste(a);
      } else if (k == SDLK_T) {
        timing_open(a);
      } else if (k == SDLK_A) {
        for (unsigned i = 0; i < a->doc.nodes; i++)
          a->selection[i] = true;
        a->selected = a->selected_wire = a->tool = a->source = -1;
        for (unsigned w = 0; w < a->doc.wires; w++)
          a->wire_selection[w] = true;
        notice(a, "All components and wires selected");
      } else if (k == SDLK_S)
        save(a, (e->key.mod & SDL_KMOD_SHIFT) != 0);
      else if (k == SDLK_O)
        open_modal(a, 1);
      else if (k == SDLK_N)
        action(a, 0);
      else if (k == SDLK_Z)
        history(a, (e->key.mod & SDL_KMOD_SHIFT) != 0);
      else if (k == SDLK_Y)
        history(a, true);
      return;
    }
    if (a->selected >= 0 && cd_dip_positions(a->doc.node[a->selected].type) &&
        k >= SDLK_1 && k <= SDLK_8)
      dip_toggle(a, (unsigned)a->selected, (unsigned)(k - SDLK_1));
    else if (k == SDLK_TAB)
      panels(a, 2);
    else if (k == SDLK_G)
      panels(a, 0);
    else if (k == SDLK_I)
      panels(a, 1);
    else if (k == SDLK_RETURN) {
      if (a->selected >= 0 && a->doc.node[a->selected].type == CD_NET_LABEL) {
        net_label_open(a);
        return;
      }
      if(a->selected>=0 && a->doc.node[a->selected].section_box) {
        a->modal=ED_MODAL_SECTION;return;
      }
      if (a->selected >= 0 && a->doc.node[a->selected].type == CD_NOTE) {
        note_open(a);
        return;
      }
      if (a->selected >= 0 && cd_header_pins(a->doc.node[a->selected].type)) {
        header_open(a);
        return;
      }
      if (a->selected >= 0 && cd_is_transistor(a->doc.node[a->selected].type))
        bjt_open(a);
      else if (a->selected >= 0 && cd_is_diode(a->doc.node[a->selected].type))
        diode_open(a);
      else if (a->selected >= 0 &&
               (cd_is_logic(a->doc.node[a->selected].type) ||
                cd_is_flipflop(a->doc.node[a->selected].type)))
        logic_open(a);
      else
        open_rate(a);
    } else if (k == SDLK_V)
      open_clock_voltage(a);
    else if (k == SDLK_SPACE) {
      if (!e->key.repeat)
        action(a, 4);
    } else if (k == SDLK_F1)
      a->help = true;
    else if (k == SDLK_F2)
      load_defaults(a);
    else if (k == SDLK_M)
      cycle_model(a);
    else if (k == SDLK_F)
      fit(a);
    else if (k == SDLK_R)
      rotate_node(a, a->selected);
    else if (k == SDLK_X)
      mirror_node(a, 1);
    else if (k == SDLK_Y)
      mirror_node(a, 2);
    else if (k == SDLK_PERIOD)
      action(a, 5);
    else if (k == SDLK_DELETE || k == SDLK_BACKSPACE) {
      if (selection_count(a) || wire_selection_count(a))
        delete_items(a, true);
      else if (a->selected_wire >= 0)
        delete_wire(a, (unsigned)a->selected_wire);
      else if (a->selected >= 0)
        delete_items(a, false);
    } else if (k == SDLK_T)
      toggle(a, a->selected);
    else if (k == SDLK_EQUALS || k == SDLK_PLUS || k == SDLK_KP_PLUS)
      change_property(a, 1, (e->key.mod & SDL_KMOD_SHIFT) ? 10 : 1);
    else if (k == SDLK_MINUS || k == SDLK_KP_MINUS)
      change_property(a, 1, (e->key.mod & SDL_KMOD_SHIFT) ? -10 : -1);
    return;
  }
  if (a->modal && e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
      e->button.button == SDL_BUTTON_LEFT) {
    if (a->modal == 4) {
      float dx = (WIDTH - 560) / 2.0f, dy = (HEIGHT - 360) / 2.0f,
            px = e->button.x, py = e->button.y;
      for (unsigned colour = 0; colour < 8; colour++)
        if (inside(px, py, dx + 24 + 128 * (colour % 4),
                   dy + 110 + 44 * (colour / 4), 120, 32)) {
          led_choose_colour(a, colour);
          led_focus_field(a, 2);
          return;
        }
      if (inside(px, py, dx + 24, dy + 224, 144, 32)) {
        led_focus_field(a, 0);
        return;
      }
      if (inside(px, py, dx + 224, dy + 224, 144, 32)) {
        led_focus_field(a, 1);
        return;
      }
      if (inside(px, py, dx + 400, dy + 62, 56, 28)) {
        led_cycle_model(a, -1);
        return;
      }
      if (inside(px, py, dx + 464, dy + 62, 56, 28)) {
        led_cycle_model(a, 1);
        return;
      }
      if (inside(px, py, dx + 400, dy + 224, 120, 28)) {
        modal_accept(a);
        return;
      }
      if (inside(px, py, dx + 400, dy + 264, 120, 28)) {
        a->modal = 0;
        SDL_StopTextInput(a->window);
        return;
      }
      return;
    }
    float dw = modal_width(a), dx = (WIDTH - dw) / 2, dy = (HEIGHT - 240) / 2;
    if(a->modal==3 && a->selected>=0 && a->doc.node[a->selected].type==CD_POTENTIOMETER &&
       inside(e->button.x,e->button.y,dx+26,dy+148,dw-52,28)) {
        a->pot_edit=fmax(0,fmin(1,(e->button.x-dx-26)/(dw-52)));return;
    }
    float field_w = (split_value(a) || power_value(a)) ? 112 : dw - 52;
    float px = e->button.x, py = e->button.y;
    if (frequency_value(a) && inside(px, py, dx + 26, dy + 150, 88, 28)) {
      modal_accept(a);
      return;
    }
    if (frequency_value(a) && inside(px, py, dx + 128, dy + 150, 88, 28)) {
      a->modal = 0;
      SDL_StopTextInput(a->window);
      return;
    }
    if (inside(px, py, dx + 26, dy + 98, field_w, 36)) {
      size_t visible = (size_t)((field_w - 24) / 8);
      size_t offset = a->caret > visible ? a->caret - visible : 0;
      int position = (int)roundf((px - dx - 38) / 8);
      a->caret = offset + (position < 0 ? 0 : (size_t)position);
      if (a->caret > strlen(a->input))
        a->caret = strlen(a->input);
      while (a->caret && ((unsigned char)a->input[a->caret] & 0xc0) == 0x80)
        a->caret--;
      a->replace_text = false;
      a->unit_focus = false;
    }
    if (split_value(a)) {
      unsigned first = unit_first(a);
      unsigned count = unit_count(a);
      for (unsigned u = 0; u < count; u++)
        if (inside(px, py, dx + dw - 226 + 50 * u, dy + 98, 46, 36)) {
          a->value_unit = first + u;
          a->unit_focus = true;
        }
    }
    return;
  }
  if (a->modal || a->help)
    return;
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button==SDL_BUTTON_LEFT &&
      section_begin_resize(a,e->button.x,e->button.y))return;
  if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
    a->mx = e->button.x;
    a->my = e->button.y;
    click(a, a->mx, a->my, e->button.button, e->button.clicks);
  }
  if (e->type == SDL_EVENT_MOUSE_BUTTON_UP) {
    if(e->button.button==SDL_BUTTON_LEFT && a->section_resizing) {
      section_resize(a,e->button.x,e->button.y);
      if(memcmp(&a->doc,&a->drag_start,sizeof a->doc))checkpoint(a,&a->drag_start);
      a->section_resizing=false;a->drag=-1;SDL_CaptureMouse(false);return;
    }
    if (e->button.button == SDL_BUTTON_LEFT && a->panning) {
      a->panning = false;
      SDL_CaptureMouse(false);
      return;
    }
    if (e->button.button == SDL_BUTTON_LEFT && (a->banding || a->group_drag)) {
      if (a->banding)
        band_update(a, wx(a, e->button.x), wy(a, e->button.y));
      else
        group_move(a, wx(a, e->button.x), wy(a, e->button.y));
      char message_before[sizeof a->message];
      SDL_strlcpy(message_before, a->message, sizeof message_before);
      selection_finish(a, false);
      if (!strcmp(message_before, a->message))
        notice(a, "Selection ready: drag to move | Shift-click: add/remove | "
                  "Esc: clear");
      return;
    }
    if (e->button.button == SDL_BUTTON_LEFT && a->speed_drag) {
      speed_slide(a, e->button.x);
      a->speed_drag = false;
      SDL_CaptureMouse(false);
      return;
    }
    if (e->button.button == SDL_BUTTON_LEFT)
      finish_wire_drag(a);
    if (e->button.button == SDL_BUTTON_LEFT && a->drag >= 0) {
      EdNode *n = &a->doc.node[a->drag];
      bool attached = rail_tap(n->type) && drop_rail(a, (unsigned)a->drag);
      if (!attached && !n->bus_anchor && wire_end(a, (unsigned)a->drag))
        attached = drop_wire_end(a, (unsigned)a->drag);
      if (!attached)
        snap_node_position(n);
      finish_wire_routes(a);
      attach_contacts(a, (unsigned)a->drag);
      if (attached && a->doc.node[a->drag].type==CD_JUNCTION)
        merge_wire_ends(a,(unsigned)a->drag,a->doc.nodes);
      if (a->doc.wires != a->drag_start.wires ||
          a->doc.nodes != a->drag_start.nodes) {
        if (commit(a, &a->drag_start))
          notice(a, "Coincident terminals connected");
      } else if (memcmp(&a->drag_start, &a->doc, sizeof a->doc))
        checkpoint(a, &a->drag_start);
      a->drag = -1;
    a->section_resizing=false;
      a->wire_end_drag = false;
      SDL_CaptureMouse(false);
    }
  }
  if(e->type==SDL_EVENT_MOUSE_MOTION && a->section_resizing) {
    a->mx=e->motion.x;a->my=e->motion.y;section_resize(a,a->mx,a->my);return;
  }
  if (e->type == SDL_EVENT_MOUSE_MOTION && a->speed_drag) {
    speed_slide(a, e->motion.x);
    return;
  }
  if (e->type == SDL_EVENT_MOUSE_MOTION) {
    float dx = e->motion.x - a->mx, dy = e->motion.y - a->my;
    a->mx = e->motion.x;
    a->my = e->motion.y;
    if (a->banding)
      band_update(a, wx(a, a->mx), wy(a, a->my));
    else if (a->group_drag)
      group_move(a, wx(a, a->mx), wy(a, a->my));
    else if (a->panning) {
      a->pan_x += dx;
      a->pan_y += dy;
    } else if (a->drag_wire >= 0) {
      float coordinate = a->wire_drag_axis == 1 ? wx(a, a->mx) : wy(a, a->my);
      if (fabsf(coordinate - a->wire_grab) > 2 / a->zoom ||
          memcmp(&a->doc, &a->drag_start, sizeof a->doc)) {
        float desired = a->wire_drag_origin + coordinate - a->wire_grab;
        desired =
            fmaxf(-100000,
                  fminf(100000, snap_wire_axis(a, a->wire_drag_axis, desired)));
        wire_drag_move(a, desired);
      }
    } else if (a->drag >= 0 && a->doc.node[a->drag].bus_segment) {
      bus_drag_entry(a,(unsigned)a->drag,a->mx,a->my);
    } else if (a->drag >= 0) {
      a->doc.node[a->drag].x =
          fmaxf(-100000, fminf(100000, wx(a, a->mx) - a->grab_x));
      a->doc.node[a->drag].y =
          fmaxf(-100000, fminf(100000, wy(a, a->my) - a->grab_y));
    }
  }
  if (e->type == SDL_EVENT_MOUSE_WHEEL) {
    float amount =
        e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e->wheel.y : e->wheel.y;
    if (e->wheel.mouse_x < LEFT && a->palette_open) {
      a->palette_scroll =
          fmaxf(0, fminf(max_palette_scroll(a),
                         a->palette_scroll - amount * PALETTE_ROW));
      return;
    }
    if (e->wheel.mouse_x >= RIGHT && a->inspector_open) {
      a->inspector_scroll = fmaxf(
          0, fminf(max_inspector_scroll(a), a->inspector_scroll - amount * 36));
      return;
    }
  }
  if (e->type == SDL_EVENT_MOUSE_WHEEL &&
      canvas(a, e->wheel.mouse_x, e->wheel.mouse_y)) {
    float direction = e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1;
    float amount = direction * e->wheel.y;
    float x = e->wheel.mouse_x, y = e->wheel.mouse_y, vx = wx(a, x),
          vy = wy(a, y);
    a->zoom = fmaxf(.1f, fminf(8, a->zoom * powf(1.12f, amount)));
    a->pan_x = x - vx * a->zoom;
    a->pan_y = y - vy * a->zoom;
  }

  if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
    speed_finish(a, false);
    a->speed_drag = false;
    SDL_CaptureMouse(false);
    a->panning = false;
    selection_finish(a, false);
    if (a->wire_end_drag) {
      commit(a, &a->drag_start);
      a->drag = -1;
    a->section_resizing=false;
      a->wire_end_drag = false;
      SDL_CaptureMouse(false);
    }
    if (a->drag >= 0) {
      if (memcmp(&a->drag_start, &a->doc, sizeof a->doc))
        checkpoint(a, &a->drag_start);
      a->drag = -1;
    a->section_resizing=false;
    }
  }
}
/* Draw a line using component-local gate coordinates. */
static void gate_line(App *a, const EdNode *n, float x1, float y1, float x2,
                      float y2) {
  SDL_RenderLine(a->renderer, sx(a, n->x + x1), sy(a, n->y + y1),
                 sx(a, n->x + x2), sy(a, n->y + y2));
}
/* Rail symbols use 40% of their original geometry; terminals stay on the grid.
 */
static void rail_line(App *a, const EdNode *n, float x1, float y1, float x2,
                      float y2) {
  x1 = n->x + 16 + (x1 - 48) * .4f;
  x2 = n->x + 16 + (x2 - 48) * .4f;
  y1 = n->y + 12 + y1 * .4f;
  y2 = n->y + 12 + y2 * .4f;
  ed_node_point(n, &x1, &y1, false);
  ed_node_point(n, &x2, &y2, false);
  SDL_RenderLine(a->renderer, sx(a, x1), sy(a, y1), sx(a, x2), sy(a, y2));
}
/* Draw a gate outline curve in component-local coordinates. */
static void gate_curve(App *a, const EdNode *n, float x0, float y0, float cx,
                       float cy, float x1, float y1) {
  float px = x0, py = y0;
  for (unsigned i = 1; i <= 32; i++) {
    float t = (float)i / 32, u = 1 - t;
    float x = u * u * x0 + 2 * u * t * cx + t * t * x1;
    float y = u * u * y0 + 2 * u * t * cy + t * t * y1;
    gate_line(a, n, px, py, x, y);
    px = x;
    py = y;
  }
}
/* ANSI gate outlines inside the card. Existing terminals remain the circuit's
   connection points; all input rows reach the actual outline, including 8-input
   gates. */
static void draw_gate(App *a, unsigned index) {
  const EdNode *n = &a->doc.node[index];
  bool invert = n->type == CD_NOT || n->type == CD_NAND || n->type == CD_NOR ||
                n->type == CD_XNOR;
  bool or_shape = n->type == CD_OR || n->type == CD_NOR || n->type == CD_XOR ||
                  n->type == CD_XNOR;
  bool xor_shape = n->type == CD_XOR || n->type == CD_XNOR;
  unsigned signals = n->inputs - 2;
  float top = 32,
        bottom = n->type == CD_NOT ? 56 : 56 + PIN_PITCH * (float)(signals - 1);
  float cy = (top + bottom) / 2, radius = (bottom - top) / 2;
  color(a, 201, 213, 229);
  if (n->type == CD_NOT) {
    gate_line(a, n, 30, top, 72, cy);
    gate_line(a, n, 72, cy, 30, bottom);
    gate_line(a, n, 30, bottom, 30, top);
  } else if (or_shape) {
    gate_curve(a, n, 24, top, 56, top, 76, cy);
    gate_curve(a, n, 76, cy, 56, bottom, 24, bottom);
    gate_curve(a, n, 24, top, 48, cy, 24, bottom);
    if (xor_shape)
      gate_curve(a, n, 18, top, 42, cy, 18, bottom);
  } else {
    gate_line(a, n, 30, top, 50, top);
    gate_line(a, n, 30, bottom, 50, bottom);
    gate_line(a, n, 30, top, 30, bottom);
    for (unsigned i = 0; i < 32; i++) {
      float t = -1.5707963f + 3.1415926f * (float)i / 32;
      float next = -1.5707963f + 3.1415926f * (float)(i + 1) / 32;
      gate_line(a, n, 50 + 26 * cosf(t), cy + radius * sinf(t),
                50 + 26 * cosf(next), cy + radius * sinf(next));
    }
  }
  if (n->logic.schmitt_trigger) {
    /* Hysteresis loop, kept inside even the inverter's small triangle. */
    float cx = n->type == CD_NOT ? 44 : 54;
    gate_line(a, n, cx - 7, cy + 4, cx + 2, cy + 4);
    gate_line(a, n, cx + 2, cy + 4, cx + 2, cy - 4);
    gate_line(a, n, cx + 2, cy - 4, cx + 7, cy - 4);
    gate_line(a, n, cx + 7, cy - 4, cx - 2, cy - 4);
    gate_line(a, n, cx - 2, cy - 4, cx - 2, cy + 4);
    gate_line(a, n, cx - 2, cy + 4, cx - 7, cy + 4);
  }
  float tip = n->type == CD_NOT ? 72 : 76;
  if (invert) {
    for (unsigned i = 0; i < 32; i++) {
      float t = 6.2831853f * (float)i / 32,
            next = 6.2831853f * (float)(i + 1) / 32;
      gate_line(a, n, tip + 4 + 4 * cosf(t), cy + 4 * sinf(t),
                tip + 4 + 4 * cosf(next), cy + 4 * sinf(next));
    }
    tip += 8;
  }
  for (unsigned p = 0; p < signals; p++) {
    float y = 44 + PIN_PITCH * (float)p;
    float t = (y - cy) / radius;
    float edge = or_shape ? 24 + 12 * (1 - t * t) : 30;
    bool live = terminal_high(a, index, false, p);
    color(a, live ? 72 : 121, live ? 222 : 137, live ? 168 : 158);
    gate_line(a, n, 0, y, edge, y);
  }
  cd_signal_state state = cd_logic_output_state(a->runtime, index);
  if (state >= CD_UNKNOWN) {
    float xx = sx(a, n->x + 66), yy = sy(a, n->y + cy - 18);
    text(a, xx, yy, state == CD_UNKNOWN ? "X" : "Z");
  }
  bool live = terminal_high(a, index, true, 0);
  color(a, live ? 72 : 121, live ? 222 : 137, live ? 168 : 158);
  gate_line(a, n, tip, cy, 96, cy);
}
/* Draw the speed. */
static void draw_speed(App *a) {
  float x = speed_left(a), y = BOTTOM + 30;
  text(a, x, y + 8, "Target");
  float track = x + 60, centre = y + 12;
  color(a, 93, 110, 135);
  SDL_RenderLine(a->renderer, track, centre, track + 140, centre);
  for (int tick = 0; tick < 5; tick++)
    SDL_RenderLine(a->renderer, track + 35 * tick, centre - 3,
                   track + 35 * tick, centre + 3);
  float knob = track + (float)((log10(a->speed) + 1) / 2 * 140);
  fill(a, knob - 4, centre - 7, 8, 14, 72, 222, 168);
  fill(a, x + 216, y, 72, 26, a->speed_edit ? 35 : 13, a->speed_edit ? 88 : 23,
       a->speed_edit ? 100 : 33);
  border(a, x + 216, y, 72, 26, 69, a->speed_edit ? 217 : 100, 167);
  char value[32];
  snprintf(value, sizeof value, "%.2f", a->speed);
  if (a->speed_edit && a->replace_text)
    fill(a, x + 224, y + 8, 8 * strlen(a->input), 10, 48, 110, 118);
  text(a, x + 224, y + 9, a->speed_edit ? a->input : value);
  if (a->speed_edit && (SDL_GetTicks() / 500) % 2 == 0)
    fill(a, x + 224 + 8 * a->caret, y + 5, 2, 16, 110, 245, 206);
  text(a, x + 296, y + 9, "x");
  button(a, x + 320, y - 3, 48, "1x", false);
}
/* Format the measured frequency shown in the oscilloscope. */
static void scope_frequency_text(double period, char *text_value,
                                 size_t capacity) {
  double hz = period > 0 && isfinite(period) ? 1 / period : 0;
  if (!isfinite(hz) || hz <= 0) {
    snprintf(text_value, capacity, "---");
    return;
  }
  double unit = hz >= 1e6 ? 1e6 : hz >= 1e3 ? 1e3 : 1;
  snprintf(text_value, capacity, "%.4g %s", hz / unit,
           unit == 1e6   ? "MHz"
           : unit == 1e3 ? "kHz"
                         : "Hz");
}
/* Describe the oscilloscope's current capture state. */
static const char *scope_status(const cd_scope_info *i) {
  return i->held                    ? "Captured / Hold"
         : i->mode == CD_SCOPE_AUTO ? "Running"
         : i->capturing             ? "Capturing"
                                    : "Waiting";
}
/* Draw sampled waveform data in the scope plot area. */
static void scope_plot(App *a, int n, float x, float y, float w, float h,
                       bool labels) {
  cd_scope_sample samples[CD_SCOPE_SAMPLES];
  cd_scope_info info = {0};
  unsigned count =
      cd_scope_read(a->runtime, n, samples, CD_SCOPE_SAMPLES, &info);
  double lo=INFINITY,hi=-INFINITY;
  for (unsigned k = 0; k < count; k++)
    if (isfinite(samples[k].voltage)) {
      lo = fmin(lo, samples[k].voltage);
      hi = fmax(hi, samples[k].voltage);
    }
  double measured_lo=lo,measured_hi=hi;
  if(!isfinite(lo)){lo=-1;hi=1;measured_lo=measured_hi=NAN;}
  if(lo<0&&hi>0&&fabs(lo+hi)<.2*(hi-lo)){double peak=fmax(-lo,hi);lo=-peak;hi=peak;}
  if(hi-lo<.001){lo-=.5;hi+=.5;}
  double margin = (hi - lo) * .08;
  lo -= margin;
  hi += margin;
  const EdNode*node=&a->doc.node[n];
  if(node->scope_manual)ed_scope_scale_range(node->scope_volts_per_div,node->scope_centre,&lo,&hi);
  fill(a, x, y, w, h, 10, 18, 26);
  if(lo<0&&hi>0){color(a,90,110,130);float zero=y+h*hi/(hi-lo);SDL_RenderLine(a->renderer,x,zero,x+w,zero);}
  if (labels) {
    color(a, 37, 53, 66);
    for (int k = 0; k <= 4; k++) {
      float yy = y + h * k / 4;
      color(a, 37, 53, 66);
      SDL_RenderLine(a->renderer, x, yy, x + w, yy);
      char b[64];
      snprintf(b, sizeof b, "%.3g V", hi - (hi - lo) * k / 4);
      text(a, x + 4, k == 4 ? yy - 12 : yy + 2, b);
    }
    color(a, 37, 53, 66);
    for (int k = 0; k <= 10; k++)
      SDL_RenderLine(a->renderer, x + w * k / 10, y, x + w * k / 10, y + h);
    if (info.level >= lo && info.level <= hi) {
      color(a, 235, 175, 65);
      float yy = y + h * (hi - info.level) / (hi - lo);
      SDL_RenderLine(a->renderer, x, yy, x + w, yy);
    }
  }
  color(a, 75, 227, 174);
  double t0 = count ? samples[0].time : 0;
  double span = count > 1 ? samples[count - 1].time - t0 : info.span;
  if (span <= 0)
    span = .1;
  for (unsigned k = 1; k < count; k++)
    if (isfinite(samples[k - 1].voltage) && isfinite(samples[k].voltage)) {
      double v0=samples[k-1].voltage,v1=samples[k].voltage,dv=v1-v0;
      double start=0,end=1;
      if(dv==0) {if(v0<lo||v0>hi)continue;}
      else {
        double ta=(lo-v0)/dv,tb=(hi-v0)/dv;
        start=fmax(0,fmin(ta,tb));end=fmin(1,fmax(ta,tb));
        if(start>end)continue;
      }
      double tx0=(samples[k-1].time-t0)/span,tx1=(samples[k].time-t0)/span;
      float px=x+w*(tx0+start*(tx1-tx0)),qx=x+w*(tx0+end*(tx1-tx0));
      float py=y+h*fmax(0,fmin(1,(hi-(v0+start*dv))/(hi-lo)));
      float qy=y+h*fmax(0,fmin(1,(hi-(v0+end*dv))/(hi-lo)));
      SDL_RenderLine(a->renderer,px,py,qx,qy);
    }
  if (labels) {
    char b[100];
    double squares=0;unsigned valid=0;for(unsigned k=0;k<count;k++)if(isfinite(samples[k].voltage)){squares+=samples[k].voltage*samples[k].voltage;valid++;}
    snprintf(b,sizeof b,"Span %.4gs | Window RMS %.4g V | %.4g to %.4g V",span,valid?sqrt(squares/valid):NAN,measured_lo,measured_hi);
    text(a, x, y + h + 10, b);
    if (!count)
      text(a, x + 80, y + 30,
           "Waiting for capture (floating samples have gaps)");
  }
}
/* Draw the scope window. */
static void draw_scope_window(App *a) {
  bool large = a->modal == 7;
  float w = fminf(large ? 900 : 620, WIDTH - 24),
        h = large ? fminf(660, HEIGHT - 24) : fminf(380,HEIGHT-24);
  float x = (WIDTH - w) / 2, y = (HEIGHT - h) / 2;
  cd_scope_info info = {0};
  cd_scope_read(a->runtime, a->scope_node, NULL, 0, &info);
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  char b[100];
  snprintf(b, sizeof b, "SCOPE %d - %s", a->scope_node, scope_status(&info));
  text(a, x + 20, y + 24, b);
  button(a, x + w - 100, y + 20, 80, "Close", false);
  const char *modes[] = {"Auto", "Normal", "Single"};
  for (int k = 0; k < 3; k++)
    button(a, x + 20 + 100 * k, y + 56, 92, modes[k],
           info.mode == (cd_scope_mode)k);
  text(a, x + 20, y + 92, "Trigger voltage (V)");
  child_field(a, x + 20, y + 108, 160, scope_field_text(a,0), a->scope_edit&&a->scope_field==0);
  if (a->scope_edit && a->scope_field==0 && (SDL_GetTicks() / 500) % 2 == 0) {
    color(a, 240, 240, 240);
    float cx = x + 28 + 8 * strlen(a->input);
    SDL_RenderLine(a->renderer, cx, y + 113, cx, y + 130);
  }
  button(a, x + 192, y + 108, 76, "Apply", false);
  button(a, x + 282, y + 108, 130,
         info.falling ? "Falling edge" : "Rising edge", info.falling);
  button(a, x + 20, y + 158, 120, info.held ? "Resume" : "Hold", info.held);
  button(a, x + 152, y + 158, 120, "Arm / Re-arm", false);
  button(a, x + 284, y + 158, 130, large ? "Settings only" : "View trace",
         false);
  text(a, x + 20, y + 194, "Capture time span (simulated seconds)");
  const double spans[] = {1e-8, 1e-7, 1e-6, 1e-5, .0001, .001, .01, .1, 1, 10};
  for (int k = 0; k < 10; k++) {
    const char *labels[] = {"10ns", "100ns", "1us",   "10us", "100us",
                            "1ms",  "10ms",  "100ms", "1s",   "10s"};
    snprintf(b, sizeof b, "%s", labels[k]);
    button(a, x + 12 + 59 * k, y + 210, 58, b,
           fabs(info.span - spans[k]) < 1e-12);
  }
  EdNode *node=&a->doc.node[a->scope_node];
  text(a,x+20,y+246,"Vertical scale");text(a,x+204,y+246,"Volts/div");text(a,x+340,y+246,"Centre (V)");
  button(a,x+20,y+264,80,"Auto",!node->scope_manual);
  button(a,x+108,y+264,80,"Manual",node->scope_manual);
  child_field(a, x + 204, y + 264, 120, scope_field_text(a,1),a->scope_edit&&a->scope_field==1);
  child_field(a, x + 340, y + 264, 120, scope_field_text(a,2),a->scope_edit&&a->scope_field==2);
  button(a,x+480,y+264,100,"Apply scale",false);
  text(a,x+20,y+306,"Four vertical divisions. Manual scale clips out-of-range values.");
  snprintf(b, sizeof b,
           "Solver observation gap: %.3g s; values held between observations.",
           info.resolution);
  text(a, x + 20, y + 326, b);
  if (large && h>430)
    scope_plot(a, a->scope_node, x + 20, y + 356, w - 40, h - 406, true);
  else if(large)text(a,x+20,y+350,"Increase window height to view the trace.");
  text(a, x + 20, y + h - 24,
       "Space: Run/Pause. Tab: move focus. Enter in a field: apply. Esc: close.");
}
/* Draw the logic window. */
static void draw_logic_window(App *a) {
  float w = fminf(720, WIDTH - 24), h = 520, x = (WIDTH - w) / 2,
        y = (HEIGHT - h) / 2;
  EdNode *n = &a->doc.node[a->selected];
  const EdModel *candidate = logic_candidate(a);
  const cd_logic_model *m =
      a->logic_update && candidate ? &candidate->logic : &n->logic;
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 20, y + 24,
       cd_is_flipflop(n->type) ? "FLIP-FLOP DEVICE (POWER / GROUND required)"
       : n->type == CD_HCT573
           ? "OCTAL TRANSPARENT LATCH (POWER / GROUND required)"
       : n->type == CD_COUNTER19X
           ? "192-193 UP/DOWN COUNTER (POWER / GROUND required)"
       : n->type == CD_COUNTER16X
           ? "160-163 SYNCHRONOUS COUNTER (POWER / GROUND required)"
       : n->type == CD_COMPARATOR686
           ? "686/687 COMPARATOR - TWO ENABLES (POWER / GROUND required)"
       : n->type == CD_COMPARATOR684
           ? "682/684/685 MAGNITUDE COMPARATOR (POWER / GROUND required)"
       : n->type == CD_COMPARATOR688
           ? "688 EIGHT-BIT EQUALITY COMPARATOR (POWER / GROUND required)"
       : n->type == CD_COMPARATOR85
           ? "85 MAGNITUDE COMPARATOR (POWER / GROUND required)"
       : n->type == CD_DECODER42
           ? "42 BCD-TO-DECIMAL DECODER (POWER / GROUND required)"
       : n->type == CD_DECODER138
           ? "138 DECODER (POWER / GROUND required)"
       : n->type == CD_MUX2
           ? "QUAD 157 MULTIPLEXER (POWER / GROUND required)"
           : ed_standard_ic(n->type) ? "IC DEVICE (POWER / GROUND required)"
           : "GATE DEVICE - SINGLE GATE (POWER / GROUND required)");
  char b[128];
  snprintf(b, sizeof b, "Device: %.32s  [click / left-right to choose]",
           a->logic_update && candidate ? candidate->name : n->model);
  button(a, x + 20, y + 62, w - 40, b, false);
  if (cd_is_flipflop(n->type)) {
    const cd_flipflop_model *f =
        a->logic_update && candidate ? &candidate->ff : &n->ff;
    snprintf(b, sizeof b, "Part: %.24s   Manufacturer: %.28s",
             *f->part ? f->part : "Generic", f->manufacturer);
    text(a, x + 20, y + 110, b);
    snprintf(b, sizeof b, "Revision: %s   Supply: %.4g .. %.4g V", f->revision,
             f->vmin, f->vmax);
    text(a, x + 20, y + 134, b);
    snprintf(b, sizeof b, "Input LOW <= %.4g V    HIGH >= %.4g V", f->vil,
             f->vih);
    text(a, x + 20, y + 158, b);
    snprintf(b, sizeof b, "CLK-Q: %.4g ns   Preset/clear-Q: %.4g ns",
             f->clock_q_ns, f->async_ns);
    text(a, x + 20, y + 184, b);
    snprintf(b, sizeof b,
             "Setup/hold: %.4g / %.4g ns   Recovery/removal: %.4g / %.4g ns",
             f->setup_ns, f->hold_ns, f->recovery_ns, f->removal_ns);
    text(a, x + 20, y + 208, b);
    snprintf(b, sizeof b, "Minimum pulse CLK: %.4g ns   PRE/CLR: %.4g ns",
             f->clock_pulse_ns, f->async_pulse_ns);
    text(a, x + 20, y + 232, b);
    snprintf(b, sizeof b, "Preset/clear: active %s   K input: %s",
             f->async_active_low ? "LOW" : "HIGH",
             f->k_inverted ? "inverted (/K)" : "normal");
    text(a, x + 20, y + 256, b);
    text(a, x + 20, y + 280,
         "Basic D / JK: unexposed preset and clear held inactive.");
    text(a, x + 20, y + 304,
         "TI models use conservative maximum delays at 5V, 50pF.");
  } else {
    snprintf(b, sizeof b, "Part: %.24s   Manufacturer: %.28s", m->part,
             m->manufacturer);
    if(n->type==CD_NOT&&a->logic_unbuffered)snprintf(b,sizeof b,"74HCU04-style section: typical analogue approximation");
    text(a, x + 20, y + 110, b);
    snprintf(b, sizeof b, "Revision: %s   Supply: %.4g .. %.4g V", m->revision,
             m->vmin, m->vmax);
    if(n->type==CD_NOT&&a->logic_unbuffered)snprintf(b,sizeof b,"Supply: 2 .. 6 V; finite output drive, input capacitance 3.5 pF");
    text(a, x + 20, y + 134, b);
    snprintf(b, sizeof b,
             m->thresholds_relative
                 ? "Input LOW <= %.4g x VCC    HIGH >= %.4g x VCC"
                 : "Input LOW <= %.4g V    HIGH >= %.4g V (relative to ground)",
             m->vil, m->vih);
    if(n->type==CD_LM319)snprintf(b,sizeof b,"Analogue inputs; external pull-ups; 5V response estimated.");
    if(n->type==CD_NOT&&a->logic_unbuffered)snprintf(b,sizeof b,"Continuous transfer curve; Schmitt mode unavailable while enabled.");
    text(a, x + 20, y + 158, b);
    text(a, x + 20, y + 184,
         n->type==CD_NOT&&a->logic_unbuffered?"Response comes from analogue dynamics and external loading.":
         "Path     LOW->HIGH typ/max ns     HIGH->LOW typ/max ns");
    for (unsigned k = 0;
         k <
         (n->type==CD_NOT&&a->logic_unbuffered?0:n->type==CD_LM319?2:n->type==CD_LATCH259?4:ed_standard_ic(n->type) ? 3 : n->type == CD_COMPARATOR686 ? 6 : n->type == CD_COUNTER19X ? 5 : n->type == CD_COMPARATOR688 ? 3 : (n->type == CD_COMPARATOR85 || n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || (n->type == CD_COUNTER16X || n->type == CD_COUNTER19X)) ? 4 : (n->type == CD_MUX2 || n->type == CD_HCT573)
              ? (n->type == CD_HCT573 ? 3 : 4)
              : (a->logic_update && candidate ? candidate->inputs : n->inputs) -
                    2);
         k++) {
      if(n->type==CD_COUNTER19X) {
        const char *names[]={"CLK>Q","LOAD>Q","CLR>Q","UP>/CO","DOWN>/BO"};unsigned path=k==1?6:k==2?7:k==4?1:0;
        double rise=k==3?m->counter_rco_ns[0]:k==4?m->counter_borrow_ns[0]:m->tplh_ns[path];
        double fall=k==3?m->counter_rco_ns[1]:k==4?m->counter_borrow_ns[1]:m->tphl_ns[path];
        double rm=k==3?m->counter_rco_max_ns[0]:k==4?m->counter_borrow_max_ns[0]:m->tplh_max_ns[path];
        double fm=k==3?m->counter_rco_max_ns[1]:k==4?m->counter_borrow_max_ns[1]:m->tphl_max_ns[path];
        if(rise<0)rise=m->tplh_ns[path];
        if(fall<0)fall=m->tphl_ns[path];
        char rmax[24],fmax[24];
        if(rm<0)strcpy(rmax,"unspecified");else snprintf(rmax,sizeof rmax,"%.4g",rm);
        if(fm<0)strcpy(fmax,"unspecified");else snprintf(fmax,sizeof fmax,"%.4g",fm);
        if(k==2)snprintf(b,sizeof b,"%-11s --                       %.4g / %s",names[k],fall,fmax);
        else snprintf(b,sizeof b,"%-11s %.4g / %-11s      %.4g / %s",names[k],rise,rmax,fall,fmax);
        text(a,x+20,y+206+18*k,b);continue;
      }
      if (n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688) {
        const char *names684[]={"P -> /EQ","Q -> /EQ","P -> /GT","Q -> /GT","G1 -> /EQ","G2 -> /GT"};
        const char *names688[]={"P -> /EQ","Q -> /EQ","/G -> /EQ"};
        unsigned path=n->type==CD_COMPARATOR686?(k<4?(k%2)*8:k+12):n->type==CD_COMPARATOR684?(k%2)*8:k*8;
        unsigned output=n->type==CD_COMPARATOR686?(k<4?k/2:k-4):n->type==CD_COMPARATOR684?k/2:0;
        double rise=lc684_delay(m,path,output,true,false), fall=lc684_delay(m,path,output,false,false);
        double rm=lc684_delay(m,path,output,true,true), fm=lc684_delay(m,path,output,false,true);
        char rise_max[24],fall_max[24];
        if(rm<0)strcpy(rise_max,"unspecified");else snprintf(rise_max,sizeof rise_max,"%.4g",rm);
        if(fm<0)strcpy(fall_max,"unspecified");else snprintf(fall_max,sizeof fall_max,"%.4g",fm);
        snprintf(b,sizeof b,"%-11s %.4g / %-11s      %.4g / %s",(n->type==CD_COMPARATOR684 || n->type==CD_COMPARATOR686)?names684[k]:names688[k],rise,rise_max,fall,fall_max);
        text(a,x+20,y+206+20*k,b);continue;
      }
      if (n->type == CD_COUNTER16X) {
        const char *names[]={"CLK>Q","CLK>RCO","ENT>RCO","CLR>Q"};
        unsigned path=k==2?7:k==3?8:0;
        double rise=k==1&&m->counter_rco_ns[0]>=0?m->counter_rco_ns[0]:m->tplh_ns[path];
        double fall=k==1&&m->counter_rco_ns[1]>=0?m->counter_rco_ns[1]:m->tphl_ns[path];
        double rm=k==1&&m->counter_rco_max_ns[0]>=0?m->counter_rco_max_ns[0]:m->tplh_max_ns[path];
        double fm=k==1&&m->counter_rco_max_ns[1]>=0?m->counter_rco_max_ns[1]:m->tphl_max_ns[path];
        if(k==3)snprintf(b,sizeof b,"%-11s --                       %.4g / %.4g",names[k],fall,fm);
        else snprintf(b,sizeof b,"%-11s %.4g / %.4g                 %.4g / %.4g",names[k],rise,rm,fall,fm);
        text(a,x+20,y+206+20*k,b);continue;
      }
      if (n->type == CD_COMPARATOR85) {
        const char *names[] = {"DATA>GT/LT", "DATA>EQ", "CAS>GT/LT", "CAS>EQ"};
        unsigned path = k < 2 ? 0 : 8;
        double typ = m->compare_typ_ns[k] >= 0 ? m->compare_typ_ns[k] : m->tplh_ns[path];
        double max = m->compare_max_ns[k] >= 0 ? m->compare_max_ns[k] : m->tplh_max_ns[path];
        char maximum[24];
        if (max < 0) strcpy(maximum,"unspecified"); else snprintf(maximum,sizeof maximum,"%.4g",max);
        snprintf(b,sizeof b,"%-11s %.4g / %-11s      %.4g / %s",names[k],typ,maximum,typ,maximum);
        text(a,x+20,y+206+20*k,b);
        continue;
      }
      if(extended_function(n->type)&&n->type!=CD_DECODER139&&n->type!=CD_TRANSCEIVER245){
        unsigned path=k;const char*label="";double rise,fall,rm,fm;
        if(n->type==CD_LATCH259){path=k==0?0:k==1?3:k==2?4:5;label=k==0?"ADDR>Q":k==1?"D>Q":k==2?"/G>Q":"/CLR>Q";}
        else if(n->type==CD_ADDER283){path=k?8:0;label=k==0?"A/B>SUM":k==1?"C0>SUM":"A/B>C4";}
        else if(n->type==CD_LM319){path=2*k;label=k?"CH2 (5V)":"CH1 (5V)";}
        else {path=k==0?0:n->type==CD_DRIVER75159?2:k+7;label=k==0?"DATA>Y":k==1?"EN1>Y":"EN2>Y";}
        rise=m->tplh_ns[path];fall=m->tphl_ns[path];rm=m->tplh_max_ns[path];fm=m->tphl_max_ns[path];
        if(n->type==CD_ADDER283&&k==2){rise=m->compare_typ_ns[0];fall=m->compare_typ_ns[2];rm=m->compare_max_ns[0];fm=m->compare_max_ns[2];}
        snprintf(b,sizeof b,"%-12s %.4g / %.4g          %.4g / %.4g",label,rise,rm,fall,fm);text(a,x+20,y+206+20*k,b);continue;
      }
      unsigned path = n->type == CD_HCT573 ? (k == 0 ? 0 : k + 7)
                      : n->type == CD_MUX2 ? (k < 2 ? k : k + 6)
                                           : k;
      char am[24], bm[24];
      if (m->tplh_max_ns[path] < 0)
        strcpy(am, "unspecified");
      else
        snprintf(am, sizeof am, "%.4g", m->tplh_max_ns[path]);
      if (m->tphl_max_ns[path] < 0)
        strcpy(bm, "unspecified");
      else
        snprintf(bm, sizeof bm, "%.4g", m->tphl_max_ns[path]);
      char path_name[8];
      if (n->type == CD_DECODER42) {
        snprintf(path_name, sizeof path_name, "%s", (const char *[]) {"A0","A1","A2","A3"}[k]);
      } else if (n->type == CD_DECODER138) {
        const char *names[] = {"A", "B", "C", "/G2A", "/G2B", "G1"};
        snprintf(path_name, sizeof path_name, "%s", names[k]);
      } else if (n->type == CD_HCT573)
        snprintf(path_name, sizeof path_name, "%s",
                 k == 0   ? "D"
                 : k == 1 ? "LE"
                          : "/OE");
      else if (n->type == CD_MUX2)
        snprintf(path_name, sizeof path_name, "%s",
                 k == 0   ? "1I0"
                 : k == 1 ? "1I1"
                 : k == 2 ? "S"
                          : "/E");
      else
        snprintf(path_name, sizeof path_name, "%c", 'A' + k);
      snprintf(b, sizeof b, "%s -> %s   %.4g / %-11s      %.4g / %s", path_name,
               n->type == CD_HCT573 ? "Q" : "Y", m->tplh_ns[path], am,
               m->tphl_ns[path], bm);
      text(a, x + 20, y + 206 + 20 * k, b);
    }
  }
  if(n->type==CD_COMPARATOR684 || n->type==CD_COMPARATOR686) {
    if(m->q_pullup_ohms>0)snprintf(b,sizeof b,"%s; Q input pull-ups: %.5g ohm",m->open_collector?"Open collector (pull-ups needed)":"Totem-pole outputs",m->q_pullup_ohms);
    else snprintf(b,sizeof b,"%s; no internal Q pull-ups",m->open_collector?"Open collector (pull-ups needed)":"Totem-pole outputs");
    text(a,x+20,y+(n->type==CD_COMPARATOR686?364:326),b);
  }
  if(n->type==CD_COMPARATOR684 || n->type==CD_COMPARATOR686 || n->type==CD_COMPARATOR688)
    text(a,x+20,y+(n->type==CD_COMPARATOR686?342:304),"P / Q equality rows show bit 0; other pin paths use config.");
  if(n->type==CD_COUNTER19X) {
    snprintf(b,sizeof b,"%s: rising UP/DOWN; opposite clock must stay HIGH",m->counter_bcd?"BCD 0..9":"Binary 0..15");
    text(a,x+20,y+304,b);
    snprintf(b,sizeof b,"Data setup %.4g ns / hold %.4g ns; pulse %.4g ns",m->counter_setup_ns,m->counter_hold_ns,m->counter_pulse_ns);
    text(a,x+20,y+326,b);
    snprintf(b,sizeof b,"CLR recovery %.4g ns; /LOAD recovery %.4g ns",m->counter_recovery_ns,m->counter_load_recovery_ns);
    text(a,x+20,y+348,b);
  }
  if(n->type==CD_COUNTER16X) {
    snprintf(b,sizeof b,"%s; %s clear; rising-edge load/count",m->counter_bcd?"BCD 0..9":"Binary 0..15",m->counter_sync_clear?"synchronous":"asynchronous");
    text(a,x+20,y+304,b);
    snprintf(b,sizeof b,"Setup %.4g ns  Hold %.4g ns  Clock pulse %.4g ns",m->counter_setup_ns,m->counter_hold_ns,m->counter_pulse_ns);
    text(a,x+20,y+326,b);
    snprintf(b,sizeof b,"Clear pulse %.4g ns  Clear release %.4g ns",m->counter_clear_pulse_ns,m->counter_recovery_ns);
    text(a,x+20,y+348,b);
  }
  if (n->type == CD_HCT573) {
    snprintf(b, sizeof b,
             "Setup %.4g  Hold %.4g  LE high %.4g  Disable %.4g ns",
             m->latch_setup_ns, m->latch_hold_ns, m->latch_pulse_ns,
             m->latch_disable_ns);
    text(a, x + 20, y + 284, b);
    text(a, x + 20, y + 308,
         "D rows apply to all eight channels. /OE HIGH = high impedance.");
  }
  if (n->type == CD_MUX2)
    text(a, x + 20, y + 304,
         "Data rows: channel 1. S and /E control all four channels.");
  if (is_logic_gate(n->type)) {
    const char *name =
        a->logic_update && candidate ? candidate->name : n->model;
    bool adjustable = ed_variable(n->type) && !strcmp(name, "generic");
    if(n->type==CD_NOT)button(a,x+352,y+h-118,300,
        a->logic_unbuffered?"[x] Analogue / unbuffered":"[ ] Analogue / unbuffered",a->logic_unbuffered);
    if (cd_schmitt_supported(n->type)) {
      button(a, x + 352, y + h - 154, 300,
             a->logic_schmitt ? "[x] Schmitt-trigger inputs" : "[ ] Schmitt-trigger inputs",
             a->logic_schmitt);
      text(a, x + 20, y + h - 86,
           a->logic_unbuffered?"74HCU04 analogue fit (2-6 V).":"Schmitt holds inputs between thresholds.");
    }
    text(a, x + 20, y + h - 144,
         adjustable ? "Signal inputs (2-8)" : "Signal inputs (fixed)");
    if (adjustable) {
      button(a, x + 196, y + h - 154, 36, "-", false);
      snprintf(b, sizeof b, "%u", a->logic_inputs);
      text(a, x + 252, y + h - 144, b);
      button(a, x + 284, y + h - 154, 36, "+", false);
    } else {
      snprintf(b, sizeof b, "%u",
               a->logic_update && candidate ? candidate->inputs - 2
                                            : ed_visible_inputs(n));
      text(a, x + 252, y + h - 144, b);
    }
  }
  if (extended_function(n->type) || is_logic_gate(n->type) || n->type == CD_DECODER138 || n->type == CD_DECODER42 || n->type == CD_COMPARATOR85 || n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688)
    button(a, x + 474, y + h - 86, 180, "Logic table...", false);
  button(a, x + 20, y + h - 48, 120, "Apply", false);
  button(a, x + 152, y + h - 48, 120, "Cancel", false);
  button(a, x + 284, y + h - 48, 180, "Update from config", false);
  char power[48], ground[48];
  ed_rail_name(&a->doc, n->power_id, power, sizeof power);
  ed_rail_name(&a->doc, n->ground_id, ground, sizeof ground);
  snprintf(b, sizeof b, "Power: %.30s   Ground: %.30s",
           n->rail_managed ? power : "Explicit wires",
           n->rail_managed ? ground : "Explicit wires");
  text(a, x + 20, y + h - (n->type==CD_NOT?190:116), b);
  button(a, x + 474, y + h - 48, 180, "Power rails...", false);
  text(a, x + 20, y + h - 16,
       cd_is_flipflop(n->type)
           ? "Timing violations stop at the device. Apply resets simulation."
           : "Typical timing; inertial pulse filtering. Apply resets "
             "simulation.");
}
/* Draw the rail delete warning. */
static void draw_rail_delete_warning(App *a) {
  float w=fminf(640,WIDTH-24),h=248,x=(WIDTH-w)/2,y=(HEIGHT-h)/2;
  fill(a,x,y,w,h,27,40,55);border(a,x,y,w,h,69,192,167);
  char line[160];
  if(a->rail_delete_rails==1)
    snprintf(line,sizeof line,"Delete rail \"%.48s\"?",a->rail_delete_name);
  else snprintf(line,sizeof line,"Delete %u POWER/GROUND rails?",a->rail_delete_rails);
  text(a,x+20,y+24,line);
  snprintf(line,sizeof line,"Used by %u component(s) and %u link(s).",
           a->rail_delete_components,a->rail_delete_links);
  text(a,x+20,y+64,line);
  snprintf(line,sizeof line,"Directly attached wires: %u",a->rail_delete_wires);
  text(a,x+20,y+88,line);
  text(a,x+20,y+120,"Delete anyway? Affected rail assignments will be missing.");
  text(a,x+20,y+144,"Undo can restore the deletion.");
  button(a,x+20,y+176,120,"Delete",!a->rail_delete_cancel);
  button(a,x+w-140,y+176,120,"Cancel",a->rail_delete_cancel);
  text(a,x+20,y+224,"Tab: choose   Enter: selected button   Esc: cancel");
}

/* Draw the rail window. */
static void draw_rail_window(App *a) {
  EdNode *n = &a->doc.node[a->selected];
  float w = fminf(640, WIDTH - 24), h = 320, x = (WIDTH - w) / 2,
        y = (HEIGHT - h) / 2;
  fill(a, x, y, w, h, 27, 40, 55);
  border(a, x, y, w, h, 69, 192, 167);
  text(a, x + 20, y + 24,
       n->rail_id ? "DEFINE POWER RAIL" : "POWER / GROUND RAILS");
  char b[128], name[48];
  if (n->rail_id) {
    text(a, x + 20, y + 52, "Rail label (letters, digits, + - _ .)");
    child_field(a, x + 20, y + 68, w - 40, a->rail_text[0], a->rail_field == 0);
    text(a, x + 20, y + 108,
         n->type == CD_POWER_MARKER ? "Voltage comes from the attached wire" : n->type == CD_PWR ? "Voltage (-20 to +20 V)"
                           : "Ground reference: 0 V");
    if (n->type == CD_PWR) {
      child_field(a, x + 20, y + 124, w - 40, a->rail_text[1], a->rail_field == 1);
      button(a, x + 20, y + 164, w - 40,
             a->rail_external ? "Externally fed net (voltage above is nominal)"
                              : "Ideal voltage source [click to change]",
             a->rail_external);
    }
    if(cd_is_marker(n->type))text(a,x+20,y+164,"Connect its pin to the rail. This marker is not a source.");
    if ((SDL_GetTicks() / 500) % 2 == 0) {
      float yy = y + (a->rail_field ? 124 : 68),
            cx = x + 29 + 8 * strlen(a->rail_text[a->rail_field]);
      color(a, 240, 240, 240);
      SDL_RenderLine(a->renderer, cx, yy + 5, cx, yy + 22);
    }
  } else {
    ed_rail_name(&a->doc, a->rail_power, name, sizeof name);
    const EdNode *source = ed_rail_find(&a->doc, a->rail_power);
    if(source && source->type==CD_POWER_MARKER)
      snprintf(b,sizeof b,"Power: %.35s (wire voltage) [click to choose]",name);
    else if (source)
      snprintf(b, sizeof b, "Power: %.35s (%+.4g V) [click to choose]", name,
               source->supply);
    else
      snprintf(b, sizeof b, "Power: %.47s [click to choose]", name);
    if (n->type != CD_GROUND_TAP)
      button(a, x + 20, y + 68, w - 40, b, false);
    ed_rail_name(&a->doc, a->rail_ground, name, sizeof name);
    snprintf(b, sizeof b, "Ground: %.47s [click to choose]", name);
    if (n->type != CD_SUPPLY_TAP)
      button(a, x + 20, y + 124, w - 40, b, false);
    text(a, x + 20, y + 172,
         "Selections are electrical connections; no supply wires needed.");
  }
  button(a, x + 20, y + 204, 120, "Apply", false);
  button(a, x + 152, y + 204, 120, "Cancel", false);
  if (!n->rail_id)
    button(a, x + 284, y + 204, 120, "Automatic", false);
  else
    button(a, x + 284, y + 204, 300,
           a->rail_default ? "[x] Default rail" : "[ ] Default rail",
           a->rail_default);
  if (n->type == CD_NE555)
    text(a, x + 20, y + 236,
         "TI NE555: external R/C timing; M cycles config models.");
  if (n->type == CD_CLOCK)
    button(a, x + 416, y + 204, 180, "Frequency...", false);
  text(a, x + 20, y + 254,
       "Enter applies. Esc cancels. P opens rail properties.");
  snprintf(b, sizeof b, "%.72s", a->message);
  text(a, x + 20, y + 282, b);
}
/* Render meter geometry on the canvas, avoiding rotated texture pixel offsets.
   Wires, terminal squares and leads all start from the same pin() coordinates.
 */
static void draw_meter_geometry(App *a, unsigned i, bool selected) {
  float ax, ay, bx, by;
  pin(a, i, false, 0, &ax, &ay);
  pin(a, i, true, 0, &bx, &by);
  float cx = (ax + bx) / 2, cy = (ay + by) / 2;
  float length = hypotf(bx - ax, by - ay);
  if (length <= 0)
    return;
  float dx = (bx - ax) / length, dy = (by - ay) / length;
  float radius = 14 * a->zoom;
  color(a, 201, 213, 229);
  SDL_RenderLine(a->renderer, ax, ay, cx - dx * radius, cy - dy * radius);
  SDL_RenderLine(a->renderer, cx + dx * radius, cy + dy * radius, bx, by);
  color(a, selected ? 73 : 201, selected ? 217 : 213, selected ? 192 : 229);
  for (unsigned segment = 0; segment < 48; segment++) {
    float angle = segment * 6.2831853f / 48,
          next = (segment + 1) * 6.2831853f / 48;
    SDL_RenderLine(a->renderer, cx + radius * cosf(angle),
                   cy + radius * sinf(angle), cx + radius * cosf(next),
                   cy + radius * sinf(next));
  }
  for (unsigned side = 0; side < 2; side++) {
    bool high = terminal_high(a, i, side != 0, 0);
    bool unknown = cd_terminal_state(a->runtime, i, side != 0, 0) == CD_UNKNOWN;
    fill(a, (side ? bx : ax) - 4, (side ? by : ay) - 4, 8, 8,
         unknown ? 235
         : high  ? 72
                 : 121,
         unknown ? 180
         : high  ? 222
                 : 137,
         unknown ? 65
         : high  ? 168
                 : 158);
  }
}
/* Draw a line in the diode symbol's local coordinates. */
static void diode_line(App *a, const EdNode *n, float x1, float y1, float x2,
                       float y2) {
  x1 += n->x;
  y1 += n->y;
  x2 += n->x;
  y2 += n->y;
  ed_node_point(n, &x1, &y1, false);
  ed_node_point(n, &x2, &y2, false);
  SDL_RenderLine(a->renderer, sx(a, x1), sy(a, y1), sx(a, x2), sy(a, y2));
}
/* Draw passive outlines after label texture rotation. Their leads share the
   exact canvas transform used by wire endpoints, including fractional DPI. */
static void passive_rect(App *a, const EdNode *n, float x, float y, float w,
                         float h, bool solid) {
  if (solid) {
    SDL_Vertex v[4];
    const float px[] = {x, x + w, x + w, x}, py[] = {y, y, y + h, y + h};
    Uint8 red, green, blue, alpha;
    SDL_GetRenderDrawColor(a->renderer, &red, &green, &blue, &alpha);
    for (unsigned k = 0; k < 4; k++) {
      float xx = n->x + px[k], yy = n->y + py[k];
      ed_node_point(n, &xx, &yy, false);
      v[k] = (SDL_Vertex){
          {sx(a, xx), sy(a, yy)},
          {red / 255.f, green / 255.f, blue / 255.f, alpha / 255.f},
          {0, 0}};
    }
    const int index[] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(a->renderer, NULL, v, 4, index, 6);
  } else {
    diode_line(a, n, x, y, x + w, y);
    diode_line(a, n, x + w, y, x + w, y + h);
    diode_line(a, n, x + w, y + h, x, y + h);
    diode_line(a, n, x, y + h, x, y);
  }
}
/* Draw the passive geometry. */
static void draw_passive_geometry(App *a, unsigned i, bool selected) {
  const EdNode *n = &a->doc.node[i];
  if (n->type == CD_LED2) {
    float ax, ay, bx, by;
    pin(a, i, false, 0, &ax, &ay);
    pin(a, i, true, 0, &bx, &by);
    float cx = (ax + bx) / 2, cy = (ay + by) / 2;
    float radius = 14 * a->zoom;
    float dim = .06f + .94f * sqrtf((float)cd_led_brightness(a->runtime, i));
    unsigned c = (unsigned)n->rate % 8;
    color(a, (int)(led_rgb[c][0] * dim), (int)(led_rgb[c][1] * dim),
          (int)(led_rgb[c][2] * dim));
    for (int row = -(int)ceilf(radius); row <= (int)ceilf(radius); row++) {
      float half = sqrtf(fmaxf(0, radius * radius - row * row));
      SDL_RenderLine(a->renderer, cx - half, cy + row, cx + half, cy + row);
    }
    draw_meter_geometry(a, i,
                        selected); /* Common leads, circle and contacts. */
    return;
  }
  color(a, 201, 213, 229);
  if (n->type == CD_INDUCTOR) {
    diode_line(a, n, 0, 44, 28, 44);
    diode_line(a, n, 84, 44, 112, 44);
    for (unsigned coil = 0; coil < 4; coil++)
      for (unsigned seg = 0; seg < 12; seg++) {
        float a0 = 3.14159265f * (1 - (float)seg / 12),
              a1 = 3.14159265f * (1 - (float)(seg + 1) / 12),
              cx = 35 + 14 * coil;
        diode_line(a, n, cx + 7 * cosf(a0), 44 - 7 * sinf(a0),
                   cx + 7 * cosf(a1), 44 - 7 * sinf(a1));
      }
  } else if (cd_is_resistor(n->type)) {
    diode_line(a, n, 0, 44, 20, 44);
    diode_line(a, n, 92, 44, 112, 44);
    color(a, selected ? 73 : 201, selected ? 217 : 213, selected ? 192 : 229);
    passive_rect(a, n, 20, 30, 72, 28, false);
  } else {
    color(a, selected ? 73 : 201, selected ? 217 : 213, selected ? 192 : 229);
    if (n->type == CD_CAPACITOR_POL) {
      diode_line(a, n, 0, 44, 48, 44);
      diode_line(a, n, 64, 44, 112, 44);
      passive_rect(a, n, 48, 32, 4, 24, false);
      passive_rect(a, n, 60, 32, 4, 24, true);
      diode_line(a, n, 32, 29, 40, 29);
      diode_line(a, n, 36, 25, 36, 33);
    } else {
      diode_line(a, n, 0, 44, 50, 44);
      diode_line(a, n, 62, 44, 112, 44);
      diode_line(a, n, 50, 32, 50, 56);
      diode_line(a, n, 62, 32, 62, 56);
    }
  }
  for (unsigned side = 0; side < 2; side++) {
    float x, y;
    pin(a, i, side != 0, 0, &x, &y);
    bool high = terminal_high(a, i, side != 0, 0);
    bool unknown = cd_terminal_state(a->runtime, i, side != 0, 0) == CD_UNKNOWN;
    fill(a, x - 4, y - 4, 8, 8,
         unknown ? 235
         : high  ? 72
                 : 121,
         unknown ? 180
         : high  ? 222
                 : 137,
         unknown ? 65
         : high  ? 168
                 : 158);
  }
}
/* Draw the rail geometry. */
static void draw_rail_geometry(App *a, unsigned i) {
  const EdNode *n = &a->doc.node[i];
  bool supply = n->type == CD_SUPPLY_TAP;
  color(a, supply ? 220 : 80, supply ? 75 : 145, supply ? 75 : 225);
  if (supply) {
    rail_line(a, n, 48, 80, 48, 28);
    rail_line(a, n, 32, 46, 48, 28);
    rail_line(a, n, 48, 28, 64, 46);
  } else {
    rail_line(a, n, 48, 0, 48, 28);
    rail_line(a, n, 24, 28, 72, 28);
    rail_line(a, n, 32, 40, 64, 40);
    rail_line(a, n, 42, 52, 54, 52);
  }
  float yy = supply ? 80 : 0;
  for (unsigned k = 0; k < 24; k++) {
    float t = 6.2831853f * k / 24, q = 6.2831853f * (k + 1) / 24;
    rail_line(a, n, 48 + 5 * cosf(t), yy + 5 * sinf(t), 48 + 5 * cosf(q),
              yy + 5 * sinf(q));
  }
}
/* Draw the diode geometry. */
static void draw_diode_geometry(App *a, unsigned i, bool selected) {
  const EdNode *n = &a->doc.node[i];
  color(a, selected ? 73 : 201, selected ? 217 : 213, selected ? 192 : 229);
  diode_line(a, n, 0, 44, 36, 44);
  diode_line(a, n, 36, 30, 36, 58);
  diode_line(a, n, 36, 30, 68, 44);
  diode_line(a, n, 36, 58, 68, 44);
  diode_line(a, n, 68, 30, 68, 58);
  diode_line(a, n, 68, 44, 112, 44);
  if (n->type == CD_ZENER) {
    diode_line(a, n, 68, 30, 60, 24);
    diode_line(a, n, 68, 58, 76, 64);
  }
  if (n->type == CD_SCHOTTKY) {
    diode_line(a, n, 68, 30, 76, 30);
    diode_line(a, n, 76, 30, 76, 36);
    diode_line(a, n, 68, 58, 60, 58);
    diode_line(a, n, 60, 58, 60, 52);
  }
  for (unsigned side = 0; side < 2; side++) {
    float x, y;
    pin(a, i, side != 0, 0, &x, &y);
    bool high = terminal_high(a, i, side != 0, 0);
    fill(a, x - 4, y - 4, 8, 8, high ? 72 : 121, high ? 222 : 137,
         high ? 168 : 158);
  }
}
/* Draw the transistor geometry. */
static void draw_transistor_geometry(App *a, unsigned i, bool selected) {
  const EdNode *n = &a->doc.node[i];
  color(a, selected ? 73 : 201, selected ? 217 : 213, selected ? 192 : 229);
  diode_line(a, n, 0, 60, 34, 60);
  diode_line(a, n, 33, 46, 33, 74);
  diode_line(a, n, 34, 46, 34, 74);
  diode_line(a, n, 34, 50, 64, 44);
  diode_line(a, n, 64, 44, 80, 44);
  diode_line(a, n, 34, 70, 64, 76);
  diode_line(a, n, 64, 76, 80, 76);
  const EdPoint arrow[3] = {
      {cd_is_pnp(n->type) ? 42 : 60, cd_is_pnp(n->type) ? 71.6f : 75.2f},
      {52, 68},
      {50, 78}};
  SDL_Vertex triangle[3];
  SDL_FColor tint =
      selected ? (SDL_FColor){73 / 255.f, 217 / 255.f, 192 / 255.f, 1}
               : (SDL_FColor){201 / 255.f, 213 / 255.f, 229 / 255.f, 1};
  for (unsigned k = 0; k < 3; k++) {
    float x = n->x + arrow[k].x, y = n->y + arrow[k].y;
    ed_node_point(n, &x, &y, false);
    triangle[k] = (SDL_Vertex){{sx(a, x), sy(a, y)}, tint, {0, 0}};
  }
  SDL_RenderGeometry(a->renderer, NULL, triangle, 3, NULL, 0);
  for (unsigned seg = 0; seg < 48; seg++) {
    float a0 = 6.2831853f * seg / 48, a1 = 6.2831853f * (seg + 1) / 48;
    diode_line(a, n, 48 + 20 * cosf(a0), 60 + 20 * sinf(a0), 48 + 20 * cosf(a1),
               60 + 20 * sinf(a1));
  }
  for (unsigned side = 0; side < 2; side++)
    for (unsigned pinno = 0; pinno < (side ? 2u : 1u); pinno++) {
      float x, y;
      pin(a, i, side != 0, pinno, &x, &y);
      bool high = terminal_high(a, i, side != 0, pinno);
      fill(a, x - 4, y - 4, 8, 8, high ? 72 : 121, high ? 222 : 137,
           high ? 168 : 158);
    }
}
/* Draw the open arrow. */
static void draw_open_arrow(App *a, unsigned end) {
  float x = sx(a, a->doc.node[end].x), y = sy(a, a->doc.node[end].y), dx = 1,
        dy = 0;
  for (unsigned w = 0; w < a->doc.wires; w++) {
    const EdWire *wire = &a->doc.wire[w];
    if (wire->source != end && wire->target != end)
      continue;
    float ax, ay, bx, by, px[ED_WIRE_VERTICES], py[ED_WIRE_VERTICES];
    pin(a, wire->source, !(wire->flags & 1), wire->output, &ax, &ay);
    pin(a, wire->target, (wire->flags & 2) != 0, wire->input, &bx, &by);
    unsigned count = wire_points(a, ax, ay, bx, by, wire, px, py);
    for (unsigned k = 1; k < count; k++) {
      unsigned at = wire->source == end ? k : count - 1 - k;
      float distance = hypotf(x - px[at], y - py[at]);
      if (distance > .01f) {
        dx = (x - px[at]) / distance;
        dy = (y - py[at]) / distance;
        break;
      }
    }
    break;
  }
  SDL_BlendMode previous;
  SDL_GetRenderDrawBlendMode(a->renderer, &previous);
  SDL_SetRenderDrawBlendMode(a->renderer, SDL_BLENDMODE_BLEND);
  for (int glow = 3; glow >= 0; glow--) {
    SDL_SetRenderDrawColor(a->renderer, 255, 193, 75, glow ? 35 : 255);
    for (int shift = -glow; shift <= glow; shift++) {
      float xx = x - dy * shift, yy = y + dx * shift;
      SDL_RenderLine(a->renderer, xx + dx * 6, yy + dy * 6, xx + dx * 18,
                     yy + dy * 18);
      SDL_RenderLine(a->renderer, xx + dx * 6, yy + dy * 6,
                     xx + dx * 11 - dy * 4, yy + dy * 11 + dx * 4);
      SDL_RenderLine(a->renderer, xx + dx * 6, yy + dy * 6,
                     xx + dx * 11 + dy * 4, yy + dy * 11 - dx * 4);
    }
  }
  SDL_SetRenderDrawBlendMode(a->renderer, previous);
}
/* Draw the snap grid. */
static void draw_snap_grid(App *a) {
  if (!a->show_grid)
    return;
  SDL_FPoint minor[2048], major[2048];
  int small = 0, big = 0;
  int firstx = (int)floorf(wx(a, LEFT) / 8),
      lastx = (int)ceilf(wx(a, RIGHT) / 8);
  int firsty = (int)floorf((wy(a, TOP) - 12) / 8),
      lasty = (int)ceilf((wy(a, BOTTOM) - 12) / 8);
  for (int ix = firstx; ix <= lastx; ix++)
    for (int iy = firsty; iy <= lasty; iy++) {
      float x = sx(a, ix * 8.f), y = sy(a, iy * 8.f + 12);
      if (ix % 2 == 0 && iy % 2 == 0) {
        major[big++] = (SDL_FPoint){x - .5f, y - .5f};
        major[big++] = (SDL_FPoint){x + .5f, y - .5f};
        major[big++] = (SDL_FPoint){x - .5f, y + .5f};
        major[big++] = (SDL_FPoint){x + .5f, y + .5f};
        if (big == 2048) {
          color(a, 32, 52, 84);
          SDL_RenderPoints(a->renderer, major, big);
          big = 0;
        }
      } else if (a->zoom >= .5f) {
        minor[small++] = (SDL_FPoint){x, y};
        if (small == 2048) {
          color(a, 19, 34, 57);
          SDL_RenderPoints(a->renderer, minor, small);
          small = 0;
        }
      }
    }
  if (small) {
    color(a, 19, 34, 57);
    SDL_RenderPoints(a->renderer, minor, small);
  }
  if (big) {
    color(a, 32, 52, 84);
    SDL_RenderPoints(a->renderer, major, big);
  }
}
/* Format the caption for the AC. */
static void ac_caption(App*a,float x,float y,const char*label) {
  if(a->zoom<.5f)return;
  float font=fminf(1,a->zoom);
  SDL_SetRenderScale(a->renderer,a->pixel_scale*font,a->pixel_scale*font);
  text(a,x/font,y/font,label);
  SDL_SetRenderScale(a->renderer,a->pixel_scale,a->pixel_scale);
}
#include "lm386_symbol.h"
#include "speaker_symbol.h"
/* Draw the nodes. */
static void draw_nodes(App *a, SDL_Rect clip) {
  char line[256];
  for (unsigned i = 0; i < a->doc.nodes; i++) {
    EdNode *n = &a->doc.node[i];
    if(n->section_box)continue;
    a->text_overbars=n->text_overbars;
    float minx = INFINITY, miny = INFINITY, maxx = -INFINITY, maxy = -INFINITY;
    for (unsigned corner = 0; corner < 4; corner++) {
      float px = n->x + ((corner & 1) ? ed_node_visual_width(n) : 0);
      float py = n->y + ((corner & 2) ? ed_node_height(n) : 0);
      ed_node_point(n, &px, &py, false);
      px = sx(a, px);
      py = sy(a, py);
      minx = fminf(minx, px);
      miny = fminf(miny, py);
      maxx = fmaxf(maxx, px);
      maxy = fmaxf(maxy, py);
    }
    float lx,ly,lw,lh;
    if(ed_designator_label_rect(n,&lx,&ly,&lw,&lh)) {
      minx=fminf(minx,sx(a,lx));miny=fminf(miny,sy(a,ly));
      maxx=fmaxf(maxx,sx(a,lx+lw));maxy=fmaxf(maxy,sy(a,ly+lh));
    }
    float margin = 32 * a->zoom;
    if (maxx + margin < clip.x || minx - margin > clip.x + clip.w ||
        maxy + margin < clip.y || miny - margin > clip.y + clip.h)
      continue;
    if (n->type == CD_JUNCTION) {
      float cx = sx(a, n->x), cy = sy(a, n->y), radius = fmaxf(3, 4 * a->zoom);
      bool high = terminal_high(a, i, false, 0),
           floating = terminal_floating(a, i, false, 0),
           selected = a->selected == (int)i || a->selection[i];
      if (wire_end(a, i)) {
        border(a, cx - 2, cy - 2, 4, 4, selected ? 255 : floating ? 238 : 170,
               selected ? 193 : floating ? 151 : 184, selected ? 75 : floating ? 45 : 205);
        if (a->show_open_ends)
          draw_open_arrow(a, i);
        continue;
      }
      if (!junction_blob(a, i)) {
        /* Two remaining segments stay electrically joined, but no longer
           need a branch dot. An isolated junction is removed by deletion. */
        if (selected)
          border(a, cx - 3, cy - 3, 6, 6, 250, 199, 87);
        continue;
      }
      color(a,
            selected ? 250
            : floating ? 238
            : high   ? 72
                     : 121,
            selected ? 199
            : floating ? 151
            : high   ? 222
                     : 137,
            selected ? 87
            : floating ? 45
            : high   ? 168
                     : 158);
      for (int row = -(int)ceilf(radius); row <= (int)ceilf(radius); row++) {
        float half = sqrtf(fmaxf(0, radius * radius - row * row));
        SDL_RenderLine(a->renderer, cx - half, cy + row, cx + half, cy + row);
      }
      continue;
    }
    float x = sx(a, n->x), y = sy(a, n->y), w = ed_node_width(n) * a->zoom,
          h = ed_node_height(n) * a->zoom;
    float saved_pan_x = a->pan_x, saved_pan_y = a->pan_y;
    float screen_x = x, screen_y = y;
    a->label_count = 0;
    a->label_bytes = 0;
    SDL_Texture *parent_target = SDL_GetRenderTarget(a->renderer);
    bool rotated = n->rotation != 0 || n->mirror != 0;
    if (rotated) {
      int tw = (int)ceilf((w + 16) * a->pixel_scale);
      int th = (int)ceilf((h + 16) * a->pixel_scale);
      if (!a->node_texture[i] || a->texture_w[i] != tw ||
          a->texture_h[i] != th) {
        SDL_DestroyTexture(a->node_texture[i]);
        a->node_texture[i] =
            SDL_CreateTexture(a->renderer, SDL_PIXELFORMAT_RGBA8888,
                              SDL_TEXTUREACCESS_TARGET, tw, th);
        a->texture_w[i] = tw;
        a->texture_h[i] = th;
        if (a->node_texture[i])
          SDL_SetTextureBlendMode(a->node_texture[i], SDL_BLENDMODE_BLEND);
      }
      rotated = a->node_texture[i] != NULL;
      if (rotated) {
        SDL_SetRenderTarget(a->renderer, a->node_texture[i]);
        SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
        SDL_SetRenderClipRect(a->renderer, NULL);
        SDL_SetRenderDrawColor(a->renderer, 0, 0, 0, 0);
        SDL_RenderClear(a->renderer);
        a->pan_x = 8 - n->x * a->zoom;
        a->pan_y = 8 - n->y * a->zoom;
        a->drawing_node = true;
        x = y = 8;
      }
    }
    bool selected = (int)i == a->selected || a->selection[i];
    if (!is_symbol(n->type) && !is_logic_gate(n->type) && !rail_tap(n->type) &&
        !(n->type == CD_NOTE && n->note_borderless)) {
      fill(a, x + 4, y + 5, w, h, 8, 13, 20);
      fill(a, x, y, w, h, 32, 44, 59);
      if (n->type != CD_NOTE) {
        if (cd_is_power_rail(n->type))
          fill(a, x, y, w, 24 * a->zoom, selected ? 165 : 125,
               selected ? 49 : 38, selected ? 56 : 45);
        else if (cd_is_ground_rail(n->type))
          fill(a, x, y, w, 24 * a->zoom, selected ? 39 : 30, selected ? 89 : 62,
               selected ? 165 : 122);
        else
          fill(a, x, y, w, 24 * a->zoom, selected ? 37 : 43,
               selected ? 104 : 59, selected ? 105 : 80);
      }
      bool bad_rails =
          n->rail_managed &&
          !ed_rails_compatible(&a->doc, n, n->power_id, n->ground_id);
      border(a, x, y, w, h,
             bad_rails  ? 230
             : selected ? 73
                        : 71,
             bad_rails  ? 115
             : selected ? 217
                        : 91,
             bad_rails  ? 65
             : selected ? 192
                        : 113);
      if (n->type != CD_NOTE) {
        if (*n->designator)
          snprintf(line, sizeof line, "%s  %s", n->designator, component_title(n->type));
        else
          snprintf(line, sizeof line, "%s", component_title(n->type));
        if (cd_resistor_elements(n->type) && !cd_isolated_resistors(n->type) && *n->designator)
          snprintf(line,sizeof line,"%s %u BUS",n->designator,cd_resistor_elements(n->type));
        if (cd_isolated_resistors(n->type)) {
          char value[48];
          ed_format_value(n->type, n->rate, value, sizeof value);
          snprintf(line, sizeof line, "%s%s%s", n->designator,
                   *n->designator ? "  " : "", value);
        }
        float font = fminf(cd_isolated_resistors(n->type) ? 1.5f : 1,
                           (w - 10) / (8 * (float)strlen(line)));
        SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                           a->pixel_scale * font);
        text(a, (x + 5) / font, (y + 6) / font, line);
        SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
      }
    }
    for (unsigned side = 0; side < 2; side++) {
      unsigned count = (cd_is_transistor(n->type) || rail_tap(n->type) ||
                        is_meter(n->type) || cd_is_diode(n->type) ||
                        (is_value(n->type) && n->type!=CD_POTENTIOMETER && !cd_resistor_elements(n->type)) ||
                        n->type == CD_LED2)
                           ? 0
                       : side ? ed_visible_outputs(n)
                              : ed_visible_inputs(n);
      for (unsigned p = 0; p < count; p++) {
        if (n->type == CD_NET_LABEL && !n->net_tag && !selected &&
            !a->wire_tool && a->source < 0)
          continue;
        float px, py;
        pin(a, i, side != 0, p, &px, &py);
        bool v = terminal_high(a, i, side != 0, p);
        bool unknown =
            cd_terminal_state(a->runtime, i, side != 0, p) == CD_UNKNOWN;
        fill(a, px - 4, py - 4, 8, 8,
             unknown ? 235
             : v     ? 72
                     : 121,
             unknown ? 180
             : v     ? 222
                     : 137,
             unknown ? 65
             : v     ? 168
                     : 158);
        const char *s = side ? (n->type == CD_NE555    ? (p ? "DIS 7" : "OUT 3")
                                : cd_is_logic(n->type) ? "Y"
                                : count == 2           ? (p ? "!Q" : "Q")
                                                       : "O")
                             : node_pin_name(n, p);
        char pbuf[16];
        if(ed_standard_ic(n->type))s=ed_standard_pin(n->type,side!=0,p);
        if(n->type==CD_SPDT && side)s=p?"NO":"NC";
        if(n->type==CD_POTENTIOMETER && side)s="WIPER";
        if (side && n->type == CD_MCP7940N)
          s = "MFP (7)";
        if(side && cd_is_marker(n->type))s="NET";
        if(side&&cd_is_opamp(n->type))s=cd_is_opamp_section(n->type)?"OUT":p?"B OUT (7)":"A OUT (1)";
        if(side&&n->type==CD_LM386)s="OUT (5)";
        if(side&&n->type==CD_SN76489)s=p?"AUDIO (7)":"READY (4)";
        if(side&&n->type==CD_PSG_PLAYER){static const char*labels[]={"D0","D1","D2","D3","D4","D5","D6","D7","/CE","/WE","CLK"};s=labels[p];}
        if(side && cd_is_regulator(n->type))s="OUT (3)";
        if(side && n->type==CD_TRANSFORMER)s=p?"S2":"S1";
        if(side && n->type==CD_AC_SOURCE)s="+";
        if (side && n->type == CD_BATTERY)
          s = "+";
        if (side && n->type == CD_CRYSTAL)
          s = "X2";
        if (side && cd_dip_positions(n->type)) {
          snprintf(pbuf, sizeof pbuf, "%u", 2 * cd_dip_positions(n->type) - p);
          s = pbuf;
        }
        if(side&&n->type==CD_COUNTER19X) {
          const char *outputs[]={"Q0 (3)","Q1 (2)","Q2 (6)","Q3 (7)","/CO (12)","/BO (13)"};s=outputs[p];
        }
        if(side&&n->type==CD_COUNTER16X) {
          const char *outputs[]={"Q0 (14)","Q1 (13)","Q2 (12)","Q3 (11)","RCO (15)"};s=outputs[p];
        }
        if (side && (n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688))
          s = p ? "/GT (1)" : n->type==CD_COMPARATOR686?"/EQ (22)":"/EQ (19)";
        if (side && n->type == CD_COMPARATOR85) {
          const char *outputs[] = {"A>B (5)", "A=B (6)", "A<B (7)"};
          s=outputs[p];
        }
        if (side && n->type == CD_DECODER42) {
          static const char *outputs[] = {"/Y0 (1)","/Y1 (2)","/Y2 (3)","/Y3 (4)","/Y4 (5)","/Y5 (6)","/Y6 (7)","/Y7 (9)","/Y8 (10)","/Y9 (11)"};
          s = outputs[p];
        }
        if (side && n->type == CD_DECODER138) {
          static const char *outputs[] = {"/Y0 (15)", "/Y1 (14)", "/Y2 (13)", "/Y3 (12)", "/Y4 (11)", "/Y5 (10)", "/Y6 (9)", "/Y7 (7)"};
          s = outputs[p];
        }
        if (side && n->type == CD_HCT573) {
          snprintf(pbuf, sizeof pbuf, "%uQ (%u)", p + 1, 19 - p);
          s = pbuf;
        }
        if (side && n->type == CD_MUX2) {
          static const char *outputs[] = {"1Y (4)", "2Y (7)", "3Y (9)",
                                          "4Y (12)"};
          s = outputs[p];
        }
        if (side && cd_resistor_elements(n->type)) {
          snprintf(pbuf, sizeof pbuf, "%u",
                   cd_isolated_resistors(n->type)
                       ? cd_isolated_resistors(n->type) - p
                       : p + 2);
          s = pbuf;
        } else if (side && is_value(n->type)) {
          s = n->type == CD_POTENTIOMETER ? "WIPER" : n->type == CD_CAPACITOR_POL ? "-" : "B";
        }
        if (side && n->type!=CD_SPDT && (is_switch(n->type) || cd_is_push_button(n->type))) {
          snprintf(pbuf, sizeof pbuf, cd_is_push_button(n->type) ? "2" : "O%u",
                   p + 1);
          s = pbuf;
        }
        if (!s) {
          snprintf(pbuf, sizeof pbuf, "%u", p);
          s = pbuf;
        }
        char pin_caption[128];s=pin_markup(s,a->text_overbars,pin_caption);
        if (a->zoom >= .65f && !is_symbol(n->type) && n->type != CD_PWR)
          text(a, (side || (n->type==CD_TRANSCEIVER245 && p>=8 && p<16) || (cd_is_parallel(n->type)&&n->type>=CD_EEPROM64&&p>=cd_parallel_address_bits(n->type)&&p<cd_parallel_address_bits(n->type)+8)) ? px - 12 - (float)ed_text_columns(s,a->text_overbars) * 8 : px + 10,
               py - (cd_dip_positions(n->type)       ? 12 * a->zoom
                     : cd_resistor_elements(n->type) ? 12 * a->zoom
                     : cd_header_pins(n->type)       ? 14 * a->zoom
                     : n->type == CD_POTENTIOMETER   ? 16
                     : (n->type==CD_TRANSFORMER || n->type==CD_AC_SOURCE || n->type==CD_SCOPE || is_logic_gate(n->type) || n->type == CD_MUX2 ||
                        n->type == CD_HCT573 || n->type == CD_DECODER138 || n->type == CD_DECODER42 || n->type == CD_COMPARATOR85 || n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688 || (n->type == CD_COUNTER16X || n->type == CD_COUNTER19X))
                         ? 12
                         : 3),
               s);
      }
    }
    if (cd_header_pins(n->type)) {
      for (unsigned p = 0; p < n->inputs; p++) {
        float px, py;
        pin(a, i, false, p, &px, &py);
        float bx = px + 48 * a->zoom;
        color(a, 211, 183, 92);
        SDL_RenderLine(a->renderer, px, py, bx, py);
        border(a, bx - 4 * a->zoom, py - 4 * a->zoom, 8 * a->zoom, 8 * a->zoom,
               211, 183, 92);
        if (n->jumpers & (1u << p)) {
          color(a, 69, 217, 181);
          for (int dx = -3; dx <= 3; dx++)
            SDL_RenderLine(a->renderer, bx + dx * a->zoom, py,
                           bx + dx * a->zoom, py + PIN_PITCH * a->zoom);
        }
      }
    }
    if (n->type == CD_NOTE || cd_header_pins(n->type)) {
      float note_scale = n->type == CD_NOTE ? (float)(n->note_size + 1) : 1;
      float font = a->zoom * note_scale;
      SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                         a->pixel_scale * font);
      bool any = false;
      if (n->type == CD_NOTE) {
        char value[ED_NOTE_TEXT + 1];
        EdTextRow rows[ED_NOTE_TEXT + 1];
        ed_note_text(n, value);
        size_t columns;
        size_t count = nt_canvas_format(value, rows, ED_NOTE_TEXT + 1, &columns,n->text_overbars);
        for (size_t row = 0; row < count; row++) {
          char line_text[ED_NOTE_TEXT + 1];
          size_t len = rows[row].end - rows[row].start;
          memcpy(line_text, value + rows[row].start, len);
          line_text[len] = 0;
          size_t line_columns = ed_text_columns(line_text,n->text_overbars);
          float offset = 8 * (float)(columns - line_columns) *
                         (n->note_alignment == 1   ? .5f
                          : n->note_alignment == 2 ? 1.f
                                                   : 0.f);
          text(a, (x + (4 + offset) * font) / font,
               (y + (4 + 18 * (float)row) * font) / font, line_text);
        }
        any = *value != 0;
      }
      for (unsigned row = 0; n->type != CD_NOTE && row < ED_NOTE_LINES; row++)
        if (*n->notes[row]) {
          any = true;
          float nx =
              sx(a, n->x + (n->type == CD_NOTE ? 8 : ed_node_width(n) + 12));
          float ny =
              sy(a, n->y + (n->type == CD_NOTE ? 32 + 18 * (float)row
                                               : 36 + PIN_PITCH * (float)row));
          text(a, nx / a->zoom, ny / a->zoom, n->notes[row]);
        }
      (void)any;
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
    }
    if (cd_resistor_elements(n->type)) {
      color(a, 201, 213, 229);
      unsigned count = cd_resistor_elements(n->type);
      if (!cd_isolated_resistors(n->type)) {
        SDL_RenderLine(a->renderer, x, y + 44 * a->zoom, x + 24 * a->zoom,
                       y + 44 * a->zoom);
        SDL_RenderLine(a->renderer, x + 24 * a->zoom, y + 44 * a->zoom,
                       x + 24 * a->zoom, y + (44 + 16 * (count - 1)) * a->zoom);
      }
      for (unsigned p = 0; p < count; p++) {
        float yy = y + (44 + 16 * (float)p) * a->zoom;
        SDL_RenderLine(a->renderer,
                       x + (cd_isolated_resistors(n->type) ? 0 : 24) * a->zoom,
                       yy, x + 32 * a->zoom, yy);
        border(a, x + 32 * a->zoom, yy - 5 * a->zoom, 32 * a->zoom,
               10 * a->zoom, 201, 213, 229);
        SDL_RenderLine(a->renderer, x + 64 * a->zoom, yy, x + w, yy);
      }
    }
    if(n->type==CD_COUNTER16X || n->type==CD_COUNTER19X) {
      color(a,201,213,229);
      border(a,x+112*a->zoom,y+30*a->zoom,48*a->zoom,(n->type==CD_COUNTER19X?256:288)*a->zoom,201,213,229);
      for(unsigned p=0;p<(n->type==CD_COUNTER19X?8u:9u);p++){float yy=y+(44+32*p)*a->zoom;SDL_RenderLine(a->renderer,x,yy,x+112*a->zoom,yy);}
      for(unsigned p=0;p<(n->type==CD_COUNTER19X?6u:5u);p++){float yy=y+((n->type==CD_COUNTER19X?76:108)+32*p)*a->zoom;SDL_RenderLine(a->renderer,x+160*a->zoom,yy,x+w,yy);}
      text(a,x+120*a->zoom,y+162*a->zoom,"CNT");
    }
    if (n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688) {
      color(a,201,213,229);
      border(a,x+112*a->zoom,y+30*a->zoom,56*a->zoom,(n->type==CD_COMPARATOR686?576:n->type==CD_COMPARATOR684?512:544)*a->zoom,201,213,229);
      for(unsigned p=0;p<ed_visible_inputs(n);p++) {
        float yy=y+(44+32*p)*a->zoom;
        SDL_RenderLine(a->renderer,x,yy,x+(n->type==CD_COMPARATOR686&&p>=18?12:112)*a->zoom,yy);
      }
      for(unsigned p=0;p<ed_visible_outputs(n);p++) {
        float yy=y+(n->type==CD_COMPARATOR686?300+32*p:n->type==CD_COMPARATOR684?268+32*p:300)*a->zoom;
        SDL_RenderLine(a->renderer,x+168*a->zoom,yy,x+w,yy);
      }
      text(a,x+124*a->zoom,y+246*a->zoom,(n->type==CD_COMPARATOR684 || n->type==CD_COMPARATOR686)?">":"=");
    }
    if (n->type == CD_COMPARATOR85) {
      color(a,201,213,229);
      border(a,x+128*a->zoom,y+30*a->zoom,48*a->zoom,352*a->zoom,201,213,229);
      for (unsigned p=0;p<11;p++) {
        float yy=y+(44+32*p)*a->zoom;
        SDL_RenderLine(a->renderer,x,yy,x+128*a->zoom,yy);
      }
      for (unsigned p=0;p<3;p++) {
        float yy=y+(172+32*p)*a->zoom;
        SDL_RenderLine(a->renderer,x+176*a->zoom,yy,x+w,yy);
      }
      text(a,x+136*a->zoom,y+194*a->zoom,"A:B");
    }
    if (n->type == CD_DECODER42) {
      color(a, 201, 213, 229);
      border(a, x + 88*a->zoom, y + 30*a->zoom, 48*a->zoom, 320*a->zoom, 201, 213, 229);
      for (unsigned p=0;p<4;p++) {
        float yy=y+(44+32*p)*a->zoom;
        SDL_RenderLine(a->renderer,x,yy,x+88*a->zoom,yy);
      }
      for (unsigned p=0;p<10;p++) {
        float yy=y+(44+32*p)*a->zoom;
        SDL_RenderLine(a->renderer,x+136*a->zoom,yy,x+w,yy);
      }
      text(a,x+92*a->zoom,y+178*a->zoom,"BCD");
    }
    if (n->type == CD_DECODER138) {
      color(a, 201, 213, 229);
      border(a, x + 88 * a->zoom, y + 30 * a->zoom, 48 * a->zoom, 256 * a->zoom, 201, 213, 229);
      for (unsigned p = 0; p < 6; p++) {
        float yy = y + (44 + 32 * p) * a->zoom;
        SDL_RenderLine(a->renderer, x, yy, x + 88 * a->zoom, yy);
      }
      for (unsigned p = 0; p < 8; p++) {
        float yy = y + (44 + 32 * p) * a->zoom;
        SDL_RenderLine(a->renderer, x + 136 * a->zoom, yy, x + w, yy);
      }
      text(a, x + 100 * a->zoom, y + 146 * a->zoom, "3:8");
    }
    if (n->type == CD_HCT573) {
      for (unsigned p = 0; p < 8; p++) {
        float yy = y + (44 + 32 * (float)p) * a->zoom;
        color(a, 201, 213, 229);
        SDL_RenderLine(a->renderer, x, yy, x + 90 * a->zoom, yy);
        SDL_RenderLine(a->renderer, x + 102 * a->zoom, yy, x + w, yy);
        cd_signal_state state = cd_latch_state(a->runtime, i, p);
        fill(a, x + 90 * a->zoom, yy - 6 * a->zoom, 12 * a->zoom, 12 * a->zoom,
             state == CD_HIGH      ? 230
             : state == CD_LOW     ? 55
             : state == CD_UNKNOWN ? 235
                                   : 100,
             state == CD_HIGH      ? 55
             : state == CD_LOW     ? 115
             : state == CD_UNKNOWN ? 180
                                   : 110,
             state == CD_HIGH      ? 55
             : state == CD_LOW     ? 230
             : state == CD_UNKNOWN ? 65
                                   : 125);
        border(a, x + 90 * a->zoom, yy - 6 * a->zoom, 12 * a->zoom,
               12 * a->zoom, 201, 213, 229);
      }
    }
    if (n->type == CD_MUX2) {
      color(a, 201, 213, 229);
      for (unsigned channel = 0; channel < 4; channel++) {
        float base = 64 * (float)channel;
        SDL_FPoint shape[] = {{x + 96 * a->zoom, y + (28 + base) * a->zoom},
                              {x + 144 * a->zoom, y + (44 + base) * a->zoom},
                              {x + 144 * a->zoom, y + (76 + base) * a->zoom},
                              {x + 96 * a->zoom, y + (92 + base) * a->zoom},
                              {x + 96 * a->zoom, y + (28 + base) * a->zoom}};
        SDL_RenderLines(a->renderer, shape, 5);
        for (unsigned bit = 0; bit < 2; bit++)
          SDL_RenderLine(
              a->renderer, x, y + (44 + base + 32 * (float)bit) * a->zoom,
              x + 96 * a->zoom, y + (44 + base + 32 * (float)bit) * a->zoom);
        SDL_RenderLine(a->renderer, x + 144 * a->zoom,
                       y + (60 + base) * a->zoom, x + w,
                       y + (60 + base) * a->zoom);
        char label[8];
        snprintf(label, sizeof label, "%u", channel + 1);
        text(a, x + 112 * a->zoom, y + (56 + base) * a->zoom, label);
      }
      for (unsigned p = 8; p < 10; p++)
        SDL_RenderLine(a->renderer, x, y + (44 + 32 * (float)p) * a->zoom,
                       x + 96 * a->zoom, y + (44 + 32 * (float)p) * a->zoom);
      text(a, x + 110 * a->zoom, y + 310 * a->zoom, "shared");
    }
    if (n->type == CD_NET_LABEL) {
      color(a, selected ? 73 : 201, selected ? 217 : 213, selected ? 192 : 229);
      if (n->net_tag) {
        SDL_RenderLine(a->renderer, x, y + 44 * a->zoom, x, y + 16 * a->zoom);
        SDL_RenderLine(a->renderer, x, y + 16 * a->zoom, x + 12 * a->zoom,
                       y + 4 * a->zoom);
        SDL_RenderLine(a->renderer, x + 12 * a->zoom, y + 4 * a->zoom, x + w,
                       y + 4 * a->zoom);
        SDL_RenderLine(a->renderer, x + w, y + 4 * a->zoom, x + w,
                       y + 28 * a->zoom);
        SDL_RenderLine(a->renderer, x + w, y + 28 * a->zoom, x + 12 * a->zoom,
                       y + 28 * a->zoom);
        SDL_RenderLine(a->renderer, x + 12 * a->zoom, y + 28 * a->zoom, x,
                       y + 16 * a->zoom);
        text(a, x + 16 * a->zoom, y + 12 * a->zoom, n->net_label);
      } else
        text(a, x, y + 28 * a->zoom, n->net_label);
    }
    if(n->type==CD_SPEAKER)draw_speaker(a,n,i,selected);
    if(n->type==CD_LM386)draw_lm386(a,n,selected);
    if(cd_is_opamp_section(n->type)){
      color(a,selected?73:201,selected?217:213,selected?192:229);
      gate_line(a,n,28,24,28,96); gate_line(a,n,28,24,92,60); gate_line(a,n,92,60,28,96);
      gate_line(a,n,0,44,28,44); gate_line(a,n,0,76,28,76); gate_line(a,n,92,60,112,60);
      gate_line(a,n,35,44,43,44); gate_line(a,n,39,40,39,48); gate_line(a,n,35,76,43,76);
      if(!n->rail_managed){
        gate_line(a,n,ED_OPAMP_SUPPLY_X,ED_OPAMP_SUPPLY_TOP,ED_OPAMP_SUPPLY_X,ED_OPAMP_SUPPLY_TOP_EDGE);
        gate_line(a,n,ED_OPAMP_SUPPLY_X,ED_OPAMP_SUPPLY_BOTTOM_EDGE,ED_OPAMP_SUPPLY_X,ED_OPAMP_SUPPLY_BOTTOM);
      }
      char title[40];snprintf(title,sizeof title,"%s %s",n->designator,cd_opamp_spec(n->type)->name);
      /* Keep the title left of the upward supply-wire escape column. */
      float font=fminf(.75f,52/(8*fmaxf(1,(float)strlen(title))))*a->zoom;
      SDL_SetRenderScale(a->renderer,a->pixel_scale*font,a->pixel_scale*font);
      text(a,(x+4*a->zoom)/font,(y+4*a->zoom)/font,title);
      if(!n->rail_managed){text(a,(x+(ED_OPAMP_SUPPLY_X+4)*a->zoom)/font,(y+25*a->zoom)/font,"V+");text(a,(x+(ED_OPAMP_SUPPLY_X+4)*a->zoom)/font,(y+ED_OPAMP_SUPPLY_BOTTOM*a->zoom)/font,"V-");}
      SDL_SetRenderScale(a->renderer,a->pixel_scale,a->pixel_scale);
    }
    if (is_logic_gate(n->type)) {
      color(a, selected ? 73 : 201, selected ? 217 : 213, selected ? 192 : 229);
      char gate_title[80];
      snprintf(gate_title,sizeof gate_title,"%s%s%s%s",n->designator,
               *n->designator ? " " : "",component_title(n->type),
               n->logic.analogue_unbuffered?" (U04)":"");
      float font=fminf(a->zoom,86*a->zoom/(8*fmaxf(1,(float)strlen(gate_title))));
      SDL_SetRenderScale(a->renderer,a->pixel_scale*font,a->pixel_scale*font);
      text(a,(x+5*a->zoom)/font,(y+8*a->zoom)/font,gate_title);
      SDL_SetRenderScale(a->renderer,a->pixel_scale,a->pixel_scale);
      draw_gate(a, i);
    }
    if (cd_dip_positions(n->type)) {
      for (unsigned p = 0; p < cd_dip_positions(n->type); p++) {
        float cy = y + (44 + 32 * (float)p) * a->zoom;
        bool closed = ((unsigned)n->rate & (1u << p)) != 0;
        color(a, 150, 170, 190);
        SDL_RenderLine(a->renderer, x, cy, x + 38 * a->zoom, cy);
        SDL_RenderLine(a->renderer, x + 74 * a->zoom, cy, x + w, cy);
        fill(a, x + 34 * a->zoom, cy - 8 * a->zoom, 44 * a->zoom, 16 * a->zoom,
             closed ? 32 : 60, closed ? 125 : 65, closed ? 90 : 75);
        float font = .75f * a->zoom;
        SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                           a->pixel_scale * font);
        text(a, (x + 56 * a->zoom) / font - (closed ? 8 : 12),
             (cy - 3 * a->zoom) / font, closed ? "ON" : "OFF");
        SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
      }
    }
    if(n->type==CD_POTENTIOMETER) {
      color(a,201,213,229);
      diode_line(a,n,0,44,72,44);diode_line(a,n,0,76,72,76);
      passive_rect(a,n,72,38,22,44,false);
      diode_line(a,n,ed_node_width(n),44,122,44);diode_line(a,n,122,44,99,60);
      diode_line(a,n,99,60,104,50);diode_line(a,n,99,60,111,60);
      char value[64];ed_format_value(n->type,n->rate,value,sizeof value);
      text(a,sx(a,n->x+104),sy(a,n->y+82),value);
      snprintf(value,sizeof value,"W %.0f%%",n->pot_position*100);
      text(a,sx(a,n->x+16),sy(a,n->y+102),value);
    }
    if(n->type==CD_SPDT) {
      color(a,201,213,229);
      diode_line(a,n,0,44,58,44);
      diode_line(a,n,58,44,118,n->initial?76:44);
      diode_line(a,n,118,44,ed_node_width(n),44);
      diode_line(a,n,118,76,ed_node_width(n),76);
      text(a,sx(a,n->x+32),sy(a,n->y+96),n->initial?"COM - NO":"COM - NC");
    }
    if(cd_is_display7(n->type)) {
      static const float segments[8][4]={{94,75,140,75},{144,79,144,124},{144,132,144,177},{94,181,140,181},{90,132,90,177},{90,79,90,124},{94,128,140,128},{157,181,159,181}};
      for(unsigned segment=0;segment<8;segment++) {
        float brightness=(float)cd_segment_brightness(a->runtime,i,segment);
        color(a,40+215*sqrtf(brightness),18+35*sqrtf(brightness),18+25*sqrtf(brightness));
        for(int offset=-2;offset<=2;offset++)
          diode_line(a,n,segments[segment][0]+(segments[segment][0]==segments[segment][2]?offset:0),segments[segment][1]+(segments[segment][0]!=segments[segment][2]?offset:0),segments[segment][2]+(segments[segment][0]==segments[segment][2]?offset:0),segments[segment][3]+(segments[segment][0]!=segments[segment][2]?offset:0));
      }
    }
    if ((is_switch(n->type) && n->type!=CD_SPDT) || cd_is_push_button(n->type)) {
      bool pressed = a->push_node == (int)i;
      bool closed = cd_is_push_button(n->type)
                        ? (n->type == CD_PUSH_NC ? !pressed : pressed)
                        : n->initial;
      if (cd_is_push_button(n->type)) {
        float cx = sx(a, n->x + 56), top = sy(a, n->y + (pressed ? 24 : 20));
        color(a, 201, 213, 229);
        SDL_RenderLine(a->renderer, cx, top, cx, top + 12 * a->zoom);
        SDL_RenderLine(a->renderer, cx - 9 * a->zoom, top, cx + 9 * a->zoom,
                       top);
      }
      for (unsigned pole = 0; pole < n->inputs; pole++) {
        float cy = sy(a, n->y + 44 + PIN_PITCH * (float)pole),
              x1 = sx(a, n->x + 38), x2 = sx(a, n->x + 76);
        color(a, closed ? 72 : 170, closed ? 222 : 181, closed ? 168 : 195);
        SDL_RenderLine(a->renderer, x1, cy, x2,
                       closed ? cy : cy - 10 * a->zoom);
        fill(a, x1 - 2, cy - 2, 4, 4, 180, 193, 208);
        fill(a, x2 - 2, cy - 2, 4, 4, 180, 193, 208);
      }
      if (a->zoom >= .7f) {
        float bx = sx(a, n->x + 20), by = sy(a, n->y + ed_node_height(n) - 26);
        fill(a, bx, by, 72 * a->zoom, 20 * a->zoom, closed ? 28 : 50,
             closed ? 105 : 61, closed ? 83 : 74);
        text(a, bx + 6 * a->zoom, by + 6 * a->zoom,
             cd_is_push_button(n->type) ? (pressed ? "HELD" : "PRESS")
             : closed                   ? "CLOSED"
                                        : "OPEN");
      }
    }
    if (cd_resistor_elements(n->type)) {
      color(a, 201, 213, 229);
      ed_format_value(n->type, n->rate, line, sizeof line);
      float font =
          fminf(.6f * a->zoom, 28 * a->zoom / (8 * (float)strlen(line)));
      SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                         a->pixel_scale * font);
      for (unsigned p = 0; p < cd_resistor_elements(n->type); p++)
        text(a, (x + 48 * a->zoom) / font - 4 * strlen(line),
             (y + (44 + 16 * (float)p) * a->zoom) / font - 4, line);
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
    }
    if (is_value(n->type) && n->type!=CD_POTENTIOMETER && !cd_resistor_elements(n->type)) {
      color(a, 201, 213, 229);
      if (cd_is_resistor(n->type)) {
        float yy = sy(a, n->y + 44);
        ed_format_value(n->type, n->rate, line, sizeof line);
        float font = fminf(a->zoom, 64 * a->zoom / (8 * (float)strlen(line)));
        SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                           a->pixel_scale * font);
        text(a, (sx(a, n->x + 56) - 4 * strlen(line) * font) / font,
             (yy - 4 * font) / font, line);
        SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
      } else {
        ed_format_value(n->type, n->rate, line, sizeof line);
        float font = fminf(a->zoom, 88 * a->zoom / (8 * (float)strlen(line)));
        SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                           a->pixel_scale * font);
        text(a, (sx(a, n->x + 56) - 4 * strlen(line) * font) / font,
             sy(a, n->y + 64) / font, line);
        SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
      }
    }
    if (cd_is_transistor(n->type) && a->zoom >= .65f) {
      text(a, sx(a, n->x + 4), sy(a, n->y + 46),
           cd_is_pnp(n->type) && n->type != CD_PNP ? "B2" : "B");
      text(a, sx(a, n->x + 68), sy(a, n->y + 28),
           n->type == CD_BC557    ? "C1"
           : n->type == CD_2N3906 ? "C3"
                                  : "C");
      text(a, sx(a, n->x + 68), sy(a, n->y + 82),
           n->type == CD_BC557    ? "E3"
           : n->type == CD_2N3906 ? "E1"
                                  : "E");
      const char *part = n->transistor.part;
      float font =
          fminf(a->zoom, 72 * a->zoom / (8 * fmaxf(1, (float)strlen(part))));
      SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                         a->pixel_scale * font);
      text(a, (sx(a, n->x + 40) - 4 * strlen(part) * font) / font,
           sy(a, n->y + 98) / font, part);
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
    }
    if (cd_is_diode(n->type) && a->zoom >= .65f) {
      text(a, sx(a, n->x + 8), sy(a, n->y + 25), "A");
      text(a, sx(a, n->x + 68), sy(a, n->y + 28), "K");
      char name[64];
      snprintf(name, sizeof name, "%.47s", n->diode.part);
      float font =
          fminf(a->zoom, 104 * a->zoom / (8 * fmaxf(1, (float)strlen(name))));
      SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                         a->pixel_scale * font);
      text(a, (sx(a, n->x + 56) - 4 * strlen(name) * font) / font,
           sy(a, n->y + 68) / font, name);
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
    }
    if (n->type == CD_LED2 || is_meter(n->type)) {
      float cy = sy(a, n->y + 44), cx = sx(a, n->x + 56);
      unsigned colour = (unsigned)n->rate % 8;
      if (a->zoom >= .65f) {
        text(a, sx(a, n->x + 12), sy(a, n->y + 26), "+");
        text(a, sx(a, n->x + 94), sy(a, n->y + 26), "-");
        if (n->type == CD_LED2) {
          const char *label = led_colours[colour];
          float font =
              fminf(a->zoom, 104 * a->zoom / (8 * (float)strlen(label)));
          SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                             a->pixel_scale * font);
          text(a, (cx - 4 * strlen(label) * font) / font,
               sy(a, n->y + 68) / font, label);
          SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
        }
        if (is_meter(n->type)) {
          text(a, cx - 4, cy - 4, n->type == CD_VOLTMETER ? "V" : "A");
          double reading;
          if (cd_meter_reading(a->runtime, i, &reading))
            snprintf(line, sizeof line,
                     "%.3f %s%s",
                     n->type == CD_VOLTMETER ? reading : reading * 1000,
                     n->type == CD_VOLTMETER ? "V" : "mA",
                     n->meter_mode==CD_METER_AC_RMS?" AC":n->meter_mode==CD_METER_TOTAL_RMS?" A+D":"");
          else
            snprintf(line, sizeof line, "%s",
                     *cd_error(a->runtime) ? "FAULT" : n->meter_mode&&cd_meter_instantaneous(a->runtime,i,&reading)?"WAIT":"FLOAT");
          float font =
              fminf(a->zoom, 104 * a->zoom / (8 * (float)strlen(line)));
          SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                             a->pixel_scale * font);
          text(a, (cx - 4 * strlen(line) * font) / font,
               sy(a, n->y + 68) / font, line);
          SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
        }
      }
    }
    if (n->type == CD_LED8) {
      for (unsigned bit = 0; bit < 8; bit++) {
        float brightness=(float)cd_segment_brightness(a->runtime,i,bit);
        bool on = brightness>0;
        float cx = sx(a, n->x + 64), cy = sy(a, n->y + 44 + PIN_PITCH * bit),
              rad = 6 * a->zoom;
        for (int row = -(int)ceilf(rad); row <= (int)ceilf(rad); row++) {
          float half = sqrtf(fmaxf(0, rad * rad - row * row));
          color(a, on ? 28+37*sqrtf(brightness) : 28, on ? 59+176*sqrtf(brightness) : 59, on ? 46+79*sqrtf(brightness) : 46);
          SDL_RenderLine(a->renderer, cx - half, cy + row, cx + half, cy + row);
        }
        if (a->zoom >= .65f) {
          snprintf(line, sizeof line, "%u", bit);
          text(a, sx(a, n->x + 84), cy - 3, line);
        }
      }
    }
    if (n->type == CD_LED) {
      bool on = level(a, i, 0);
      float cx = sx(a, n->x + 56), cy = sy(a, n->y + 62), radius = 15 * a->zoom;
      for (int row = -(int)ceilf(radius); row <= (int)ceilf(radius); row++) {
        float span = sqrtf(fmaxf(0, radius * radius - row * row));
        color(a,on?65:28,on?235:59,on?125:46);
        SDL_RenderLine(a->renderer, cx - span, cy + row, cx + span, cy + row);
      }
      if (on)
        fill(a, cx - 5 * a->zoom, cy - 7 * a->zoom, 5 * a->zoom, 4 * a->zoom,
             183, 255, 207);
      if (a->zoom >= .65f)
        text(a, cx - 12, sy(a, n->y + 94), on ? "ON" : "OFF");
    }
    if (n->type == CD_UNUSED7 && a->zoom >= .7f) {
      button(a, x + 28 * a->zoom, y + 40 * a->zoom, 56 * a->zoom,
             n->initial ? "HIGH" : "LOW", n->initial);
    }
    if (n->type == CD_UNUSED8 && a->zoom >= .7f) {
      text(a, x + 24 * a->zoom, y + 43 * a->zoom,
           level(a, i, 0) ? "HIGH / 1" : "LOW / 0");
    }
    if(cd_is_marker(n->type)) {
      double v=0;const char *status="Unconnected";
      bool connected=false;for(unsigned k=0;k<a->doc.wires;k++)connected|=a->doc.wire[k].source==i||a->doc.wire[k].target==i;
      if(connected && !a->depowered && cd_get_voltage(a->runtime,i,true,0,&v)) {
        if(cd_is_floating(a->runtime,i,true,0))status="No reference";
        else {snprintf(line,sizeof line,"%+.4g V",v);status=line;}
      } else if(connected)status="OFF";
      ac_caption(a,x+8*a->zoom,y+50*a->zoom,status);
    }
    if(n->type==CD_AUDIO_OUTPUT){snprintf(line,sizeof line,"8 ohm | %s | %.0f%%",n->audio_mute?"MUTE":"Audio",100*n->audio_volume);ac_caption(a,x+8*a->zoom,y+84*a->zoom,line);}
    if(n->type==CD_PSG_PLAYER){bool playing=false;unsigned index=0;cd_psg_player_status(a->runtime,i,&playing,&index,NULL);snprintf(line,sizeof line,"%s | write %u",playing?"Playing":"Stopped",index);ac_caption(a,x+8*a->zoom,y+100*a->zoom,line);}
    if(cd_is_regulator(n->type)) {
      snprintf(line,sizeof line,"%+.3g V / 1 A",cd_regulator_voltage(n->type));
      ac_caption(a,x+8*a->zoom,y+108*a->zoom,line);
    }
    if (n->type == CD_PWR) {
      snprintf(line, sizeof line, "%+.2f V", n->supply);
      float font = fminf(1, 64 * a->zoom / (8 * (float)strlen(line)));
      SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                         a->pixel_scale * font);
      text(a, (x + w / 2 - 4 * strlen(line) * font) / font,
           (sy(a, n->y + 44) - 4 * font) / font, line);
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
    }
    if (n->type == CD_PWR && a->depowered && a->zoom >= .65f) {
      float font = .5f * a->zoom;
      SDL_SetRenderScale(a->renderer,a->pixel_scale*font,a->pixel_scale*font);
      text(a,(x+w/2)/font-12,sy(a,n->y+56)/font,"OFF");
      SDL_SetRenderScale(a->renderer,a->pixel_scale,a->pixel_scale);
    }
    if(n->type==CD_AC_SOURCE) {
      color(a,201,213,229);
      diode_line(a,n,0,44,56,44);diode_line(a,n,56,44,56,70);diode_line(a,n,56,70,68,70);
      diode_line(a,n,108,70,120,70);diode_line(a,n,120,70,120,44);diode_line(a,n,120,44,176,44);
      for(unsigned k=0;k<48;k++){float t=k*6.2831853f/48,u=(k+1)*6.2831853f/48;diode_line(a,n,88+20*cosf(t),70+20*sinf(t),88+20*cosf(u),70+20*sinf(u));}
      for(unsigned k=0;k<32;k++)diode_line(a,n,74+k*.875f,70-8*sinf(k*6.2831853f/32),74+(k+1)*.875f,70-8*sinf((k+1)*6.2831853f/32));
      snprintf(line,sizeof line,n->ac_rms?"%.4g Hz / %.4g Vrms":"%.4g Hz / %.4g Vpk",n->ac.hz,n->ac_rms?n->ac.peak/sqrt(2.0):n->ac.peak);
      ac_caption(a,x+8*a->zoom,y+102*a->zoom,line);
      snprintf(line,sizeof line,n->ac_rms?"%.4g Vpk (AC)":"%.4g Vrms (AC)",n->ac_rms?n->ac.peak:n->ac.peak/sqrt(2.0));
      ac_caption(a,x+8*a->zoom,y+124*a->zoom,line);
      snprintf(line,sizeof line,"DC %+.3g V / %.3g deg",n->ac.offset,n->ac.phase);
      ac_caption(a,x+8*a->zoom,y+144*a->zoom,line);
    }
    if(n->type==CD_TRANSFORMER) {
      snprintf(line,sizeof line,"%.4g:1 / %.4g H",n->transformer.ratio,n->transformer.primary_h);
      ac_caption(a,x+8*a->zoom,y+124*a->zoom,line);
      color(a,201,213,229);
      for(unsigned side=0;side<2;side++)for(unsigned turn=0;turn<4;turn++)
        for(unsigned k=0;k<12;k++) {
          float t=k*3.14159265f/12,u=(k+1)*3.14159265f/12,cx=side?108:68,cy=36+12*turn;
          diode_line(a,n,cx+(side?1:-1)*7*sinf(t),cy-6*cosf(t),cx+(side?1:-1)*7*sinf(u),cy-6*cosf(u));
        }
      for(unsigned k=0;k<16;k++){float t=k*6.2831853f/16,u=(k+1)*6.2831853f/16;diode_line(a,n,55+2*cosf(t),28+2*sinf(t),55+2*cosf(u),28+2*sinf(u));float yy=n->transformer.reversed?80:28;diode_line(a,n,121+2*cosf(t),yy+2*sinf(t),121+2*cosf(u),yy+2*sinf(u));}
      diode_line(a,n,82,26,82,86);diode_line(a,n,94,26,94,86);
      diode_line(a,n,0,44,44,44);diode_line(a,n,44,44,44,30);diode_line(a,n,44,30,68,30);
      diode_line(a,n,0,76,44,76);diode_line(a,n,44,76,44,78);diode_line(a,n,44,78,68,78);
      diode_line(a,n,108,30,120,30);diode_line(a,n,120,30,120,44);diode_line(a,n,120,44,176,44);
      diode_line(a,n,108,78,120,78);diode_line(a,n,120,78,120,76);diode_line(a,n,120,76,176,76);
    }
    if ((n->type == CD_BATTERY || n->type == CD_CRYSTAL) && a->zoom >= .7f) {
      snprintf(line, sizeof line, n->type == CD_BATTERY ? "%.4g V" : "%.7g Hz",
               n->rate);
      text(a, x + 8, y + 60 * a->zoom, line);
      if (n->type == CD_CRYSTAL) {
        snprintf(line, sizeof line, "CL %.4g pF / Rm %.4g ohm", n->crystal.cl*1e12,n->crystal.rm);
        text(a, x + 8, y + 78 * a->zoom, line);
      }
    }
    if (n->type == CD_CLOCK && a->zoom >= .7f) {
      double factor = n->rate > 999e3 ? 1e6 : n->rate > 999 ? 1000 : 1;
      snprintf(line, sizeof line, "%.4g %s", n->rate / factor,
               factor == 1e6    ? "MHz"
               : factor == 1000 ? "kHz"
                                : "Hz");
      float font = fminf(1, 56 * a->zoom / (8 * (float)strlen(line)));
      SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                         a->pixel_scale * font);
      text(a, (x + w / 2 - 4 * strlen(line) * font) / font,
           (sy(a, n->y + 44) - 4 * font) / font, line);
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
    }

    if (rail_tap(n->type)) {
      bool supply = n->type == CD_SUPPLY_TAP;
      bool saved_overbars=a->text_overbars;
      const EdNode *provider=ed_rail_find(&a->doc,supply?n->power_id:n->ground_id);
      if(provider)a->text_overbars=provider->text_overbars;
      char rail[48];
      ed_rail_name(&a->doc, supply ? n->power_id : n->ground_id, rail,
                   sizeof rail);
      float font = fminf(1, (w - 8) / (8 * fmaxf(1, (float)ed_text_columns(rail,a->text_overbars))));
      SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                         a->pixel_scale * font);
      text(a, (x + 16 * a->zoom - 4 * ed_text_columns(rail,a->text_overbars) * font) / font,
           (y + (supply ? 13.6f : 40) * a->zoom) / font, rail);
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
      a->text_overbars=saved_overbars;
    }
    if (n->rail_default && n->rail_id) {
      border(a, x - 3 * a->zoom, y - 3 * a->zoom, w + 6 * a->zoom,
             h + 6 * a->zoom, cd_is_power_rail(n->type) ? 245 : 85,
             cd_is_power_rail(n->type) ? 95 : 155, cd_is_power_rail(n->type) ? 95 : 255);
    }
    if (n->rail_id)
      text(a, x + 5, y + 28 * a->zoom, n->rail_label);
    const char *variant = ed_ic_device_variant(n);
    float variant_height = variant ? 16 * a->zoom : 0;
    if (n->rail_managed && cd_needs_rails(n->type) && !is_logic_gate(n->type) && !cd_is_opamp_section(n->type) && n->type!=CD_LM386) {
      char power[48], ground[48];
      ed_rail_name(&a->doc, n->power_id, power, sizeof power);
      ed_rail_name(&a->doc, n->ground_id, ground, sizeof ground);
      snprintf(line, sizeof line,
               (n->type == CD_EEPROM1026 || n->type == CD_MCP7940N)
                   ? "P(8):%.12s"
               : n->type==CD_SCHMITT14 ? "P(14):%.12s"
               : (n->type==CD_TRANSCEIVER245 || (n->type>=CD_BUFFER244&&n->type<=CD_BUFFER541) || n->type==CD_BUFFER95) ? "P(20):%.12s"
               : n->type==CD_DRIVER75159 ? "P(14):%.12s"
               : cd_is_parallel(n->type) ? ((n->type==CD_SRAM4008||n->type==CD_SRAM1008)?"P(32):%.12s":"P(28):%.12s")
               : ed_standard_ic(n->type) ? "P(16):%.12s"
               : n->type==CD_COMPARATOR686 ? "P(24):%.12s"
               : (n->type == CD_HCT573 || n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688) ? "P(20):%.12s"
               : n->type == CD_MUX2 || n->type == CD_DECODER138 || n->type == CD_DECODER42 || n->type == CD_COMPARATOR85 || n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688 || (n->type == CD_COUNTER16X || n->type == CD_COUNTER19X) ? "P(16):%.12s"
                                      : "P:%.12s",
               power);
      const EdNode *power_source=ed_rail_find(&a->doc,n->power_id);
      formatted_text(a, x + 5, y + h - 28 * a->zoom - variant_height, line,
                     power_source?power_source->text_overbars:n->text_overbars);
      snprintf(line, sizeof line,
               (n->type == CD_EEPROM1026 || n->type == CD_MCP7940N)
                   ? "G(4):%.12s"
               : n->type==CD_SCHMITT14 ? "G(7):%.12s"
               : (n->type==CD_TRANSCEIVER245 || (n->type>=CD_BUFFER244&&n->type<=CD_BUFFER541) || n->type==CD_BUFFER95) ? "G(10):%.12s"
               : n->type==CD_DRIVER75159 ? "G(7):%.12s"
               : cd_is_parallel(n->type) ? ((n->type==CD_SRAM4008||n->type==CD_SRAM1008)?"G(16):%.12s":"G(14):%.12s")
               : ed_standard_ic(n->type) ? "G(8):%.12s"
               : n->type==CD_COMPARATOR686 ? "G(12):%.12s"
               : (n->type == CD_HCT573 || n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688) ? "G(10):%.12s"
               : n->type == CD_MUX2 || n->type == CD_DECODER138 || n->type == CD_DECODER42 || n->type == CD_COMPARATOR85 || n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688 || (n->type == CD_COUNTER16X || n->type == CD_COUNTER19X) ? "G(8):%.12s"
                                      : "G:%.12s",
               ground);
      text(a, x + 5, y + h - 14 * a->zoom - variant_height, line);
    }
    if (variant) {
      float font =
          fminf(fminf(1, a->zoom),
                (w - 10 * a->zoom) / (8 * fmaxf(1, (float)strlen(variant))));
      SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                         a->pixel_scale * font);
      text(a, (x + 5 * a->zoom) / font, (y + h - 14 * a->zoom) / font, variant);
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
    }
    if (n->type == CD_SCOPE) {
      scope_frequency_text(cd_scope_period(a->runtime, i), line, sizeof line);
      float font = fminf(1, a->zoom);
      SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                         a->pixel_scale * font);
      text(a, (x + 92 * a->zoom - 4 * (float)strlen(line) * font) / font,
           (y + 40 * a->zoom) / font, line);
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
      float gx = x + 64 * a->zoom, gy = y + 64 * a->zoom, gw = w - 76 * a->zoom;
      fill(a, gx, gy, gw, 35 * a->zoom, 10, 18, 26);
      scope_plot(a, i, gx, gy, gw, 35 * a->zoom, false);
      cd_scope_info info = {0};
      cd_scope_read(a->runtime, i, NULL, 0, &info);
      if (a->zoom >= .8f) {
        fill(a, x + 8 * a->zoom, y + 102 * a->zoom, 128 * a->zoom, 22 * a->zoom,
             34, 65, 70);
        border(a, x + 8 * a->zoom, y + 102 * a->zoom, 128 * a->zoom,
               22 * a->zoom, 69, 192, 167);
        snprintf(line, sizeof line, "Trigger: %s",
                 info.held                    ? "Hold"
                 : info.mode == CD_SCOPE_AUTO ? "Run"
                 : info.capturing             ? "Busy"
                                              : "Wait");
        text(a, x + 10, y + 108 * a->zoom, line);
      }
    }
    if (rotated) {
      a->drawing_node = false;
      a->pan_x = saved_pan_x;
      a->pan_y = saved_pan_y;
      SDL_SetRenderTarget(a->renderer, parent_target);
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
      SDL_SetRenderClipRect(a->renderer, &clip);
      SDL_FRect dest = {screen_x - 8, screen_y - 8,
                        a->texture_w[i] / a->pixel_scale,
                        a->texture_h[i] / a->pixel_scale};
      SDL_Vertex vertices[4];
      for (unsigned corner = 0; corner < 4; corner++) {
        float vx =
            n->x + ((corner == 1 || corner == 2) ? dest.w - 8 : -8) / a->zoom;
        float vy = n->y + (corner >= 2 ? dest.h - 8 : -8) / a->zoom;
        ed_node_point(n, &vx, &vy, false);
        vertices[corner] = (SDL_Vertex){
            {sx(a, vx), sy(a, vy)},
            {1, 1, 1, 1},
            {(corner == 1 || corner == 2) ? 1 : 0, corner >= 2 ? 1 : 0}};
      }
      const int indices[] = {0, 1, 2, 0, 2, 3};
      /* Submit triangles separately: SDL's software quad fast path can
         treat a reflected quarter-turn as an unrotated rectangle. */
      SDL_RenderGeometry(a->renderer, a->node_texture[i], vertices, 4, indices,
                         3);
      SDL_RenderGeometry(a->renderer, a->node_texture[i], vertices, 4,
                         indices + 3, 3);
      draw_node_labels(a, n, &clip);
    }
    if (cd_resistor_elements(n->type) && !cd_isolated_resistors(n->type)) {
      float l, t, r, b;
      node_bounds(n, &l, &t, &r, &b);
      char value[48];
      ed_format_value(n->type, n->rate, value, sizeof value);
      float font = fminf(a->zoom, (r - l - 16) * a->zoom /
                                      (8 * fmaxf(1, (float)strlen(value))));
      SDL_SetRenderScale(a->renderer, a->pixel_scale * font,
                         a->pixel_scale * font);
      float label_x = n->rotation % 2
                          ? sx(a, l + 8)
                          : sx(a, (l + r) / 2) - 4 * strlen(value) * font;
      text(a, label_x / font, sy(a, t + (n->rotation % 2 ? 10 : 28)) / font,
           value);
      SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
    }
    if (rail_tap(n->type))
      draw_rail_geometry(a, i);
    if ((is_value(n->type) && n->type!=CD_POTENTIOMETER && !cd_resistor_elements(n->type)) ||
        n->type == CD_LED2 || n->type == CD_INDUCTOR)
      draw_passive_geometry(a, i, selected);
    if (is_meter(n->type))
      draw_meter_geometry(a, i, selected);
    if (cd_is_transistor(n->type))
      draw_transistor_geometry(a, i, selected);
    if (cd_is_diode(n->type))
      draw_diode_geometry(a, i, selected);
    {
      float lx,ly,lw,lh;
      if (ed_designator_label_rect(n,&lx,&ly,&lw,&lh)) {
        float font=a->zoom;
        color(a,201,213,229);
        SDL_SetRenderScale(a->renderer,a->pixel_scale*font,a->pixel_scale*font);
        text(a,sx(a,lx)/font,sy(a,ly)/font,n->designator);
        SDL_SetRenderScale(a->renderer,a->pixel_scale,a->pixel_scale);
      }
    }
    if (cd_led_failed(a->runtime, i)) {
      float cx = n->x + 56, cy = n->y + 44;
      ed_node_point(n, &cx, &cy, false);
      cx = sx(a, cx);
      cy = sy(a, cy);
      float radius = 21 * a->zoom;
      color(a, 255, 64, 64);
      for (unsigned segment = 0; segment < 48; segment++) {
        float angle = segment * 6.2831853f / 48,
              next = (segment + 1) * 6.2831853f / 48;
        SDL_RenderLine(a->renderer, cx + radius * cosf(angle),
                       cy + radius * sinf(angle), cx + radius * cosf(next),
                       cy + radius * sinf(next));
      }
      SDL_RenderLine(a->renderer, cx - radius, cy - radius, cx + radius,
                     cy + radius);
      SDL_RenderLine(a->renderer, cx - radius, cy + radius, cx + radius,
                     cy - radius);
      text(a, cx - 24, cy - radius - 14, "FAILED");
    }
  }
  a->text_overbars=false;
}

/* Validate or draw a component illustration referenced by the Guide. */
static bool help_symbol(App *a, const char *name, float x, float y, float w,
                        float h, bool draw) {
  int type = cd_type_parse(name);
  if (type < 0 || !ed_available((cd_type)type))
    return false;
  if (!draw)
    return true;
  EdDocument *saved = malloc(sizeof *saved);
  if (!saved)
    return false;
  *saved = a->doc;
  cd_circuit *runtime = a->runtime;
  float zoom = a->zoom, px = a->pan_x, py = a->pan_y;
  int selected = a->selected;
  bool selection[CD_MAX_NODES];
  memcpy(selection, a->selection, sizeof selection);
  memset(&a->doc, 0, sizeof a->doc);
  ed_add(&a->doc, (cd_type)type, 0, 0);
  /* Use the very same component renderer as the canvas, with no live circuit.
   */
  a->doc.node[0].rail_managed = false;
  a->runtime = NULL;
  a->selected = -1;
  memset(a->selection, 0, sizeof a->selection);
  memset(a->wire_selection, 0, sizeof a->wire_selection);
  float nw = ed_node_width(&a->doc.node[0]), nh = ed_node_height(&a->doc.node[0]);
  a->zoom = fminf((w - 12) / nw, (h - 12) / nh);
  a->pan_x = x + (w - nw * a->zoom) / 2;
  a->pan_y = y + (h - nh * a->zoom) / 2;
  SDL_Rect clip;
  bool clipped = SDL_RenderClipEnabled(a->renderer);
  SDL_GetRenderClipRect(a->renderer, &clip);
  draw_nodes(a, clip);
  *(&a->doc) = *saved;
  free(saved);
  a->runtime = runtime;
  a->zoom = zoom;
  a->pan_x = px;
  a->pan_y = py;
  a->selected = selected;
  memcpy(a->selection, selection, sizeof selection);
  SDL_SetRenderClipRect(a->renderer, clipped ? &clip : NULL);
  return true;
}

#include "canvas_export.h"
/* Calculate the opacity of the temporary power-rail hint. */
static float power_hint_alpha(const App *a, Uint64 now) {
  return now >= a->power_hint_until
             ? 0
             : fminf(1, (float)(a->power_hint_until - now) / 1500.f);
}
/* Draw the power hint. */
static void draw_power_hint(App *a) {
  float alpha = power_hint_alpha(a, SDL_GetTicks());
  if (alpha <= 0)
    return;
  const char *lines[] = {"Place POWER and GROUND components first.",
                         "Both are in the POWER section.",
                         "Then choose the component you need."};
  float font = fminf(1.25f, (WIDTH - 64) / 344.f), w = 344 * font,
        h = 92 * font;
  float x = (WIDTH - w) / 2.f, y = (HEIGHT - h) / 2.f;
  SDL_BlendMode old;
  SDL_GetRenderDrawBlendMode(a->renderer, &old);
  SDL_SetRenderDrawBlendMode(a->renderer, SDL_BLENDMODE_BLEND);
  for (int halo = 12; halo > 0; halo--) {
    SDL_FRect r = {x - halo, y - halo, w + 2 * halo, h + 2 * halo};
    SDL_SetRenderDrawColor(a->renderer, 65, 220, 190,
                           (Uint8)(alpha * (14 - halo) * 2));
    SDL_RenderRect(a->renderer, &r);
  }
  SDL_FRect panel = {x, y, w, h};
  SDL_SetRenderDrawColor(a->renderer, 18, 35, 46, (Uint8)(alpha * 245));
  SDL_RenderFillRect(a->renderer, &panel);
  SDL_SetRenderDrawColor(a->renderer, 85, 240, 205, (Uint8)(alpha * 255));
  SDL_RenderRect(a->renderer, &panel);
  SDL_SetRenderScale(a->renderer, a->pixel_scale * font, a->pixel_scale * font);
  for (unsigned row = 0; row < 3; row++) {
    SDL_SetRenderDrawColor(a->renderer, 225, 255, 244, (Uint8)(alpha * 255));
    cd_font_text(&a->font, a->renderer,
                 (WIDTH / 2.f - 4 * strlen(lines[row]) * font) / font,
                 (y + (20 + 24 * (float)row) * font) / font, lines[row]);
  }
  SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
  SDL_SetRenderDrawBlendMode(a->renderer, old);
}
#include "launch_splash.h"
/* Draw the editor canvas, panels, toolbar, and active overlays. */
static void render(App *a) {
  ed_bus_sync(&a->doc);
  update_window_title(a);
  if (a->invaders.active) { draw_invaders(a); return; }
  color(a, 14, 20, 29);
  SDL_RenderClear(a->renderer);
  fill(a, 0, 0, WIDTH, TOP - 8, 22, 31, 44);
  char line[256];
  static const char *const ui_labels[] = {"-", "+", "Reset"};
  for (unsigned i = 0; i < 3; i++)
    button(a, toolbar_ui_x(a, i), 10, toolbar_ui_width(i), ui_labels[i], false);
  if (WIDTH >= 1000) {
    snprintf(line, sizeof line, "UI %.0f%%", a->pixel_scale / a->dpi * 100);
    text(a, WIDTH - 184, 20, line);
  }
  for (unsigned i = 0; i < 14; i++) {
    if (i > 0 && i < 4)
      continue;
    float width, x = toolbar_rect(a, i, &width), scale = toolbar_scale(a);
    if (toolbar_separator(i)) {
      color(a, 75, 94, 115);
      float previous_width = 0;
      float previous_x = toolbar_rect(a, toolbar_previous(i), &previous_width);
      float divider_x = (previous_x + previous_width * scale + x) / 2;
      SDL_RenderLine(a->renderer, divider_x, 14, divider_x, 34);
    }
    SDL_SetRenderScale(a->renderer, a->pixel_scale * scale, a->pixel_scale);
    button(a, x / scale, 10, width,
           i == 0   ? "FILE"
           : i == 4 ? (a->running ? "Pause (F9)" : "Run (F9)")
                    : toolbar_names[i],
           i == 4    ? a->running
           : i == 10 ? a->show_grid
           : (i==0||i==11||i==12) ? (a->file_menu&&a->menu_root==(i==0?0u:i==11?1u:2u))
                     : false);
    SDL_SetRenderScale(a->renderer, a->pixel_scale, a->pixel_scale);
  }
  fill(a, 0, TOP - 8, LEFT, HEIGHT - (TOP - 8), 21, 29, 40);
  if (a->palette_open) {
    button(a, 16, TOP + 8, 164, a->wire_tool ? "Wire [W]" : "Select / move",
           a->tool < 0);
    button(a, LEFT - 28, TOP + 8, 20, "<", false);
    draw_palette_search(a);
    SDL_Rect palette_clip = {0, PALETTE_TOP, LEFT, BOTTOM - 72 - PALETTE_TOP};
    SDL_SetRenderClipRect(a->renderer, &palette_clip);
    for (int item = 0; item < palette_count(a); item++) {
      int t = palette_type(a, item);
      float y = PALETTE_TOP + PALETTE_ROW * (float)item - a->palette_scroll;
      fill(a, 16, y, LEFT - 32, 24, a->tool == t ? 33 : 28,
           a->tool == t ? 89 : 39, a->tool == t ? 91 : 54);
      if (t <= -20) {
        if (palette_subsection_row(t)) {
          unsigned section = (unsigned)(-t - 32);
          snprintf(line, sizeof line, "  %s %s",
                   (a->palette_subsections & (1u << section)) ? "-" : "+",
                   palette_subsection_names[section]);
        } else if (t == -31)
          snprintf(line, sizeof line, "  %s TRANSISTORS",
                   a->transistors_open ? "-" : "+");
        else if (t == -30)
          snprintf(line, sizeof line, "  %s TIMERS",
                   a->timers_open ? "-" : "+");
        else if (t == -20)
          snprintf(line, sizeof line, "  %s DIODES",
                   a->diodes_open ? "-" : "+");
        else {
          int group = -t - 21;
          snprintf(line, sizeof line, "    %s %s",
                   a->diode_group == group ? "-" : "+", diode_sections[group]);
        }
      } else if (t < -1) {
        int g = -t - 2;
        snprintf(line, sizeof line, "%s %s", a->palette_group == g ? "-" : "+",
                 palette_groups[g]);
      } else
        snprintf(
            line, sizeof line, "%s%s",
            !palette_searching(a) && t >= 0 && diode_family(t)
                ? "      "
            : !palette_searching(a) && t >= 0 && (palette_subsection(t) >= 0 ||
                         cd_is_transistor((cd_type)t) || t == CD_NE555 ||
                         t == CD_CLOCK)
                ? "    "
                : palette_searching(a)?"":"  ",
            component_full((cd_type)t));
      const char *row_label=line;
      float label_x=25;
      while(*row_label==' ') {label_x+=8;row_label++;}
      float row_scale=fminf(1,(LEFT-24-label_x)/(8*fmaxf(1,(float)strlen(row_label))));
      SDL_SetRenderScale(a->renderer,a->pixel_scale*row_scale,a->pixel_scale*row_scale);
      text(a,label_x/row_scale,(y+8)/row_scale,row_label);
      SDL_SetRenderScale(a->renderer,a->pixel_scale,a->pixel_scale);
    }
    if(palette_searching(a) && !palette_count(a)) text(a,25,PALETTE_TOP+10,"No matching components");
    SDL_SetRenderClipRect(a->renderer, NULL);
    button(a, 16, BOTTOM - 60, 184, "Timing... [Ctrl+T]", a->timing_pick != 0);
    text(a, 16, BOTTOM - 24, "G: hide gate palette");
  } else
    button(a, 4, TOP + 8, 20, "G", false);
  SDL_Rect clip = {LEFT, TOP, RIGHT - LEFT, BOTTOM - TOP};
  SDL_SetRenderClipRect(a->renderer, &clip);
  fill(a, LEFT, TOP, RIGHT - LEFT, BOTTOM - TOP, 15, 23, 33);
  draw_snap_grid(a);
  draw_sections(a);
  for (unsigned i = 0; i < a->doc.wires; i++) {
    EdWire *w = &a->doc.wire[i];
    float x, y, tx, ty;
    pin(a, w->source, !(w->flags & 1), w->output, &x, &y);
    pin(a, w->target, (w->flags & 2) != 0, w->input, &tx, &ty);
    wire_draw(a, x, y, tx, ty,
              terminal_high(a, w->source, !(w->flags & 1), w->output),
              terminal_floating(a, w->source, !(w->flags & 1), w->output),
              (int)i == a->selected_wire || a->wire_selection[i] ||
                  a->timing_result.net[ed_timing_key(w->source, !(w->flags & 1),
                                                     w->output)],
              w);
  }
  if (a->source >= 0) {
    float x, y;
    pin(a, (unsigned)a->source, a->source_out, (unsigned)a->source_pin, &x, &y);
    float tx = sx(a, snap(wx(a, a->mx))),
          ty = sy(a, snap(wy(a, a->my) - 12) + 12);
    wire_draw(a, x, y, tx, ty, false, false, true, &a->wire_draft);
    for (unsigned k = 0; k < a->wire_draft.points; k++)
      border(a, sx(a, a->wire_draft.point[k].x) - 3,
             sy(a, a->wire_draft.point[k].y) - 3, 6, 6, 250, 199, 87);
  }
  draw_nodes(a, clip);
  draw_bus_overlay(a);
  draw_blocked_routes(a);
  for (unsigned i = 0; i < 2; i++)
    if (a->timing_point[i].valid) {
      EdTimingPoint p = a->timing_point[i];
      float x, y;
      pin(a, p.node, p.out, p.pin, &x, &y);
      int index = a->timing_wire[i];
      if (index >= 0 && (unsigned)index < a->doc.wires) {
        EdWire *w = &a->doc.wire[index];
        float ax, ay, bx, by, px[ED_WIRE_VERTICES], py[ED_WIRE_VERTICES];
        pin(a, w->source, !(w->flags & 1), w->output, &ax, &ay);
        pin(a, w->target, (w->flags & 2) != 0, w->input, &bx, &by);
        unsigned vertices = wire_points(a, ax, ay, bx, by, w, px, py);
        unsigned seg = SDL_min(a->timing_segment[i], vertices - 2);
        float f = a->timing_fraction[i];
        x = px[seg] + f * (px[seg + 1] - px[seg]);
        y = py[seg] + f * (py[seg + 1] - py[seg]);
      }
      border(a, x - 6, y - 6, 12, 12, 255, 205, 75);
      color(a, 255, 205, 75);
      text(a, x + 10, y - 18, i ? "TO" : "FROM");
    }
  for (unsigned i = 0; i < a->doc.nodes; i++)
    if (a->selection[i] || a->timing_result.gate[i]) {
      float l, t, r, b;
      node_bounds(&a->doc.node[i], &l, &t, &r, &b);
      border(a, sx(a, l) - 4, sy(a, t) - 4, (r - l) * a->zoom + 8,
             (b - t) * a->zoom + 8, 73, 217, 192);
    }
  if (a->banding) {
    float l = sx(a, fminf(a->band_x, a->band_end_x));
    float t = sy(a, fminf(a->band_y, a->band_end_y));
    float w = fabsf(a->band_end_x - a->band_x) * a->zoom;
    float h = fabsf(a->band_end_y - a->band_y) * a->zoom;
    bool crossing = a->band_end_x < a->band_x;
    border(a, l, t, w, h, crossing ? 90 : 100, crossing ? 170 : 240,
           crossing ? 255 : 210);
    text(a, l + 4, t + 4,
         crossing ? "Crossing: touched" : "Window: fully inside");
  }
  if (*cd_error(a->runtime)) {
    fill(a, LEFT + 8, TOP + 8, RIGHT - LEFT - 16, 24, 112, 31, 38);
    snprintf(line, sizeof line, "%.*s", (RIGHT - LEFT - 32) / 8,
             cd_error(a->runtime));
    text(a, LEFT + 16, TOP + 16, line);
  }
  if (!*cd_error(a->runtime)) {
    EdCheckReport ground_report={0};
    ed_ground_check(&a->doc,a->runtime,&ground_report);
    if(ground_report.count) {
      unsigned selected=0;
      for(unsigned i=0;i<ground_report.count;i++)
        if(ground_report.finding[i].severity==ED_CHECK_WARNING) {selected=i;break;}
      const EdCheckFinding *issue=&ground_report.finding[selected];
      const char *message=issue->text;
      EdTextRow rows[16];
      size_t columns = (size_t)fmaxf(4, (RIGHT - LEFT - 32) / 8.f);
      size_t count = nt_wrap(message, columns, rows, 16);
      bool warning=issue->severity==ED_CHECK_WARNING;
      fill(a, LEFT + 8, TOP + 8, RIGHT - LEFT - 16, 12 + 18 * (float)count,
           warning?81:27,warning?61:49,warning?24:65);
      for (size_t row = 0; row < count; row++) {
        snprintf(line, sizeof line, "%.*s",
                 (int)(rows[row].end - rows[row].start),
                 message + rows[row].start);
        text(a, LEFT + 16, TOP + 16 + 18 * (float)row, line);
      }
    }
  }
  draw_new_canvas(a);
  SDL_SetRenderClipRect(a->renderer, NULL);
  fill(a, RIGHT, TOP - 8, WIDTH - RIGHT, HEIGHT - (TOP - 8), 21, 29, 40);
  if (a->inspector_open) {
    SDL_Rect inspector_clip = {RIGHT, TOP, WIDTH - RIGHT, BOTTOM - TOP - 72};
    SDL_SetRenderClipRect(a->renderer, &inspector_clip);
    a->draw_y = TOP - 104 - a->inspector_scroll;
    text(a, (RIGHT + 24), 120, "INSPECTOR");
    if (a->selected >= 0) {
      EdNode *n = &a->doc.node[a->selected];
      snprintf(line, sizeof line, "NODE %d / %s", a->selected,
               n->section_box?"SECTION BOX":component_full(n->type));
      if (ed_ref_category(n->type) >= 0) {
        snprintf(line,sizeof line,"Designator: %s [Ctrl F2]",*n->designator?n->designator:"(none)");
        button(a,RIGHT+24,148,208,line,false);
      } else text(a, (RIGHT + 24), 156, line);
      snprintf(line, sizeof line, "Position: %.0f, %.0f", n->x, n->y);
      text(a, (RIGHT + 24), 184, line);
      snprintf(line, sizeof line, "Inputs %u  Outputs %u", n->inputs,
               ed_visible_outputs(n));
      text(a, (RIGHT + 24), 206, line);
      if (is_meter(n->type)) {
        double reading;
        if (cd_meter_reading(a->runtime, (unsigned)a->selected, &reading))
          snprintf(line, sizeof line,
                   n->type == CD_VOLTMETER ? "Reading: %.3f V"
                                           : "Reading: %.3f mA",
                   n->type == CD_VOLTMETER ? reading : reading * 1000);
        else
          snprintf(line, sizeof line, "Reading: %s",
                   *cd_error(a->runtime) ? "FAULT" : n->meter_mode&&cd_meter_instantaneous(a->runtime,(unsigned)a->selected,&reading)?"WAIT":"FLOAT");
      } else if(cd_is_marker(n->type)) {
        double v;
        if(!a->depowered&&cd_get_voltage(a->runtime,a->selected,true,0,&v)&&!cd_is_floating(a->runtime,a->selected,true,0))snprintf(line,sizeof line,"Rail: %+.4g V",v);
        else snprintf(line,sizeof line,"Rail: %s",a->depowered?"OFF":"NO REFERENCE");
      } else if(cd_is_opamp(n->type)||n->type==CD_LM386||n->type==CD_SN76489){
        double v=0;unsigned pin=n->type==CD_SN76489?1:0;
        if(cd_get_voltage(a->runtime,a->selected,true,pin,&v)&&isfinite(v))snprintf(line,sizeof line,"Output: %+.4g V",v);
        else snprintf(line,sizeof line,"Output: UNKNOWN / unpowered");
      } else if(n->type==CD_PSG_PLAYER){bool playing=false;cd_psg_player_status(a->runtime,a->selected,&playing,NULL,NULL);snprintf(line,sizeof line,"Player: %s",playing?"playing":"stopped");
      } else if(n->type==CD_SPEAKER){double watts=0;bool over=false;
        if(cd_speaker_status(a->runtime,a->selected,&watts,&over))snprintf(line,sizeof line,"%s %.3gW / 0.5W",over?"OVERLOAD":"Speaker:",watts);
        else snprintf(line,sizeof line,"Speaker: OFF / no reference");
      } else if(n->type==CD_AUDIO_OUTPUT)snprintf(line,sizeof line,"Listening: %s %.0f%%",n->audio_mute?"MUTE":"ON",100*n->audio_volume);
      else if (n->type == CD_PWR)
        snprintf(line, sizeof line, "Supply: %+.2f V", n->supply);
      else if (cd_is_logic(n->type)) {
        cd_signal_state state = cd_logic_output_state(a->runtime, a->selected);
        snprintf(line, sizeof line, "Output: %s",
                 state == CD_UNKNOWN    ? "UNKNOWN (X)"
                 : state == CD_UNDRIVEN ? "UNDRIVEN (Z)"
                 : state == CD_HIGH     ? "HIGH"
                                        : "LOW");
      } else if (cd_led_failed(a->runtime, (unsigned)a->selected))
        snprintf(line, sizeof line, "LED: FAILED");
      else
        snprintf(line, sizeof line,
                 n->type == CD_LED2 ? "LED: %s" : "Observed: %s",
                 level(a, (unsigned)a->selected, 0)
                     ? (n->type == CD_LED2 ? "ON" : "HIGH")
                     : (n->type == CD_LED2 ? "OFF" : "LOW"));
      text(a, (RIGHT + 24), 228, line);
      snprintf(line, sizeof line, "Model: %.18s [M]",
               cd_is_opamp(n->type) ? cd_opamp_spec(n->type)->name : *n->model ? n->model : "generic");
      text(a, RIGHT + 24, 244, line);
      text(a, (RIGHT + 24), 258, "INPUT COUNT");
      snprintf(line, sizeof line, "%u %s",
               cd_is_logic(n->type) ? n->inputs - 2 : n->inputs,
               ed_variable(n->type) ? "signals (2..8)" : "(fixed)");
      text(a, (RIGHT + 24), 288, line);
      if (ed_variable(n->type)) {
        button(a, (RIGHT + 144), 278, 38, "-", false);
        button(a, (RIGHT + 194), 278, 38, "+", false);
      }
      if (n->type == CD_PWR || n->type == CD_CLOCK ||
          is_value(n->type) || n->type == CD_LED2) {
        text(a, (RIGHT + 24), 322,
             n->type == CD_PWR         ? "SUPPLY VOLTAGE (Enter)"
             : n->type == CD_LED2      ? "LED PROPERTIES (Enter)"
             : n->type == CD_POTENTIOMETER ? "WIPER POSITION (Enter)"
             : cd_is_resistor(n->type) ? "RESISTANCE / R K M"
             : is_capacitor(n->type)   ? "CAPACITANCE F/uF/nF/pF"
             : n->type == CD_CLOCK     ? "FREQUENCY / Hz"
             : n->type == CD_INDUCTOR  ? "INDUCTANCE H/mH/uH/nH"
                                       : "VALUE");
        if (n->type == CD_PWR)
          snprintf(line, sizeof line, "%+.2f V", n->supply);
        else if (n->type == CD_LED2)
          snprintf(line, sizeof line, "%s", led_colours[(unsigned)n->rate % 8]);
        else if (n->type == CD_POTENTIOMETER)
          snprintf(line, sizeof line, "%.2f%%", n->pot_position * 100);
        else
          ed_format_value(n->type, n->rate, line, sizeof line);
        text(a, (RIGHT + 24), 352, line);
        button(a, (RIGHT + 144), 342, 38, "-", false);
        button(a, (RIGHT + 194), 342, 38, "+", false);
      } else if (cd_is_logic(n->type)) {
        text(a, RIGHT + 24, 322, "DEVICE (double-click)");
        snprintf(line, sizeof line, "%.24s", n->logic.part);
        text(a, RIGHT + 24, 342, line);
        snprintf(line, sizeof line, "VCC %.3g..%.3g V", n->logic.vmin,
                 n->logic.vmax);
        text(a, RIGHT + 24, 360, line);
      } else if (cd_is_flipflop(n->type)) {
        snprintf(line, sizeof line, "%.26s (double-click)", n->model);
        text(a, RIGHT + 24, 322, line);
        snprintf(line, sizeof line, "CLK-Q %.3g ns", n->ff.clock_q_ns);
        text(a, RIGHT + 24, 342, line);
        snprintf(line, sizeof line, "Setup/hold %.3g/%.3g ns", n->ff.setup_ns,
                 n->ff.hold_ns);
        text(a, RIGHT + 24, 362, line);
      } else if (n->type == CD_NE555) {
        snprintf(line, sizeof line, "Model: %.20s", n->model);
        text(a, RIGHT + 24, 322, line);
        snprintf(line, sizeof line, "T/H/R %.3g/%.3g/%.3g ns",
                 n->timer.trigger_ns, n->timer.threshold_ns, n->timer.reset_ns);
        text(a, RIGHT + 24, 342, line);
        snprintf(line, sizeof line, "Supply %.3g..%.3g V", n->timer.vmin,
                 n->timer.vmax);
        text(a, RIGHT + 24, 362, line);
      } else
        text(a, (RIGHT + 24), 334, "No timing parameter");
      if (is_value(n->type)) {
        if (ed_increment_supported(n->type))
          snprintf(line, sizeof line, n->type == CD_POTENTIOMETER
                       ? "Increment: ON  step 1%%"
                       : "Increment: ON  step 1%s", value_units[n->increment_unit]);
        else
          snprintf(line, sizeof line, "Increment: OFF");
        text(a, RIGHT + 24, 384, line);
        text(a, RIGHT + 24, 404,
             a->increment_active ? "PREVIEW: Space / Home"
                                 : "Shift: 10  Ctrl: 100");
      }
      if (n->type == CD_UNUSED7 || is_switch(n->type) || n->type == CD_LATCH ||
          n->type == CD_TFF || n->type == CD_DFF || n->type == CD_DFFA ||
          n->type == CD_JK || n->type == CD_JKA)
        button(
            a, (RIGHT + 24), 380, 208,
            is_switch(n->type)
                ? (n->initial ? "Initial: CLOSED" : "Initial: OPEN")
                : (n->initial ? "Initial state: HIGH" : "Initial state: LOW"),
            n->initial);
      else if (cd_is_push_button(n->type))
        text(a, RIGHT + 24, 390, "Hold PRESS or hold T");
      else if (!is_value(n->type))
        text(a, (RIGHT + 24), 390, "No initial-state control");
      if (cd_is_logic(n->type)) {
        cd_signal_state state = cd_logic_output_state(a->runtime, a->selected);
        text(a, RIGHT + 24, 422,
             state == CD_UNKNOWN    ? "X: input/supply uncertain"
             : state == CD_UNDRIVEN ? "Z: undriven / starting"
                                    : "Output driven by power rails");
      }
      if (n->type == CD_UNUSED7 || is_switch(n->type))
        button(a, RIGHT + 24, 422, 208,
               is_switch(n->type) ? "Toggle switch [T]" : "Toggle IN [T]",
               false);
      if (rail_properties(n->type))
        button(a, RIGHT + 24, 422, 208, "Power rails [P]", false);
      if(n->section_box)button(a,RIGHT+24,422,208,"Style / colour...",false);
      button(a, (RIGHT + 24), 464, 208, "Delete node [Del]", false);
      text(a, (RIGHT + 24), 520, "PIN ORDER");
      unsigned row = 0;
      for (unsigned side = 0; side < 2; side++)
        for (unsigned p = 0; p < (side ? ed_visible_outputs(n) : n->inputs); p++) {
          double v = 0;
          bool ok = cd_get_voltage(a->runtime, (unsigned)a->selected, side != 0,
                                   p, &v);
          bool floating =
              cd_is_floating(a->runtime, (unsigned)a->selected, side != 0, p);
          bool unknown = cd_terminal_state(a->runtime, a->selected, side != 0,
                                           p) == CD_UNKNOWN;
          const char *name = !side ? node_pin_name(n, p)
                             : n->type == CD_CAPACITOR_POL ||
                                     n->type == CD_LED2 || is_meter(n->type)
                                 ? "-"
                             : cd_is_transistor(n->type) ? (p ? "E" : "C")
                             : n->type == CD_NE555  ? (p ? "DISCH 7" : "OUT 3")
                             : is_value(n->type)    ? "B"
                             : cd_is_logic(n->type) ? "Y"
                                                    : NULL;
          char label[12];
          if (cd_resistor_elements(n->type)) {
            snprintf(label, sizeof label, "PIN %u",
                     cd_isolated_resistors(n->type)
                         ? (side ? cd_isolated_resistors(n->type) - p
                                 : cd_isolated_resistors(n->type) + 1 + p)
                         : (side ? p + 2 : 1));
            name = label;
          }
          if (!name) {
            snprintf(label, sizeof label, "%c%u", side ? 'O' : 'I', p);
            name = label;
          }
          char pin_caption[128];name=pin_markup(name,n->text_overbars,pin_caption);
          if (unknown)
            snprintf(line, sizeof line, "%s UNKNOWN", name);
          else
            snprintf(line, sizeof line, "%s  %.3fV %s", name, v,
                     ok ? (floating ? "FLOAT" : "") : "FAULT");
          formatted_text(a, RIGHT + 24, 542 + 18 * (float)row++, line,n->text_overbars);
        }
      if (cd_is_transistor(n->type)) {
        double ib, ic, ie;
        if (cd_transistor_currents(a->runtime, (unsigned)a->selected, &ib, &ic,
                                   &ie)) {
          snprintf(line, sizeof line, "IB %.4g uA", ib * 1e6);
          text(a, RIGHT + 24, 620, line);
          snprintf(line, sizeof line, "IC %.4g mA", ic * 1000);
          text(a, RIGHT + 24, 640, line);
          snprintf(line, sizeof line, "IE %.4g mA", ie * 1000);
          text(a, RIGHT + 24, 660, line);
        }
      }
      if (n->type == CD_RESISTOR) {
        double left, right;
        if (cd_get_voltage(a->runtime, (unsigned)a->selected, false, 0,
                           &left) &&
            cd_get_voltage(a->runtime, (unsigned)a->selected, true, 0,
                           &right) &&
            !cd_is_floating(a->runtime, (unsigned)a->selected, false, 0)) {
          snprintf(line, sizeof line, "Drop %+.4g V", left - right);
          text(a, RIGHT + 24, 692, line);
        }
      }
      if (is_symbol(n->type)) {
        double current;
        if (cd_component_current(a->runtime, (unsigned)a->selected, &current)) {
          snprintf(line, sizeof line, "Current %.4g A", current);
          text(a, RIGHT + 24, 714, line);
        }
      }
    } else if (a->selected_wire >= 0 &&
               (unsigned)a->selected_wire < a->doc.wires) {
      EdWire *wire = &a->doc.wire[a->selected_wire];
      snprintf(line, sizeof line, "WIRE %d", a->selected_wire);
      text(a, RIGHT + 24, 160, line);
      snprintf(line, sizeof line, "Node %u to node %u", wire->source,
               wire->target);
      text(a, RIGHT + 24, 188, line);
      double volts = 0;
      if (cd_get_voltage(a->runtime, wire->source, !(wire->flags & 1),
                         wire->output, &volts) &&
          !cd_is_floating(a->runtime, wire->source, !(wire->flags & 1),
                          wire->output))
        snprintf(line, sizeof line,
                 isfinite(volts) ? "Voltage: %+.3f V" : "Voltage: UNKNOWN",
                 volts);
      else
        snprintf(line, sizeof line, a->depowered ? "Voltage: unpowered" : "Floating (no defined voltage)");
      text(a, RIGHT + 24, 208, line);
      text(a, RIGHT + 24, 236, "Drag a segment to move");
      text(a, RIGHT + 24, 256, "its route; pins stay put.");
      text(a, RIGHT + 24, 280, "Delete: remove wire");
      text(a, RIGHT + 24, 308, "Double-click: branch");
      text(a, RIGHT + 24, 336, "Ctrl+Z: undo");
    } else {
      text(a, (RIGHT + 24), 160, "Select a gate to inspect");
      text(a, (RIGHT + 24), 180, "its pins and settings.");
    }
    a->draw_y = 0;
    SDL_SetRenderClipRect(a->renderer, NULL);
    text(a, RIGHT + 24, BOTTOM - 64, "Wheel here: scroll details");
    text(a, RIGHT + 24, BOTTOM - 44, "Wheel: zoom | Ctrl+drag: pan");
    text(a, RIGHT + 24, BOTTOM - 24, "I: hide properties");
  }
  button(a, WIDTH - 24, TOP + 8, 20, a->inspector_open ? ">" : "I", false);
  fill(a, 0, BOTTOM, WIDTH, 60, 22, 31, 44);
  if (a->capacity_notice) {
    const char *counts = strstr(a->message, ". Needs ");
    if (counts) {
      snprintf(line, sizeof line, "%.*s", (int)(counts - a->message), a->message);
      text(a, 16, BOTTOM + 10, line);
      text(a, 16, BOTTOM + 26, counts + 2);
      text(a, 16, BOTTOM + 42, ED_LIMITS_HINT);
    } else {
      snprintf(line, sizeof line, "%.*s", (WIDTH - 380) / 8, a->message);
      text(a, 16, BOTTOM + 14, line);
      text(a, 16, BOTTOM + 38, ED_LIMITS_HINT);
    }
  } else if (a->zoom_notice) {
    float effective = a->pixel_scale / a->dpi;
    snprintf(line, sizeof line, "UI zoom %.0f%%%s", effective * 100,
             effective < a->ui_scale - .01f ? " (limited by window size)" : "");
    color(a, 255, 231, 174);
    cd_font_styled_text(&a->font, a->renderer, 16, BOTTOM + 14, line, 1);
#ifdef __APPLE__
    const char *shortcut = "Command+Keypad 0 to reset";
#else
    const char *shortcut = "Ctrl+Keypad 0 to reset";
#endif
    cd_font_styled_text(&a->font, a->renderer, 16, BOTTOM + 38, shortcut, 1);
  } else {
    snprintf(line, sizeof line, "%s%.*s", dirty(a) ? "* " : "", (WIDTH - 390) / 8,
             *a->doc.title ? a->doc.title : (*a->path ? a->path : "(empty title)"));
    text(a, 16, BOTTOM + 14, line);
    snprintf(line, sizeof line, "%.*s", (WIDTH - 432) / 8,
             a->recovery_disk_paused ? "Auto recovery paused: low/unavailable disk space. Free space or check the recovery folder."
                                      : a->message);
    text(a, 16, BOTTOM + 38, line);
  }
  draw_speed(a);
  if (a->elapsed > 0 && a->elapsed < .001)
    snprintf(line, sizeof line, "t=%.3g%s Zoom %.0f%% UI %.0f%%",
             a->elapsed * (a->elapsed < 1e-6 ? 1e9 : 1e6),
             a->elapsed < 1e-6 ? "ns" : "us", a->zoom * 100,
             a->pixel_scale / a->dpi * 100);
  else
    snprintf(line, sizeof line, "t=%.2fs Zoom %.0f%% UI %.0f%%", a->elapsed,
             a->zoom * 100, a->pixel_scale / a->dpi * 100);
  if (a->running && a->speed_measured)
    snprintf(line, sizeof line, "t=%.3gs Actual %.2fx%s", a->elapsed,
             a->actual_speed, a->actual_speed < a->speed * .9 ? " LIMIT" : "");
  text(a, WIDTH - 350, BOTTOM + 14, line);
  int owner = child_window(a), page = child_window_page(a, owner);
  if (owner != a->child_owner || page != a->child_page)
    a->child_focus = -1;
  a->child_owner = owner;
  a->child_page = page;
  a->child_count = 0;
  a->child_collecting = owner == -1;
  if (a->help)
    draw_help(a);
  a->child_collecting = owner == -2;
  analyser_draw(a);
  a->child_collecting = a->modal != 0;
  if(bu_form_active(a)) {
    draw_bus_form(a);
  } else if(a->modal==ED_MODAL_TITLE || a->modal==ED_MODAL_AUTOSAVE || a->modal==ED_MODAL_RECOVERY_LOCATION) {
    draw_design_settings(a);
  } else if(a->modal==ED_MODAL_SECTION) {
    draw_section_window(a);
  } else if (a->modal == ED_MODAL_LIMITS) {
    draw_limits_window(a);
  } else if (a->modal == 32) {
    draw_overbar_window(a);
  } else if (a->modal >= 27 && a->modal <= 32) {
    draw_designators_window(a);
  } else if (a->modal == 26) {
    draw_rail_delete_warning(a);
  } else if (a->modal == 25) {
    draw_examples_window(a);
  } else if(a->modal==ED_MODAL_AUDIO){
    draw_audio_window(a);
  } else if(a->modal==ED_MODAL_REGULATOR){
    draw_regulator_window(a);
  } else if(a->modal==ED_MODAL_AC){
    draw_ac_window(a);
  } else if (a->modal == 24) {
    draw_check_window(a);
  } else if (a->modal == 23) {
    draw_net_label_window(a);
  } else if (a->modal == 22) {
    draw_truth_window(a);
  } else if (a->modal == 19 || a->modal == 20) {
    draw_hardware_window(a);
  } else if (a->modal == 21) {
    draw_utility_window(a);
  } else if (a->modal == 18) {
    draw_eeprom_window(a);
  } else if (a->modal == 17) {
    float w = fminf(600, WIDTH - 24), h = 180, x = (WIDTH - w) / 2,
          y = (HEIGHT - h) / 2;
    fill(a, x, y, w, h, 27, 40, 55);
    border(a, x, y, w, h, 69, 192, 167);
    text(a, x + 20, y + 24, "UNSAVED CIRCUIT");
    text(a, x + 20, y + 62, "This circuit has unsaved changes. Discard them?");
    button(a, x + 20, y + 104, 168, "Discard changes", false);
    button(a, x + w - 132, y + 104, 112, "Cancel", a->child_focus < 0);
    text(a, x + 20, y + 152, "Tab: choose   Enter: confirm   Escape: cancel");
  } else if (a->modal == 16) {
    draw_note_window(a);
  } else if (a->modal == 15) {
    draw_header_window(a);
  } else if (a->modal == 14) {
    float x, y, w;
    increment_box(a, &x, &y, &w);
    fill(a, x, y, w, 252, 27, 40, 55);
    border(a, x, y, w, 252, 69, 192, 167);
    text(a, x + 20, y + 24, "Apply the previewed value?");
    text(a, x + 20, y + 56, "Apply keeps the new value. Discard restores the original.");
    text(a, x + 20, y + 80, "Both continue with the action you just tried.");
    text(a, x + 20, y + 104, "Keep adjusting stays with the current preview.");
    static const char *const labels[] = {
        "Apply & continue", "Discard & continue", "Keep adjusting"};
    for (unsigned choice = 0; choice < INCREMENT_CHOICES; choice++)
      button(a, increment_button_x(x, w, choice), y + 144, increment_button_width(w),
             labels[choice], a->increment_choice == choice);
    text(a, x + 20, y + 188, "Tab / arrows: focus   Enter: activate   Space: apply");
    text(a, x + 20, y + 212, "Esc: keep adjusting   Home restores the value while adjusting.");
  } else if (a->modal == 13) {
    draw_bjt_window(a);
  } else if (a->modal == 12) {
    draw_about(a);
  } else if (a->modal == 11) {
    draw_diode_window(a);
  } else if (a->modal == 10) {
    draw_timing_window(a);
  } else if (a->modal == 9) {
    draw_rail_window(a);
  } else if (a->modal == 8) {
    draw_logic_window(a);
  } else if (a->modal == 6 || a->modal == 7) {
    draw_scope_window(a);
  } else if (a->modal == 4) {
    float dx = (WIDTH - 560) / 2.0f, dy = (HEIGHT - 360) / 2.0f;
    fill(a, dx, dy, 560, 360, 27, 40, 55);
    border(a, dx, dy, 560, 360, 69, 192, 167);
    title(a, dx + 24, dy + 24, "GENERIC LED PROPERTIES");
    snprintf(line, sizeof line, "Model: %.30s", a->led_model);
    text(a, dx + 24, dy + 72, line);
    button(a, dx + 400, dy + 62, 56, "Prev", a->led_field == 3);
    button(a, dx + 464, dy + 62, 56, "Next", a->led_field == 3);
    for (unsigned colour = 0; colour < 8; colour++)
      button(a, dx + 24 + 128 * (colour % 4), dy + 110 + 44 * (colour / 4), 120,
             led_colours[colour], a->colour_choice == colour);
    text(a, dx + 24, dy + 206, "Forward voltage (V)");
    text(a, dx + 224, dy + 206, "Max current (mA)");
    for (unsigned field = 0; field < 2; field++) {
      float x = dx + 24 + 200 * field;
      bool active = a->led_field == field;
      fill(a, x, dy + 224, 144, 32, active ? 35 : 13, active ? 88 : 23,
           active ? 100 : 33);
      border(a, x, dy + 224, 144, 32, 69, active ? 217 : 100, 167);
      child_control(a, x, dy + 224, 144, 32, true);
      const char *value = active ? a->input : a->led_text[field];
      text(a, x + 12, dy + 236, value);
      if (active && (SDL_GetTicks() / 500) % 2 == 0)
        fill(a, x + 12 + 8 * a->caret, dy + 230, 2, 18, 110, 245, 206);
    }
    button(a, dx + 400, dy + 224, 120, "Apply", false);
    button(a, dx + 400, dy + 264, 120, "Cancel", false);
    text(a, dx + 24, dy + 282, "Tab: move focus");
    text(a, dx + 24, dy + 306,
         "Enter applies. Escape cancels. F2 reloads config.");
    snprintf(line, sizeof line, "%.*s", 64, a->message);
    text(a, dx + 24, dy + 334, line);
  } else if (a->modal) {
    float dw = modal_width(a), dx = (WIDTH - dw) / 2.0f,
          dy = (HEIGHT - 240) / 2.0f;
    fill(a, dx, dy, dw, 240, 27, 40, 55);
    border(a, dx, dy, dw, 240, 69, 192, 167);
    title(a, dx + 26, dy + 30,
          frequency_value(a) ? "CLOCK FREQUENCY"
          : a->modal == 5    ? "CLOCK OUTPUT VOLTS"
          : power_value(a)   ? "SET SUPPLY VOLTAGE"
          : a->modal == 1    ? "OPEN CIRCUIT"
          : a->modal == 2    ? "SAVE CIRCUIT AS"
                             : "SET COMPONENT VALUE");
    bool split = split_value(a);
    text(a, dx + 26, dy + 72,
         frequency_value(a) ? "0.0000 to 999.0000"
         : power_value(a)   ? "-20.00 to +20.00 V"
         : split            ? "VALUE"
         : a->modal == 3
             ? "Enter a component value."
             : "Enter a .lg path. Ctrl+V pastes. Ctrl+A selects all.");
    if (split)
      text(a, dx + dw - 226, dy + 72, "UNIT");
    float field_w = (split || power_value(a)) ? 112 : dw - 52;
    fill(a, dx + 26, dy + 98, field_w, 36, a->replace_text ? 35 : 13,
         a->replace_text ? 88 : 23, a->replace_text ? 100 : 33);
    border(a, dx + 26, dy + 98, field_w, 36, 69, a->unit_focus ? 100 : 192,
           167);
    size_t visible = (size_t)((field_w - 24) / 8);
    size_t offset = a->caret > visible ? a->caret - visible : 0;
    char shown[ED_PATH_MAX];
    snprintf(shown, sizeof shown, "%.*s", (int)visible, a->input + offset);
    text(a, dx + 38, dy + 112, shown);
    child_control(a, dx + 26, dy + 98, field_w, 36, true);
    if (power_value(a))
      text(a, dx + 150, dy + 112, "V");
    if (!a->unit_focus && (SDL_GetTicks() / 500) % 2 == 0)
      fill(a, dx + 38 + 8 * (a->caret - offset), dy + 108, 2, 18, 110, 245,
           206);
    if (split) {
      unsigned first = unit_first(a);
      unsigned count = unit_count(a);
      for (unsigned u = 0; u < count; u++) {
        float ux = dx + dw - 226 + 50 * u;
        bool active = a->value_unit == first + u;
        fill(a, ux, dy + 98, 46, 36, active ? 35 : 13, active ? 104 : 23,
             active ? 100 : 33);
        border(a, ux, dy + 98, 46, 36, 69, active ? 217 : 100, 167);
        text(a, ux + 8, dy + 112, value_units[first + u]);
        child_control(a, ux, dy + 98, 46, 36, false);
      }
    }
    bool passive_value = a->modal == 3 && a->selected >= 0 &&
                         is_value(a->doc.node[a->selected].type);
    if(passive_value && a->doc.node[a->selected].type==CD_POTENTIOMETER) {
      snprintf(line,sizeof line,"Wiper: %.0f%%  (A=0%%, B=100%%)",a->pot_edit*100);
      text(a,dx+26,dy+145,line);
      fill(a,dx+26,dy+167,dw-52,3,69,100,167);
      fill(a,dx+23+(dw-52)*a->pot_edit,dy+161,6,15,69,217,167);
      text(a,dx+26,dy+192,"Click wiper scale. Enter: apply  Esc: cancel");
    } else if (passive_value) {
      text(a, dx + 26, dy + 158,
           ed_increment_supported(a->doc.node[a->selected].type)
               ? "Increment keys enabled by type config"
               : "Increment keys disabled by type config");
      text(a, dx + 26, dy + 192, "Enter: apply  Esc: cancel  Tab: move focus");
    } else if (frequency_value(a)) {
      button(a, dx + 26, dy + 150, 88, "Apply", false);
      button(a, dx + 128, dy + 150, 88, "Cancel", false);
      text(a, dx + 26, dy + 190, "Enter: apply  Esc: cancel  Tab: move focus");
    } else
      text(a, dx + 26, dy + 158,
           power_value(a)
               ? "Enter: apply   Esc: cancel"
               : "Enter: confirm   Escape: cancel   Tab: move focus");
    char message[256];
    snprintf(message, sizeof message, "%.*s", (int)(dw - 52) / 8, a->message);
    text(a, dx + 26, dy + ((frequency_value(a) || passive_value) ? 216 : 194),
         message);
  }
  draw_designator_property(a);
  a->child_collecting = false;
  if (a->child_focus >= (int)a->child_count)
    a->child_focus = -1;
  if (a->child_focus < 0 && a->child_count == 1 && a->child_controls[0].dismiss) {
    SDL_FRect b = a->child_controls[0].bounds;
    border(a, b.x, b.y, b.w, b.h, 255, 225, 137);
  }
  draw_power_hint(a);
  draw_file_menu(a);
  if (a->splash_visible)
    draw_launch_splash(a);
}
/* Initialise SDL and the editor, then run the event and simulation loop. */
int main(int argc, char **argv) {
  if (argc > 2) {
    fprintf(stderr, "Usage: circuit-dreams-editor [FILE.lg]\n");
    return 2;
  }
  if (argc == 2 && strlen(argv[1]) >= ED_PATH_MAX) {
    fprintf(stderr, "Circuit path is too long\n");
    return 2;
  }
  SDL_SetAppMetadata("Circuit Dreams", CD_APP_VERSION, CD_DESKTOP_ID);
  SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "permonitorv2");
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  App *a = calloc(1, sizeof *a);
  if (!a) {
    SDL_Quit();
    return 1;
  }
  a->selected_wire = a->drag_wire = -1;
  a->recovery_lock = ED_RECOVERY_UNLOCKED;
  a->tool = a->selected = a->source = a->drag = -1;
  a->push_node = -1;
  a->analyser_pick=-1;a->bus_entry_node=-1;
  a->zoom = 1;
  a->speed = 1;
  a->palette_open = true;
  a->inspector_open = false;
  a->ui_scale = DEFAULT_UI_SCALE;
  a->depowered = true;
  a->splash_visible = true;
  a->show_grid = true;
  load_defaults(a);
  a->pending_limits = ed_limits_current();
  designators_initialize(a);
  recent_initialize(a);
  invaders_preferences(a);
  scale_preferences(a, false);
  design_directory_preferences(a, false);
  a->pan_x = LEFT + 48;
  a->pan_y = TOP + 56;
  if (!SDL_CreateWindowAndRenderer(
          "Circuit Dreams", START_WIDTH, START_HEIGHT,
          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &a->window,
          &a->renderer)) {
    fprintf(stderr, "Window: %s\n", SDL_GetError());
    free(a->rail_placement_before);
    free(a->clipboard_doc);
    free(a);
    SDL_Quit();
    return 1;
  }
  cd_set_window_icon(a->window);
  {
    float density = SDL_GetWindowPixelDensity(a->window),
          dpi = SDL_GetWindowDisplayScale(a->window);
    float units = density > 0 && dpi > 0 ? dpi / density : 1;
    int w = (int)lroundf(START_WIDTH * units),
        h = (int)lroundf(START_HEIGHT * units);
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(a->window),
                                   &usable)) {
      w = (int)fminf((float)w, usable.w * .94f);
      h = (int)fminf((float)h, usable.h * .90f);
    }
    SDL_SetWindowSize(a->window, w, h);
    SDL_MaximizeWindow(a->window);
  }
  size_t history_bytes = history_slot_bytes(ed_limits_current());
  a->history_data = malloc(2 * ED_HISTORY * history_bytes);
  if (a->history_data) {
    for (unsigned i = 0; i < ED_HISTORY; i++) {
      a->undo[i] = a->history_data + i * history_bytes;
      a->redo[i] = a->history_data + (i + ED_HISTORY) * history_bytes;
    }
  }
  SDL_SetWindowMinimumSize(a->window, 960, 480);
  ensure_scale_window(a);
  update_view(a);
  SDL_SetRenderVSync(a->renderer, 1);
  if (!rebuild(a)) {
    fprintf(stderr, "%s\n", a->message);
    free(a->history_data);
    for (unsigned i = 0; i < CD_MAX_NODES; i++)
      SDL_DestroyTexture(a->node_texture[i]);
    SDL_DestroyTexture(a->label_texture);
    cd_font_destroy(&a->font);
    SDL_DestroyRenderer(a->renderer);
    SDL_DestroyWindow(a->window);
    free(a->rail_placement_before);
    free(a->clipboard_doc);
    free(a);
    SDL_Quit();
    return 1;
  }
  notice(a, !a->history_data ? "Unable to allocate undo and redo history"
            : *a->defaults_message
                ? a->defaults_message
                : "Unpowered. Run applies power. G: palette | I: properties "
                  "| Tab: canvas focus | F1: help");
  recovery_preferences(a, false);
  bool restored_recovery = recovery_start(a);
  if (argc == 2 && !restored_recovery) {
    char error[256] = {0};
    if (ed_load(&a->doc, argv[1], error, sizeof error) &&
        ed_property_power(&a->doc, error, sizeof error) && rebuild(a)) {
      a->saved = a->doc;
      snprintf(a->path, sizeof a->path, "%s", argv[1]);
      remember_design_directory(a, argv[1]);
      fit(a);
      notice(a, "Opened circuit, unpowered. Click Run to apply power");
    designators_review_open(a);
    } else {
      if (!*error) snprintf(error, sizeof error, "%s", a->message);
      memset(&a->doc, 0, sizeof a->doc);
      notice(a, error);
    }
  }
  if (*a->designator_error && !a->modal) designators_open(a,29);
  if (restored_recovery && !a->modal) save(a,true);
  recovery_tick(a,SDL_GetTicks());
  {
    Uint64 last = SDL_GetPerformanceCounter(), last_frame = 0;
    Uint64 rtc_wall_last = SDL_GetPerformanceCounter();
    Uint64 blink_phase = SDL_GetTicks() / 500;
    bool dirty_frame = true, was_active = false;
    while (!a->quit) {
      Uint64 ticks = SDL_GetTicks();
      bool active = simulation_active(a);
      bool rtc_interval_paused = !active;
      bool hint = power_hint_alpha(a, ticks) > 0;
      int wait = redraw_wait(active || hint || invaders_animating(a), dirty_frame,
                             a->modal || a->speed_edit ||
                                 cd_rtcc_wall_active(a->runtime),
                             ticks, last_frame);
      if (about_cat_visible(a)) {
        int cat_wait;
        if (about_cat_frame_at(a, ticks) != a->about_cat_frame)
          cat_wait = ticks >= last_frame + 17 ? 0 : (int)(last_frame + 17 - ticks);
        else
          cat_wait = ABOUT_CAT_FRAME_MS - (int)((ticks - a->about_cat_started) % ABOUT_CAT_FRAME_MS);
        if (wait < 0 || wait > cat_wait) wait = cat_wait;
      }
      /* Wake for autosave even when the idle UI would otherwise wait forever. */
      if (a->autosave_enabled && a->recovery_timer_started && (wait < 0 || wait > 1000)) wait = 1000;
      if (a->dialog_pending) {
        if (SDL_SetAtomicInt(&file_dialog_delivery_failed, 0)) {
          a->dialog_pending = false;
          SDL_DestroySurface(a->pending_export);
          a->pending_export = NULL;
          notice(a, "File dialog result could not be delivered. Try again.");
          dirty_frame = true;
          wait = 0;
        } else if (wait < 0 || wait > 100) {
          wait = 100;
        }
      }
      SDL_Event e;
      bool received = wait < 0 ? SDL_WaitEvent(&e)
                      : wait   ? SDL_WaitEventTimeout(&e, wait)
                               : SDL_PollEvent(&e);
      if (received) {
        do {
          SDL_ConvertEventToRenderCoordinates(a->renderer, &e);
          int owner_before = child_window(a);
          int page_before = child_window_page(a, owner_before);
          int guide_scroll_before = a->help_scroll;
          event(a, &e);
          if (owner_before != child_window(a) ||
              page_before != child_window_page(a, owner_before) ||
              (owner_before == -1 && guide_scroll_before != a->help_scroll)) {
            a->child_count = 0;
            a->child_focus = -1;
          }
          dirty_frame = true;
        } while (SDL_PollEvent(&e));
      }
      if (a->quit)
        break;
      ticks = SDL_GetTicks();
      if (about_cat_visible(a) && about_cat_frame_at(a, ticks) != a->about_cat_frame)
        dirty_frame = true;
      if ((a->modal || a->speed_edit || cd_rtcc_wall_active(a->runtime)) &&
          ticks / 500 != blink_phase)
        dirty_frame = true;
      blink_phase = ticks / 500;
      cd_transformer_monitor(a->runtime, transformer_window(a) ? a->selected : -1);
      active = simulation_active(a);
      Uint64 now = SDL_GetPerformanceCounter();
      invaders_tick(a,now);
      double rtc_wall_dt =
          (double)(now - rtc_wall_last) / (double)SDL_GetPerformanceFrequency();
      rtc_wall_last = now;
      if (rtc_interval_paused && cd_rtcc_wall_active(a->runtime)) {
        if (!cd_rtcc_wall_tick(a->runtime, rtc_wall_dt))
          notice(a, cd_error(a->runtime));
        ed_memory_sync(&a->doc, a->runtime);
      }
      if (!active || !was_active)
        last = now; /* Pausing or waiting for input must not accumulate time. */
      was_active = active;
      if ((dirty_frame || active || hint || invaders_animating(a)) && ticks >= last_frame + 17) {
        double dt =
            (double)(now - last) / (double)SDL_GetPerformanceFrequency();
        last = now;
        advance_frame(a, dt);
        circuit_audio_service(a);
        SDL_WindowFlags flags = SDL_GetWindowFlags(a->window);
        if (!(flags & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN))) {
          render(a);
          SDL_RenderPresent(a->renderer);
        }
        last_frame = ticks;
        dirty_frame = false;
      }
      ed_bus_sync(&a->doc);
      bool was_disk_paused=a->recovery_disk_paused,was_recovery_failed=a->recovery_failed;
      recovery_tick(a, SDL_GetTicks());
      if(was_disk_paused!=a->recovery_disk_paused||was_recovery_failed!=a->recovery_failed)dirty_frame=true;
      if (received || a->help) collect_memories(a);
    }
  }
  recovery_clear(a); /* Normal quit follows save/discard confirmation. */
  if (a->recovery_lock != ED_RECOVERY_UNLOCKED) recovery_unlock(a->recovery_lock);
  circuit_audio_destroy(a);
  li_audio_destroy(&a->arcade.audio);
  cd_destroy(a->runtime);
  ed_audio_clear();
  for (unsigned i = 0; i < CD_MAX_NODES; i++)
    SDL_DestroyTexture(a->node_texture[i]);
  SDL_DestroyTexture(a->label_texture);
  cd_font_destroy(&a->font);
  SDL_DestroyRenderer(a->renderer);
  SDL_DestroyWindow(a->window);
  SDL_DestroySurface(a->pending_export);
  SDL_DestroyTexture(a->about_cat_texture);
  free(a->rail_placement_before);
  free(a->clipboard_doc);
  free(a->history_data);
  free(a);
  SDL_Quit();
  return EXIT_SUCCESS;
}
