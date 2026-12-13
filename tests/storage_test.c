/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
#include "document.h"
#include "defaults.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "document_history.h"
extern const char *cd_test_directory;
static const char *context="storage";
#define CHECK(x) do {if(!(x)){fprintf(stderr,"%s:%d [%s] %s\n",__FILE__,__LINE__,context,#x);exit(1);}}while(0)
static bool close_number(double a,double b){return fabs(a-b)<=1e-8*fmax(1,fmax(fabs(a),fabs(b)));}
static void compare(const EdDocument *a,const EdDocument *b) {
 CHECK(!strcmp(a->title,b->title));CHECK(a->nodes==b->nodes&&a->wires==b->wires);
 for(unsigned i=0;i<a->nodes;++i){const EdNode *x=&a->node[i],*y=&b->node[i];
  CHECK(x->type==y->type&&x->inputs==y->inputs&&x->rotation==y->rotation&&x->mirror==y->mirror);
  CHECK(close_number(x->x,y->x)&&close_number(x->y,y->y)&&close_number(x->rate,y->rate));
  CHECK(!strcmp(x->designator,y->designator)&&!strcmp(x->model,y->model));
  char left[ED_NOTE_TEXT+1],right[ED_NOTE_TEXT+1];ed_note_text(x,left);ed_note_text(y,right);CHECK(!strcmp(left,right));
 }
 for(unsigned i=0;i<a->wires;++i){const EdWire *x=&a->wire[i],*y=&b->wire[i];
  CHECK(x->source==y->source&&x->target==y->target&&x->output==y->output&&x->input==y->input&&x->flags==y->flags);
  CHECK(x->points==y->points&&x->route_axis==y->route_axis&&close_number(x->route,y->route));
  for(unsigned p=0;p<x->points;++p)CHECK(close_number(x->point[p].x,y->point[p].x)&&close_number(x->point[p].y,y->point[p].y));
 }
}
static void capacity_roundtrip(EdDocument *a, EdDocument *b, const char *path) {
 context="configured capacity and compact history";
 char error[256];
 EdLimits settings = ed_limits_parse("[Nodes & Wires]\r\nMaxNodes=256\r\nMaxWires=1024\r\n");
 CHECK(settings.nodes == 256 && settings.wires == 1024);
 EdLimits invalid = ed_limits_parse("[Nodes & Wires]\nMaxNodes=257\nMaxWires=-128\n");
 CHECK(invalid.nodes == ED_DEFAULT_NODES && invalid.wires == ED_DEFAULT_WIRES);
 CHECK(!ed_limits_set((EdLimits){0, 0}));
 CHECK(ed_limits_set(settings));
 memset(a, 0, sizeof *a);
 memset(b, 0, sizeof *b);
 for (unsigned n = 0; n < settings.nodes; n++)
  CHECK(ed_place(a, CD_JUNCTION, n * 24, 0, error, sizeof error));
 CHECK(!ed_place(a, CD_JUNCTION, 0, 0, error, sizeof error));
 CHECK(strstr(error, "Node limit reached"));
 for (unsigned w = 0; w < settings.wires; w++) {
  unsigned source = w % settings.nodes;
  unsigned target = (source + 1 + w / settings.nodes) % settings.nodes;
  a->wire[a->wires++] = (EdWire){.source = source, .target = target, .flags = 2};
 }
 CHECK(!ed_join(a, 0, true, 0, 5, true, 0, error, sizeof error));
 CHECK(strstr(error, "Wire limit reached"));
 unsigned char *slot = malloc(history_slot_bytes(settings));
 CHECK(slot);
 history_store(slot, a);
 CHECK(history_nodes(slot).nodes == 256 && history_nodes(slot).node[255].type == CD_JUNCTION);
 history_restore(b, slot);
 CHECK(!memcmp(a, b, sizeof *a));
 free(slot);
 CHECK(ed_save(a, path, error, sizeof error));
 CHECK(ed_limits_set((EdLimits){ED_MIN_NODES, ED_MIN_WIRES}));
 CHECK(!ed_load(b, path, error, sizeof error));
 CHECK(strstr(error, "Needs 256 nodes, 1024 wires"));
 CHECK(!memcmp(a, b, sizeof *a));
 CHECK(ed_limits_set(settings));
 CHECK(ed_load(b, path, error, sizeof error));
 compare(a, b);
 CHECK(ed_limits_set((EdLimits){ED_DEFAULT_NODES, ED_DEFAULT_WIRES}));
 remove(path);
}
static void hardened_io(const char *path, EdDocument *doc) {
 context = "checked numeric input and atomic library save";
 char error[256], temporary[ED_PATH_MAX + 32];
 cd_circuit *original = cd_create(), *replacement = cd_create();
 CHECK(original && replacement);
 CHECK(cd_add(original, CD_GND, 0, false, 0) == 0);
 CHECK(cd_reset(original) && cd_reset(replacement));
 CHECK(cd_save(original, path));
 CHECK(snprintf(temporary, sizeof temporary, "%s.circuit-dreams-tmp", path)
       < (int)sizeof temporary);
 FILE *file = fopen(temporary, "wbx");
 CHECK(file && fclose(file) == 0);
 CHECK(!cd_save(replacement, path));
 cd_circuit *loaded = cd_load(path, error, sizeof error);
 CHECK(loaded && cd_node_count(loaded) == 1);
 cd_destroy(loaded);
 CHECK(remove(temporary) == 0);
 CHECK(cd_save(replacement, path));
 loaded = cd_load(path, error, sizeof error);
 CHECK(loaded && cd_node_count(loaded) == 0);
 cd_destroy(loaded);
 cd_destroy(original);
 cd_destroy(replacement);
 CHECK(remove(path) == 0);

 const char *invalid[] = {
  "LG1\nnode GND 999999999999999999999 0 0\n",
  "LG1\nnode GND 0 0 1e9999\n",
  "LG1\nnode GND 0 0 0\n# editor-pos 999999999999999999999 0 0\n"
 };
 for (size_t i = 0; i < sizeof invalid / sizeof *invalid; i++)
  CHECK(!ed_load_bytes(doc, invalid[i], strlen(invalid[i]), error, sizeof error));
 static const char binary[] = "LG1\n# comment\0hidden";
 file = fopen(path, "wb");
 CHECK(file && fwrite(binary, 1, sizeof binary - 1, file) == sizeof binary - 1);
 CHECK(fclose(file) == 0);
 CHECK(!cd_load(path, error, sizeof error));
 CHECK(remove(path) == 0);
}
int main(int argc,char **argv) {
 CHECK(argc>=2);cd_test_directory=argv[1];ed_defaults_reset();
 char path[ED_PATH_MAX],error[512];CHECK(snprintf(path,sizeof path,"%s/roundtrip.lg",argv[1])<(int)sizeof path);
 EdDocument *a=calloc(1,sizeof *a),*b=calloc(1,sizeof *b);CHECK(a&&b);
 for(int i=2;i<argc;++i){context=argv[i];CHECK(ed_load(a,argv[i],error,sizeof error));CHECK(*a->title&&ed_title_valid(a->title));
  CHECK(ed_save(a,path,error,sizeof error));CHECK(ed_load(b,path,error,sizeof error));compare(a,b);
  cd_circuit *c=ed_build_inspection(b,error,sizeof error);CHECK(c);cd_destroy(c);remove(path);
  ed_memory_collect(NULL,0,NULL);ed_audio_clear();memset(a,0,sizeof *a);memset(b,0,sizeof *b);
 }
 context="transactional malformed document loads";strcpy(a->title,"Keep this design");
 const char *invalid[]={"bad format\n","LG1\nnode NO_SUCH_COMPONENT 0 0 0\n","LG1\n# circuit-title: invalid\ttext\n","LG1\n# circuit-title: one\n# circuit-title: two\n"};
 for(unsigned i=0;i<sizeof invalid/sizeof *invalid;++i){CHECK(!ed_load_bytes(a,invalid[i],strlen(invalid[i]),error,sizeof error));CHECK(!strcmp(a->title,"Keep this design")&&a->nodes==0);}
 context="full-capacity parallel image roundtrips";
 for(cd_type type=CD_ROM23128;type<=CD_SRAM1008;type++) {
  memset(a,0,sizeof *a);memset(b,0,sizeof *b);strcpy(a->title,"Memory image regression");
  CHECK(ed_place(a,CD_PWR,0,0,error,sizeof error));CHECK(ed_place(a,CD_GND,0,100,error,sizeof error));CHECK(ed_place(a,type,100,100,error,sizeof error));
  unsigned capacity=cd_parallel_capacity(type);unsigned char *expected=malloc(capacity),*actual=malloc(capacity);CHECK(expected&&actual);
  for(unsigned n=0;n<capacity;++n)expected[n]=(unsigned char)(n*37u+(unsigned)type);
  cd_circuit *c=ed_build(a,error,sizeof error);CHECK(c);CHECK(cd_eeprom_write_memory(c,2,0,expected,capacity));CHECK(ed_memory_sync(a,c));cd_destroy(c);
  CHECK(ed_save(a,path,error,sizeof error));CHECK(ed_load(b,path,error,sizeof error));compare(a,b);
  c=ed_build(b,error,sizeof error);CHECK(c);CHECK(cd_eeprom_read_memory(c,2,0,actual,capacity));CHECK(!memcmp(actual,expected,capacity));cd_destroy(c);
  free(actual);free(expected);remove(path);ed_memory_collect(NULL,0,NULL);
 }
 hardened_io(path,a);
 capacity_roundtrip(a,b,path);
 free(a);free(b);printf("Storage tests passed: %d guided roundtrips, malformed loads, seven full-size parallel images, configured capacity and history\n",argc-2);return 0;
}
