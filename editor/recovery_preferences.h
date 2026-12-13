/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Read and update the recovery section of the editor settings. */
#include "settings_lock.h"
/* Recovery preferences share settings.ini with panels, prefixes and features. */
static char *recovery_trim(char *s) {
  while(*s==' '||*s=='\t')++s;
  size_t n=strlen(s);while(n&&(s[n-1]==' '||s[n-1]=='\t'||s[n-1]=='\r'||s[n-1]=='\n'))s[--n]=0;
  return s;
}
/* Compare ASCII settings keys without regard to case. */
static bool recovery_iequal(const char *a,const char *b) {
  for(;*a&&*b;++a,++b) {
    unsigned char x=(unsigned char)*a,y=(unsigned char)*b;
    if(x>='A'&&x<='Z')x+=32;
    if(y>='A'&&y<='Z')y+=32;
    if(x!=y)return false;
  }return *a==*b;
}
/* Prepare display text for the recovery path. */
static bool recovery_path_text(const char *path) {
  size_t n=0;for(;path[n];++n)if(n>=ED_PATH_MAX-1||(unsigned char)path[n]<32)return false;
  return true;
}
/* Read or update recovery settings with the write lock held when needed. */
static bool recovery_preferences_locked(App *a,bool write) {
  if(!write){a->autosave_enabled=true;a->autosave_minutes=10;a->recovery_same_original=true;a->recovery_directory[0]=0;}
  if(!*a->designator_settings_path)return !write;
  FILE *old=fopen(a->designator_settings_path,"rb");char *text=NULL;size_t size=0;
  if(old) {
    bool ok=!fseek(old,0,SEEK_END);long length=ok?ftell(old):-1;
    if(length<0||length>1024*1024||fseek(old,0,SEEK_SET)){fclose(old);return false;}
    size=(size_t)length;text=malloc(size+1);
    if(!text){fclose(old);return false;}
    ok=fread(text,1,size,old)==size;if(fclose(old))ok=false;
    if(!ok||memchr(text,0,size)){free(text);return false;}text[size]=0;
  } else { SDL_PathInfo info;if(SDL_GetPathInfo(a->designator_settings_path,&info))return false; }
  if(!write) {
    bool section=false,found=false;char *position=text;
    while(position&&*position) {
      char *end=strchr(position,'\n');if(end)*end=0;
      char *line=recovery_trim(position);
      if(*line=='['){section=recovery_iequal(line,"[Recovery]");found|=section;}
      else if(section&&*line!=';'&&*line!='#') {
        char *eq=strchr(line,'=');if(eq) {
          *eq++=0;char *key=recovery_trim(line),*value=recovery_trim(eq),*tail;
          unsigned long number=strtoul(value,&tail,10);bool numeric=*value&&!*tail;
          if(recovery_iequal(key,"Enabled")&&numeric&&number<=1)a->autosave_enabled=number!=0;
          if(recovery_iequal(key,"Minutes")&&numeric&&number<=30&&autosave_valid((unsigned)number))a->autosave_minutes=(unsigned)number;
          if(recovery_iequal(key,"SameAsOriginal")&&numeric&&number<=1)a->recovery_same_original=number!=0;
          if(recovery_iequal(key,"Directory")&&recovery_path_text(value))SDL_strlcpy(a->recovery_directory,value,sizeof a->recovery_directory);
        }
      }
      position=end?end+1:NULL;
    }
    free(text);
    /* Migrate the preceding release's settings only if no Recovery section exists. */
    if(!found) {
      char *dir=SDL_GetPrefPath("CircuitDreams","CircuitDreams");
      if(dir) {
        char path[ED_PATH_MAX];int length=SDL_snprintf(path,sizeof path,"%sautosave.txt",dir);SDL_free(dir);
        FILE *legacy=length>0&&length<(int)sizeof path?fopen(path,"rb"):NULL;
        if(legacy){unsigned enabled,minutes;char tail;
          if(fscanf(legacy,"%u %u %c",&enabled,&minutes,&tail)==2&&enabled<=1&&autosave_valid(minutes)){
            a->autosave_enabled=enabled!=0;a->autosave_minutes=minutes;
          }fclose(legacy);
        }
      }
    }
    return true;
  }
  if(!autosave_valid(a->autosave_minutes)||!recovery_path_text(a->recovery_directory)){free(text);return false;}
  char temp[ED_PATH_MAX+48];snprintf(temp,sizeof temp,"%s.%llu.tmp",a->designator_settings_path,(unsigned long long)SDL_GetPerformanceCounter());
  FILE *f=fopen(temp,"wbx");if(!f){free(text);return false;}
  bool ok=true,skip=false;const char *position=text;
  while(position&&*position) {
    const char *end=strchr(position,'\n');size_t n=end?(size_t)(end-position)+1:strlen(position);
    char line[128];size_t k=n<sizeof line-1?n:sizeof line-1;memcpy(line,position,k);line[k]=0;
    char *trimmed=recovery_trim(line);
    if(*trimmed=='[')skip=recovery_iequal(trimmed,"[Recovery]");
    if(!skip)ok&=fwrite(position,1,n,f)==n;
    position+=n;
  }
  free(text);
  ok&=fprintf(f,"\n[Recovery]\nEnabled=%u\nMinutes=%u\nSameAsOriginal=%u\nDirectory=%s\n",
    a->autosave_enabled?1:0,a->autosave_minutes,a->recovery_same_original?1:0,a->recovery_directory)>0;
  if(fclose(f))ok=false;
  if(ok)ok=SDL_RenamePath(temp,a->designator_settings_path);
  if(!ok)SDL_RemovePath(temp);
  return ok;
}
/* Load recovery settings or save them under the shared settings lock. */
static bool recovery_preferences(App *a, bool write) {
  if (!write) return recovery_preferences_locked(a, false);
  EdRecoveryLock lock = settings_lock(a->designator_settings_path);
  if (lock == ED_RECOVERY_UNLOCKED) return false;
  bool ok = recovery_preferences_locked(a, true);
  recovery_unlock(lock);
  return ok;
}
