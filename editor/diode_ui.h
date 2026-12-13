/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Included by main.c after the common drawing and editor helpers. */
static const char *diode_field_name[8] = {
    "Vf (V)",    "Fit Rs (ohm)",        "Limit (mA)",           "Reverse (V)",
    "Zener (V)", "Cj (pF; -1 unknown)", "trr (ns; -1 unknown)", "Power (W; -1 unknown)"};
/* Populate the property fields from the current diode model. */
static void diode_fields(App *a) {
    cd_diode_model *m = &a->diode_draft;
    double values[] = {m->vf,     m->rs,  m->imax * 1000,
                       m->vr,     m->vz,  m->cj < 0 ? -1 : m->cj * 1e12,
                       m->trr_ns, m->pmax};
    for (unsigned i = 0; i < 8; i++)
        snprintf(a->diode_text[i], 32, "%.8g", values[i]);
    a->diode_field = 0;
    a->replace_text = true;
}
/* Open the diode dialog. */
static void diode_open(App *a) {
    if (a->selected < 0 || !cd_is_diode(a->doc.node[a->selected].type))
        return;
    a->diode_draft = a->doc.node[a->selected].diode;
    a->diode_choice = 0;
    for (unsigned i = 0; i < ed_model_count(a->doc.node[a->selected].type); i++)
        if (!strcmp(ed_model_at(a->doc.node[a->selected].type, i)->name,
                    a->doc.node[a->selected].model))
            a->diode_choice = i;
    diode_fields(a);
    a->modal = 11;
    if (!strcmp(a->diode_draft.id, "generic"))
        SDL_StartTextInput(a->window);
}
/* Apply the selected diode choice. */
static void diode_choose(App *a, int direction) {
    cd_type type = a->doc.node[a->selected].type;
    unsigned count = ed_model_count(type);
    if (!count)
        return;
    a->diode_choice = (a->diode_choice + count + direction) % count;
    const EdModel *m = ed_model_at(type, a->diode_choice);
    a->diode_draft = m->diode;
    memset(a->diode_draft.id, 0, sizeof a->diode_draft.id);
    strcpy(a->diode_draft.id, m->name);
    diode_fields(a);
    if (!strcmp(a->diode_draft.id, "generic"))
        SDL_StartTextInput(a->window);
    else
        SDL_StopTextInput(a->window);
}
/* Validate and apply diode settings. */
static void diode_apply(App *a) {
    cd_diode_model model = a->diode_draft;
    if (!strcmp(model.id, "generic")) {
        double values[8];
        for (unsigned i = 0; i < 8; i++) {
            char *end;
            values[i] = strtod(a->diode_text[i], &end);
            if (!*a->diode_text[i] || *end || !isfinite(values[i])) {
                notice(a, "Invalid diode number");
                return;
            }
        }
        model.vf = values[0];
        model.rs = values[1];
        model.imax = values[2] / 1000;
        model.vr = values[3];
        model.vz = values[4];
        model.cj = values[5] < 0 ? values[5] : values[5] * 1e-12;
        model.trr_ns = values[6];
        model.pmax = values[7];
    }
    if (!ld_valid(&model) || ((a->doc.node[a->selected].type == CD_ZENER) != (model.vz > 0))) {
        notice(a, "Invalid diode limits: positive Vf/R/current/VR; Cj/trr/power may be -1");
        return;
    }
    EdDocument before = a->doc;
    EdNode *n = &a->doc.node[a->selected];
    n->diode = model;
    memset(n->model, 0, sizeof n->model);
    snprintf(n->model, sizeof n->model, "%s", model.id);
    if (commit(a, &before)) {
        a->modal = 0;
        SDL_StopTextInput(a->window);
        notice(a, "Diode model applied; simulation reset");
    }
}
/* Handle input for the diode view. */
static bool diode_event(App *a, SDL_Event *e) {
    if (a->modal != 11)
        return false;
    float x = (WIDTH - 800) / 2.0f, y = (HEIGHT - 580) / 2.0f;
    bool editable = !strcmp(a->diode_draft.id, "generic");
    if (e->type == SDL_EVENT_KEY_DOWN) {
        if (e->key.key == SDLK_ESCAPE) {
            a->modal = 0;
            SDL_StopTextInput(a->window);
        } else if (e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER)
            diode_apply(a);
        else if (e->key.key == SDLK_LEFT)
            diode_choose(a, -1);
        else if (e->key.key == SDLK_RIGHT)
            diode_choose(a, 1);
        else if (editable && e->key.key == SDLK_TAB) {
            a->diode_field = (a->diode_field + 1) % 8;
            a->replace_text = true;
        } else if (editable && e->key.key == SDLK_BACKSPACE) {
            char *t = a->diode_text[a->diode_field];
            size_t len = strlen(t);
            if (a->replace_text)
                *t = 0;
            else if (len)
                t[len - 1] = 0;
            a->replace_text = false;
        }
    } else if (editable && e->type == SDL_EVENT_TEXT_INPUT) {
        char *t = a->diode_text[a->diode_field];
        for (const char *c = e->text.text; *c; c++)
            if ((*c >= '0' && *c <= '9') || *c == '.' || *c == '-' || *c == 'e' || *c == '+') {
                if (a->replace_text) {
                    *t = 0;
                    a->replace_text = false;
                }
                size_t len = strlen(t);
                if (len < 14) {
                    t[len] = *c;
                    t[len + 1] = 0;
                }
            }
    } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT) {
        float px = e->button.x, py = e->button.y;
        if (inside(px, py, x + 24, y + 62, 64, 28))
            diode_choose(a, -1);
        if (inside(px, py, x + 708, y + 62, 64, 28))
            diode_choose(a, 1);
        if (inside(px, py, x + 24, y + 530, 120, 28))
            diode_apply(a);
        if (inside(px, py, x + 160, y + 530, 120, 28)) {
            a->modal = 0;
            SDL_StopTextInput(a->window);
        }
        for (unsigned i = 0; editable && i < 8; i++)
            if (inside(px, py, x + 24 + 384 * (i % 2), y + 166 + 54 * (i / 2), 140, 28)) {
                a->diode_field = i;
                a->replace_text = true;
            }
    }
    return true;
}
/* Draw the diode window. */
static void draw_diode_window(App *a) {
    float x = (WIDTH - 800) / 2.0f, y = (HEIGHT - 580) / 2.0f;
    char line[192];
    cd_diode_model *m = &a->diode_draft;
    bool editable = !strcmp(m->id, "generic");
    fill(a, x, y, 800, 580, 27, 40, 55);
    border(a, x, y, 800, 580, 69, 192, 167);
    title(a, x + 24, y + 24, "DIODE MODEL");
    button(a, x + 24, y + 62, 64, "Prev", false);
    button(a, x + 708, y + 62, 64, "Next", false);
    snprintf(line, sizeof line, "%.47s", m->id);
    text(a, x + 104, y + 72, line);
    snprintf(line, sizeof line, "%.40s / %.40s / Rev %.40s", m->part, m->manufacturer, m->revision);
    text(a, x + 24, y + 104, line);
    text(a, x + 24, y + 128,
         editable ? "Generic assumptions: edit values; Tab selects next field."
                  : "Manufacturer data + approximate fit: select Generic to customise.");
    for (unsigned i = 0; i < 8; i++) {
        float fx = x + 24 + 384 * (i % 2), fy = y + 148 + 54 * (i / 2);
        text(a, fx, fy, diode_field_name[i]);
        fill(a, fx, fy + 18, 140, 28, 13, 23, 33);
        border(a, fx, fy + 18, 140, 28, 69, editable && a->diode_field == i ? 217 : 100, 167);
        text(a, fx + 8, fy + 28, a->diode_text[i]);
        if (editable)child_control(a, fx, fy + 18, 140, 28, true);
        if (editable && a->diode_field == i && (SDL_GetTicks() / 500) % 2 == 0)
            fill(a, fx + 8 + 8 * strlen(a->diode_text[i]), fy + 24, 2, 16, 110, 245, 206);
    }
    snprintf(line, sizeof line, "VF spec(max): %.4g V @ %.4g A | Cj bias %.4g V, %.4g Hz",
             m->vf_max, m->vf_test_a, m->cj_bias, m->cj_hz);
    text(a, x + 24, y + 374, line);
    text(a, x + 24, y + 398,
         "-1 = unspecified. Recovery is reference data, not a fixed propagation delay.");
    snprintf(line, sizeof line, "Source: %.86s", m->url);
    text(a, x + 24, y + 422, line);
    for (unsigned row = 0; row < 3; row++) {
        size_t offset = row * 90, len = strlen(m->conditions);
        snprintf(line, sizeof line, "%.*s", 90, offset < len ? m->conditions + offset : "");
        for (char *c = line; *c; c++)
            if (*c == '_')
                *c = ' ';
        text(a, x + 24, y + 448 + 20 * row, line);
    }
    button(a, x + 24, y + 530, 120, "Apply", false);
    button(a, x + 160, y + 530, 120, "Cancel", false);
    text(a, x + 304, y + 540, "PWL + Cj; no thermal/recovery dynamics.");
}
