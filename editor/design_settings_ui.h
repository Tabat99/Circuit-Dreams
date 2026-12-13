/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Title and autosave dialogs own their input, including clipboard validation. */
static void design_dialog_close(App *a) { a->modal=0;SDL_StopTextInput(a->window); }
/* Open the title dialog. */
static void title_open(App *a,bool is_new) {
  wire_abort(a);a->title_new=is_new;
  SDL_strlcpy(a->title_draft,is_new?"":a->doc.title,sizeof a->title_draft);
  a->design_caret=strlen(a->title_draft);a->design_replace=false;
  a->modal=ED_MODAL_TITLE;notice(a,"Title: up to 72 printable ASCII characters; empty is allowed.");
  SDL_StartTextInput(a->window);
}
/* Open the autosave dialog. */
static void autosave_open(App *a) {
  a->autosave_draft_enabled=a->autosave_enabled;
  snprintf(a->autosave_text,sizeof a->autosave_text,"%u",a->autosave_minutes);
  a->design_caret=strlen(a->autosave_text);a->design_replace=false;
  a->modal=ED_MODAL_AUTOSAVE;notice(a,"Frequency: 5-30 minutes (whole numbers).");
  if(a->autosave_draft_enabled)SDL_StartTextInput(a->window);else SDL_StopTextInput(a->window);
}
/* Open the recovery location dialog. */
static void recovery_location_open(App *a) {
  a->recovery_same_draft=a->recovery_same_original;
  SDL_strlcpy(a->recovery_directory_draft,a->recovery_directory,sizeof a->recovery_directory_draft);
  a->design_caret=strlen(a->recovery_directory_draft);a->design_replace=false;
  a->modal=ED_MODAL_RECOVERY_LOCATION;
  notice(a,"Choose the original file's folder or a custom recovery folder.");
  if(a->recovery_same_draft)SDL_StopTextInput(a->window);else SDL_StartTextInput(a->window);
}
/* Check whether the design field is enabled. */
static bool design_field_enabled(const App *a) {
  return a->modal==ED_MODAL_TITLE || (a->modal==ED_MODAL_AUTOSAVE&&a->autosave_draft_enabled) ||
    (a->modal==ED_MODAL_RECOVERY_LOCATION&&!a->recovery_same_draft);
}
/* Update text input availability for the selected settings field. */
static void design_input_state(App *a) {
  if(design_field_enabled(a))SDL_StartTextInput(a->window);else SDL_StopTextInput(a->window);
}
/* Commit the recovery location after validation. */
static void recovery_location_accept(App *a) {
  SDL_PathInfo info;
  if(!a->recovery_same_draft&&(!*a->recovery_directory_draft||!recovery_path_text(a->recovery_directory_draft)||
     !SDL_GetPathInfo(a->recovery_directory_draft,&info)||info.type!=SDL_PATHTYPE_DIRECTORY)) {
    notice(a,"Choose an existing recovery folder.");return;
  }
  char old[ED_PATH_MAX];SDL_strlcpy(old,a->recovery_directory,sizeof old);bool same=a->recovery_same_original;
  a->recovery_same_original=a->recovery_same_draft;
  SDL_strlcpy(a->recovery_directory,a->recovery_directory_draft,sizeof a->recovery_directory);
  if(!a->recovery_same_original) {
    char absolute[ED_PATH_MAX];
    if(!recovery_directory_for(a,absolute)) {
      a->recovery_same_original=same;SDL_strlcpy(a->recovery_directory,old,sizeof a->recovery_directory);
      notice(a,"Cannot resolve the selected recovery folder.");return;
    }
    SDL_strlcpy(a->recovery_directory,absolute,sizeof a->recovery_directory);
  }
  if(!recovery_preferences(a,true)) {
    a->recovery_same_original=same;SDL_strlcpy(a->recovery_directory,old,sizeof a->recovery_directory);
    notice(a,"Cannot save recovery location. Settings have not changed.");return;
  }
  a->recovery_name_pending=true;a->recovery_timer_started=false;a->recovery_due=0;
  a->recovery_disk_paused=false;
  design_dialog_close(a);notice(a,"Auto recovery location saved.");
}
/* Open the native folder picker for emergency saves. */
static void recovery_folder_browse(App *a) {
  if(a->dialog_pending||a->recovery_same_draft)return;
  if(!file_dialog_event)file_dialog_event=SDL_RegisterEvents(1);
  int *request=SDL_malloc(sizeof *request);
  if(!request||file_dialog_event==(Uint32)-1){SDL_free(request);notice(a,"Cannot open folder browser.");return;}
  *request=50;a->dialog_pending=true;
  SDL_ShowOpenFolderDialog(file_dialog_result,request,a->window,
    *a->recovery_directory_draft?a->recovery_directory_draft:NULL,false);
}
/* Commit the title after validation. */
static void title_accept(App *a) {
  if (!ed_title_valid(a->title_draft)) { notice(a,"Title: maximum 72 printable ASCII characters.");return; }
  if (a->title_new) {
    if (!confirm_discard(a,4)) return;
    EdDocument *before=malloc(sizeof *before);
    if (!before) { notice(a,"Cannot create circuit: out of memory.");return; }
    *before=a->doc;bool old_power=a->depowered;
    memset(&a->doc,0,sizeof a->doc);
    SDL_strlcpy(a->doc.title,a->title_draft,sizeof a->doc.title);
    a->depowered=true;
    if (!rebuild(a)) { a->doc=*before;a->depowered=old_power;rebuild(a);free(before);return; }
    free(before);recovery_clear(a);a->recovered=false;
    memset(&a->saved,0,sizeof a->saved);
    a->path[0]=0;a->undos=a->redos=0;
    a->selected=a->source=-1;a->splash_visible=false;fit(a);
    a->recovery_timer_started=false;a->recovery_due=0;
    notice(a,"New circuit, unpowered. Click Run to apply power.");
  } else {
    EdDocument before=a->doc;
    SDL_strlcpy(a->doc.title,a->title_draft,sizeof a->doc.title);
    if (memcmp(&before,&a->doc,sizeof before)) checkpoint(a,&before);
    notice(a,"Circuit title updated.");
  }
  design_dialog_close(a);
}
/* Commit the autosave after validation. */
static void autosave_accept(App *a) {
  char *end;unsigned long value=strtoul(a->autosave_text,&end,10);
  if (a->autosave_draft_enabled && (!*a->autosave_text || *end || value>30 || !autosave_valid((unsigned)value))) {
    notice(a,"Frequency must be a whole number from 5 to 30 minutes.");return;
  }
  bool old_enabled=a->autosave_enabled;unsigned old_minutes=a->autosave_minutes;
  a->autosave_enabled=a->autosave_draft_enabled;a->autosave_minutes=a->autosave_draft_enabled?(unsigned)value:old_minutes;
  if (!recovery_preferences(a,true)) {
    a->autosave_enabled=old_enabled;a->autosave_minutes=old_minutes;
    notice(a,"Cannot save autosave settings. Settings have not changed.");return;
  }
  a->recovery_timer_started=false;a->recovery_due=0;
  if(!a->autosave_enabled)a->recovery_disk_paused=false;
  /* Turning Off stops new copies; keep any existing emergency copy until save/exit. */
  design_dialog_close(a);notice(a,a->autosave_enabled?"Automatic recovery saves enabled.":"Automatic recovery saves disabled.");
}
/* Select a text field in the design settings dialog. */
static char *design_field(App *a) {
  return a->modal==ED_MODAL_TITLE?a->title_draft:a->modal==ED_MODAL_AUTOSAVE?a->autosave_text:a->recovery_directory_draft;
}
/* Insert validated text into the design. */
static void design_insert(App *a,const char *value) {
  if(!design_field_enabled(a))return;
  char *field=design_field(a);size_t used=strlen(field),count=strlen(value);
  size_t cap=a->modal==ED_MODAL_TITLE?ED_TITLE_MAX:a->modal==ED_MODAL_AUTOSAVE?2:ED_PATH_MAX-1;
  if (count>cap || (a->design_replace?0:used)+count>cap) {
    notice(a,a->modal==ED_MODAL_TITLE?"Title is too long (maximum 72 characters).":a->modal==ED_MODAL_AUTOSAVE?"Frequency accepts at most two digits.":"Folder path is too long.");return;
  }
  for (size_t i=0;i<count;++i) {
    unsigned char ch=(unsigned char)value[i];
    if (ch<32 || (a->modal==ED_MODAL_TITLE&&ch>126) || (a->modal==ED_MODAL_AUTOSAVE && (ch<'0'||ch>'9'))) {
      notice(a,a->modal==ED_MODAL_TITLE?"Only printable ASCII characters are allowed.":a->modal==ED_MODAL_AUTOSAVE?"Frequency accepts digits only.":"Folder paths cannot contain control characters.");return;
    }
  }
  if (a->design_replace) { field[0]=0;used=0;a->design_caret=0; }
  memmove(field+a->design_caret+count,field+a->design_caret,used-a->design_caret+1);
  memcpy(field+a->design_caret,value,count);a->design_caret+=count;a->design_replace=false;
}
/* Calculate the bounds of the design settings dialog. */
static void design_dialog_box(App *a,float *x,float *y,float *w) {
  *w=fminf(a->modal==ED_MODAL_AUTOSAVE?500:660,WIDTH-24);*x=(WIDTH-*w)/2;*y=(HEIGHT-260)/2;
}
/* Calculate the vertical position of a design settings field. */
static size_t design_field_offset(const App *a,float w) {
  size_t visible=(size_t)((w-24)/8);
  return a->design_caret>visible?a->design_caret-visible:0;
}
/* Handle input for the design settings view. */
static bool design_settings_event(App *a,SDL_Event *e) {
  if (a->modal!=ED_MODAL_TITLE && a->modal!=ED_MODAL_AUTOSAVE && a->modal!=ED_MODAL_RECOVERY_LOCATION) return false;
  /* Let application quit and window lifecycle events reach their normal handlers. */
  if (e->type==SDL_EVENT_QUIT || e->type==SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
      e->type==SDL_EVENT_WINDOW_RESIZED || e->type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
      e->type==SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) return false;
  if(a->dialog_pending)return true;
  if (e->type==SDL_EVENT_TEXT_INPUT) { design_insert(a,e->text.text);return true; }
  if (e->type==SDL_EVENT_KEY_DOWN) {
    bool ctrl=(e->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_GUI))!=0;
    char *field=design_field(a);size_t length=strlen(field);
    if (e->key.key==SDLK_ESCAPE) design_dialog_close(a);
    else if (e->key.key==SDLK_RETURN || e->key.key==SDLK_KP_ENTER) {
      if(a->modal==ED_MODAL_TITLE)title_accept(a);else if(a->modal==ED_MODAL_AUTOSAVE)autosave_accept(a);else recovery_location_accept(a);
    } else if(e->key.key==SDLK_TAB && a->modal!=ED_MODAL_TITLE) {
      if(a->modal==ED_MODAL_AUTOSAVE)a->autosave_draft_enabled=!a->autosave_draft_enabled;
      else a->recovery_same_draft=!a->recovery_same_draft;
      design_input_state(a);
    } else if(!design_field_enabled(a))return true;
    else if (ctrl && e->key.key==SDLK_A) { a->design_replace=true;a->design_caret=length; }
    else if (ctrl && e->key.key==SDLK_V) {
      char *value=SDL_GetClipboardText();if(value){design_insert(a,value);SDL_free(value);}
    } else if (e->key.key==SDLK_HOME) { a->design_caret=0;a->design_replace=false; }
    else if (e->key.key==SDLK_END) { a->design_caret=length;a->design_replace=false; }
    else if (e->key.key==SDLK_LEFT) { if(a->design_caret)--a->design_caret;a->design_replace=false; }
    else if (e->key.key==SDLK_RIGHT) { if(a->design_caret<length)++a->design_caret;a->design_replace=false; }
    else if (e->key.key==SDLK_BACKSPACE || e->key.key==SDLK_DELETE) {
      if (a->design_replace) { field[0]=0;a->design_caret=0; }
      else if (e->key.key==SDLK_BACKSPACE && a->design_caret) {
        memmove(field+a->design_caret-1,field+a->design_caret,length-a->design_caret+1);--a->design_caret;
      } else if (e->key.key==SDLK_DELETE && a->design_caret<length)
        memmove(field+a->design_caret,field+a->design_caret+1,length-a->design_caret);
      a->design_replace=false;
    }
    return true;
  }
  if (e->type==SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button==SDL_BUTTON_LEFT) {
    float x,y,w;design_dialog_box(a,&x,&y,&w);float mx=e->button.x,my=e->button.y;
    float fx=x+24,fy=y+88,fw=w-48;
    if(a->modal==ED_MODAL_AUTOSAVE){fx=x+w-104;fw=64;}
    if(a->modal==ED_MODAL_RECOVERY_LOCATION){fy=y+102;fw=w-104;}
    if(design_field_enabled(a)&&inside(mx,my,fx,fy,fw,34)) {
      size_t offset=design_field_offset(a,fw),index=(size_t)fmaxf(0,(mx-fx-12)/8);
      size_t length=strlen(design_field(a));a->design_caret=offset+index;
      if(a->design_caret>length)a->design_caret=length;
      a->design_replace=false;
    } else if(inside(mx,my,x+w-232,y+166,96,28)) {
      if(a->modal==ED_MODAL_TITLE)title_accept(a);else if(a->modal==ED_MODAL_AUTOSAVE)autosave_accept(a);else recovery_location_accept(a);
    } else if(inside(mx,my,x+w-120,y+166,96,28))design_dialog_close(a);
    else if(a->modal==ED_MODAL_AUTOSAVE) {
      if(inside(mx,my,x+24,y+88,80,28))a->autosave_draft_enabled=true;
      else if(inside(mx,my,x+116,y+88,80,28))a->autosave_draft_enabled=false;
      design_input_state(a);
    } else if(a->modal==ED_MODAL_RECOVERY_LOCATION) {
      if(inside(mx,my,x+24,y+54,w-48,30)){a->recovery_same_draft=!a->recovery_same_draft;design_input_state(a);}
      else if(inside(mx,my,x+w-64,y+102,40,34))recovery_folder_browse(a);
    }
  }
  return true;
}
/* Draw the design settings. */
static void draw_design_settings(App *a) {
  bool editing_title=a->modal==ED_MODAL_TITLE,frequency=a->modal==ED_MODAL_AUTOSAVE;
  bool enabled=design_field_enabled(a);
  float x,y,w;design_dialog_box(a,&x,&y,&w);
  fill(a,x,y,w,260,27,40,55);border(a,x,y,w,260,69,192,167);
  title(a,x+24,y+24,editing_title?(a->title_new?"NEW CIRCUIT TITLE":"RENAME TITLE"):
    frequency?"AUTO SAVE FREQUENCY":"AUTO RECOVERY LOCATION");
  if(editing_title)text(a,x+24,y+62,"Title (optional, 0-72 printable ASCII characters)");
  else if(frequency){text(a,x+24,y+62,"Automatic recovery");text(a,x+w-160,y+62,"Minutes (5-30)");}
  else text(a,x+24,y+62,a->recovery_same_draft?"[x] Same location as original file":"[ ] Same location as original file");
  float fx=x+24,fy=y+88,fw=w-48;
  if(frequency){fx=x+w-104;fw=64;button(a,x+24,y+88,80,"On",a->autosave_draft_enabled);button(a,x+116,y+88,80,"Off",!a->autosave_draft_enabled);}
  if(!editing_title&&!frequency){fy=y+102;fw=w-104;}
  fill(a,fx,fy,fw,34,enabled?13:55,enabled?40:55,55);
  border(a,fx,fy,fw,34,enabled?69:85,enabled?217:85,enabled?167:85);
  size_t offset=design_field_offset(a,fw);char shown[ED_PATH_MAX];
  snprintf(shown,sizeof shown,"%.*s",(int)((fw-24)/8),design_field(a)+offset);
  text(a,fx+12,fy+12,shown);
  if(enabled)fill(a,fx+12+8*(a->design_caret-offset),fy+6,2,20,110,245,206);
  if(!editing_title&&!frequency) {
    float bx=x+w-64;fill(a,bx,y+102,40,34,enabled?13:55,40,55);
    border(a,bx+9,y+114,23,13,enabled?69:85,enabled?217:85,enabled?167:85);
    fill(a,bx+9,y+110,10,4,enabled?69:85,enabled?217:85,enabled?167:85);
    text(a,x+24,y+146,"Unnamed designs use the app data folder until saved.");
  }
  button(a,x+w-232,y+166,96,"OK",false);button(a,x+w-120,y+166,96,"Cancel",false);
  char message[80];snprintf(message,sizeof message,"%.*s",(int)((w-48)/8),a->message);
  text(a,x+24,y+216,message);text(a,x+24,y+240,"Enter: OK   Esc: Cancel   Ctrl+A: select all");
}
