/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Headless storage/timer tests. Link storage + core; SDL UI entry points are
   discarded with -ffunction-sections -Wl,--gc-sections for this harness. */
#include <SDL3/SDL.h>
#include "document.h"
#include "recovery_lock.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <glob.h>
#include <sys/stat.h>
#include <math.h>
#include <errno.h>
typedef struct {
  char recovery_path[ED_PATH_MAX], path[ED_PATH_MAX],recovery_index_path[ED_PATH_MAX];
  char designator_settings_path[ED_PATH_MAX],recovery_directory[ED_PATH_MAX],recovery_directory_draft[ED_PATH_MAX];
  bool recovery_same_original,recovery_same_draft,recovery_timer_started,recovery_disk_paused;
  EdRecoveryLock recovery_lock;
  Uint64 recovery_due;
  bool recovery_failed, recovered, recovery_name_pending, group_drag, wire_provisional, wire_end_drag;
  bool autosave_enabled,autosave_draft_enabled,title_new,design_replace,depowered;
  unsigned autosave_minutes,undos,redos;
  int modal,selected,source;
  char message[256];
  size_t design_caret;
  char title_draft[ED_TITLE_MAX+1],autosave_text[3];
  bool increment_active, dialog_pending, splash_visible;
  int drag;
  SDL_Window *window;
  EdDocument doc, saved;
  cd_circuit *runtime;
} App;
/* --wrap=tmpfile keeps temporary snapshots inside the test workspace. */
static const char *test_directory;
FILE *__wrap_tmpfile(void) {
  static unsigned sequence;
  char path[ED_PATH_MAX];
  snprintf(path,sizeof path,"%s/snapshot-%u.tmp",test_directory,sequence++);
  FILE *f=fopen(path,"w+bx");
  if(f)remove(path);
  return f;
}
static unsigned notices, prompts;
static int recovery_answer;
static bool check_recovery_identity;
static Uint64 fake_ticks;
Uint64 SDL_GetTicks(void) { return fake_ticks; }
Uint64 SDL_GetPerformanceCounter(void) { static Uint64 n=100; return ++n; }
void SDL_free(void *p) { free(p); }
size_t SDL_strlcpy(char *dst,const char *src,size_t cap) {
  size_t n=strlen(src); if(cap){size_t k=n<cap-1?n:cap-1;memcpy(dst,src,k);dst[k]=0;}return n;
}
int SDL_snprintf(char *dst,size_t cap,const char *format,...) {
  va_list args; va_start(args,format);int n=vsnprintf(dst,cap,format,args);va_end(args);return n;
}
char *SDL_GetPrefPath(const char *org,const char *app) {
  (void)org;(void)app;size_t n=strlen(test_directory);char *p=malloc(n+2);
  memcpy(p,test_directory,n);p[n]='/';p[n+1]=0;return p;
}
bool SDL_GetPathInfo(const char *p,SDL_PathInfo *info) {
  struct stat st;if(stat(p,&st))return false;
  if(info){memset(info,0,sizeof *info);info->type=S_ISDIR(st.st_mode)?SDL_PATHTYPE_DIRECTORY:SDL_PATHTYPE_FILE;info->size=(Uint64)st.st_size;}return true;
}
char **SDL_GlobDirectory(const char *path,const char *pattern,SDL_GlobFlags flags,int *count) {
  (void)flags;char full[ED_PATH_MAX];snprintf(full,sizeof full,"%s%s",path,pattern);
  glob_t g;int result=glob(full,0,NULL,&g);assert(result==0||result==GLOB_NOMATCH);
  size_t bytes=(g.gl_pathc+1)*sizeof(char*);
  for(size_t i=0;i<g.gl_pathc;i++)bytes+=strlen(strrchr(g.gl_pathv[i],'/')+1)+1;
  char **list=calloc(1,bytes);char *next=(char*)(list+g.gl_pathc+1);
  for(size_t i=0;i<g.gl_pathc;i++){const char *name=strrchr(g.gl_pathv[i],'/')+1;
    list[i]=next;strcpy(next,name);next+=strlen(name)+1;}
  if(count)*count=(int)g.gl_pathc;
  globfree(&g);return list;
}
bool SDL_ShowMessageBox(const SDL_MessageBoxData *data,int *answer) {
  assert(data->numbuttons==3);
  assert(strstr(data->message,"Circuit title:") && strstr(data->message,"Filename:"));
  if(check_recovery_identity)assert(strstr(data->message,"Clock and LED recovery")&&strstr(data->message,"/designs/counter.lg"));
  prompts++;*answer=recovery_answer;return true;
}
static bool dirty(const App *a) { return a->recovered || memcmp(&a->doc,&a->saved,sizeof a->doc); }
static void notice(App *a,const char *s) { (void)a; (void)s; notices++; }
static bool rebuild(App *a) { (void)a; return true; }
static void fit(App *a) { (void)a; }
bool SDL_RemovePath(const char *p) { return remove(p)==0; }
bool SDL_RenamePath(const char *a,const char *b) { return rename(a,b)==0; }
char *SDL_GetCurrentDirectory(void) {
  char cwd[ED_PATH_MAX];assert(getcwd(cwd,sizeof cwd));size_t n=strlen(cwd);char *s=malloc(n+2);memcpy(s,cwd,n);s[n]='/';s[n+1]=0;return s;
}
/* Exercise the real disk query, then inject deterministic threshold results. */
#define recovery_disk_fraction recovery_disk_fraction_real
#include "recovery_disk.h"
#undef recovery_disk_fraction
static double disk_fraction=0.50;
static bool disk_query_ok=true;
static unsigned disk_checks;
static bool recovery_disk_fraction(const char *directory,double *fraction) {
  (void)directory;disk_checks++;*fraction=disk_fraction;return disk_query_ok;
}
#include "recovery.h"

#define ED_MODAL_TITLE 37
#define ED_MODAL_AUTOSAVE 38
#define ED_MODAL_RECOVERY_LOCATION 39
#define WIDTH ((void)a,1280)
#define HEIGHT ((void)a,800)
static unsigned checkpoints,carets;
static bool allow_discard=true;
static const char *clipboard="";
static Uint32 file_dialog_event;
static void SDLCALL file_dialog_result(void *userdata,const char *const *files,int filter){(void)userdata;(void)files;(void)filter;}
Uint32 SDL_RegisterEvents(int n){(void)n;return 100;}
void *SDL_malloc(size_t n){return malloc(n);}
void SDL_ShowOpenFolderDialog(SDL_DialogFileCallback cb,void *user,SDL_Window *window,const char *location,bool many) {
  (void)cb;(void)window;(void)location;(void)many;free(user);
}
bool SDL_StartTextInput(SDL_Window *w){(void)w;return true;}
bool SDL_StopTextInput(SDL_Window *w){(void)w;return true;}
char *SDL_GetClipboardText(void){size_t n=strlen(clipboard)+1;char *p=malloc(n);memcpy(p,clipboard,n);return p;}
static void wire_abort(App *a){(void)a;}
static bool confirm_discard(App *a,int operation){(void)a;(void)operation;return allow_discard;}
static void checkpoint(App *a,const EdDocument *before){(void)a;(void)before;checkpoints++;}
static bool inside(float mx,float my,float x,float y,float w,float h){return mx>=x&&mx<x+w&&my>=y&&my<y+h;}
static void fill(App *a,float x,float y,float w,float h,int r,int g,int b){(void)a;(void)x;(void)y;(void)r;(void)g;(void)b;if(w==2&&h==20)carets++;}
static void border(App *a,float x,float y,float w,float h,int r,int g,int b){(void)a;(void)x;(void)y;(void)w;(void)h;(void)r;(void)g;(void)b;}
static void text(App *a,float x,float y,const char *s){(void)a;(void)x;(void)y;(void)s;}
static void title(App *a,float x,float y,const char *s){text(a,x,y,s);}
static void button(App *a,float x,float y,float w,const char *s,bool selected){(void)w;(void)selected;text(a,x,y,s);}
/* Rendering-only keyboard focus hook for this isolated window test. */
static void child_control(App *a, float x, float y, float w, float h, bool field) {
  (void)a; (void)x; (void)y; (void)w; (void)h; (void)field;
}
#include "design_settings_ui.h"

static bool exists(const char *p) { FILE *f=fopen(p,"rb"); if(!f)return false; fclose(f);return true; }
int main(int argc,char **argv) {
  assert(argc==2);
  test_directory=argv[1];
  App *a=calloc(1,sizeof *a);
  EdDocument *loaded=calloc(1,sizeof *loaded);
  assert(a&&loaded);
  char error[256], temp[ED_PATH_MAX+32];
  snprintf(a->recovery_path,sizeof a->recovery_path,"%s/recovery-test.lg",argv[1]);
  a->recovery_lock=ED_RECOVERY_UNLOCKED;
  a->autosave_enabled=true;a->autosave_minutes=5;
  a->drag=-1; a->recovery_due=300000;a->recovery_timer_started=true;
  SDL_strlcpy(a->recovery_directory,test_directory,sizeof a->recovery_directory);
  snprintf(a->designator_settings_path,sizeof a->designator_settings_path,"%s/settings.ini",test_directory);
  assert(ed_place(&a->doc,CD_RESISTOR,10,20,error,sizeof error));
  a->doc.node[0].rate=1234;
  recovery_tick(a,299999); assert(!exists(a->recovery_path));
  a->group_drag=true; recovery_tick(a,300000); assert(!exists(a->recovery_path));
  a->group_drag=false; recovery_tick(a,300000); assert(exists(a->recovery_path));
  if(!ed_load(loaded,a->recovery_path,error,sizeof error)){fprintf(stderr,"%s\n",error);abort();}
  assert(loaded->node[0].rate==1234 && loaded->node[0].x==10);
  /* Exclusive temporary-file failure must retain the previous valid copy. */
  snprintf(temp,sizeof temp,"%s.editor-tmp",a->recovery_path);
  FILE *f=fopen(temp,"wb"); assert(f); fputs("interrupted",f); fclose(f);
  a->doc.node[0].rate=5678;
  recovery_tick(a,600000); assert(a->recovery_failed && notices==1);
  if(!ed_load(loaded,a->recovery_path,error,sizeof error)){fprintf(stderr,"%s\n",error);abort();}
  assert(loaded->node[0].rate==1234);
  recovery_tick(a,900000); assert(notices==1);
  remove(temp); recovery_tick(a,1200000); assert(!a->recovery_failed);
  if(!ed_load(loaded,a->recovery_path,error,sizeof error)){fprintf(stderr,"%s\n",error);abort();}
  assert(loaded->node[0].rate==5678);
  /* Unfinished duplicate designators may be recovered, but normal Save rejects. */
  assert(ed_place(&a->doc,CD_RESISTOR,30,40,error,sizeof error));
  strcpy(a->doc.node[1].designator,a->doc.node[0].designator);
  assert(!ed_save(&a->doc,a->recovery_path,error,sizeof error));
  assert(recovery_write(a));
  if(!ed_load(loaded,a->recovery_path,error,sizeof error)){fprintf(stderr,"%s\n",error);abort();}
  assert(!strcmp(loaded->node[0].designator,loaded->node[1].designator));
  a->saved=a->doc; recovery_tick(a,1500000); assert(!exists(a->recovery_path));
  a->recovered=true; recovery_tick(a,1800000); assert(exists(a->recovery_path));
  recovery_clear(a); assert(!exists(a->recovery_path));
  snprintf(temp,sizeof temp,"%s/test.lock",argv[1]);
  EdRecoveryLock first=recovery_lock(temp); assert(first!=ED_RECOVERY_UNLOCKED);
  EdRecoveryLock second=recovery_lock(temp); assert(second==ED_RECOVERY_UNLOCKED);
  recovery_unlock(first); second=recovery_lock(temp); assert(second!=ED_RECOVERY_UNLOCKED);
  recovery_unlock(second); remove(temp);
  /* Startup skips files locked by a live editor. */
  strcpy(a->doc.title,"Clock and LED recovery");
  strcpy(a->path,"/designs/counter.lg");
  check_recovery_identity=true;
  assert(recovery_write(a));
  snprintf(temp,sizeof temp,"%s.lock",a->recovery_path);
  first=a->recovery_lock;assert(first!=ED_RECOVERY_UNLOCKED);
  App *b=calloc(1,sizeof *b);b->drag=-1;b->recovery_lock=ED_RECOVERY_UNLOCKED;b->autosave_minutes=5;b->recovery_lock=ED_RECOVERY_UNLOCKED;b->autosave_minutes=5;
  assert(!recovery_start(b));assert(prompts==0);if(b->recovery_lock!=ED_RECOVERY_UNLOCKED)recovery_unlock(b->recovery_lock);
  free(b);
  recovery_unlock(first);a->recovery_lock=ED_RECOVERY_UNLOCKED;
  /* Keep for later retains the old file and allocates a different session. */
  b=calloc(1,sizeof *b);b->drag=-1;b->recovery_lock=ED_RECOVERY_UNLOCKED;b->autosave_minutes=5;recovery_answer=0;
  assert(!recovery_start(b));assert(prompts==1 && exists(a->recovery_path));
  assert(strcmp(b->recovery_path,a->recovery_path));if(b->recovery_lock!=ED_RECOVERY_UNLOCKED)recovery_unlock(b->recovery_lock);
  free(b);
  /* Interrupted temp is removed only after obtaining the session lock. */
  snprintf(temp,sizeof temp,"%s.editor-tmp",a->recovery_path);
  f=fopen(temp,"wb");assert(f);fclose(f);
  b=calloc(1,sizeof *b);b->drag=-1;b->recovery_lock=ED_RECOVERY_UNLOCKED;b->autosave_minutes=5;recovery_answer=1;
  assert(recovery_start(b));assert(b->recovered && !*b->path && dirty(b));
  assert(b->doc.nodes==2 && b->doc.node[0].rate==5678 && !exists(temp));
  assert(!strcmp(b->doc.title,"Clock and LED recovery"));
  if(b->recovery_lock!=ED_RECOVERY_UNLOCKED)recovery_unlock(b->recovery_lock);
  free(b);
  /* Corrupt recovery remains available, rather than silently deleting it. */
  check_recovery_identity=false;
  f=fopen(a->recovery_path,"wb");assert(f);fputs("not LG1",f);fclose(f);
  b=calloc(1,sizeof *b);b->drag=-1;b->recovery_lock=ED_RECOVERY_UNLOCKED;b->autosave_minutes=5;
  assert(!recovery_start(b));assert(exists(a->recovery_path));
  if(b->recovery_lock!=ED_RECOVERY_UNLOCKED)recovery_unlock(b->recovery_lock);
  free(b);
  /* Explicit discard removes only the selected abandoned session. */
  b=calloc(1,sizeof *b);b->drag=-1;b->recovery_lock=ED_RECOVERY_UNLOCKED;b->autosave_minutes=5;recovery_answer=2;
  assert(!recovery_start(b));assert(!exists(a->recovery_path));
  if(b->recovery_lock!=ED_RECOVERY_UNLOCKED)recovery_unlock(b->recovery_lock);
  free(b);
  /* Recovery serializes committed EEPROM contents, not just layout. */
  memset(&a->doc,0,sizeof a->doc);
  assert(ed_place(&a->doc,CD_PWR,0,0,error,sizeof error));
  assert(ed_place(&a->doc,CD_GND,0,100,error,sizeof error));
  assert(ed_place(&a->doc,CD_EEPROM1026,80,90,error,sizeof error));
  a->runtime=ed_build(&a->doc,error,sizeof error);assert(a->runtime);
  const unsigned char expected[]={0x43,0x44,0x00,0xff,0x81};
  assert(cd_eeprom_write_memory(a->runtime,2,123,expected,sizeof expected));
  assert(recovery_write(a));
  assert(ed_load(loaded,a->recovery_path,error,sizeof error));
  cd_circuit *restored=ed_build(loaded,error,sizeof error);assert(restored);
  unsigned char actual[sizeof expected];
  assert(cd_eeprom_read_memory(restored,2,123,actual,sizeof actual));
  assert(!memcmp(expected,actual,sizeof expected));
  cd_destroy(restored);cd_destroy(a->runtime);a->runtime=NULL;recovery_clear(a);
  /* Printable ASCII and length checks apply to file loading and saving. */
  assert(ed_title_valid("") && ed_title_valid("Circuit ! ~ 123"));
  assert(!ed_title_valid("bad\tvalue") && !ed_title_valid("bad\x7f"));
  assert(!ed_title_valid("\xc3\xa9"));
  char maximum[ED_TITLE_MAX+2];memset(maximum,'T',ED_TITLE_MAX);maximum[ED_TITLE_MAX]=0;
  assert(ed_title_valid(maximum));maximum[ED_TITLE_MAX]='T';maximum[ED_TITLE_MAX+1]=0;
  assert(!ed_title_valid(maximum));
  const char legacy[]="LG1\n";
  strcpy(loaded->title,"previous title");
  assert(ed_load_bytes(loaded,legacy,sizeof legacy-1,error,sizeof error));assert(!*loaded->title);
  const char empty[]="LG1\n# circuit-title: \n";
  assert(ed_load_bytes(loaded,empty,sizeof empty-1,error,sizeof error));assert(!*loaded->title);
  const char good[]="LG1\n# circuit-title: Clock circuit  \n";
  assert(ed_load_bytes(loaded,good,sizeof good-1,error,sizeof error));assert(!strcmp(loaded->title,"Clock circuit  "));
  const char duplicate[]="LG1\n# circuit-title: One\n# circuit-title: Two\n";
  assert(!ed_load_bytes(loaded,duplicate,sizeof duplicate-1,error,sizeof error));
  assert(!strcmp(loaded->title,"Clock circuit  "));
  const char invalid[]="LG1\n# circuit-title: bad\tvalue\n";
  assert(!ed_load_bytes(loaded,invalid,sizeof invalid-1,error,sizeof error));
  char long_file[150];snprintf(long_file,sizeof long_file,"LG1\n# circuit-title: %s\n",maximum);
  assert(!ed_load_bytes(loaded,long_file,strlen(long_file),error,sizeof error));
  memset(a->doc.title,'T',ED_TITLE_MAX);a->doc.title[ED_TITLE_MAX]=0;
  a->recovery_name_pending=true;
  strcpy(a->path,"/designs/My Clock.lg");
  assert(recovery_write(a));
  assert(strstr(a->recovery_path,"My_Clock_") && strstr(a->recovery_path,".lg_t"));
  assert(ed_load(loaded,a->recovery_path,error,sizeof error));assert(!strcmp(loaded->title,a->doc.title));
  a->doc.title[0]='\t';assert(!recovery_write(a));
  a->doc.title[0]='T';recovery_clear(a);
  /* Persisted On/Off and minute range, including rejection of corrupt settings. */
  assert(!autosave_valid(4)&&autosave_valid(5)&&autosave_valid(30)&&!autosave_valid(31));
  a->autosave_enabled=false;a->autosave_minutes=30;assert(recovery_preferences(a,true));
  b=calloc(1,sizeof *b);SDL_strlcpy(b->designator_settings_path,a->designator_settings_path,sizeof b->designator_settings_path);assert(recovery_preferences(b,false));assert(!b->autosave_enabled&&b->autosave_minutes==30);
  snprintf(temp,sizeof temp,"%s/settings.ini",argv[1]);
  f=fopen(temp,"wb");assert(f);fputs("[Recovery]\nEnabled=1\nMinutes=4\n",f);fclose(f);
  assert(recovery_preferences(b,false));assert(b->autosave_enabled&&b->autosave_minutes==10);
  remove(temp);
  char legacy_settings[ED_PATH_MAX];snprintf(legacy_settings,sizeof legacy_settings,"%s/autosave.txt",argv[1]);
  f=fopen(legacy_settings,"wb");assert(f);fputs("1 7\n",f);fclose(f);
  assert(recovery_preferences(b,false));assert(b->autosave_minutes==7&&b->recovery_same_original);
  assert(recovery_preferences(b,true));assert(exists(b->designator_settings_path));
  remove(legacy_settings);remove(temp);free(b);
  a->autosave_enabled=false;a->recovered=true;a->recovery_due=0;
  recovery_tick(a,9999999);assert(!exists(a->recovery_path));
  if(a->recovery_lock!=ED_RECOVERY_UNLOCKED)recovery_unlock(a->recovery_lock);
  /* Headless title/frequency dialog event tests: no desktop is needed. */
  App *c=calloc(1,sizeof *c);c->recovery_lock=ED_RECOVERY_UNLOCKED;c->autosave_minutes=10;
  snprintf(c->designator_settings_path,sizeof c->designator_settings_path,"%s/settings.ini",test_directory);
  strcpy(c->doc.title,"Original");c->saved=c->doc;
  title_open(c,false);assert(c->design_caret==8);
  design_insert(c,"\tbad");assert(!strcmp(c->title_draft,"Original"));
  design_insert(c,maximum);assert(!strcmp(c->title_draft,"Original"));
  SDL_Event event;memset(&event,0,sizeof event);event.type=SDL_EVENT_KEY_DOWN;
  event.key.key=SDLK_A;event.key.mod=SDL_KMOD_CTRL;assert(design_settings_event(c,&event));
  clipboard="New Title";event.key.key=SDLK_V;assert(design_settings_event(c,&event));
  assert(!strcmp(c->title_draft,"New Title"));assert(!strcmp(c->doc.title,"Original"));
  event.key.mod=0;event.key.key=SDLK_LEFT;design_settings_event(c,&event);design_insert(c,"!");
  assert(!strcmp(c->title_draft,"New Titl!e"));
  event.key.key=SDLK_ESCAPE;design_settings_event(c,&event);assert(!strcmp(c->doc.title,"Original")&&!c->modal);
  title_open(c,false);c->design_replace=true;design_insert(c,"Renamed");
  event.key.key=SDLK_RETURN;design_settings_event(c,&event);assert(!strcmp(c->doc.title,"Renamed")&&checkpoints==1);
  title_open(c,true);draw_design_settings(c);assert(carets==1);assert(!*c->title_draft);
  event.key.key=SDLK_ESCAPE;design_settings_event(c,&event);assert(!strcmp(c->doc.title,"Renamed"));
  title_open(c,true);allow_discard=false;title_accept(c);assert(!strcmp(c->doc.title,"Renamed"));
  allow_discard=true;title_accept(c);assert(!*c->doc.title && c->doc.nodes==0);
  autosave_open(c);design_dialog_close(c);assert(c->autosave_minutes==10);
  c->autosave_enabled=true;autosave_open(c);strcpy(c->autosave_text,"4");autosave_accept(c);assert(c->modal==ED_MODAL_AUTOSAVE&&c->autosave_minutes==10);
  strcpy(c->autosave_text,"30");c->autosave_draft_enabled=true;autosave_accept(c);
  assert(!c->modal&&c->autosave_minutes==30&&c->autosave_enabled);
  autosave_open(c);c->autosave_draft_enabled=false;design_dialog_close(c);assert(c->autosave_enabled);
  /* Off locks every edit path, including clipboard and Delete, and hides the caret. */
  autosave_open(c);c->autosave_draft_enabled=false;strcpy(c->autosave_text,"30");
  unsigned before_carets=carets;draw_design_settings(c);assert(carets==before_carets);
  c->design_replace=true;design_insert(c,"5");assert(!strcmp(c->autosave_text,"30"));
  event.key.key=SDLK_DELETE;event.key.mod=0;design_settings_event(c,&event);assert(!strcmp(c->autosave_text,"30"));
  event.key.key=SDLK_TAB;design_settings_event(c,&event);assert(!c->autosave_draft_enabled);
  float dialog_x,dialog_y,dialog_w;design_dialog_box(c,&dialog_x,&dialog_y,&dialog_w);
  SDL_Event click={.type=SDL_EVENT_MOUSE_BUTTON_DOWN};
  click.button.button=SDL_BUTTON_LEFT;click.button.x=dialog_x+40;click.button.y=dialog_y+100;
  design_settings_event(c,&click);assert(c->autosave_draft_enabled);
  design_insert(c,"5");assert(!strcmp(c->autosave_text,"5"));design_dialog_close(c);
  /* Location checkbox locks field and browser; Cancel does not commit draft. */
  c->recovery_same_original=true;recovery_location_open(c);assert(!design_field_enabled(c));
  design_insert(c,"ignored");assert(!*c->recovery_directory_draft);
  recovery_folder_browse(c);assert(!c->dialog_pending);
  c->recovery_same_draft=false;SDL_strlcpy(c->recovery_directory_draft,test_directory,sizeof c->recovery_directory_draft);
  recovery_location_accept(c);assert(!c->modal&&!c->recovery_same_original);
  App *settings=calloc(1,sizeof *settings);SDL_strlcpy(settings->designator_settings_path,c->designator_settings_path,sizeof settings->designator_settings_path);
  assert(recovery_preferences(settings,false));assert(!settings->recovery_same_original&&!strcmp(settings->recovery_directory,test_directory));
  recovery_location_open(c);c->recovery_same_draft=true;design_dialog_close(c);assert(!c->recovery_same_original);
  free(settings);
  /* Preserve existing INI sections and unknown keys while updating Recovery. */
  f=fopen(c->designator_settings_path,"ab");assert(f);fputs("\n[Prefixes]\nResistor=RR\n[Other]\nKeep=yes\n",f);fclose(f);
  assert(recovery_preferences(c,true));char ini[4096];f=fopen(c->designator_settings_path,"rb");assert(f);
  size_t bytes=fread(ini,1,sizeof ini-1,f);ini[bytes]=0;fclose(f);assert(strstr(ini,"Resistor=RR")&&strstr(ini,"Keep=yes"));
  snprintf(temp,sizeof temp,"%s/settings.ini",argv[1]);remove(temp);free(c);
  /* Fresh titles alone do not start a timer; the first addition starts a full interval. */
  App *d=calloc(1,sizeof *d);d->drag=-1;d->recovery_lock=ED_RECOVERY_UNLOCKED;
  d->autosave_enabled=true;d->autosave_minutes=10;d->recovery_same_original=true;
  strcpy(d->doc.title,"New title only");unsigned checks=disk_checks;
  recovery_tick(d,100);assert(!d->recovery_timer_started&&!d->recovery_due&&disk_checks==checks);
  assert(ed_place(&d->doc,CD_RESISTOR,10,10,error,sizeof error));
  recovery_tick(d,1000000);assert(d->recovery_due==1600000&&disk_checks==checks);
  recovery_tick(d,1599999);assert(disk_checks==checks);
  disk_fraction=0.049;recovery_tick(d,1600000);assert(d->recovery_disk_paused&&disk_checks==checks+1&&!exists(d->recovery_path));
  d->saved=d->doc;recovery_tick(d,d->recovery_due);assert(disk_checks==checks+2&&d->recovery_disk_paused);
  disk_fraction=0.05;recovery_tick(d,d->recovery_due);assert(!d->recovery_disk_paused&&disk_checks==checks+3);
  d->doc.node[0].rate+=1;d->recovery_name_pending=true;
  disk_query_ok=false;recovery_tick(d,d->recovery_due);assert(d->recovery_disk_paused&&!exists(d->recovery_path));
  disk_query_ok=true;disk_fraction=0.50;recovery_tick(d,d->recovery_due);
  assert(!d->recovery_disk_paused&&exists(d->recovery_path)&&exists(d->recovery_index_path));
  char manifest[ED_PATH_MAX];SDL_strlcpy(manifest,d->recovery_index_path,sizeof manifest);
  recovery_clear(d);assert(!exists(d->recovery_path)&&!exists(manifest));
  if(d->recovery_lock!=ED_RECOVERY_UNLOCKED)recovery_unlock(d->recovery_lock);
  d->recovery_lock=ED_RECOVERY_UNLOCKED;
  double actual_fraction;assert(recovery_disk_fraction_real(test_directory,&actual_fraction));assert(actual_fraction>=0&&actual_fraction<=1);
  /* Original-file placement and custom-folder discovery through the index. */
  snprintf(d->path,sizeof d->path,"%s/original.lg",test_directory);char resolved[ED_PATH_MAX];
  assert(recovery_directory_for(d,resolved));assert(!strncmp(resolved,test_directory,strlen(test_directory)));
  char custom[ED_PATH_MAX];snprintf(custom,sizeof custom,"%s/custom-recovery",test_directory);assert(!mkdir(custom,0700)||errno==EEXIST);
  d->recovery_same_original=false;SDL_strlcpy(d->recovery_directory,custom,sizeof d->recovery_directory);
  assert(recovery_write(d));assert(!strncmp(d->recovery_path,custom,strlen(custom)));
  assert(exists(d->recovery_index_path));recovery_unlock(d->recovery_lock);d->recovery_lock=ED_RECOVERY_UNLOCKED;
  App *opened=calloc(1,sizeof *opened);opened->recovery_lock=ED_RECOVERY_UNLOCKED;recovery_answer=1;
  assert(recovery_start(opened));assert(!strcmp(opened->doc.title,d->doc.title));assert(!strncmp(opened->recovery_path,custom,strlen(custom)));
  recovery_clear(opened);assert(!exists(opened->recovery_path)&&!exists(opened->recovery_index_path));
  recovery_unlock(opened->recovery_lock);free(opened);free(d);
  free(loaded);free(a);
  puts("Recovery tests passed");return 0;
}
