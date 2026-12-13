# Overbars in circuit text

New components interpret slash formatting in their displayed text: notes, header-pin notes, component and pin labels, net labels and rail labels. The same text renderer is used for the canvas and bitmap/JPEG exports, including rotated and mirrored components. Text remains upright or right-facing as before.

| Source text | Display |
| --- | --- |
| `/CLR` | CLR with a bar above it |
| `/Y0` | Y0 with a bar above it |
| `/{Output Enable}` | A bar over the complete phrase |
| `//` | One literal slash |
| `HC//HCT` | HC/HCT with no bar |
| `end/` | A literal trailing slash |

An unbraced word consists of letters, digits and underscores. Spaces and punctuation end its bar. Braced phrases end at the first closing brace and cannot cross a newline. An incomplete braced expression is displayed literally. A slash followed by whitespace or punctuation is literal. Inside a braced phrase, slashes are literal; doubled slashes still produce a single slash.

## Editing

Text fields show the original source syntax so that cursor movement, text selection, copy, cut, paste and Undo work with exactly what was typed. Notes show a syntax reminder. The net-label editor also shows a formatted preview. The canvas measures the displayed glyphs when sizing notes, aligning text and positioning labels.

Net names and rail names keep their existing length and character restrictions (braces are now also accepted). They cannot contain spaces; use underscores for multiword names. Use identical source spelling for electrically matching net labels: `/RESET` and `/{RESET}` look alike but remain different net names. Formatting never changes electrical connectivity or signal polarity.

## Older designs

Components loaded from files without formatting metadata retain literal text. Existing files are not silently converted. Choose **PREFS > Text overbars** to review the syntax and enable it for all components in a design. Check existing paths, fractions and wording such as HC/HCT before enabling; change intended literal slashes to double slashes. **Use literal text** disables formatting for all existing components. **Cancel** leaves the modes unchanged.

The selected mode is saved per component as `# editor-overbars <node> 0|1` in the .lg file. This permits a design to contain both older literal components and newly placed formatted components. Copy and paste retains each component's mode. Newly placed components always start with formatting enabled.

Mode changes are undoable, do not reset the running simulation and only reach disk when the design is saved. Application controls, file paths and editable fields remain literal UI text.
