/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Editor controls for reference designators and their saved preferences. */
#include "settings_lock.h"
/* Designator settings and dialogs. Included after main.c's save helpers. */
static void designators_box(App *a,float *x,float *y,float *w,float *h) {
    *w=fminf(760,WIDTH-24); *h=fminf(510,HEIGHT-24);
    *x=(WIDTH-*w)/2; *y=(HEIGHT-*h)/2;
}
/* Replace one INI section while retaining sections owned by other settings. */
static bool settings_write_locked(App *a, const char *section, const char *body) {
    if(!*a->designator_settings_path){snprintf(a->designator_error,sizeof a->designator_error,"Settings directory is unavailable");return false;}
    SDL_PathInfo existing;
    if(SDL_GetPathInfo(a->designator_settings_path,&existing) && existing.size>1024*1024) {
        snprintf(a->designator_error,sizeof a->designator_error,"Settings file exceeds 1 MiB");return false;
    }
    size_t size=0;char *old=SDL_LoadFile(a->designator_settings_path,&size);
    if(!old && SDL_GetPathInfo(a->designator_settings_path,&existing)) {
        snprintf(a->designator_error,sizeof a->designator_error,"Cannot read settings.ini");return false;
    }
    if(old&&(size>1024*1024||memchr(old,0,size))){SDL_free(old);snprintf(a->designator_error,sizeof a->designator_error,"Settings file is too large or contains NUL bytes");return false;}
    char *text=SDL_malloc(size+2048);if(!text){SDL_free(old);snprintf(a->designator_error,sizeof a->designator_error,"Not enough memory for settings");return false;}
    size_t used=0;bool skip=false;
    if(old)for(const char *p=old;*p;){const char *end=strchr(p,'\n');size_t n=end?(size_t)(end-p)+1:strlen(p);const char *s=p;while(s<p+n&&(*s==' '||*s=='\t'))s++;
        if(s<p+n&&*s=='[') {
            size_t length=strlen(section);
            skip=(size_t)(p+n-s)>=length&&!SDL_strncasecmp(s,section,length);
        }
        if(!skip){memcpy(text+used,p,n);used+=n;}p+=n;
    }
    SDL_free(old);
    if(used&&text[used-1]!='\n')text[used++]='\n';
    used+=(size_t)snprintf(text+used,2048,"\n%s\n%s",section,body);
    char temporary[ED_PATH_MAX+64];snprintf(temporary,sizeof temporary,"%s.%llu.tmp",a->designator_settings_path,(unsigned long long)SDL_GetTicksNS());
    SDL_IOStream *file=SDL_IOFromFile(temporary,"wbx");bool ok=false;
    if(file){ok=SDL_WriteIO(file,text,used)==used;ok=SDL_CloseIO(file)&&ok;if(ok)ok=SDL_RenamePath(temporary,a->designator_settings_path);if(!ok)SDL_RemovePath(temporary);}
    SDL_free(text);
    if(!ok)snprintf(a->designator_error,sizeof a->designator_error,"Cannot write settings: %.110s",SDL_GetError());
    return ok;
}
/* Acquire the shared settings lock before updating an INI section. */
static bool settings_write_section(App *a, const char *section, const char *body) {
    EdRecoveryLock lock = settings_lock(a->designator_settings_path);
    if (lock == ED_RECOVERY_UNLOCKED) {
        snprintf(a->designator_error, sizeof a->designator_error,
                 "Settings are busy or unavailable");
        return false;
    }
    bool ok = settings_write_locked(a, section, body);
    recovery_unlock(lock);
    return ok;
}
/* Write the designators settings. */
static bool designators_settings_write(App *a,const EdPrefixes *prefixes) {
    char body[1024];size_t used=0;
    for(unsigned c=0;c<ED_PREFIX_COUNT;c++)
        used+=(size_t)snprintf(body+used,sizeof body-used,"%s=%s\n",ed_prefix_key(c),prefixes->value[c]);
    return settings_write_section(a,"[Prefixes]",body);
}
/* Save the panel preferences to disk. */
static bool panel_preferences_save(App *a) {
    char body[128];
    snprintf(body,sizeof body,"PaletteOpen=%d\nInspectorOpen=%d\nShowGrid=%d\n",
             a->palette_open,a->inspector_open,a->show_grid);
    return settings_write_section(a,"[Panels]",body);
}
/* Read the panel preferences into caller-provided storage. */
static void panel_preferences_read(App *a,const char *text) {
    bool section=false;
    while(text&&*text) {
        const char *end=strchr(text,'\n');size_t length=end?(size_t)(end-text):strlen(text);
        char line[512];
        if(length<sizeof line) {
            memcpy(line,text,length);line[length]=0;char *p=line;
            while(*p==' '||*p=='\t')p++;
            if(*p=='[') {char *close=strchr(p,']');if(close){close[1]=0;section=!SDL_strcasecmp(p,"[Panels]");}else section=false;}
            else if(section&&*p!='#'&&*p!=';') {
                char *eq=strchr(p,'=');if(eq) {
                    *eq++=0;char *tail=p+strlen(p);while(tail>p&&(tail[-1]==' '||tail[-1]=='\t'))*--tail=0;
                    while(*eq==' '||*eq=='\t')eq++;
                    tail=strpbrk(eq,";#\r");if(tail)*tail=0;
                    tail=eq+strlen(eq);while(tail>eq&&(tail[-1]==' '||tail[-1]=='\t'))*--tail=0;
                    bool valid=!strcmp(eq,"0")||!strcmp(eq,"1")||!SDL_strcasecmp(eq,"true")||!SDL_strcasecmp(eq,"false");
                    bool value=!strcmp(eq,"1")||!SDL_strcasecmp(eq,"true");
                    if(valid&&!SDL_strcasecmp(p,"PaletteOpen"))a->palette_open=value;
                    if(valid&&!SDL_strcasecmp(p,"InspectorOpen"))a->inspector_open=value;
                    if(valid&&!SDL_strcasecmp(p,"ShowGrid"))a->show_grid=value;
                }
            }
        }
        text+=length;if(*text)text++;
    }
}
/* Initialise the designators state. */
static void designators_initialize(App *a) {
    EdPrefixes prefixes;ed_prefix_defaults(&prefixes);ed_prefix_use(&prefixes);
    char directory[ED_PATH_MAX];directory[0]=0;
#ifdef _WIN32
    char *base=SDL_GetPrefPath(NULL,"CircuitDreams");
    if(base){SDL_strlcpy(directory,base,sizeof directory);SDL_free(base);}
#else
    const char *base=getenv("XDG_CONFIG_HOME");
    if(base&&base[0]=='/')snprintf(directory,sizeof directory,"%s/circuit-dreams",base);
    else {base=SDL_GetUserFolder(SDL_FOLDER_HOME);if(base)snprintf(directory,sizeof directory,"%s/.config/circuit-dreams",base);}
#endif
    if(!*directory||strlen(directory)+15>=sizeof a->designator_settings_path||!SDL_CreateDirectory(directory)){
        snprintf(a->designator_error,sizeof a->designator_error,"Cannot create settings directory: %.95s",SDL_GetError());return;
    }
    size_t len=strlen(directory);
    memcpy(a->designator_settings_path,directory,len);
    if(directory[len-1]!='/' && directory[len-1]!='\\')a->designator_settings_path[len++]='/';
    memcpy(a->designator_settings_path+len,"settings.ini",13);
    SDL_PathInfo info;
    if(!SDL_GetPathInfo(a->designator_settings_path,&info)){designators_settings_write(a,&prefixes);return;}
    if(info.size>1024*1024){snprintf(a->designator_error,sizeof a->designator_error,"Settings file exceeds 1 MiB");return;}
    size_t size=0;char *text=SDL_LoadFile(a->designator_settings_path,&size);
    if(!text||size>1024*1024||memchr(text,0,size))snprintf(a->designator_error,sizeof a->designator_error,"Cannot read settings.ini (or file exceeds 1 MiB)");
    else {
        panel_preferences_read(a,text);
        a->pending_limits = ed_limits_parse(text);
        ed_limits_set(a->pending_limits);
        if(ed_prefix_parse(&prefixes,text,a->designator_error,sizeof a->designator_error))ed_prefix_use(&prefixes);
    }
    SDL_free(text);
}
/* Open the designators dialog. */
static void designators_open(App *a,int kind) {
    a->designator_return_modal=0;
    wire_abort(a);a->file_menu=a->file_export_menu=false;
    a->designator_field=0;a->designator_replace=true;a->designator_reset=false;
    if(kind==27||kind==28)a->designator_error[0]=0;
    if(kind==27){if(a->selected<0||ed_ref_category(a->doc.node[a->selected].type)<0){notice(a,"Select a component with a designator");return;}snprintf(a->designator_text,sizeof a->designator_text,"%s",a->doc.node[a->selected].designator);}
    if(kind==29)a->designator_draft=*ed_prefix_current();
    a->modal=kind;
    if(kind==27||kind==29)SDL_StartTextInput(a->window);else SDL_StopTextInput(a->window);
}
/* Calculate the bounds of the designator property. */
static bool designator_property_bounds(App *a,float *x,float *y,float *w) {
    if(a->selected<0||(unsigned)a->selected>=a->doc.nodes||ed_ref_category(a->doc.node[a->selected].type)<0)return false;
    float h;
    switch(a->modal) {
    case 3: case 5: *w=modal_width(a);h=240;break;
    case 4: *w=560;h=360;break;
    case 6: *w=fminf(620,WIDTH-24);h=fminf(380,HEIGHT-24);break;
    case 7: *w=fminf(900,WIDTH-24);h=fminf(660,HEIGHT-24);break;
    case 8: *w=fminf(720,WIDTH-24);h=520;break;
    case 9: *w=fminf(640,WIDTH-24);h=320;break;
    case 11: *w=800;h=580;break;
    case 13: *w=fminf(740,WIDTH-24);h=fminf(440,HEIGHT-24);break;
    case 15: *w=fminf(640,WIDTH-24);h=420;break;
    case 18: *w=fminf(660,WIDTH-24);h=504;break;
    case 19: case 20: *w=fminf(660,WIDTH-24);h=a->modal==19?300:430;break;
    case 21: *w=fminf(900,WIDTH-24);h=fminf(650,HEIGHT-24);break;
    case ED_MODAL_AC: *w=fminf(720,WIDTH-24);h=ac_window_height(a);break;
    case ED_MODAL_REGULATOR: *w=fminf(720,WIDTH-24);h=360;break;
    case ED_MODAL_AUDIO: *w=fminf(780,WIDTH-24);h=fminf(500,HEIGHT-24);break;
    default:return false;
    }
    *x=(WIDTH-*w)/2;*y=fmaxf(0,(HEIGHT-h)/2-36);return true;
}
/* Close the designator rename form and restore its caller. */
static void designators_close_rename(App *a) {
    a->modal=a->designator_return_modal;a->designator_return_modal=0;
    if(a->modal&&a->designator_return_text)SDL_StartTextInput(a->window);else SDL_StopTextInput(a->window);
}
/* Handle input for the designator property view. */
static bool designator_property_event(App *a,SDL_Event *e) {
    float x,y,w;if(!designator_property_bounds(a,&x,&y,&w))return false;
    bool click=e->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e->button.button==SDL_BUTTON_LEFT&&inside(e->button.x,e->button.y,x+w-208,y+2,200,28);
    bool shortcut=e->type==SDL_EVENT_KEY_DOWN&&e->key.key==SDLK_F2&&(e->key.mod&SDL_KMOD_CTRL);
    if(!click&&!shortcut)return false;
    int previous=a->modal;bool text_active=SDL_TextInputActive(a->window);
    designators_open(a,27);a->designator_return_modal=previous;a->designator_return_text=text_active;return true;
}
/* Draw the designator property. */
static void draw_designator_property(App *a) {
    float x,y,w;if(!designator_property_bounds(a,&x,&y,&w))return;
    char label[80];snprintf(label,sizeof label,"Designator: %s",*a->doc.node[a->selected].designator?a->doc.node[a->selected].designator:"(unassigned)");
    fill(a,x,y,w,34,27,40,55);border(a,x,y,w,34,69,192,167);
    text(a,x+12,y+12,label);button(a,x+w-208,y+2,200,"Edit ID (Ctrl+F2)",false);
}
/* Open the designators review dialog. */
static void designators_review_open(App *a) {
    EdRefIssues issues=ed_ref_issues(&a->doc);
    if(issues.missing||issues.mismatched||issues.duplicates){a->modal=30;SDL_StopTextInput(a->window);}
}
/* Apply a reference-designator operation to the active document. */
static bool designators_change_doc(App *a,int operation) {
    EdDocument *before=malloc(sizeof *before);if(!before){snprintf(a->designator_error,sizeof a->designator_error,"Not enough memory");return false;}*before=a->doc;
    bool ok=operation==-2?ed_ref_repair(&a->doc,ED_REF_FILL|ED_REF_ALIGN|ED_REF_DEDUP,a->designator_error,sizeof a->designator_error):ed_ref_renumber(&a->doc,operation,a->designator_error,sizeof a->designator_error);
    if(ok&&memcmp(before,&a->doc,sizeof *before))checkpoint(a,before);
    free(before);return ok;
}
/* Validate and save the edited reference prefixes. */
static void designators_commit_settings(App *a,bool update) {
    EdPrefixes previous=*ed_prefix_current();EdDocument *next=NULL;
    if(!ed_prefix_validate(&a->designator_draft,a->designator_error,sizeof a->designator_error))return;
    if(update){next=malloc(sizeof *next);if(!next){snprintf(a->designator_error,sizeof a->designator_error,"Not enough memory");return;}*next=a->doc;
        ed_prefix_use(&a->designator_draft);bool ok=ed_ref_repair(next,ED_REF_FILL|ED_REF_ALIGN|ED_REF_DEDUP,a->designator_error,sizeof a->designator_error);ed_prefix_use(&previous);if(!ok){free(next);return;}}
    if(!designators_settings_write(a,&a->designator_draft)){free(next);return;}
    ed_prefix_use(&a->designator_draft);
    if(next){if(memcmp(next,&a->doc,sizeof *next)){checkpoint(a,&a->doc);a->doc=*next;}free(next);}
    a->designator_error[0]=0;a->modal=0;SDL_StopTextInput(a->window);
    notice(a,update?"Prefixes saved; designators updated (design not saved)":"Prefixes saved; existing designators kept");
}
/* Validate and commit the selected component's new designator. */
static void designators_apply_rename(App *a) {
    if(a->selected<0)return;
    EdDocument *before=malloc(sizeof *before);if(!before)return;*before=a->doc;
    if(ed_ref_assign(&a->doc,(unsigned)a->selected,a->designator_text,a->designator_error,sizeof a->designator_error)){
        if(memcmp(before,&a->doc,sizeof *before))checkpoint(a,before);
        designators_close_rename(a);notice(a,"Designator changed");
    }free(before);
}
/* Handle input for the designators view. */
static bool designators_event(App *a,SDL_Event *e) {
    if(a->modal<27||a->modal>31)return false;
    if(e->type==SDL_EVENT_QUIT)return false;
    if(e->type==SDL_EVENT_KEY_DOWN&&e->key.key==SDLK_ESCAPE){
        if(a->modal==27){designators_close_rename(a);return true;}
        a->modal=a->modal==31?29:0;
        if(a->modal==29)SDL_StartTextInput(a->window);else SDL_StopTextInput(a->window);
        return true;
    }
    if(e->type==SDL_EVENT_TEXT_INPUT&&(a->modal==27||a->modal==29)){
        char *value=a->modal==27?a->designator_text:a->designator_draft.value[a->designator_field];
        size_t max=a->modal==27?ED_DESIGNATOR_BYTES-1:2;
        for(const unsigned char *p=(const unsigned char *)e->text.text;*p;p++){
            int c=*p;if(c>='a'&&c<='z')c+='A'-'a';
            if(!((c>='A'&&c<='Z')||(a->modal==27&&c>='0'&&c<='9')))continue;
            if(a->designator_replace){*value=0;a->designator_replace=false;}
            size_t len=strlen(value);if(len<max){value[len]=(char)c;value[len+1]=0;}
        }return true;
    }
    if(e->type==SDL_EVENT_KEY_DOWN){
        SDL_Keycode key=e->key.key;
        if((a->modal==27||a->modal==29)&&key==SDLK_A&&(e->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_GUI)))a->designator_replace=true;
        else if((a->modal==27||a->modal==29)&&(key==SDLK_BACKSPACE||key==SDLK_DELETE)){
            char *v=a->modal==27?a->designator_text:a->designator_draft.value[a->designator_field];size_t n=strlen(v);if(a->designator_replace)*v=0;else if(n)v[n-1]=0;a->designator_replace=false;
        }else if(a->modal==29&&key==SDLK_TAB){a->designator_field=(a->designator_field+((e->key.mod&SDL_KMOD_SHIFT)?ED_PREFIX_COUNT-1:1))%ED_PREFIX_COUNT;a->designator_replace=true;}
        else if(a->modal==27&&(key==SDLK_RETURN||key==SDLK_KP_ENTER))designators_apply_rename(a);
        /* Loading never accepts a conversion merely because Enter was pressed. */
        return true;
    }
    if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e->button.button==SDL_BUTTON_LEFT){
        float x,y,w,h;designators_box(a,&x,&y,&w,&h);float mx=e->button.x,my=e->button.y;
        if(a->modal==27){
            if(inside(mx,my,x+24,y+96,180,28))a->designator_replace=true;
            else if(inside(mx,my,x+24,y+h-48,112,28))designators_apply_rename(a);
            else if(inside(mx,my,x+152,y+h-48,112,28))designators_close_rename(a);
        }else if(a->modal==28){
            for(int i=-1;i<ED_REF_FILTER_COUNT;i++){
                int k=i+1;float xx=x+16+(k%3)*(w/3),yy=y+66+(k/3)*36;
                if(inside(mx,my,xx,yy,w/3-24,28)&&designators_change_doc(a,i)){a->modal=0;notice(a,"Renumbered from top to bottom; Undo restores previous names");return true;}
            }
            if(inside(mx,my,x+24,y+h-48,144,28))designators_open(a,27);
            else if(inside(mx,my,x+w-136,y+h-48,112,28))a->modal=0;
        }else if(a->modal==29){
            for(unsigned c=0;c<ED_PREFIX_COUNT;c++){float xx=x+24+(c%2)*(w/2),yy=y+66+(c/2)*fminf(38,fmaxf(28,(h-200)/7));
                if(inside(mx,my,xx+212,yy,64,28)){a->designator_field=c;a->designator_replace=true;return true;}}
            if(inside(mx,my,x+24,y+h-48,112,28)){
                if(ed_prefix_validate(&a->designator_draft,a->designator_error,sizeof a->designator_error)){a->modal=31;SDL_StopTextInput(a->window);}
            }else if(inside(mx,my,x+152,y+h-48,144,28)){ed_prefix_defaults(&a->designator_draft);a->designator_reset=true;a->modal=31;SDL_StopTextInput(a->window);}
            else if(inside(mx,my,x+w-136,y+h-48,112,28)){a->modal=0;SDL_StopTextInput(a->window);}
        }else if(a->modal==30){
            if(inside(mx,my,x+24,y+h-48,160,28)&&designators_change_doc(a,-2)){a->modal=0;notice(a,"Designators updated; save the design to keep the changes");}
            else if(inside(mx,my,x+200,y+h-48,160,28)){a->modal=0;notice(a,ed_ref_issues(&a->doc).duplicates?"Duplicate designators remain; resolve them before saving":"Existing designators kept");}
        }else if(a->modal==31){
            if(inside(mx,my,x+24,y+h-48,208,28))designators_commit_settings(a,true);
            else if(inside(mx,my,x+248,y+h-48,208,28))designators_commit_settings(a,false);
            else if(inside(mx,my,x+w-136,y+h-48,112,28)){a->modal=29;SDL_StartTextInput(a->window);}
        }
        return true;
    }
    return e->type==SDL_EVENT_KEY_UP||e->type==SDL_EVENT_TEXT_INPUT||e->type==SDL_EVENT_MOUSE_BUTTON_DOWN||e->type==SDL_EVENT_MOUSE_BUTTON_UP||e->type==SDL_EVENT_MOUSE_MOTION||e->type==SDL_EVENT_MOUSE_WHEEL;
}
/* Draw the designators window. */
static void draw_designators_window(App *a) {
    float x,y,w,h;designators_box(a,&x,&y,&w,&h);fill(a,x,y,w,h,27,40,55);border(a,x,y,w,h,69,192,167);
    const char *heading=a->modal==27?"COMPONENT DESIGNATOR":a->modal==28?"RENUMBER DESIGNATORS":a->modal==29?"DESIGNATOR PREFIX SETTINGS":a->modal==30?"DESIGNATORS IN THIS DESIGN":"CONFIRM PREFIX CHANGE";
    text(a,x+24,y+24,heading);
    if(a->modal==27){int c=ed_ref_category(a->doc.node[a->selected].type);char line[128];snprintf(line,sizeof line,"%s: use %s followed by a positive number",ed_prefix_label(c),ed_prefix_current()->value[c]);text(a,x+24,y+64,line);child_field(a,x+24,y+96,180,a->designator_text,true);
        if((SDL_GetTicks()/500)%2==0){float xx=x+33+8*strlen(a->designator_text);color(a,240,240,240);SDL_RenderLine(a->renderer,xx,y+101,xx,y+119);}
        text(a,x+24,y+144,"Ctrl+A: replace. Empty clears the designator. Enter: apply.");
        button(a,x+24,y+h-48,112,"Apply",false);button(a,x+152,y+h-48,112,"Cancel",false);
    }else if(a->modal==28){
        text(a,x+24,y+48,"Choose a category. Other designators are reserved and stay unchanged.");
        for(int i=-1;i<ED_REF_FILTER_COUNT;i++){int k=i+1;button(a,x+16+(k%3)*(w/3),y+66+(k/3)*36,w/3-24,ed_ref_filter_label(i),false);}
        text(a,x+24,y+h-90,"Top to bottom, then left to right. The whole change can be undone.");button(a,x+24,y+h-48,144,"Edit selected",false);button(a,x+w-136,y+h-48,112,"Cancel",false);
    }else if(a->modal==29){
        for(unsigned c=0;c<ED_PREFIX_COUNT;c++){float xx=x+24+(c%2)*(w/2),yy=y+66+(c/2)*fminf(38,fmaxf(28,(h-200)/7));text(a,xx,yy+8,ed_prefix_label(c));child_field(a,xx+212,yy,64,a->designator_draft.value[c],a->designator_field==c);
            if(a->designator_field==c&&(SDL_GetTicks()/500)%2==0){float cx=xx+221+8*strlen(a->designator_draft.value[c]);color(a,240,240,240);SDL_RenderLine(a->renderer,cx,yy+5,cx,yy+23);}}
        text(a,x+24,y+h-120,"1-2 letters A-Z. Prefixes must be unique. Tab changes fields.");
        char path[96];snprintf(path,sizeof path,"File: ...%.75s",strlen(a->designator_settings_path)>75?a->designator_settings_path+strlen(a->designator_settings_path)-75:a->designator_settings_path);text(a,x+24,y+h-96,path);
        button(a,x+24,y+h-48,112,"Apply",false);button(a,x+152,y+h-48,144,"Reset defaults",false);button(a,x+w-136,y+h-48,112,"Cancel",false);
    }else if(a->modal==30){
        EdRefIssues issues=ed_ref_issues(&a->doc);char line[160];snprintf(line,sizeof line,"Missing: %u    Duplicate names: %u    Different prefixes: %u",issues.missing,issues.duplicates,issues.mismatched);text(a,x+24,y+76,line);
        text(a,x+24,y+120,"Add missing names and update prefixes to match your settings?");text(a,x+24,y+152,"Numbers are preserved where possible; conflicts get free numbers.");text(a,x+24,y+184,"The design will be marked modified. Nothing is saved automatically.");
        text(a,x+24,y+228,"Keep existing leaves names unchanged; duplicates must be fixed to save.");
        button(a,x+24,y+h-48,160,"Update",false);button(a,x+200,y+h-48,160,"Keep existing",false);
    }else{
        text(a,x+24,y+76,a->designator_reset?"Reset all prefixes to their defaults?":"Save the new prefix settings?");
        text(a,x+24,y+120,"Should this open design also be updated to use those prefixes?");text(a,x+24,y+152,"Updating preserves numbers where possible and resolves conflicts.");text(a,x+24,y+200,"Other designs will be offered conversion when you open them.");
        button(a,x+24,y+h-48,208,"Update this design",false);button(a,x+248,y+h-48,208,"Keep this design",false);button(a,x+w-136,y+h-48,112,"Cancel",false);
    }
    if(*a->designator_error){color(a,245,180,90);char line[90];snprintf(line,sizeof line,"%.85s",a->designator_error);text(a,x+24,y+h-70,line);}
}
