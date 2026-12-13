# NOTE text capacity and validation

A NOTE can contain up to **4,096 UTF-8 bytes**, excluding the terminating NUL. This is a byte limit: ASCII characters use one byte, while other characters may use two, three or four. The NOTE editor displays its current byte count and maximum.

- Typing or other direct text insertion that exceeds the remaining space is rejected without changing the text or adding an Undo entry. A multibyte character is never partially inserted. Invalid UTF-8 and selections inside a character are rejected.
- Clipboard paste keeps the existing punctuation-to-ASCII conversion. It truncates to the remaining capacity after conversion and shows a truncation notice. Complete replacement sequences are kept together.
- Copy, Cut, Select All, Delete, wrapping, scrolling and local Undo/Redo use the same capacity. Applying a NOTE validates the draft before changing the design.
- Loading validates each hexadecimal text chunk, its node ID and sequential byte offset before copying. Numeric overflow, negative offsets, oversized chunks, overlapping/gapped chunks, NUL bytes and invalid text are rejected. UTF-8 is checked after the complete note is assembled, allowing a character to span saved chunks. Load failure leaves the currently open design unchanged.
- Saving validates bounded termination and UTF-8 before opening the output temporary file, so an invalid NOTE cannot replace an existing design file.

The LG1 format and 96-byte chunk size are unchanged. Existing shorter notes and the older per-line note format still load. Pin-header notes retain their separate 96-byte-per-line capacity.

One shared `ED_NOTE_TEXT` definition controls NOTE storage and editor buffers. Rotated labels use a bounded shared text pool and enough row records for the enlarged capacity, rather than stopping at the old 64-label limit. The project's existing 16 MiB Windows stack reservation is retained.
