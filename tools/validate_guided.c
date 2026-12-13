/* Build-time validation tool, not linked into or installed with the editor. */
#include "document.h"
#include "defaults.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc,char **argv) {
    if(argc!=2) {fprintf(stderr,"Usage: cd-guided-validator FILE.lg\n");return 2;}
    const size_t maximum=64u*1024u*1024u;
    FILE *f=fopen(argv[1],"rb");
    if(!f) {fprintf(stderr,"%s: cannot open guided example\n",argv[1]);return 1;}
    if(fseek(f,0,SEEK_END)) {fclose(f);return 1;}
    long length=ftell(f);
    if(length<=0 || (unsigned long)length>maximum || fseek(f,0,SEEK_SET)) {
        fprintf(stderr,"%s: empty, unreadable or over 64 MiB\n",argv[1]);fclose(f);return 1;
    }
    unsigned char *bytes=malloc((size_t)length);
    EdDocument *doc=calloc(1,sizeof *doc);
    if(!bytes || !doc) {fprintf(stderr,"%s: out of memory\n",argv[1]);free(bytes);free(doc);fclose(f);return 1;}
    bool ok=fread(bytes,1,(size_t)length,f)==(size_t)length;
    if(fclose(f)) ok=false;
    char error[512]="Could not read design";
    ed_defaults_reset();
    if(ok) ok=ed_load_bytes(doc,bytes,(size_t)length,error,sizeof error);
    if(ok && !*doc->title) {snprintf(error,sizeof error,"Guided example requires a nonempty circuit title");ok=false;}
    if(ok) {
        cd_circuit *c=ed_build_inspection(doc,error,sizeof error);
        if(!c) ok=false;
        else if(*cd_error(c)) {snprintf(error,sizeof error,"%s",cd_error(c));ok=false;}
        cd_destroy(c);
    }
    if(!ok) fprintf(stderr,"%s: %s\n",argv[1],error);
    free(bytes);free(doc);
    return ok?0:1;
}
