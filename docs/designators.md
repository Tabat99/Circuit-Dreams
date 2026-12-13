# Component designators

New components receive the lowest free number for their prefix. Deleting a component or changing its name frees its old number. Copy and paste assigns fresh names.

Select a component and click its Designator in the inspector, or press Ctrl+F2, to rename it. Component property dialogs also show the current Designator above their title and an Edit ID (Ctrl+F2) button. Editing or cancelling the name returns to those properties without discarding an unfinished value edit. Enter an unused name with the configured prefix, or clear the field to leave it unnamed. F2 retains its existing configuration reload action.

PREFS > Designators opens renumbering. Choose all components or a category. Ordinary resistors, pots, bussed networks and isolated networks can also be renumbered separately. Numbering proceeds from top to bottom, then left to right; names belonging to other components are reserved. Rename and renumber support Undo/Redo and do not reset a running circuit.

## Loading and saving

When a design contains missing names, duplicate names or names with different prefixes, a dialog offers to update them or keep them. Keeping duplicates is allowed while editing, but saving is refused until the duplicates are resolved. Existing designs remain unchanged on disk until saved.

Designators are saved as editor comments in the .lg file. POWER, GROUND, their links, notes, junctions and net labels do not receive designators. Each placed logic gate receives its own IC designator; this does not group gates into physical packages.

## Prefix settings

PREFS > Prefix settings edits the defaults and can reset them. Apply and Reset ask whether to update the current design or retain its existing names. Other designs are reviewed when opened. Updating a design does not save it automatically.

Settings are created on startup at:

- Windows: %APPDATA%\CircuitDreams\settings.ini
- Linux: $XDG_CONFIG_HOME/circuit-dreams/settings.ini, or ~/.config/circuit-dreams/settings.ini

The dialog shows the actual path. To edit this file externally, close the app first, then restart it. Prefixes must be unique and contain one or two ASCII letters; lowercase letters are converted to uppercase. Invalid settings produce an error and use the built-in defaults without overwriting the invalid file. Unrelated INI sections are preserved when prefix settings are saved.

```ini
[Prefixes]
Resistors=R
ResistorNetworks=RN
Capacitors=C
Inductors=L
Diodes=D
Transistors=Q
ICs=IC
Switches=SW
Connectors=J
Batteries=BT
Crystals=X
Fuses=F
Instruments=M
```

Resistors includes potentiometers. ResistorNetworks includes bussed and isolated networks. Diodes includes LEDs. Crystals includes oscillators. Instruments includes meters, scopes and the I2C utility. Fuses reserves a prefix for future fuse support.

## Remembering side panels

The palette on the left and Inspector on the right remember whether they were open or closed. Clicking their collapse buttons or using G, I or Tab saves the visible state immediately in the same settings.ini file. Prefix settings are preserved.

```ini
[Panels]
PaletteOpen=1
InspectorOpen=0
```

Values can be 1/0 or true/false. If these entries are absent, the palette starts open and the Inspector starts closed.
