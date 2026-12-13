/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* UTF-8 validation, wrapping, navigation, and display of schematic notes. */
#ifndef ED_NOTE_TEXT_H
#define ED_NOTE_TEXT_H
#include <stddef.h>
#include "text_format.h"
#include <string.h>
/* One complete Unicode scalar, bounded by the available byte count. */
static inline size_t nt_utf8_size(const char *text, size_t available) {
    if (!available) return 0;
    unsigned c=(unsigned char)text[0], needed, minimum;
    if(c<128)return 1;
    if(c>=0xc2&&c<=0xdf){needed=2;minimum=0x80;c&=31;}
    else if(c>=0xe0&&c<=0xef){needed=3;minimum=0x800;c&=15;}
    else if(c>=0xf0&&c<=0xf4){needed=4;minimum=0x10000;c&=7;}
    else return 0;
    if(needed>available)return 0;
    for(unsigned i=1;i<needed;i++){unsigned ch=(unsigned char)text[i];if((ch&0xc0)!=0x80)return 0;c=(c<<6)|(ch&63);}
    return c<minimum||c>0x10ffff||(c>=0xd800&&c<=0xdfff)?0:needed;
}
/* Capacity includes the terminating NUL. Reject controls and invalid UTF-8. */
static inline bool nt_text_length(const char *text,size_t capacity,bool multiline,size_t *length) {
    const char *end=memchr(text,0,capacity);if(!end)return false;
    size_t n=(size_t)(end-text);
    for(size_t i=0;i<n;) {
        unsigned c=(unsigned char)text[i];
        if((c<32&&!(multiline&&(c=='\n'||c=='\t')))||c==127)return false;
        size_t bytes=nt_utf8_size(text+i,n-i);if(!bytes)return false;i+=bytes;
    }
    if(length)*length=n;
    return true;
}
/* Check that a byte offset is on a UTF-8 character boundary. */
static inline bool nt_boundary(const char *text,size_t position) {
    return !position||((unsigned char)text[position]&0xc0)!=0x80;
}
/* Clipboard text is deliberately ASCII. Decode UTF-8 before folding punctuation,
   so neither a malformed sequence nor a capacity limit can split a character.
   cap includes the terminator; expansions such as "..." are kept whole. */
static inline size_t nt_clipboard_ascii(char *out, size_t cap, const char *input,
                                        int *truncated) {
    size_t used = 0;
    const unsigned char *p = (const unsigned char *)(input ? input : "");
    if (truncated)
        *truncated = 0;
    if (!cap)
        return 0;
    while (*p) {
        unsigned c = *p++, extra = 0, minimum = 0;
        if (c >= 128) {
            if (c >= 0xc2 && c <= 0xdf) { c &= 0x1f; extra = 1; minimum = 0x80; }
            else if (c >= 0xe0 && c <= 0xef) { c &= 0x0f; extra = 2; minimum = 0x800; }
            else if (c >= 0xf0 && c <= 0xf4) { c &= 7; extra = 3; minimum = 0x10000; }
            else continue;
            unsigned k = 0;
            while (k < extra && *p && (*p & 0xc0) == 0x80) {
                c = (c << 6) | (*p++ & 0x3f);
                k++;
            }
            if (k != extra || c < minimum || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
                continue;
        }
        char ascii[2] = {0, 0};
        const char *replacement = "";
        if (c == '\r') {
            if (*p == '\n') p++;
            replacement = "\n";
        } else if (c == '\n' || (c >= 32 && c <= 126)) {
            ascii[0] = (char)c;
            replacement = ascii;
        } else if (c == '\t') replacement = "    ";
        else if ((c >= 0x2000 && c <= 0x200a) || c == 0xa0 || c == 0x202f ||
                 c == 0x205f || c == 0x3000) replacement = " ";
        else if (c == 0x85 || c == 0x2028 || c == 0x2029) replacement = "\n";
        else if ((c >= 0x2018 && c <= 0x201b) || c == 0x2032 || c == 0x2035 ||
                 c == 0x2039 || c == 0x203a || c == 0xff07) replacement = "'";
        else if ((c >= 0x201c && c <= 0x201f) || c == 0xab || c == 0xbb ||
                 c == 0x2033 || c == 0x2036 || c == 0x275d || c == 0x275e ||
                 c == 0xff02) replacement = "\"";
        else if ((c >= 0x2010 && c <= 0x2015) || c == 0x2212 || c == 0xfe58 ||
                 c == 0xfe63 || c == 0xff0d) replacement = "-";
        else if (c == 0x2026) replacement = "...";
        else if (c == 0x2022 || c == 0x2023 || c == 0x2043 || c == 0x25cf) replacement = "*";
        else if (c == 0xd7) replacement = "x";
        else if (c == 0xf7) replacement = "/";
        else if (c == 0x2264) replacement = "<=";
        else if (c == 0x2265) replacement = ">=";
        else if (c == 0x2260) replacement = "!=";
        else if (c == 0xb5 || c == 0x3bc) replacement = "u";
        else if (c == 0x3a9 || c == 0x2126) replacement = "Ohm";
        else if (c == 0xb0) replacement = " deg";
        else if (c >= 0xc0 && c <= 0xc5) replacement = "A";
        else if (c == 0xc6) replacement = "AE";
        else if (c == 0xc7) replacement = "C";
        else if (c >= 0xc8 && c <= 0xcb) replacement = "E";
        else if (c >= 0xcc && c <= 0xcf) replacement = "I";
        else if (c == 0xd0) replacement = "D";
        else if (c == 0xd1) replacement = "N";
        else if ((c >= 0xd2 && c <= 0xd6) || c == 0xd8) replacement = "O";
        else if (c >= 0xd9 && c <= 0xdc) replacement = "U";
        else if (c == 0xdd) replacement = "Y";
        else if (c == 0xde) replacement = "Th";
        else if (c == 0xdf) replacement = "ss";
        else if (c >= 0xe0 && c <= 0xe5) replacement = "a";
        else if (c == 0xe6) replacement = "ae";
        else if (c == 0xe7) replacement = "c";
        else if (c >= 0xe8 && c <= 0xeb) replacement = "e";
        else if (c >= 0xec && c <= 0xef) replacement = "i";
        else if (c == 0xf0) replacement = "d";
        else if (c == 0xf1) replacement = "n";
        else if ((c >= 0xf2 && c <= 0xf6) || c == 0xf8) replacement = "o";
        else if (c >= 0xf9 && c <= 0xfc) replacement = "u";
        else if (c == 0xfd || c == 0xff) replacement = "y";
        else if (c == 0xfe) replacement = "th";
        size_t bytes = strlen(replacement);
        if (bytes > cap - 1 - used) {
            if (truncated) *truncated = 1;
            break;
        }
        memcpy(out + used, replacement, bytes);
        used += bytes;
    }
    out[used] = 0;
    return used;
}
typedef struct {
    size_t start, end;
} EdTextRow;
/* Return the byte offset of the next UTF-8 character. */
static inline size_t nt_next(const char *s, size_t p) {
    if (s[p]) {
        p++;
        while (s[p] && ((unsigned char)s[p] & 0xc0) == 0x80)
            p++;
    }
    return p;
}
/* Return the byte offset of the previous UTF-8 character. */
static inline size_t nt_prev(const char *s, size_t p) {
    if (p) {
        p--;
        while (p && ((unsigned char)s[p] & 0xc0) == 0x80)
            p--;
    }
    return p;
}
/* Measure the number of display columns occupied by note text. */
static inline size_t nt_columns(const char *s, size_t a, size_t b) {
    size_t count = 0;
    while (a < b && s[a]) {
        a = nt_next(s, a);
        count++;
    }
    return count;
}
/* Soft wraps retain all bytes, including spaces. Explicit newlines stay editable. */
static inline size_t nt_wrap(const char *s, size_t columns, EdTextRow *rows, size_t cap) {
    size_t start = 0, count = 0;
    if (!columns)
        columns = 1;
    do {
        size_t p = start, last_space = start, n = 0;
        while (s[p] && s[p] != '\n' && n < columns) {
            if (s[p] == ' ' || s[p] == '\t')
                last_space = nt_next(s, p);
            p = nt_next(s, p);
            n++;
        }
        if (s[p] && s[p] != '\n' && s[p] != ' ' && s[p] != '\t' && last_space > start)
            p = last_space;
        if (count < cap)
            rows[count] = (EdTextRow){start, p};
        count++;
        if (!s[p])
            break;
        start = s[p] == '\n' ? p + 1 : p;
    } while (count < cap);
    return count;
}
/* Locate the wrapped display row for a note text offset. */
static inline size_t nt_row(const EdTextRow *rows, size_t count, size_t caret) {
    size_t row = 0;
    while (row + 1 < count && caret >= rows[row + 1].start)
        row++;
    return row;
}
/* Canvas annotations fit explicit text lines, ignoring trailing whitespace only.
   Soft wrapping is confined to the editing viewport. Stored text is unchanged. */
static inline size_t nt_canvas(char *text, EdTextRow *rows, size_t cap, size_t *columns) {
    size_t len = strlen(text);
    while (len && (text[len - 1] == '\n' || text[len - 1] == '\r' || text[len - 1] == ' ' ||
                   text[len - 1] == '\t'))
        text[--len] = 0;
    size_t count = nt_wrap(text, len + 1, rows, cap);
    *columns = 1;
    for (size_t row = 0; row < count; row++) {
        while (rows[row].end > rows[row].start &&
               (text[rows[row].end - 1] == ' ' || text[rows[row].end - 1] == '\t'))
            rows[row].end--;
        size_t width = 0;
        for (size_t p = rows[row].start; p < rows[row].end; p = nt_next(text, p))
            width += text[p] == '\t' ? 4 : 1;
        if (width > *columns)
            *columns = width;
    }
    return count;
}
/* Keep editable rows as raw source, but size the canvas using visible glyphs. */
static inline size_t nt_canvas_format(char *text,EdTextRow *rows,size_t cap,size_t *columns,bool enabled) {
    size_t count=nt_canvas(text,rows,cap,columns);
    if(enabled){*columns=1;for(size_t row=0;row<count;row++){
        char saved=text[rows[row].end];text[rows[row].end]=0;
        size_t width=ed_text_columns(text+rows[row].start,true);text[rows[row].end]=saved;
        if(width>*columns)*columns=width;
    }}return count;
}
#endif
