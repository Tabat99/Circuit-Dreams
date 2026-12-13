# Logic Invaders (hidden arcade game)

From the normal editor, press **Ctrl+Shift+Alt+M**, release the modifiers, then type **invaders** within five seconds. Letter case does not matter. A wrong character, mouse click, focus loss or timeout cancels the sequence. Activation is disabled while a dialog or editing gesture is in progress. The game is absent from normal menus and help.

The game temporarily replaces the editor display without changing its document, view, selection, saved state or undo history. Circuit simulation steps pause. Returning restores the previous Run/Pause state without rebuilding or catching up on elapsed game time. Battery-backed real-time clock behaviour remains the same as during an ordinary simulation pause.

## Controls

- Z / Left arrow: left; X / Right arrow: right.
- Apostrophe (') / Up arrow: up; slash (/) / Down arrow: down.
- Space or either Ctrl key: fire. Fresh presses can fire about every 0.14 seconds. Held fire repeats every 0.40 seconds. Both methods share the same cooldown and maximum of five player shots in flight, so alternating fire keys cannot bypass the limit. Operating-system key repeats are ignored.
- Q: toggle quiet synthesised arcade sound. The HUD indicates sound on, off or unavailable. The choice is saved as LOGINVS in settings.ini and restored on the next launch.
- Escape: freeze everything, including stars, and open the quit confirmation. Y / Yes quits; N / No or Escape resumes. Left/Right or Tab changes the selection, and Enter activates it. No is selected initially.
- After Game Over, Enter starts again and Escape returns to the editor, once any high-score entry has been handled.

The triangle starts with three lives and brief protection after a hit. Vertical movement is limited to 15% of the display height above the starting position. Shots and collisions follow the actual position. Focus loss or minimisation pauses play, clears held controls and stops sound. Release held game keys after leaving before using editor shortcuts.

## Ten-wave pattern

Thirty downward-facing gates occupy three rows, with a wider side-to-side sweep. Individual enemies peel away, dive while firing and return from above. AND/OR fly more slowly than NOT. NAND/NOR fly at NOT's speed but fire slightly more often. XOR/XNOR occasionally fire thick pink bullets that steer gently sideways while always travelling downward; steering stops near the player.

| Wave | AND | OR | NOT | NAND | NOR | XOR | XNOR |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 14 | 14 | 2 | 0 | 0 | 0 | 0 |
| 2 | 13 | 13 | 4 | 0 | 0 | 0 | 0 |
| 3 | 9 | 9 | 10 | 1 | 1 | 0 | 0 |
| 4 | 8 | 8 | 10 | 2 | 2 | 0 | 0 |
| 5 | 6 | 6 | 10 | 4 | 4 | 0 | 0 |
| 6 | 4 | 4 | 10 | 6 | 6 | 0 | 0 |
| 7 | 3 | 3 | 10 | 7 | 7 | 0 | 0 |
| 8 | 2 | 2 | 10 | 8 | 8 | 0 | 0 |
| 9 | 0 | 0 | 0 | 14 | 14 | 2 | 0 |
| 10 | 0 | 0 | 0 | 4 | 4 | 11 | 11 |

The pattern repeats after ten waves. The HUD shows the pattern's wave number and current set.

- Set 1 (overall waves 1-10): no enemy shields.
- Set 2 (11-20): nine randomly selected enemies per wave receive a one-hit shield.
- Set 3 onward: retain the one-hit shields; up to three randomly selected XOR/XNOR gates receive two-hit shields when available. Thick shields dim after their first hit. Shields remain until broken and do not expire like player spawn protection.
- Each new set increases enemy bullet speed by 8% of the original speed, capped at a 56% set bonus. The ten-wave pattern's attack pacing also increases gradually within each set.

A one-hit shield absorbs one shot before the gate itself can be destroyed; a two-hit shield absorbs two. Shield hits award no points. AND/OR/NOT score 10, NAND/NOR 20, and XOR/XNOR 30. Destruction during diving or return flight doubles these points.

Clearing a wave removes remaining bullets, plays a short completion jingle and pauses combat for about two seconds, including the next-wave introduction. Stars and explosions continue during that break. Sound also includes different player/enemy firing effects, explosions and shield hits. Simultaneous sounds are limited. There are no external sound files, power-ups or bonus lives.

## High scores

The best ten positive scores are retained. A qualifying Game Over or confirmed voluntary quit opens a three-character entry. Letters, digits and printable ASCII symbols are accepted; lowercase becomes uppercase. Enter saves; Backspace/Delete edits; Ctrl+V pastes up to the available space; Escape skips entry. Sound's Q shortcut is suspended while entering initials, so Q can be part of a name.

After entry, the table appears. Enter restarts after Game Over, or returns to the editor after voluntary quit. Escape returns to the editor. A qualifying application-close request also allows score entry before the ordinary close/unsaved-design flow continues; closing the window again skips the pending entry.

Scores are stored in **highscores.ini**, beside settings.ini, not inside it:

- Windows: %APPDATA%\CircuitDreams\highscores.ini
- Linux: $XDG_CONFIG_HOME/circuit-dreams/highscores.ini or ~/.config/circuit-dreams/highscores.ini

The file is written only when a qualifying score is entered. Names use six hexadecimal digits to preserve symbols such as #, ; and = safely in INI data. Entries include the overall wave number (for example 30 rather than set 3's wave 10). Ties keep the older score first. Invalid entries are ignored with a message. If saving fails, the table retains the new score for that session and displays an error instead of claiming it was saved.

## Disable switch

At startup the app adds missing feature entries to settings.ini. Existing values, comments and other sections are preserved. A missing section is added as:

```ini
[Features]
LOGINV=1
LOGINVS=1
```

Set `LOGINV=0` to disable the game; `LOGINV=1` enables it. Set `LOGINVS=0` for sound off or `LOGINVS=1` for sound on. Q updates LOGINVS immediately and does not change LOGINV. Both default to 1 when absent.

There is no in-app game-disable control. Preferences are read at startup and on activation/restart attempts. Other settings operations preserve both entries. No audio device is opened when the game is disabled, muted or unused. If a preference cannot be saved, an on-screen warning appears; unreadable files and files containing NUL bytes are not overwritten.

## Implementation

- `logic_invaders.h`: bounded state, wave mixtures, shields, projectiles and fixed 120 Hz update; long frame delays are capped.
- `logic_invaders_ui.h`: editor bridge, drawing, input and score-entry flow.
- `logic_invaders_storage.h`: feature parsing, bounded top-ten table, validated load and temporary-file/rename writes.
- `logic_invaders_audio.h`: lazy SDL audio stream and six quiet generated voices; no callback thread touches editor state.
- `logic_invaders_session.h`: preferences, audio and persistent-score session state.

The existing renderer and font are reused. Presentation retains the editor's roughly 60 Hz cap while playing. Unfocused, minimised and quit-confirmation screens stop continuous animation; leaving or muting stops queued sound. Missing audio hardware is non-fatal.
