/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Component catalogue metadata and identifier validation. */
#ifndef CD_COMPONENT_METADATA_H
#define CD_COMPONENT_METADATA_H
#include <stdbool.h>
typedef struct {
    const char *token, *display;
    unsigned inputs, outputs;
    bool variable;
} CdComponentInfo;
static const CdComponentInfo cd_component_info[] = {
#define CD_COMPONENT(id, token, display, inputs, outputs, variable)                                \
    {token, display, inputs, outputs, variable},
#include "../include/component_catalog.def"
#undef CD_COMPONENT
};
/* Check whether the component meets its limits. */
static inline bool cd_component_valid(int type) {
    return type >= 0 && (unsigned)type < sizeof cd_component_info / sizeof *cd_component_info;
}
#endif
