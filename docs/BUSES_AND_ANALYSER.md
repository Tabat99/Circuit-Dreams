# Bus lines and the eight-channel logic analyser

Rebuild the core library and editor together after applying this patch. Existing
component IDs are unchanged; bus trunks are editor wire metadata, with dedicated
junction anchors. A bus is a bundle of independent named nets, never a conductor
that shorts its members together.

## Try the example

Open `examples/bus-logic-analyser.lg`, then press **F4**, or choose
**MEASUREMENTS > LOGIC ANALYSER** in the component palette. Click **Arm**.

The example has D0..7, eight switches with pull-downs, and a separate 1kHz clock.
Slot 1 observes the clock directly; slots 2-8 reference D0..D6 by name. Toggle
switches while running. Use **Bus range** to choose another subset, or drag the
D trunk onto slot 1 to assign all eight members. The window can be moved by
its title bar so it does not cover the circuit you want to pick or drag.

## Drawing a bus

Under **MISC**, choose **BUS LINE**. Click the first endpoint, then the second.
The dialog requires a bus name and last member index. Name `D`, last index `7`
produces the label **D0..7**, with eight independent nets D0 through D7. Empty
names are refused; the minimum range is 0..0. Escape or Cancel aborts the draft.

There can be up to 32 bus declarations. Names are 1-31 ASCII identifier characters:
a letter/underscore first, then letters/digits/underscores. A name must end with
a letter or underscore, so `D` and `D1` cannot ambiguously generate the same net
name. Last index is 0-255. The analyser still has eight slots, independent of the
width of a bus declaration.

Trunks are thick violet lines. Their normal wire-selection, segment routing,
endpoint dragging, rectangle selection, group movement, copy/cut/paste, deletion
and undo/redo operations remain available. Their route is kept explicit rather
than automatically detouring around component bodies. Geometric crossings are
not connections. Each trunk consumes two document nodes for its endpoints and
one wire slot; each connector consumes one node, within the existing document
limits.

## Connecting members

Choose **MISC > BUS CONNECTOR** and click near a bus trunk. Placement elsewhere
is refused. Select a member index in the dialog, then OK. The diagonal entry
is labelled automatically (D4, for example). Use its ordinary-wire end to wire
that member into the circuit. A normal wire cannot attach directly to the trunk
or its endpoint anchors, and double-clicking a bus does not create a normal
wire branch.

Click on either side of a trunk when placing an entry, or use the side button
in its dialog. Horizontal buses support entries above/below as well. Drag an
entry to slide it along its own trunk or across to the other side. Its
attachment is stored relative to the routed trunk, so entries follow changes to
trunk geometry; labels remain readable. Double-click the entry/label to change
its member. It cannot be independently renamed into an unrelated net.

Deleting a trunk removes its connector identity, leaving ordinary attached
wires with loose junction contacts. Undo restores the complete operation.
Deleting a connector also leaves the ordinary wires available for reconnection.

## Shared names, editing and validation

Separate sections named D are the same logical bundle and must use the same
range. Ordinary net labels such as D4 join the corresponding member, regardless
of where they are drawn; placing a label on top of a trunk does not create a
physical trunk connection.

Double-click any trunk section to edit its declaration. Renaming D to DATA
updates all matching sections, connector labels, matching ordinary member labels
and assigned analyser references in one undoable edit. A rename that would
implicitly merge with another declared bus or existing destination nets is
refused. Copies of a bus section continue to refer to the same named bundle.

A smaller range is refused if it would exclude a connector, existing member
alias or assigned analyser channel. The first offending physical connector/net
label is selected and centred. The analyser window is hidden if necessary so
that this selection is visible; its retained capture can be reopened with F4.
If the conflict is only an analyser assignment, the error identifies that cause.
No partial rename or range change is committed.

## Assigning analyser slots

The analyser is a floating measurement window, not a load or a wired component.
Each of its eight slots can be edited independently:

- Click its signal name to enter an existing ordinary net name, or leave the
  field empty and press OK to clear it.
- **Pick wire/pin** closes the small slot dialog so you can click a discrete
  wire or terminal on the canvas. This adds no electrical wire or load. Picked
  terminals display their component designator/type and IN/OUT pin identity.
- **Bus range** accepts a declared bus name, first index, last index and first
  slot (1-8). D4..7 can occupy slots 1-4, for example, alongside discrete signals
  in the remaining slots. The assignment must fit all eight slots.
- Drag a bus trunk onto a slot to assign its entire range from that slot. The
  trunk is restored to its starting geometry after the drop. Buses that do not
  fit are refused; use Bus range to select a subset instead.

Replacing occupied slots asks for confirmation with the proposed bus range and
slot span. Cancel leaves assignments unchanged. Assignments and acquisition
settings are saved with the design. Changing analyser settings clears its
capture, while retaining the circuit's running state and stored electrical
state. Circuit edits follow the existing normal rebuild/reset behaviour.

Declared bus members without any physical contact are shown as Z (unconnected).
Unassigned slots or unresolved ordinary net names are explicitly marked missing,
not LOW. Deleting a directly observed component leaves that reference missing
rather than silently observing whichever component inherits its old index.

## Capturing and reading traces

**Arm** starts a fresh capture and powers/runs the circuit if needed. **Stop**
freezes acquisition without stopping the circuit. Closing the window stops its
capture and preserves it until rearm or a circuit/configuration change. Reopen
with F4. Acquisition modes cycle through:

- **Free**: a rolling capture window.
- **Rise**: wait for a LOW-to-HIGH edge on the selected Trig slot, then stop
  after half a capture span of post-trigger data.
- **Fall**: the corresponding HIGH-to-LOW single-shot capture.

Trig cycles through slots 1-8. X/Z/missing transitions do not qualify as edges.
**Span** sets the capture window in seconds (1ns-100s, default 10ms). The single
capture keeps up to half a span of available pre-trigger history. Changing Span
clears acquisition; zooming the view does not.

The eight traces share a timeline and display LOW, HIGH, X and Z. Missing
references are distinct. Left-click the graph for cursor A, right-click for B;
the footer reports their times and signed delta. Wheel zooms the view;
Shift+wheel pans. Header dragging moves the window. Opening menus or Guide
retains normal menu/help interaction priority.

Capture records shared-state transition events at successful settled solver
observations, including events occurring inside a single `cd_step` call. It
never uses display frames as the sampling clock. Internal Newton iterations
are not treated as physical transitions. Audio-only clock folding is disabled
for the observed capture, and clock/event boundaries constrain stepping so fast
edges remain observable. No observer stamp or additional electrical loading is
added to the circuit.

The capture buffer is bounded to **4096 combined transition events**. The window
reports **OVERFLOW (history lost)** if the event density exceeds the buffer.
The observation-gap readout reports timing resolution; a simulation cannot
reveal pulses absent from its device models or solved observations. High clock
rates and dense captures can run more slowly than normal audio-only simulation.
Protocol decoding and waveform export are separate future additions.

## Files, API and tests

Bus declarations, trunk/entry identities, attachment positions and analyser
assignments are validated LG1 metadata records. Invalid/dangling references,
out-of-range indices, duplicate declarations/identities and invalid acquisition
settings are rejected transactionally on load. Actual captures, viewport zoom,
window location and cursors are transient. The updated editor is required to edit
bus metadata; older editors do not understand the bus presentation records.

The public C API provides `cd_analyser_configure`, `cd_analyser_arm`,
`cd_analyser_stop` and `cd_analyser_read`. Channels can identify real terminals,
explicitly missing references, or declared but unconnected virtual nets. Captures
are lazily allocated and are cleared on circuit reset. Destruction frees them.

Run the full offline suite with:

```sh
python3 tests/run_tests.py
```

The new bus/analyser model test covers range refusal, alias isolation, movement,
rename, save/reload, invalid metadata, missing/X/Z states, transitions within one
caller step, propagation delays, edge triggering, exact post-trigger end and
explicit overflow. A headless UI test exercises the real placement/edit/drop
handlers with simulated drawing and dialogs. Native desktop appearance and
Windows-specific behaviour still require platform testing.
