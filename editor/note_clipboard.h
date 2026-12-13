/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Included after block_note.h: delegate insertion to the existing text editor,
   retaining its selection, undo and caret scrolling behaviour. */
static void note_clipboard_paste(App *a) {
    char *value = SDL_GetClipboardText();
    if (!value) return;
    size_t length;
    if(!nt_text_length(a->block_text,sizeof a->block_text,true,&length)){notice(a,"Invalid or oversized note text");SDL_free(value);return;}
    if (a->caret > length) a->caret = length;
    if (a->block_anchor > length) a->block_anchor = length;
    size_t lo = a->caret < a->block_anchor ? a->caret : a->block_anchor;
    size_t hi = a->caret > a->block_anchor ? a->caret : a->block_anchor;
    size_t room = ED_NOTE_TEXT - (length - (hi - lo));
    char clean[ED_NOTE_TEXT + 1];
    int truncated = 0;
    size_t bytes = nt_clipboard_ascii(clean, room + 1, value, &truncated);
    SDL_free(value);
    a->note_paste_menu = false;
    a->block_drag = false;
    if (bytes) {
        SDL_Event input = {0};
        input.type = SDL_EVENT_TEXT_INPUT;
        input.text.text = clean;
        block_event(a, &input);
    }
    if (truncated)
        notice(a, "Pasted text truncated to the note's remaining capacity");
}
enum { NOTE_COPY, NOTE_CUT, NOTE_PASTE, NOTE_SELECT_ALL, NOTE_DELETE, NOTE_MENU_COUNT };
#define NOTE_MENU_WIDTH 240
#define NOTE_MENU_ROW 32
#define NOTE_MENU_HEIGHT (NOTE_MENU_COUNT * NOTE_MENU_ROW + 8)
/* Check whether the note clipboard is enabled. */
static bool note_clipboard_enabled(App *a, int action) {
    bool selected=a->caret!=a->block_anchor;
    if(action==NOTE_COPY||action==NOTE_CUT||action==NOTE_DELETE)return selected;
    if(action==NOTE_PASTE)return SDL_HasClipboardText();
    return action==NOTE_SELECT_ALL&&*a->block_text;
}
/* Perform the selected copy, cut, or paste action on note text. */
static void note_clipboard_action(App *a,int action) {
    a->note_paste_menu=false;a->block_drag=false;
    if(!note_clipboard_enabled(a,action))return;
    if(action==NOTE_PASTE){note_clipboard_paste(a);return;}
    if(action==NOTE_SELECT_ALL){a->block_anchor=0;a->caret=strlen(a->block_text);block_reveal(a);return;}
    if(action==NOTE_COPY||action==NOTE_CUT) {
        size_t lo=a->caret<a->block_anchor?a->caret:a->block_anchor;
        size_t hi=a->caret>a->block_anchor?a->caret:a->block_anchor;
        char text[ED_NOTE_TEXT+1];memcpy(text,a->block_text+lo,hi-lo);text[hi-lo]=0;
        if(!SDL_SetClipboardText(text)){notice(a,"Cannot copy note text to the clipboard");return;}
    }
    if(action==NOTE_CUT||action==NOTE_DELETE)block_insert(a,"");
}
/* Handle input for the note clipboard view. */
static bool note_clipboard_event(App *a, SDL_Event *e) {
    if(e->type==SDL_EVENT_KEY_DOWN&&(e->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_GUI))) {
        int action=e->key.key==SDLK_C?NOTE_COPY:e->key.key==SDLK_X?NOTE_CUT:
                   e->key.key==SDLK_V?NOTE_PASTE:e->key.key==SDLK_A?NOTE_SELECT_ALL:-1;
        if(action>=0){if(!e->key.repeat)note_clipboard_action(a,action);return true;}
    }
    if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
        e->type == SDL_EVENT_WINDOW_RESIZED ||
        e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
        e->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
        a->note_paste_menu = false;
        a->block_drag = false;
    }
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        e->button.button == SDL_BUTTON_RIGHT) {
        float x,y,w,h;block_box(a,&x,&y,&w,&h);
        a->note_paste_menu = inside(e->button.x, e->button.y,
                                    x + 24, y + 110, w - 48, h - 182);
        a->block_drag = false;
        if(a->note_paste_menu&&a->caret==a->block_anchor)
            a->caret=a->block_anchor=block_hit(a,e->button.x,e->button.y);
        a->note_paste_x = fmaxf(4, fminf(e->button.x, WIDTH - NOTE_MENU_WIDTH - 4));
        a->note_paste_y = fmaxf(4, fminf(e->button.y, HEIGHT - NOTE_MENU_HEIGHT - 4));
        a->note_menu_item=-1;
        return true;
    }
    if (a->note_paste_menu) {
        if (e->type == SDL_EVENT_KEY_DOWN) {
            if(e->key.key==SDLK_ESCAPE)a->note_paste_menu=false;
            else if(e->key.key==SDLK_UP||e->key.key==SDLK_DOWN||e->key.key==SDLK_TAB) {
                int direction=(e->key.key==SDLK_UP ||
                    (e->key.key==SDLK_TAB && (e->key.mod&SDL_KMOD_SHIFT)))?-1:1;
                if(a->note_menu_item<0)a->note_menu_item=direction>0?NOTE_MENU_COUNT-1:0;
                for(int n=0;n<NOTE_MENU_COUNT;n++) {
                    a->note_menu_item=(a->note_menu_item+direction+NOTE_MENU_COUNT)%NOTE_MENU_COUNT;
                    if(note_clipboard_enabled(a,a->note_menu_item))break;
                }
            } else if(!e->key.repeat&&(e->key.key==SDLK_RETURN||e->key.key==SDLK_KP_ENTER)) {
                if(a->note_menu_item>=0)note_clipboard_action(a,a->note_menu_item);
            }
        } else if(e->type==SDL_EVENT_MOUSE_MOTION) {
            a->note_menu_item=inside(e->motion.x,e->motion.y,a->note_paste_x+4,a->note_paste_y+4,NOTE_MENU_WIDTH-8,NOTE_MENU_COUNT*NOTE_MENU_ROW)?
                (int)((e->motion.y-a->note_paste_y-4)/NOTE_MENU_ROW):-1;
        } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            if(e->button.button==SDL_BUTTON_LEFT&&inside(e->button.x,e->button.y,
                a->note_paste_x+4,a->note_paste_y+4,NOTE_MENU_WIDTH-8,NOTE_MENU_COUNT*NOTE_MENU_ROW)) {
                int action=(int)((e->button.y-a->note_paste_y-4)/NOTE_MENU_ROW);
                note_clipboard_action(a,action);
            }
            a->note_paste_menu=false;
        }
        if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
            e->type == SDL_EVENT_TEXT_INPUT || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
            e->type == SDL_EVENT_MOUSE_BUTTON_UP || e->type == SDL_EVENT_MOUSE_MOTION ||
            e->type == SDL_EVENT_MOUSE_WHEEL)
            return true;
    }
    return block_event(a, e);
}
/* Draw the note paste menu. */
static void draw_note_paste_menu(App *a) {
    if (!a->note_paste_menu) return;
    static const char *labels[]={"Copy        Ctrl+C","Cut         Ctrl+X","Paste       Ctrl+V","Select All  Ctrl+A","Delete      Del"};
    fill(a,a->note_paste_x,a->note_paste_y,NOTE_MENU_WIDTH,NOTE_MENU_HEIGHT,27,40,55);
    border(a,a->note_paste_x,a->note_paste_y,NOTE_MENU_WIDTH,NOTE_MENU_HEIGHT,69,192,167);
    for(int item=0;item<NOTE_MENU_COUNT;item++) {
        float x=a->note_paste_x+4,y=a->note_paste_y+4+NOTE_MENU_ROW*item;
        bool enabled=note_clipboard_enabled(a,item);
        if(enabled)button(a,x,y,NOTE_MENU_WIDTH-8,labels[item],a->note_menu_item==item);
        else {color(a,105,120,132);cd_font_text(&a->font,a->renderer,x+8,y+10+a->draw_y,labels[item]);}
    }
}
