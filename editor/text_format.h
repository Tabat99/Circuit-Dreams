/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Text iteration and display widths for markup and UTF-8 glyphs. */
#ifndef ED_TEXT_FORMAT_H
#define ED_TEXT_FORMAT_H
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
/* Source byte offsets are retained. Editing and clipboard operations use the
   original spelling; drawing and sizing share this iterator. */
typedef struct {
    const char *text;
    size_t pos, bar_end, close;
    bool enabled;
} EdTextCursor;
typedef struct {
    const char *text;
    size_t bytes;
    bool overbar;
} EdTextGlyph;
/* Prepare display text for the cursor. */
static inline EdTextCursor ed_text_cursor(const char *text, bool enabled) {
    EdTextCursor c={text?text:"",0,0,(size_t)-1,enabled};return c;
}
/* Prepare display text for the word. */
static inline bool ed_text_word(unsigned char c) {
    return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c>=128;
}
/* Advance the display cursor and return the next styled glyph. */
static inline bool ed_text_next(EdTextCursor *c,EdTextGlyph *g) {
    const char *s=c->text;
    while(s[c->pos]) {
        size_t p=c->pos;
        if(c->enabled&&p==c->close){c->pos++;c->close=(size_t)-1;c->bar_end=0;continue;}
        if(p>=c->bar_end)c->bar_end=0;
        if(c->enabled&&s[p]=='/') {
            if(s[p+1]=='/') {g->text=s+p;g->bytes=1;g->overbar=p<c->bar_end;c->pos+=2;return true;}
            if(!c->bar_end&&s[p+1]=='{') {
                size_t end=p+2;while(s[end]&&s[end]!='}'&&s[end]!='\n'&&s[end]!='\r')end++;
                if(s[end]=='}'){c->pos=p+2;c->bar_end=c->close=end;continue;}
            } else if(!c->bar_end&&ed_text_word((unsigned char)s[p+1])) {
                size_t end=p+1;while(ed_text_word((unsigned char)s[end]))end++;
                c->bar_end=end;c->pos++;continue;
            }
        }
        size_t end=p+1;
        while(s[end]&&((unsigned char)s[end]&0xc0)==0x80)end++;
        g->text=s+p;g->bytes=end-p;g->overbar=p<c->bar_end;c->pos=end;return true;
    }
    return false;
}
/* Maximum rendered columns on any line; tabs use the renderer's four cells. */
static inline size_t ed_text_columns(const char *text,bool enabled) {
    EdTextCursor c=ed_text_cursor(text,enabled);EdTextGlyph g;size_t width=0,max=0;
    while(ed_text_next(&c,&g)) {
        if(*g.text=='\n'){if(width>max)max=width;width=0;}
        else if(*g.text!='\r')width+=*g.text=='\t'?4:1;
    }
    return width>max?width:max;
}
#endif
