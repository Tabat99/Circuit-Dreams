/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Pack each history slot to the configured capacity, keeping the regular
 * document layout for editing and file I/O. */
typedef struct { char byte; EdNode node; } EdHistoryAlignment;
#define ED_HISTORY_PREFIX offsetof(EdDocument, node)

/* Calculate the storage needed for one packed history slot. */
static size_t history_slot_bytes(EdLimits limits) {
  size_t alignment = offsetof(EdHistoryAlignment, node);
  size_t bytes = ED_HISTORY_PREFIX + limits.nodes * sizeof(EdNode) +
                 limits.wires * sizeof(EdWire);
  return (bytes + alignment - 1) / alignment * alignment;
}

/* Expose the node span in a packed history snapshot for resource collection. */
static EdNodeSpan history_nodes(const unsigned char *slot) {
  unsigned nodes;
  memcpy(&nodes, slot + offsetof(EdDocument, nodes), sizeof nodes);
  return (EdNodeSpan){(const EdNode *)(slot + ED_HISTORY_PREFIX), nodes};
}

/* Pack a document's used capacity into an undo or redo slot. */
static void history_store(unsigned char *slot, const EdDocument *doc) {
  EdLimits limits = ed_limits_current();
  size_t nodes = limits.nodes * sizeof(EdNode);
  memcpy(slot, doc, ED_HISTORY_PREFIX);
  memcpy(slot + ED_HISTORY_PREFIX, doc->node, nodes);
  memcpy(slot + ED_HISTORY_PREFIX + nodes, doc->wire, limits.wires * sizeof(EdWire));
}

/* Restore a full editor document from a packed history slot. */
static void history_restore(EdDocument *doc, const unsigned char *slot) {
  EdLimits limits = ed_limits_current();
  size_t nodes = limits.nodes * sizeof(EdNode);
  memset(doc, 0, sizeof *doc);
  memcpy(doc, slot, ED_HISTORY_PREFIX);
  memcpy(doc->node, slot + ED_HISTORY_PREFIX, nodes);
  memcpy(doc->wire, slot + ED_HISTORY_PREFIX + nodes, limits.wires * sizeof(EdWire));
}
