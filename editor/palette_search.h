/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Search is transient editor UI state, not a design or settings property. */
static void palette_search_blur(App *a) {
  a->palette_search_focus=false;
  a->palette_search_replace=false;
  SDL_StopTextInput(a->window);
}
/* Append the supplied data to the palette search. */
static void palette_search_append(App *a,const char *value) {
  size_t used=a->palette_search_replace?0:strlen(a->palette_search);
  bool added=false;
  for(const unsigned char *p=(const unsigned char *)value;*p;p++) {
    if(*p<32 || *p>126) continue; /* Component names are ASCII. */
    if(used+1>=sizeof a->palette_search) break;
    a->palette_search[used++]=(char)*p; added=true;
  }
  if(!added) return;
  a->palette_search[used]=0;a->palette_search_replace=false;a->palette_scroll=0;
}
/* Handle input for the palette search view. */
static bool palette_search_event(App *a,SDL_Event *e) {
  bool enabled=a->palette_open && !a->file_menu && !a->modal && !a->help && !a->dialog_pending &&
               !a->splash_visible && !a->invaders.active && !a->speed_edit;
  if(!enabled) {
    /* Do not stop another editor field's text session after a modal opens. */
    a->palette_search_focus=false;a->palette_search_replace=false;
    return false;
  }
  if(e->type==SDL_EVENT_WINDOW_FOCUS_LOST && a->palette_search_focus) {
    palette_search_blur(a);return false;
  }
  if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN) {
    bool row=inside(e->button.x,e->button.y,16,TOP+48,LEFT-32,28);
    if(row && e->button.button==SDL_BUTTON_LEFT) {
      if(inside(e->button.x,e->button.y,LEFT-72,TOP+48,24,28)) {
        a->palette_search[0]=0;a->palette_scroll=0;a->palette_search_replace=false;
      }
      a->palette_search_focus=true;SDL_StartTextInput(a->window);return true;
    }
    if(a->palette_search_focus) palette_search_blur(a);
    return false;
  }
  if(!a->palette_search_focus) return false;
  if(e->type==SDL_EVENT_TEXT_INPUT) {palette_search_append(a,e->text.text);return true;}
  if(e->type==SDL_EVENT_KEY_UP) return true;
  if(e->type!=SDL_EVENT_KEY_DOWN) return false;
  SDL_Keycode key=e->key.key;
  bool control=(e->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_GUI))!=0;
  if(key==SDLK_ESCAPE || key==SDLK_RETURN || key==SDLK_KP_ENTER || key==SDLK_TAB) {
    palette_search_blur(a);return true;
  }
  if(control && key==SDLK_A) a->palette_search_replace=true;
  else if(control && key==SDLK_V) {
    char *value=SDL_GetClipboardText();
    if(value){palette_search_append(a,value);SDL_free(value);}
  } else if(key==SDLK_BACKSPACE || key==SDLK_DELETE) {
    size_t length=strlen(a->palette_search);
    if(a->palette_search_replace || control || key==SDLK_DELETE) a->palette_search[0]=0;
    else if(length) a->palette_search[length-1]=0;
    a->palette_search_replace=false;a->palette_scroll=0;
  }
  return true; /* Typing must not activate canvas shortcuts. */
}
/* Draw the palette search. */
static void draw_palette_search(App *a) {
  float y=TOP+48, field_width=LEFT-96;
  fill(a,16,y,field_width,28,17,30,44);
  border(a,16,y,field_width,28,a->palette_search_focus?69:66,
         a->palette_search_focus?192:85,a->palette_search_focus?167:108);
  const char *value=a->palette_search;
  bool empty=!*value;
  if(empty) value="Search components...";
  size_t length=strlen(value),visible=(size_t)((field_width-16)/8);
  if(length>visible)value+=length-visible;
  if(a->palette_search_replace && !empty) fill(a,23,y+6,8*strlen(value),16,38,89,105);
  text(a,24,y+9,value);
  if(a->palette_search_focus && (SDL_GetTicks()/500)%2==0) {
    float cursor=24+(empty?0:8*strlen(value));
    color(a,220,235,240);SDL_RenderLine(a->renderer,cursor,y+6,cursor,y+22);
  }
  button(a,LEFT-72,y,24,"",false);
  color(a,201,213,229);
  SDL_RenderLine(a->renderer,LEFT-66,y+8,LEFT-54,y+20);
  SDL_RenderLine(a->renderer,LEFT-66,y+20,LEFT-54,y+8);
  button(a,LEFT-44,y,28,"",false);
  for(unsigned i=0;i<24;i++) {
    float t=6.2831853f*i/24,q=6.2831853f*(i+1)/24;
    SDL_RenderLine(a->renderer,LEFT-33+6*cosf(t),y+11+6*sinf(t),
                   LEFT-33+6*cosf(q),y+11+6*sinf(q));
  }
  SDL_RenderLine(a->renderer,LEFT-29,y+16,LEFT-22,y+23);
}
