/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Editor session state for the Logic Invaders game. */
#ifndef CD_LOGIC_INVADERS_SESSION_H
#define CD_LOGIC_INVADERS_SESSION_H
#include "logic_invaders_storage.h"
#include "logic_invaders_audio.h"
typedef struct {
    bool initialized,enabled,scores_loaded,scored,leave_after,close_after;
    unsigned page,name_length;int new_row;
    char name[4],score_path[ED_PATH_MAX],error[160],settings_error[160];
    LiScores scores;LiAudio audio;
} LiArcade;
#endif
