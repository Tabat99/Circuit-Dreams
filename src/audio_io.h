/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Hexadecimal VGM data records and audio configuration serialisation. */

/* Decode a hexadecimal digit from an audio file record. */
static int av_hex(unsigned char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;
    }
/* Decode a chunk of VGM bytes from an LG1 record. */
static bool av_hex_chunk(unsigned char*dest,size_t capacity,size_t*used,unsigned offset,const char*hex){
 size_t length=strlen(hex);
    if(offset!=*used||!length||length>128||length%2||length/2>capacity-*used)return false;
 for(size_t k=0;k<length;k+=2){int a=av_hex(hex[k]),b=av_hex(hex[k+1]);
        if(a<0||b<0)return false;
        dest[(*used)++]=(unsigned char)(16*a+b);
        }return true;
}
/* Write the VGM. */
static bool av_write(FILE*f,unsigned n,double volume,bool mute,bool loop,bool autoplay,unsigned demo,const unsigned char*data,size_t size){
 if(fprintf(f,"audio-config %u %.17g %u %u %u %u\n",n,volume,mute,loop,autoplay,demo)<0)return false;
 if(!data)return demo!=4;
 if(fprintf(f,"vgm-size %u %zu\n",n,size)<0)return false;
 for(size_t p=0;p<size;p+=64){if(fprintf(f,"vgm-data %u %zu ",n,p)<0)return false;
        for(size_t k=p;k<size&&k<p+64;k++)if(fprintf(f,"%02x",data[k])<0)return false;
        if(fputc('\n',f)==EOF)return false;
        }return true;
}
