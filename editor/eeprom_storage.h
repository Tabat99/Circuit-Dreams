/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Sparse document EEPROM store. EdNode holds a stable identity so layout/history
   copies remain small. Layout undo does not roll back programmed hardware bytes.
   Collection keeps explicit document/history/clipboard/runtime roots alive. */
typedef struct EdMemory {
    struct EdMemory *next;
    unsigned id, revision, runtime_revision, capacity, image_bytes, cs_mask;
    unsigned char *data;
    cd_rtcc_clock rtc;
    bool has_rtc,protected_data;
} EdMemory;
static EdMemory *ed_memories;
static unsigned ed_memory_next = 1;
/* Release the editor's persistent memory stores at shutdown. */
static void ed_memory_cleanup(void) {
    while (ed_memories) {
        EdMemory *s = ed_memories;
        ed_memories = s->next;
        free(s->data);
        free(s);
    }
}
/* Failed transactions own only the entries prepended since this checkpoint. */
static void ed_memory_rollback(EdMemory *checkpoint) {
    while (ed_memories != checkpoint) {
        EdMemory *s = ed_memories;
        if (!s) break;
        ed_memories = s->next;
        free(s->data);
        free(s);
    }
}
/* Compare two memory ID values for ordering. */
static int ed_memory_id_compare(const void *a, const void *b) {
    unsigned x = *(const unsigned *)a, y = *(const unsigned *)b;
    return (x > y) - (x < y);
}
/* Release unreferenced memory entries. */
size_t ed_memory_collect(const EdNodeSpan *roots, size_t count, const cd_circuit *runtime) {
    if (!ed_memories || (count && !roots) || count > SIZE_MAX / CD_MAX_NODES - 1)
        return 0;
    size_t capacity = (count + 1) * CD_MAX_NODES, used = 0, reclaimed = 0;
    if (capacity > SIZE_MAX / sizeof(unsigned)) return 0;
    unsigned *ids = malloc(capacity * sizeof *ids);
    if (!ids) return 0; /* Retain everything if the collector cannot allocate. */
    for (size_t k = 0; k < count; k++) {
        const EdNodeSpan *d = &roots[k];
        if (!d->node) continue;
        if (d->nodes > CD_MAX_NODES) { free(ids); return 0; }
        for (unsigned n = 0; n < d->nodes; n++)
            if ((d->node[n].type == CD_EEPROM1026 || d->node[n].type == CD_MCP7940N || cd_is_parallel(d->node[n].type)) &&
                d->node[n].memory_id)
                ids[used++] = d->node[n].memory_id;
    }
    for (unsigned n = 0; n < cd_node_count(runtime); n++) {
        unsigned id = cd_eeprom_get_identity(runtime, n);
        if (id) ids[used++] = id;
    }
    qsort(ids, used, sizeof *ids, ed_memory_id_compare);
    EdMemory **link = &ed_memories;
    while (*link) {
        EdMemory *s = *link;
        if (bsearch(&s->id, ids, used, sizeof *ids, ed_memory_id_compare)) link = &s->next;
        else {
            *link = s->next;
            free(s->data); free(s); reclaimed++;
        }
    }
    free(ids);
    return reclaimed;
}
/* Find the matching memory. */
static EdMemory *ed_memory_find(unsigned id) {
    for (EdMemory *s = ed_memories; s; s = s->next)
        if (s->id == id)
            return s;
    return NULL;
}
/* Allocate and initialise a memory. */
static unsigned ed_memory_new(void) {
    if (ed_memory_next == ~0u)
        return 0;
    EdMemory *s = calloc(1, sizeof *s);
    if (!s)
        return 0;
    if (ed_memory_next == 1)
        atexit(ed_memory_cleanup);
    s->id = ed_memory_next++;
    s->next = ed_memories;
    ed_memories = s;
    return s->id;
}
/* Allocate and initialise a persistent image if one is needed. */
static bool ed_memory_allocate(EdMemory *s) {
    if (!s)
        return false;
    if (s->data)
        return true;
    if(!s->capacity)s->capacity=CD_EEPROM_BYTES;
    s->data = malloc(s->capacity);
    if (!s->data)
        return false;
    memset(s->data, 255, s->capacity);
    return true;
}
/* Duplicate the memory state for a new owner. */
bool ed_memory_clone(EdNode *n) {
    if (n->type != CD_EEPROM1026 && n->type != CD_MCP7940N && !cd_is_parallel(n->type))
        return true;
    EdMemory *old = ed_memory_find(n->memory_id);
    unsigned id = ed_memory_new();
    EdMemory *s = ed_memory_find(id);
    if (!s)
        return false;
    s->capacity=cd_is_parallel(n->type)?cd_parallel_capacity(n->type):CD_EEPROM_BYTES;
    if(old){s->image_bytes=old->image_bytes;s->cs_mask=old->cs_mask;s->protected_data=old->protected_data;}
    if (old && old->data) {
        if (!ed_memory_allocate(s)) {
            ed_memory_rollback(s->next);
            return false;
        }
        memcpy(s->data, old->data, s->capacity);
    }
    if (old) {
        s->rtc = old->rtc;
        s->has_rtc = old->has_rtc;
    }
    n->memory_id = id;
    n->memory_revision = 0;
    return true;
}
/* Synchronise the memory with its saved or runtime state. */
bool ed_memory_sync(EdDocument *d, cd_circuit *c) {
    if (!c)
        return true;
    for (unsigned n = 0; n < cd_node_count(c); n++) {
        unsigned id = cd_eeprom_get_identity(c, n);
        if (!id)
            continue;
        EdMemory *s = ed_memory_find(id);
        if (!s)
            continue;
        s->has_rtc = cd_rtcc_clock_get(c, n, &s->rtc);
        s->protected_data=cd_parallel_protected(c,n);
        unsigned rev;
        if (!cd_eeprom_status(c, n, NULL, NULL, &rev))
            continue;
        if (rev != s->runtime_revision) {
            unsigned capacity=s->capacity?s->capacity:CD_EEPROM_BYTES;
            unsigned char *data = malloc(capacity);
            if (!data)
                return false;
            cd_type type=cd_node_type(c,n);
            bool parallel=cd_is_parallel(type);
            if (!(parallel?cd_parallel_image(c,n,data,capacity,&s->image_bytes):cd_eeprom_read_memory(c, n, 0, data, capacity))) {
                free(data);
                return false;
            }
            bool changed = parallel;
            if (s->data)
                changed = memcmp(s->data, data, capacity) != 0;
            else
                for (unsigned j = 0; j < capacity; j++)
                    if (data[j] != 255) {
                        changed = true;
                        break;
                    }
            if (changed) {
                free(s->data);
                s->data = data;
                s->revision++;
            } else
                free(data);
            s->runtime_revision = rev;
        }
    }
    for (unsigned n = 0; n < d->nodes; n++)
        if (d->node[n].type == CD_EEPROM1026 || d->node[n].type == CD_MCP7940N || cd_is_parallel(d->node[n].type)) {
            EdMemory *s = ed_memory_find(d->node[n].memory_id);
            if (s)
                d->node[n].memory_revision = s->revision;
        }
    return true;
}
/* Construct the memory from the current configuration. */
static bool ed_memory_build(cd_circuit *c, unsigned n, const EdNode *node, bool track_revision) {
    EdMemory *s = ed_memory_find(node->memory_id);
    if (!s)
        return false;
    if(cd_is_parallel(node->type)){
        if(!cd_eeprom_identity(c,n,s->id))return false;
        if(node->type==CD_EEPROM64&&!cd_parallel_protect(c,n,s->protected_data))return false;
        if(node->type==CD_ROM23128&&!cd_parallel_cs(c,n,node->parallel_cs))return false;
        if(s->data && s->image_bytes && !cd_eeprom_write_memory(c,n,0,s->data,s->image_bytes))return false;
        if(track_revision)cd_eeprom_status(c,n,NULL,NULL,&s->runtime_revision);
        return true;
    }
    if (!cd_eeprom_configure(c, n, &node->eeprom) || !cd_eeprom_identity(c, n, s->id))
        return false;
    if (s->data && !cd_eeprom_write_memory(c, n, 0, s->data, CD_EEPROM_BYTES))
        return false;
    if (s->has_rtc && !cd_rtcc_clock_set(c, n, &s->rtc))
        return false;
    if (track_revision)
        cd_eeprom_status(c, n, NULL, NULL, &s->runtime_revision);
    return true;
}
