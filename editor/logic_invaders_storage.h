/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Logic Invaders preferences and persistent high scores. */
#include "settings_lock.h"
#ifndef CD_LOGIC_INVADERS_STORAGE_H
#define CD_LOGIC_INVADERS_STORAGE_H
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#define LI_SCORE_ROWS 10
typedef struct {char name[4];uint32_t score,wave;} LiScore;
typedef struct {LiScore row[LI_SCORE_ROWS];unsigned count;} LiScores;
/* Trim INI field whitespace for the arcade settings parser. */
static char *li_trim(char *s) {
    while(*s==' '||*s=='\t'||*s=='\r')s++;
    char *end=s+strlen(s);while(end>s&&(end[-1]==' '||end[-1]=='\t'||end[-1]=='\r'))*--end=0;
    return s;
}
typedef struct {bool enabled,sound,has_enabled,has_sound;} LiFeatures;
/* Prepare the default arcade features settings. */
static LiFeatures li_features_defaults(void) {
    LiFeatures f={true,true,false,false};return f;
}
/* Each line is inspected without changing the stored bytes or comments. */
static bool li_feature_section(const char *line,size_t length) {
    if(length>=3&&!memcmp(line,"\xef\xbb\xbf",3)){line+=3;length-=3;}
    while(length&&(*line==' '||*line=='\t')){line++;length--;}
    return length&&*line=='[';
}
/* Recognise the arcade Features section in the settings file. */
static bool li_features_heading(const char *line,size_t length) {
    if(length>=3&&!memcmp(line,"\xef\xbb\xbf",3)){line+=3;length-=3;}
    while(length&&(*line==' '||*line=='\t')){line++;length--;}
    if(!length||*line!='[')return false;
    const char *end=memchr(line,']',length);
    return end&&end-line==9&&!SDL_strncasecmp(line+1,"Features",8);
}
/* Returns 1 for LOGINV or 2 for LOGINVS and locates just the value token. */
static unsigned li_feature_key(const char *line,size_t length,size_t *start,size_t *end) {
    size_t p=0;while(p<length&&(line[p]==' '||line[p]=='\t'))p++;
    if(p==length||line[p]=='#'||line[p]==';')return 0;
    const char *eq=memchr(line+p,'=',length-p);if(!eq)return 0;
    size_t key_end=(size_t)(eq-line);while(key_end>p&&(line[key_end-1]==' '||line[key_end-1]=='\t'))key_end--;
    unsigned key=key_end-p==6&&!SDL_strncasecmp(line+p,"LOGINV",6)?1:
        key_end-p==7&&!SDL_strncasecmp(line+p,"LOGINVS",7)?2:0;
    if(!key)return 0;
    p=(size_t)(eq-line)+1;while(p<length&&(line[p]==' '||line[p]=='\t'))p++;
    *start=p;
    while(p<length&&line[p]!='#'&&line[p]!=';'&&line[p]!='\r'&&line[p]!='\n')p++;
    while(p>*start&&(line[p-1]==' '||line[p-1]=='\t'))p--;
    *end=p;return key;
}
/* Prepare display text for the arcade features. */
static LiFeatures li_features_text(const char *text) {
    LiFeatures f=li_features_defaults();bool section=false;
    while(text&&*text) {
        const char *newline=strchr(text,'\n');size_t n=newline?(size_t)(newline-text)+1:strlen(text);
        if(li_feature_section(text,n))section=li_features_heading(text,n);
        else if(section) {
            size_t start,end;unsigned key=li_feature_key(text,n,&start,&end);
            if(key) {
                bool *value=key==1?&f.enabled:&f.sound;
                if(key==1)f.has_enabled=true;else f.has_sound=true;
                size_t length=end-start;
                if((length==1&&text[start]=='0')||(length==5&&!SDL_strncasecmp(text+start,"false",5)))*value=false;
                else if((length==1&&text[start]=='1')||(length==4&&!SDL_strncasecmp(text+start,"true",4)))*value=true;
            }
        }
        text+=n;
    }
    return f;
}
/* Record a arcade features error. */
static bool li_features_error(char *error,size_t cap,const char *message) {
    if(error&&cap)SDL_strlcpy(error,message,cap);
    return false;
}
/* Bounded read. A failed read never authorizes overwriting an existing file. */
static char *li_features_read(const char *path,size_t *length,bool *missing,char *error,size_t cap) {
    *length=0;*missing=false;SDL_IOStream *file=SDL_IOFromFile(path,"rb");
    if(!file) {
        SDL_PathInfo info;
        if(SDL_GetPathInfo(path,&info)){li_features_error(error,cap,"Cannot read settings.ini");return NULL;}
        *missing=true;char *empty=SDL_malloc(1);if(empty)empty[0]=0;
        else li_features_error(error,cap,"Not enough memory for settings");
        return empty;
    }
    const size_t limit=1024*1024;char *text=SDL_malloc(limit+2);
    if(!text){SDL_CloseIO(file);li_features_error(error,cap,"Not enough memory for settings");return NULL;}
    size_t n=SDL_ReadIO(file,text,limit+1);bool ok=SDL_GetIOStatus(file)!=SDL_IO_STATUS_ERROR;
    ok=SDL_CloseIO(file)&&ok;
    if(!ok||n>limit||memchr(text,0,n)){SDL_free(text);li_features_error(error,cap,"Cannot read settings.ini (invalid or larger than 1 MiB)");return NULL;}
    text[n]=0;*length=n;return text;
}
/* sound=-1 fills only missing keys. 0/1 changes LOGINVS, never LOGINV. */
static bool li_features_sync_locked(const char *path,int sound,LiFeatures *result,char *error,size_t cap) {
    *result=li_features_defaults();
    if(!path||!*path)return li_features_error(error,cap,"Settings path unavailable; preferences were not saved");
    size_t length;bool missing;char *old=li_features_read(path,&length,&missing,error,cap);if(!old)return false;
    LiFeatures f=li_features_text(old);*result=f;
    if(sound>=0)result->sound=sound!=0;
    if(f.has_enabled&&f.has_sound&&sound<0){SDL_free(old);return true;}
    bool section=false,found=false;size_t insert=length;
    for(size_t p=0;p<length;) {
        const char *next=strchr(old+p,'\n');size_t n=next?(size_t)(next-old-p)+1:length-p;
        if(li_feature_section(old+p,n)) {
            if(section)insert=p;
            section=li_features_heading(old+p,n);if(section){found=true;insert=length;}
        }p+=n;
    }
    const char *newline="\n";const char *lf=strchr(old,'\n');if(lf&&lf>old&&lf[-1]=='\r')newline="\r\n";
    size_t newline_size=strlen(newline),used=0,capacity=length*2+256;char *out=SDL_malloc(capacity);
    if(!out){SDL_free(old);return li_features_error(error,cap,"Not enough memory for settings");}
    section=false;
    for(size_t p=0;;) {
        if(p==insert) {
            if(used&&out[used-1]!='\n'){memcpy(out+used,newline,newline_size);used+=newline_size;}
            if(!found)used+=(size_t)snprintf(out+used,capacity-used,"[Features]%s",newline);
            if(!f.has_enabled)used+=(size_t)snprintf(out+used,capacity-used,"LOGINV=1%s",newline);
            if(!f.has_sound)used+=(size_t)snprintf(out+used,capacity-used,"LOGINVS=%u%s",sound>=0?(unsigned)(sound!=0):1u,newline);
        }
        if(p==length)break;
        const char *next=strchr(old+p,'\n');size_t n=next?(size_t)(next-old-p)+1:length-p;
        if(li_feature_section(old+p,n))section=li_features_heading(old+p,n);
        size_t start=0,end=0;
        unsigned key=section?li_feature_key(old+p,n,&start,&end):0;
        if(sound>=0&&key==2) {
            memcpy(out+used,old+p,start);used+=start;out[used++]=sound?'1':'0';
            memcpy(out+used,old+p+end,n-end);used+=n-end;
        } else {memcpy(out+used,old+p,n);used+=n;}
        p+=n;
    }
    SDL_free(old);
    char temporary[1200];bool ok=false;
    if(strlen(path)+40>=sizeof temporary){SDL_free(out);return li_features_error(error,cap,"Settings path is too long");}
    snprintf(temporary,sizeof temporary,"%s.%llu.tmp",path,(unsigned long long)SDL_GetTicksNS());
    const char *target=missing?path:temporary;SDL_IOStream *file=SDL_IOFromFile(target,"wbx");
    if(file){ok=SDL_WriteIO(file,out,used)==used;ok=SDL_CloseIO(file)&&ok;if(ok&&!missing)ok=SDL_RenamePath(temporary,path);if(!ok)SDL_RemovePath(target);}
    SDL_free(out);
    if(!ok)return li_features_error(error,cap,"Cannot save feature settings; sound choice was not saved");
    result->has_enabled=result->has_sound=true;return true;
}
/* Lock the settings file while merging arcade feature preferences. */
static bool li_features_sync(const char *path, int sound, LiFeatures *result,
                             char *error, size_t cap) {
    EdRecoveryLock lock = settings_lock(path);
    if (lock == ED_RECOVERY_UNLOCKED) {
        *result = li_features_defaults();
        return li_features_error(error, cap, "Settings are busy or unavailable");
    }
    bool ok = li_features_sync_locked(path, sound, result, error, cap);
    recovery_unlock(lock);
    return ok;
}
/* Parse an unsigned 32-bit integer from a score record. */
static bool li_u32(const char *s,uint32_t *out) {
    if(!*s)return false;
    uint32_t value=0;
    for(;*s;s++){unsigned digit=(unsigned char)*s-'0';if(digit>9||value>(UINT32_MAX-digit)/10)return false;value=value*10+digit;}
    *out=value;return true;
}
/* Decode one hexadecimal digit from a stored score field. */
static int li_hex(int c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;}
/* Find where a score belongs in the high-score table. */
static int li_score_position(const LiScores *s,uint32_t score) {
    if(!score)return -1;
    for(unsigned i=0;i<s->count;i++)if(score>s->row[i].score)return (int)i;
    return s->count<LI_SCORE_ROWS?(int)s->count:-1;
}
/* Insert validated text into the arcade score. */
static int li_score_insert(LiScores *s,const char name[4],uint32_t score,uint32_t wave) {
    int place=li_score_position(s,score);if(place<0)return -1;
    if(s->count<LI_SCORE_ROWS)s->count++;
    for(unsigned i=s->count-1;i>(unsigned)place;i--)s->row[i]=s->row[i-1];
    LiScore *row=&s->row[place];for(unsigned i=0;i<3;i++){unsigned char c=(unsigned char)name[i];row->name[i]=(c>=32&&c<=126)?(char)(c>='a'&&c<='z'?c-32:c):' ';}row->name[3]=0;row->score=score;row->wave=wave;
    return place;
}
/* Load the requested arcade scores. */
static bool li_scores_load(LiScores *scores,const char *path,char *error,size_t cap) {
    memset(scores,0,sizeof *scores);SDL_PathInfo info;
    if(!SDL_GetPathInfo(path,&info))return true;
    if(info.size>65536){snprintf(error,cap,"High-score file is too large; ignored");return false;}
    size_t size;char *text=SDL_LoadFile(path,&size);
    if(!text||memchr(text,0,size)){SDL_free(text);snprintf(error,cap,"Cannot read high-score file");return false;}
    bool section=false,ok=true;char *p=text;
    while(*p){char *end=strchr(p,'\n');if(end)*end=0;char *line=li_trim(p);
        if(*line=='['){char *close=strchr(line,']');if(close){*close=0;section=!SDL_strcasecmp(line+1,"HighScores");}else section=false;}
        else if(section&&*line&&*line!='#'&&*line!=';') {
            char *eq=strchr(line,'=');if(!eq){ok=false;goto next;}*eq++=0;
            if(!SDL_strcasecmp(li_trim(line),"Version"))goto next;
            uint32_t index;if(!li_u32(li_trim(line),&index)||index<1||index>LI_SCORE_ROWS){ok=false;goto next;}
            char *comma=strchr(eq,',');if(!comma){ok=false;goto next;}*comma++=0;
            char *second=strchr(comma,',');if(!second){ok=false;goto next;}*second++=0;
            char name[4]={0};char *hex=li_trim(eq);uint32_t score,wave;
            if(strlen(hex)!=6||!li_u32(li_trim(comma),&score)||!li_u32(li_trim(second),&wave)||!wave||!score){ok=false;goto next;}
            for(unsigned i=0;i<3;i++){int h=li_hex(hex[2*i]),l=li_hex(hex[2*i+1]);int c=h<0||l<0?-1:h*16+l;if(c<32||c>126){ok=false;goto next;}name[i]=(char)c;}
            li_score_insert(scores,name,score,wave);
        }
next:  if(!end)break;p=end+1;
    }
    SDL_free(text);if(!ok)snprintf(error,cap,"Some invalid high-score entries were ignored");return ok;
}
/* Save the arcade scores to disk. */
static bool li_scores_save(const LiScores *scores,const char *path,char *error,size_t cap) {
    if(!path||!*path){snprintf(error,cap,"High scores are only available this session: no config path");return false;}
    char text[1024];size_t used=(size_t)snprintf(text,sizeof text,"[HighScores]\nVersion=1\n");
    for(unsigned i=0;i<scores->count&&i<LI_SCORE_ROWS;i++) {
        const LiScore *r=&scores->row[i];
        used+=(size_t)snprintf(text+used,sizeof text-used,"%u=%02X%02X%02X,%u,%u\n",i+1,
            (unsigned char)r->name[0],(unsigned char)r->name[1],(unsigned char)r->name[2],r->score,r->wave);
    }
    char temporary[1200];if(strlen(path)+40>=sizeof temporary){snprintf(error,cap,"High-score path is too long");return false;}
    snprintf(temporary,sizeof temporary,"%s.%llu.tmp",path,(unsigned long long)SDL_GetTicksNS());
    SDL_IOStream *file=SDL_IOFromFile(temporary,"wbx");bool ok=false;
    if(file){ok=SDL_WriteIO(file,text,used)==used;ok=SDL_CloseIO(file)&&ok;if(ok)ok=SDL_RenamePath(temporary,path);if(!ok)SDL_RemovePath(temporary);}
    if(!ok)snprintf(error,cap,"Could not save high scores; retained for this session");
    return ok;
}
#endif
