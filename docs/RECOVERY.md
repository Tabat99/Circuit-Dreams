# Circuit titles and emergency saves

## Titles

**New** opens a title dialog before creating a circuit. A title may be empty.
Both New and **FILE > Rename title** have OK and Cancel buttons, Enter/Escape
shortcuts, a visible text cursor, cursor movement, delete/backspace, Ctrl+A and
validated clipboard paste. Cancel leaves the current circuit unchanged.

Titles contain **0 to 72 printable ASCII characters** (byte values 32 through
126). Unicode, tabs, line breaks, control characters and overlong input are
rejected. Files are checked on load and save too; malformed or duplicate title
records are rejected without replacing the open document. Leading/trailing
spaces are preserved. Renaming is undoable and marks the design unsaved.

A title is stored inside the LG1 file as `# circuit-title: ...`. A file without
that record loads with an **empty title**, regardless of its filename or guided
menu title. Older readers can ignore the metadata comment. The native window
caption shows the design title and filename; the footer shows the title (or
filename when the title is empty). All 31 embedded guided templates and the 12
older guided example files have explicit, descriptive circuit titles. The guided
build validator requires a nonempty title for each template.

## Auto save frequency

Use **FILE > Auto save > Frequency**, under the Auto save submenu.
Choose **On** or **Off** and a whole-number frequency from **5 to 30 minutes**.
The default for a new installation is **On, 10 minutes**. OK validates and saves the settings for future
launches. Cancel discards edits. Invalid settings files fall back to defaults.
The compact frequency field allows two digits, with room for five characters; it is grey and locked while Off is selected. On/Off is on the left, with the frequency field on the right. Changing frequency restarts the timer. Off stops new copies; an existing copy
is retained until normal save, discard/replacement, or successful exit.

The editor writes the latest unsaved design to an emergency file at each
interval. A fresh empty design (including a title-only New design) starts no
timer until something is added. The first addition starts a full interval.
Loaded/saved designs continue interval checks, including when clean. The timer
runs during idle and paused operation too. An unfinished
drag, route, value preview or native file dialog waits until it completes.
Manual Save remains important: up to one interval of work can be lost, and
long-running gestures, dialogs, slow storage or failed writes can extend that.

Normal saves are never overwritten by autosave. Each editing session keeps at
most one current emergency file, named like:

- `My_Circuit_20261114_213000_<unique-session>.lg_t`
- `new_20261114_213000_<unique-session>.lg_t` for an unsaved circuit.

The filename uses the original filename's stem, with unsafe characters replaced
and long stems shortened. The timestamp is local creation time, not necessarily
the time of the most recent update. A unique suffix avoids concurrent-session
collisions. The full original filename and design title are stored inside the
file and shown during recovery.

## Auto recovery location and settings

**FILE > Auto save > Location** is in the same menu section as frequency.
**Same location as original file** is checked by default. The path field and
folder browser are greyed and locked while checked. Uncheck it to type a folder
or use the folder icon to browse. OK validates and saves; Cancel leaves the
previous location unchanged. Custom locations must already exist. Relative
custom paths are resolved to absolute paths when saved.

With the checkbox checked, named designs use the folder containing their
original file. Unnamed designs use the app data folder from
`SDL_GetPrefPath("CircuitDreams", "CircuitDreams")` until given a filename.
When a destination changes, an existing recovery is retained until its
replacement has been written successfully. The original remains if that write
fails.

These preferences are now in the existing **settings.ini**, under `[Recovery]`:

```ini
[Recovery]
Enabled=1
Minutes=10
SameAsOriginal=1
Directory=
```

Other sections, including Prefixes, Panels and Features, are preserved. Existing
valid frequency settings migrate from the previous release's `autosave.txt`
when settings.ini has no Recovery section; existing user choices are retained.
Small per-session indexes in the app data folder record recovery filenames so
startup finds files written alongside originals or in custom folders, even if
the preferred location subsequently changes. Indexes are recovery bookkeeping,
not user settings. They are cleared with the corresponding recovery copy.

## Disk space

At every due interval, **before deciding whether the design needs saving**, the
editor checks available space on the selected destination's filesystem. Below
**5% available to the current user**, recovery saving pauses and a persistent
status warning asks the user to free space. An unavailable folder or failed
space query also pauses saving. Checks continue each interval while paused and
while the design is saved/clean; recovery automatically resumes when a later
check succeeds with at least 5% free. Untouched new designs and explicitly Off
recovery do not run these checks. Linux uses `statvfs`; Windows uses
`GetDiskFreeSpaceExW`. A space check cannot guarantee that a later write will
succeed, so the existing failed-write handling still applies.

## Startup recovery and cleanup

After an unexpected exit, startup examines abandoned `.lg_t` files (and recovery
files from the preceding implementation). Each prompt lists **circuit title,
original filename, and emergency filename**. Missing titles appear as `(empty)`.

- **Open & Save...** opens the circuit unpowered and immediately requests Save As.
  Cancelling Save As leaves the recovered circuit open and unsaved. If title or
  designator issues prevent saving, correct them and save normally.
- **Discard** permanently deletes the selected emergency copy.
- **Cancel** keeps the copy available for a later launch.

A failed restore preserves the file. Recovering a circuit takes priority over a
command-line file argument; open that file separately. Recovery detection runs
even when automatic saving is Off.

Successful normal saves and explicitly confirmed circuit replacement/discard
clear this session's emergency file. A successful normal exit also clears it,
including when autosaving has been turned Off. Copies deliberately kept for
later, or belonging to other sessions, remain untouched. Sessions use OS locks
so another live editor's recovery cannot be opened or discarded. Crashes release
those locks automatically. Empty `.lock` files remain to avoid inode races;
they contain no design data. Stale `.editor-tmp` files are removed only after
obtaining the abandoned session's lock.

Recovery includes normal LG1 data: title, components, wires, layout, notes,
settings, attached memory/audio data, and committed persistent memory contents.
It permits duplicate designators in an unfinished circuit, while normal Save
still requires correction. It is not a live simulation checkpoint: scope history,
capacitor charge, SRAM runtime writes and unapplied dialog text follow the
existing design save/load semantics. Atomic file replacement preserves the last
complete copy if a write fails. A notice is shown and later intervals retry.
Disk failure and sudden power loss are not guaranteed recoverable.

## Tests

Native Linux CTest runs without a desktop:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure -R recovery
```

Coverage includes timer boundaries, deferred gestures, failed-write retention,
startup choices, concurrent-session locks, corrupt-file retention, stale temporary
cleanup, EEPROM data, title roundtrips/legacy defaults/invalid characters/lengths,
settings persistence/ranges/migration and preservation of unrelated INI sections,
title editing/cancel/paste/cursor, locked frequency/location input, delayed timer
start, simulated low-space boundaries and recovery, clean-design space checks,
custom-folder discovery, and frequency/location validation/cancel. Dialogs and drawing are simulated. Desktop rendering and the
Windows-specific lock implementation still require platform testing.

To manually test a crash, edit a design, wait past the configured interval,
terminate the process without closing normally, and relaunch. Confirm the title
and filename in the recovery prompt, open and save, then verify no recovery
prompt appears after a normal exit.
