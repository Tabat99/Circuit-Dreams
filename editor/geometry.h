/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Schematic geometry and hit-test interfaces. */
#ifndef ED_GEOMETRY_H
#define ED_GEOMETRY_H
#include "document.h"
#define ED_PIN_PITCH 32.0f
/* World-space component layout. Hidden supply pins are excluded from visible counts. */
float ed_node_width(const EdNode *n);
float ed_node_height(const EdNode *n);
float ed_node_visual_width(const EdNode *n);
unsigned ed_visible_inputs(const EdNode *n);
unsigned ed_visible_outputs(const EdNode *n);
const char *ed_ic_device_variant(const EdNode *n);
void ed_node_pivot(const EdNode *n, float *x, float *y);
void ed_node_point(const EdNode *n, float *x, float *y, bool inverse);
void ed_node_pin(const EdNode *n, bool output, unsigned pin, bool transformed, float *x, float *y);
void ed_node_bounds(const EdNode *n, bool visual, float *x, float *y, float *w, float *h);
bool ed_designator_label_rect(const EdNode *, float *, float *, float *, float *);
#endif
