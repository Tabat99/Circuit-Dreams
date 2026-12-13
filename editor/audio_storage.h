/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Immutable audio imports: history snapshots share objects; the root collector
   reclaims files only when no document/saved/history/clipboard references them. */
struct EdAudioFile{struct EdAudioFile*next;
    size_t size,used;
    unsigned char data[];
    };
static EdAudioFile*ed_audio_files;
static size_t ed_audio_total;
/* Allocate and initialise a audio. */
static EdAudioFile*ed_audio_new(size_t size){if(size<64||size>CD_VGM_MAX_BYTES||ed_audio_total+size>8u*1024u*1024u)return NULL;
 EdAudioFile*a=malloc(sizeof *a+size);
    if(!a)return NULL;
    a->size=size;
    a->used=0;
    a->next=ed_audio_files;
    ed_audio_files=a;
    ed_audio_total+=size;
    return a;
    }
/* Discard audio entries created since the rollback point. */
static void ed_audio_rollback(EdAudioFile*checkpoint){while(ed_audio_files!=checkpoint){EdAudioFile*a=ed_audio_files;
        ed_audio_files=a->next;
        ed_audio_total-=a->size;
        free(a);
        }}
/* Expose the imported VGM bytes held by an editor node. */
const unsigned char*ed_audio_bytes(const EdNode*n,size_t*size){if(size)*size=0;
    if(!n||!n->audio_file)return NULL;
 EdAudioFile*a=n->audio_file;
    if(a->used!=a->size)return NULL;
    if(size)*size=a->size;
    return a->data;
    }
/* Validate VGM bytes and attach the imported data to an editor node. */
bool ed_audio_import(EdNode*n,const void*data,size_t size,char*error,size_t cap){if(!n||n->type!=CD_PSG_PLAYER)return false;
    cd_vgm_program p={0};
    if(!cd_vgm_parse(data,size,&p,error,cap))return false;
    cd_vgm_free(&p);
 for(EdAudioFile*a=ed_audio_files;a;a=a->next)if(a->used==size&&a->size==size&&!memcmp(a->data,data,size)){n->audio_file=a;
        n->audio_demo=4;
        return true;
        }
 EdAudioFile*a=ed_audio_new(size);
    if(!a){if(error&&cap)snprintf(error,cap,"Audio import limit reached (8 MiB retained in history)");
        return false;
        }memcpy(a->data,data,size);
    a->used=size;
    n->audio_file=a;
    n->audio_demo=4;
    return true;
}
/* Release unreferenced audio entries. */
void ed_audio_collect(const EdNodeSpan *roots,size_t count){EdAudioFile**link=&ed_audio_files;
    while(*link){EdAudioFile*a=*link;
        bool keep=false;
 for(size_t r=0;r<count&&!keep;r++)if(roots[r].node)for(unsigned n=0;n<roots[r].nodes;n++)if(roots[r].node[n].audio_file==a){keep=true;
            break;
            }
 if(keep)link=&a->next;
        else{*link=a->next;
            ed_audio_total-=a->size;
            free(a);
            }}}
/* Clear the audio state. */
void ed_audio_clear(void){ed_audio_rollback(NULL);
    }
