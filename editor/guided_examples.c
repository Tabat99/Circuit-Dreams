/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Lookup and loading of the guided example documents embedded at build time. */
#include "guided_examples.h"
#include <stdio.h>
typedef struct {
    unsigned number;
    const char *title;
    const unsigned char *data;
    size_t size;
} EdEmbeddedExample;
/* Generated from guided-templates/guided-01.lg .. guided-99.lg by CMake. */
#include "guided_templates.h"
/* Return the number of embedded guided example documents. */
unsigned ed_guided_count(void) { return ed_embedded_count; }
/* Return the displayed lesson number for an embedded example. */
unsigned ed_guided_number(unsigned lesson) {
    return lesson<ed_embedded_count ? ed_embedded_examples[lesson].number : 0;
}
/* Return the menu title of an embedded guided example. */
const char *ed_guided_title(unsigned lesson) {
    return lesson<ed_embedded_count ? ed_embedded_examples[lesson].title : "";
}
/* Construct the guided from the current configuration. */
bool ed_guided_build(unsigned lesson,EdDocument *doc,char *error,size_t cap) {
    if(lesson>=ed_embedded_count) {
        if(error && cap) snprintf(error,cap,"Guided example index %u is unavailable",lesson);
        return false;
    }
    const EdEmbeddedExample *example=&ed_embedded_examples[lesson];
    return ed_load_bytes(doc,example->data,example->size,error,cap);
}
