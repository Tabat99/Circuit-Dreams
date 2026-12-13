# Guided example source files

`guided-templates/` is the source of HELP > Guided examples. The editor no longer
constructs these circuits in C. CMake validates and embeds the `.lg` files during
the editor build; the compiled application does not read this folder at runtime.

## Editing an example

1. Open the actual source file, such as `guided-templates/guided-25.lg`, in the
   editor using FILE > OPEN. Change its components, wiring, layout or NOTE text.
2. Save the file. The editor preserves its optional `guided-title` comment.
3. Rebuild your existing CMake build, for example:

   ```sh
   cmake --build build-editor --target circuit-dreams-editor
   ```

4. Launch the newly built editor and open the example from HELP > Guided examples.

Loading from Guided examples opens a fresh, unpowered design without a filename.
Save/Save As lets you choose where to keep your copy. It does not automatically
write into the source-template folder. To replace the source from such a copy,
explicitly choose the corresponding source `.lg` file in Save As, then rebuild.

## Filenames and menu titles

Use exactly `guided-01.lg` through `guided-99.lg`. Numbers may have gaps. The
menu sorts by filename number, not by title. The maximum is 99 examples, and the
folder must contain at least one. Only `.lg` files directly in the folder are
included; subfolders are not scanned. Every directly included `.lg` must have a
valid filename.

After the `LG1` header, include exactly one title comment:

```text
LG1
# guided-title: Potentiometer and changeover switch
```

The title must contain 1–72 UTF-8 bytes on one line. Do not include the example
number: CMake adds it from the filename. To rename a menu entry, edit this comment
in a text editor. The NOTE heading and the menu title are independent.

To add an example, copy or save a valid design to an unused filename, add or edit
its title comment, and rebuild. To remove one, remove its `.lg` file and rebuild.
CMake detects new, removed and modified files in an existing configured build.
Windows CRLF and Linux LF line endings are accepted. Use UTF-8 without a BOM.

## Validation and generated files

The build runs `cd-guided-validator` using the real editor loader and simulation
engine before creating `generated/guided_templates.h` in the build directory.
Invalid filenames, missing/duplicate/overlong titles, malformed design data and
starting electrical faults fail the build with the affected filename and reason.
Ordinary advisory findings, such as intentionally open signal pins, are not
promoted to build errors. Check remains available inside the editor.

The validator is a build utility. It is not linked into or installed with the
application. The generated data contains the exact source design bytes; the
normal validated loader handles them transactionally at runtime. A failed load
does not replace the currently open design.

Do not edit or commit generated build files. No Python, SDL runtime or external
embedding utility is needed by the validator/generator. Normal native Linux and
Windows CMake builds are supported. Cross builds must set
`CMAKE_CROSSCOMPILING_EMULATOR` so the validator can run; validation is not skipped.

The old `editor/guided_advanced.h`, `editor/guided_standard.h` and
`editor/guided_wiring.h` generators are obsolete and can be deleted.
