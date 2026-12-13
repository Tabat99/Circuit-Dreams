/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Included after fit/rebuild/dirty/notice and before save_to. */
#include <time.h>
#define ED_AUTOSAVE_MIN 5
#define ED_AUTOSAVE_MAX 30
/* Check whether the autosave meets its limits. */
static bool autosave_valid(unsigned minutes) { return minutes>=ED_AUTOSAVE_MIN && minutes<=ED_AUTOSAVE_MAX; }
/* Return the recovery interval. */
static Uint64 recovery_interval(const App *a) { return (Uint64)a->autosave_minutes * 60000; }
#include "recovery_preferences.h"
#include "recovery_disk.h"
/* Clear the recovery state. */
static void recovery_clear(App *a) {
  if (*a->recovery_path) {
    SDL_PathInfo info;
    bool removed=SDL_RemovePath(a->recovery_path)||!SDL_GetPathInfo(a->recovery_path,&info);
    if(removed&&*a->recovery_index_path){SDL_RemovePath(a->recovery_index_path);a->recovery_index_path[0]=0;}
    char temp[ED_PATH_MAX+32];snprintf(temp,sizeof temp,"%s.editor-tmp",a->recovery_path);SDL_RemovePath(temp);
  }
  a->recovery_name_pending=true;
}
/* Choose where emergency saves for the current design belong. */
static bool recovery_directory_for(const App *a,char out[ED_PATH_MAX]) {
  if(!a->recovery_same_original) {
    if(!*a->recovery_directory||!recovery_path_text(a->recovery_directory))return false;
    SDL_strlcpy(out,a->recovery_directory,ED_PATH_MAX);
  } else if(*a->path) {
    const char *slash=NULL;for(const char *p=a->path;*p;++p)if(*p=='/'||*p=='\\')slash=p;
    size_t prefix=slash?(size_t)(slash-a->path)+1:0;
    bool absolute=a->path[0]=='/'||a->path[0]=='\\'||(strlen(a->path)>2&&a->path[1]==':');
    char *cwd=absolute?NULL:SDL_GetCurrentDirectory();
    if(!absolute&&!cwd)return false;
    int length=SDL_snprintf(out,ED_PATH_MAX,"%s%.*s",cwd?cwd:"",(int)prefix,a->path);
    SDL_free(cwd);if(length<0||length>=ED_PATH_MAX)return false;
  } else {
    char *pref=SDL_GetPrefPath("CircuitDreams","CircuitDreams");if(!pref)return false;
    size_t length=SDL_strlcpy(out,pref,ED_PATH_MAX);SDL_free(pref);if(length>=ED_PATH_MAX)return false;
  }
  if(out[0]!='/'&&out[0]!='\\'&&!(strlen(out)>2&&out[1]==':')) {
    char relative[ED_PATH_MAX];SDL_strlcpy(relative,out,sizeof relative);
    char *cwd=SDL_GetCurrentDirectory();if(!cwd)return false;
    int length=SDL_snprintf(out,ED_PATH_MAX,"%s%s",cwd,relative);SDL_free(cwd);
    if(length<0||length>=ED_PATH_MAX)return false;
  }
  SDL_PathInfo info;return SDL_GetPathInfo(out,&info)&&info.type==SDL_PATHTYPE_DIRECTORY;
}
/* Check free space before writing an automatic recovery copy. */
static bool recovery_space_ready(App *a) {
  char directory[ED_PATH_MAX];double fraction;
  bool known=recovery_directory_for(a,directory)&&recovery_disk_fraction(directory,&fraction);
  bool paused=!known||fraction<0.05;
  if(paused) {
    if(!a->recovery_disk_paused)notice(a,known?
      "Disk space below 5%. Auto recovery paused; free some space. It will retry automatically.":
      "Cannot check recovery disk space. Auto recovery paused; check the selected folder.");
  } else if(a->recovery_disk_paused)notice(a,"Disk space available. Auto recovery resumed.");
  a->recovery_disk_paused=paused;return !paused;
}
/* Record where this session's recovery copy can be found. */
static bool recovery_register(App *a) {
  char *pref=SDL_GetPrefPath("CircuitDreams","CircuitDreams");if(!pref)return false;
  bool ok=false;
  for(unsigned attempt=0;attempt<100;++attempt) {
    char path[ED_PATH_MAX];int n=SDL_snprintf(path,sizeof path,"%srecovery-index-%llu-%u.txt",pref,
      (unsigned long long)SDL_GetPerformanceCounter(),attempt);
    if(n<0||n>=(int)sizeof path)break;
    FILE *f=fopen(path,"wbx");if(!f)continue;
    ok=fprintf(f,"%s\n",a->recovery_path)>0;if(fclose(f))ok=false;
    if(ok)SDL_strlcpy(a->recovery_index_path,path,sizeof a->recovery_index_path);
    else SDL_RemovePath(path);
    break;
  }
  SDL_free(pref);return ok;
}
/* Choose a unique recovery filename for the current session. */
static bool recovery_allocate(App *a) {
  char directory[ED_PATH_MAX];
  if(!recovery_directory_for(a,directory))return false;
  const char *leaf=a->path;
  for (const char *p=a->path;*p;++p) if (*p=='/' || *p=='\\') leaf=p+1;
  char base[49]="new";
  if (*leaf) {
    size_t length=strlen(leaf);const char *dot=strrchr(leaf,'.');
    if (dot && dot>leaf) length=(size_t)(dot-leaf);
    if (length>48) length=48;
    for (size_t i=0;i<length;++i) {
      unsigned char ch=(unsigned char)leaf[i];
      base[i]=((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='-'||ch=='_')?(char)ch:'_';
    }
    base[length]=0;
  }
  char stamp[32]="unknown-time";
  time_t now=time(NULL);struct tm *local=localtime(&now);
  if (local) strftime(stamp,sizeof stamp,"%Y%m%d_%H%M%S",local);
  bool ok=false;
  for (unsigned attempt=0;attempt<100;++attempt) {
    char path[ED_PATH_MAX],lockpath[ED_PATH_MAX+8];
    int length=SDL_snprintf(path,sizeof path,"%s/%s_%s_%llu_%u.lg_t",directory,base,stamp,
      (unsigned long long)SDL_GetPerformanceCounter(),attempt);
    if (length<0 || length>=(int)sizeof path) break;
    snprintf(lockpath,sizeof lockpath,"%s.lock",path);
    EdRecoveryLock lock=recovery_lock(lockpath);
    if (lock==ED_RECOVERY_UNLOCKED) continue;
    if (SDL_GetPathInfo(path,NULL)) { recovery_unlock(lock);continue; }
    a->recovery_lock=lock;
    SDL_strlcpy(a->recovery_path,path,sizeof a->recovery_path);
    a->recovery_name_pending=false;
    a->recovery_index_path[0]=0;
    ok=recovery_register(a);break;
  }
  return ok;
}
/* Write the recovery. */
static bool recovery_write(App *a) {
  char error[256],previous[ED_PATH_MAX],index[ED_PATH_MAX];
  SDL_strlcpy(previous,a->recovery_path,sizeof previous);SDL_strlcpy(index,a->recovery_index_path,sizeof index);
  EdRecoveryLock old_lock=a->recovery_lock;bool changing=a->recovery_name_pending;
  bool ok=(!changing||recovery_allocate(a))&&ed_memory_sync(&a->doc,a->runtime)&&
    ed_save_recovery(&a->doc,a->recovery_path,a->path,error,sizeof error);
  if(changing) {
    if(ok) {
      if(*previous&&strcmp(previous,a->recovery_path))SDL_RemovePath(previous);
      if(*index)SDL_RemovePath(index);
      if(old_lock!=ED_RECOVERY_UNLOCKED)recovery_unlock(old_lock);
    } else {
      if(strcmp(previous,a->recovery_path)) {
        SDL_RemovePath(a->recovery_path);
        if(*a->recovery_index_path)SDL_RemovePath(a->recovery_index_path);
        if(a->recovery_lock!=ED_RECOVERY_UNLOCKED)recovery_unlock(a->recovery_lock);
      }
      SDL_strlcpy(a->recovery_path,previous,sizeof a->recovery_path);SDL_strlcpy(a->recovery_index_path,index,sizeof a->recovery_index_path);
      a->recovery_lock=old_lock;a->recovery_name_pending=true;
    }
  }
  if(!ok&&!a->recovery_failed)notice(a,"Recovery copy failed. Save your work manually.");
  a->recovery_failed=!ok;return ok;
}
/* Write an emergency save when the configured interval elapses. */
static void recovery_tick(App *a,Uint64 now) {
  if(!a->autosave_enabled)return;
  if(!*a->path&&!a->recovered&&!a->doc.nodes&&!a->doc.wires) {
    a->recovery_timer_started=false;a->recovery_due=0;a->recovery_disk_paused=false;return;
  }
  if(!a->recovery_timer_started) {
    a->recovery_timer_started=true;a->recovery_due=now+recovery_interval(a);return;
  }
  if(now<a->recovery_due)return;
  /* Check even clean designs and while gestures/dialogs defer the actual save. */
  bool space=recovery_space_ready(a);
  if(!space){a->recovery_due=now+recovery_interval(a);return;}
  if(a->drag>=0||a->group_drag||a->wire_provisional||a->wire_end_drag||a->increment_active||a->dialog_pending)return;
  a->recovery_due=now+recovery_interval(a);
  if(dirty(a))recovery_write(a);else recovery_clear(a);
}
/* Offer to reopen a discovered recovery file. */
static bool recovery_offer(App *a,const char *path,const char *index) {
  bool restored=false;char lockpath[ED_PATH_MAX+8];snprintf(lockpath,sizeof lockpath,"%s.lock",path);
      EdRecoveryLock lock=recovery_lock(lockpath);
      if (lock==ED_RECOVERY_UNLOCKED) return false;
      if(!SDL_GetPathInfo(path,NULL)){recovery_unlock(lock);return false;}
      char stale[ED_PATH_MAX+32];snprintf(stale,sizeof stale,"%s.editor-tmp",path);SDL_RemovePath(stale);
      char source[ED_PATH_MAX]="(not yet saved)",design[ED_TITLE_MAX+1]="",line[ED_PATH_MAX+64];
      FILE *metadata=fopen(path,"rb");
      if (metadata) {
        for (unsigned row=0;row<16 && fgets(line,sizeof line,metadata);++row) {
          line[strcspn(line,"\r\n")]=0;
          if (!strncmp(line,"# recovery-source: ",19)) SDL_strlcpy(source,line+19,sizeof source);
          if (!strncmp(line,"# circuit-title: ",17) && ed_title_valid(line+17)) SDL_strlcpy(design,line+17,sizeof design);
        }
        fclose(metadata);
      }
      const SDL_MessageBoxButtonData buttons[]={
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,1,"Open & Save..."},
        {0,2,"Discard"},{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"}};
      char message[2*ED_PATH_MAX+256];
      snprintf(message,sizeof message,
        "Previous unsaved work has been found.\n\nCircuit title: %s\nFilename: %s\nRecovery file: %s\n\nOpen the recovered circuit and choose where to save it, or discard this recovery. Cancel keeps it for later.",
        *design?design:"(empty)",source,path);
      SDL_MessageBoxData box={SDL_MESSAGEBOX_WARNING,a->window,"Recover unsaved circuit?",message,3,buttons,NULL};
      int answer=0;
      bool shown=SDL_ShowMessageBox(&box,&answer);
      if(shown&&answer==2&&SDL_RemovePath(path)&&index&&*index)SDL_RemovePath(index);
      if (shown && answer==1) {
        EdDocument *next=calloc(1,sizeof *next);char error[256] = "";
        if (next && ed_load(next,path,error,sizeof error) && ed_property_power(next,error,sizeof error)) {
          EdDocument before=a->doc;a->doc=*next;
          if (rebuild(a)) {
            SDL_strlcpy(a->recovery_path,path,sizeof a->recovery_path);
            a->recovery_lock=lock;a->recovery_name_pending=false;
            SDL_strlcpy(a->recovery_index_path,index?index:"",sizeof a->recovery_index_path);
            a->path[0]=0;a->recovered=true;a->splash_visible=false;
            fit(a);notice(a,"Recovered circuit, unpowered. Save As keeps it.");restored=true;
          } else { a->doc=before;rebuild(a); }
        }
        if (!restored) notice(a, *error ? error : "Cannot restore recovery copy. It has been kept for later.");
        free(next);
      }
      if(restored)return true;
      recovery_unlock(lock);
  return false;
}
/* Start the recovery and initialise its state. */
static bool recovery_start(App *a) {
  char *directory=SDL_GetPrefPath("CircuitDreams","CircuitDreams");
  if(!directory){notice(a,"Recovery unavailable: cannot access preferences folder.");return false;}
  bool restored=false;
  for(unsigned format=0;format<3&&!restored;++format) {
    const char *pattern=format==0?"recovery-index-*.txt":format==1?"*.lg_t":"recovery-*.lg";
    char **files=SDL_GlobDirectory(directory,pattern,0,NULL);
    if(files)for(unsigned i=0;files[i]&&!restored;++i) {
      char path[ED_PATH_MAX],index[ED_PATH_MAX];int n=SDL_snprintf(path,sizeof path,"%s%s",directory,files[i]);
      if(n<0||n>=(int)sizeof path)continue;
      if(format==0) {
        SDL_strlcpy(index,path,sizeof index);FILE *f=fopen(index,"rb");if(!f)continue;
        char target[ED_PATH_MAX+2];bool valid=fgets(target,sizeof target,f)!=NULL;
        if(valid) {size_t length=strlen(target);valid=length&&target[length-1]=='\n';if(valid)target[--length]=0;valid=valid&&*target&&recovery_path_text(target);}
        fclose(f);if(!valid)continue;SDL_strlcpy(path,target,sizeof path);
        restored=recovery_offer(a,path,index);
      } else {
        /* Indexed files were already offered above, including those kept for later. */
        bool indexed=false;char **indexes=SDL_GlobDirectory(directory,"recovery-index-*.txt",0,NULL);
        if(indexes)for(unsigned j=0;indexes[j]&&!indexed;++j) {
          char name[ED_PATH_MAX],target[ED_PATH_MAX];
          if(SDL_snprintf(name,sizeof name,"%s%s",directory,indexes[j])>=(int)sizeof name)continue;
          FILE *f=fopen(name,"rb");if(f){if(fgets(target,sizeof target,f)){target[strcspn(target,"\r\n")]=0;indexed=!strcmp(target,path);}fclose(f);}
        }
        SDL_free(indexes);if(!indexed)restored=recovery_offer(a,path,NULL);
      }
    }
    SDL_free(files);
  }
  SDL_free(directory);if(!restored)a->recovery_name_pending=true;
  a->recovery_timer_started=false;a->recovery_due=0;return restored;
}
