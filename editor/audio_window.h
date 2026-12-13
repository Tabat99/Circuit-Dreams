/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Audio UI: file-dialog callbacks post only paths; parsing runs on the UI thread. */
static void audio_import_result(App*a,const char*path){
 if(a->audio_dialog_generation!=a->document_generation||a->audio_dialog_node>=a->doc.nodes||a->doc.node[a->audio_dialog_node].type!=CD_PSG_PLAYER){notice(a,"Design changed while the VGM dialog was open");
        return;
        }
 SDL_IOStream*f=SDL_IOFromFile(path,"rb");
    if(!f){notice(a,SDL_GetError());
        return;
        }Sint64 size=SDL_GetIOSize(f);
 if(size<64||size>CD_VGM_MAX_BYTES){SDL_CloseIO(f);
        notice(a,"Use an uncompressed mono TI SN76489AN VGM, 64..65536 bytes");
        return;
        }
 void*bytes=malloc((size_t)size);
    bool ok=bytes&&SDL_ReadIO(f,bytes,(size_t)size)==(size_t)size;
    ok=SDL_CloseIO(f)&&ok;
 char error[256]={0};
    EdDocument before=a->doc;
 if(ok)ok=ed_audio_import(&a->doc.node[a->audio_dialog_node],bytes,(size_t)size,error,sizeof error);
    free(bytes);
 if(!ok){notice(a,*error?error:"Cannot read VGM file");
        return;
        }
 if(commit(a,&before))notice(a,"Imported VGM is embedded in the design; simulation reset");
}
/* Open the native VGM import dialog. */
static void audio_dialog(App*a){if(a->dialog_pending)return;
    if(!file_dialog_event)file_dialog_event=SDL_RegisterEvents(1);
 int*request=SDL_malloc(sizeof *request);
    if(!request||file_dialog_event==(Uint32)-1){SDL_free(request);
        notice(a,"Cannot open VGM file dialog");
        return;
        }
 *request=40;
    a->dialog_pending=true;
    a->audio_dialog_node=(unsigned)a->selected;
    a->audio_dialog_generation=a->document_generation;
 static const SDL_DialogFileFilter filters[]={{"SN76489AN VGM files","vgm"},{"All files","*"}};
 SDL_ShowOpenFileDialog(file_dialog_result,request,a->window,filters,2,NULL,false);
}
/* Apply edited audio controls to the current simulator circuit. */
static void audio_live_settings(App*a,double volume,bool mute,bool loop,bool autoplay){EdDocument before=a->doc;
    EdNode*n=&a->doc.node[a->selected];
 n->audio_volume=fmax(0,fmin(1,volume));
    n->audio_mute=mute;
    n->audio_loop=loop;
    n->audio_autoplay=autoplay;
 if(cd_audio_configure(a->runtime,a->selected,n->audio_volume,mute,loop,autoplay,n->audio_demo))checkpoint(a,&before);
    else {a->doc=before;
        notice(a,cd_error(a->runtime));
        }}
/* Handle input for the audio view. */
static bool audio_event(App*a,SDL_Event*e){if(a->modal!=ED_MODAL_AUDIO)return false;
    EdNode*n=&a->doc.node[a->selected];
 float w=fminf(780,WIDTH-24),h=fminf(500,HEIGHT-24),x=(WIDTH-w)/2,y=(HEIGHT-h)/2;
 if(e->type==SDL_EVENT_KEY_DOWN&&e->key.key==SDLK_ESCAPE){a->modal=0;
        return true;
        }
 if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e->button.button==SDL_BUTTON_LEFT){float px=e->button.x,py=e->button.y;
  if(inside(px,py,x+w-112,y+h-52,92,28))a->modal=0;
  if(cd_is_opamp_section(n->type))for(unsigned k=0;k<4;k++)if(inside(px,py,x+20+180*k,y+76,172,28)){
    EdDocument before=a->doc;
    n->type=(cd_type)(CD_OPAMP_LM358+k);
    if(commit(a,&before))notice(a,"Op-amp model selected; simulation reset. Check supply rails.");
  }
  if(n->type==CD_PSG_PLAYER){
   for(unsigned k=0;k<4;k++)if(inside(px,py,x+20+180*k,y+96,172,28)){EdDocument before=a->doc;
                n->audio_demo=k;
                n->audio_file=NULL;
                if(commit(a,&before))notice(a,"Demo selected; simulation reset");
                }
   if(inside(px,py,x+20,y+140,160,28))audio_dialog(a);
   if(inside(px,py,x+20,y+184,100,28)){if(power_up(a)){a->running=true;
                    cd_psg_player_control(a->runtime,a->selected,true,true);
                    }}
   if(inside(px,py,x+132,y+184,100,28))cd_psg_player_control(a->runtime,a->selected,false,false);
   if(inside(px,py,x+244,y+184,140,28))audio_live_settings(a,n->audio_volume,n->audio_mute,!n->audio_loop,n->audio_autoplay);
   if(inside(px,py,x+396,y+184,240,28))audio_live_settings(a,n->audio_volume,n->audio_mute,n->audio_loop,!n->audio_autoplay);
  }
  if(n->type==CD_AUDIO_OUTPUT||n->type==CD_SPEAKER){
   if(inside(px,py,x+20,y+120,100,28))audio_live_settings(a,n->audio_volume-.05,n->audio_mute,n->audio_loop,n->audio_autoplay);
   if(inside(px,py,x+132,y+120,100,28))audio_live_settings(a,n->audio_volume+.05,n->audio_mute,n->audio_loop,n->audio_autoplay);
   if(inside(px,py,x+244,y+120,140,28))audio_live_settings(a,n->audio_volume,!n->audio_mute,n->audio_loop,n->audio_autoplay);
  }
  if(cd_audio_rails(n->type)){
   if(inside(px,py,x+20,y+h-96,180,28))rail_open(a);
   if(inside(px,py,x+216,y+h-96,280,28)){EdDocument before=a->doc;
                n->rail_managed=false;
                commit(a,&before);
                notice(a,"Wire the visible supply pins to your supply and return");
                }
  }
 }
 return e->type==SDL_EVENT_KEY_DOWN||e->type==SDL_EVENT_KEY_UP||e->type==SDL_EVENT_TEXT_INPUT||e->type==SDL_EVENT_MOUSE_BUTTON_DOWN||e->type==SDL_EVENT_MOUSE_BUTTON_UP||e->type==SDL_EVENT_MOUSE_MOTION||e->type==SDL_EVENT_MOUSE_WHEEL;
}
/* Draw the audio window. */
static void draw_audio_window(App*a){EdNode*n=&a->doc.node[a->selected];
    float w=fminf(780,WIDTH-24),h=fminf(500,HEIGHT-24),x=(WIDTH-w)/2,y=(HEIGHT-h)/2;
 fill(a,x,y,w,h,27,40,55);
    border(a,x,y,w,h,69,192,167);
    text(a,x+20,y+24,component_full(n->type));
    char b[150];
 if(n->type==CD_PSG_PLAYER){text(a,x+20,y+62,"VGM: mono TI SN76489AN commands, 15-bit noise, <=4MHz");
  for(unsigned k=0;k<4;k++){const char*name;
            cd_audio_demo(k,NULL,&name);
            button(a,x+20+180*k,y+96,172,name,n->audio_demo==k);
            }
  button(a,x+20,y+140,160,"Load VGM...",false);
        text(a,x+196,y+148,n->audio_demo==4?"Imported file embedded in design":"Original bundled demo selected");
  bool playing=false;
        unsigned index=0;
        double clock=0;
        cd_psg_player_status(a->runtime,a->selected,&playing,&index,&clock);
  button(a,x+20,y+184,100,"Play",playing);
        button(a,x+132,y+184,100,"Stop",false);
        button(a,x+244,y+184,140,n->audio_loop?"[x] Loop":"[ ] Loop",n->audio_loop);
  button(a,x+396,y+184,240,n->audio_autoplay?"[x] Start on Run":"[ ] Start on Run",n->audio_autoplay);
  snprintf(b,sizeof b,"%s | command %u | CLK %.6g Hz",playing?"Playing":"Stopped",index,clock);
        text(a,x+20,y+236,b);
  text(a,x+20,y+272,"Wire D0..D7, /CE, /WE, CLK and READY to the sound chip.");
  if(h>440)text(a,x+20,y+304,"READY handshake is required. WAV, MP3 and Sega variants are rejected.");
 }else if(n->type==CD_AUDIO_OUTPUT||n->type==CD_SPEAKER){snprintf(b,sizeof b,"Listening volume: %.0f%%  |  %s",n->audio_volume*100,n->audio_mute?"MUTED":"ON");
        text(a,x+20,y+76,b);
  button(a,x+20,y+120,100,"- 5%",false);
        button(a,x+132,y+120,100,"+ 5%",false);
        button(a,x+244,y+120,140,n->audio_mute?"Unmute":"Mute",n->audio_mute);
  text(a,x+20,y+184,n->type==CD_SPEAKER?"8-ohm speaker, 0.5W rating; wire + and - to your circuit.":"8-ohm audio monitor; wire SIGNAL + and RETURN -.");
        text(a,x+20,y+216,"Use an output coupling capacitor with the LM386.");
  text(a,x+20,y+248,"Volume/mute change listening only; the electrical load remains.");
  text(a,x+20,y+280,"48kHz mono monitor, DC removed, soft limited. Pause silences it.");
  if(n->type==CD_SPEAKER){double watts=0;bool over=false;
        if(cd_speaker_status(a->runtime,a->selected,&watts,&over))snprintf(b,sizeof b,"100ms smoothed power: %.4g W / 0.5 W%s",watts,over?" - OVERLOAD":"");
        else snprintf(b,sizeof b,"Speaker is unpowered or has no valid signal reference.");
        text(a,x+20,y+320,b);
        text(a,x+20,y+352,"Power includes DC. Steady DC produces no continuous tone.");
  }
  if(a->circuit_audio_failed)text(a,x+20,y+384,"Audio device unavailable; electrical simulation continues.");
  else if(a->running && a->circuit_audio_buffering)
      text(a,x+20,y+384,"Audio buffering; a slow simulation may need time to catch up.");
  else if(a->running && a->circuit_audio_underruns) {
      snprintf(b,sizeof b,"Audio refills: %u (simulation fell behind playback)",a->circuit_audio_underruns);
      text(a,x+20,y+384,b);
  }
 }else if(n->type==CD_SN76489){unsigned tone[3]={0},atten[4]={0},noise=0;
        bool ready=false;
        cd_psg_registers(a->runtime,a->selected,tone,atten,&noise,&ready);
  snprintf(b,sizeof b,"Divisors: %u %u %u | attenuation: %u %u %u %u",tone[0],tone[1],tone[2],atten[0],atten[1],atten[2],atten[3]);
        text(a,x+20,y+80,b);
  snprintf(b,sizeof b,"READY: %s | noise register %u",ready?"HIGH":"LOW",noise);
        text(a,x+20,y+120,b);
  text(a,x+20,y+168,"Three tone channels, periodic/white noise; 2dB attenuation steps.");
        text(a,x+20,y+200,"4.5..5.5V supply. Wire CLK to the player or an oscillator.");
  text(a,x+20,y+232,"32 clock cycles per write. Pin 9 is NC and is not displayed.");
        text(a,x+20,y+264,"AUDIO is a loaded analogue output, not the READY logic output.");
 }else if(n->type==CD_LM386){text(a,x+20,y+76,"LM386N-1: 4..12V, ground-referenced +/-0.4V inputs.");
  text(a,x+20,y+116,"Gain 20 with pins 1/8 open; a bypass capacitor raises AC gain.");
        text(a,x+20,y+156,"OUT rests near half the supply: use a speaker coupling capacitor.");
  text(a,x+20,y+196,"Behavioural feedback network, 0.3A limit, approximate 300kHz");
        text(a,x+20,y+220,"gain-20 bandwidth. No thermal, distortion or oscillation model.");
 }else if(cd_is_opamp_section(n->type)){
  for(unsigned k=0;k<4;k++)button(a,x+20+180*k,y+76,172,cd_opamp_spec((cd_type)(CD_OPAMP_LM358+k))->name,n->type==(cd_type)(CD_OPAMP_LM358+k));
  const cd_opamp_model*m=cd_opamp_spec(n->type);
  snprintf(b,sizeof b,"Supply %.3g..%.3gV | GBW %.3gMHz | slew %.3gV/us",m->vmin,m->vmax,m->gbw/1e6,m->slew/1e6);text(a,x+20,y+132,b);
  snprintf(b,sizeof b,"Input range: V- %+.3gV to V+ %+.3gV",m->cm_low,-m->cm_high);text(a,x+20,y+172,b);
  text(a,x+20,y+212,"One amplifier section: + and - inputs, one output.");
  text(a,x+20,y+244,"Assign supply rails below, or expose V+ and V- pins.");
  text(a,x+20,y+276,"Use negative feedback. Model choice is saved with the design.");
  text(a,x+20,y+308,"Approximate bandwidth, slew, swing and current limits.");
  text(a,x+20,y+340,"No offset, noise, thermal or capacitive-load stability model.");
 }else {text(a,x+20,y+76,n->type==CD_LM358?"LM358: dual, 3..30V, 0.7MHz GBW, 0.3V/us slew.":"MCP6002: dual, 1.8..6V, 1MHz GBW, 0.6V/us slew.");
  text(a,x+20,y+120,n->type==CD_LM358?"Input range includes V- but stops 1.5V below V+.":"Rail-to-rail inputs; output headroom/load limits still apply.");
  text(a,x+20,y+164,"Both channels use their actual +/- inputs and shared supply.");
        text(a,x+20,y+204,"Behavioural dominant-pole, saturation and output current limits.");
        text(a,x+20,y+244,"No input offset, noise, thermal or precision distortion model.");
        }
 if(cd_audio_rails(n->type)){button(a,x+20,y+h-96,180,"Supply rails...",false);
        button(a,x+216,y+h-96,280,"Use wired supply pins",!n->rail_managed);
        }
 button(a,x+w-112,y+h-52,92,"Close",false);
    text(a,x+20,y+h-20,"Esc closes. Settings are saved with the design.");
}
/* Release resources owned by the circuit audio. */
static void circuit_audio_destroy(App*a){if(a->circuit_audio)SDL_DestroyAudioStream(a->circuit_audio);
    if(a->circuit_audio_initialized)SDL_QuitSubSystem(SDL_INIT_AUDIO);
    a->circuit_audio=NULL;
    a->circuit_audio_buffering=true;
    a->circuit_audio_initialized=false;
    }
/* Move simulated audio samples into the SDL playback stream. */
static void circuit_audio_service(App*a){float samples[1024];
 if(!a->running||a->depowered||a->invaders.active||*cd_error(a->runtime)){
  if(a->circuit_audio){SDL_PauseAudioStreamDevice(a->circuit_audio);
            SDL_ClearAudioStream(a->circuit_audio);
            }a->circuit_audio_buffering=true;
            a->circuit_audio_underruns=0;
            while(cd_audio_read(a->runtime,samples,1024));
        return;
        }
 unsigned count=cd_audio_read(a->runtime,samples,1024);
    if(!count)return;
 if(!a->circuit_audio&&!a->circuit_audio_attempted){a->circuit_audio_attempted=true;
        a->circuit_audio_initialized=SDL_InitSubSystem(SDL_INIT_AUDIO);
  if(a->circuit_audio_initialized){SDL_AudioSpec spec={SDL_AUDIO_F32,1,CD_AUDIO_RATE};
            a->circuit_audio=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,NULL,NULL);
            a->circuit_audio_buffering=true;
            }a->circuit_audio_failed=!a->circuit_audio;
        }
 if(!a->circuit_audio)return;
 if(SDL_GetAudioStreamQueued(a->circuit_audio)>(int)(CD_AUDIO_RATE*sizeof(float)/4))SDL_ClearAudioStream(a->circuit_audio);
 int before=SDL_GetAudioStreamQueued(a->circuit_audio);
 if(!a->circuit_audio_buffering && before<(int)(CD_AUDIO_RATE*sizeof(float)/100)) {
    SDL_PauseAudioStreamDevice(a->circuit_audio);
    a->circuit_audio_buffering=true;
    a->circuit_audio_underruns++;
 }
 do{if(!SDL_PutAudioStreamData(a->circuit_audio,samples,(int)(count*sizeof(float)))){a->circuit_audio_failed=true;
            break;
            }}while((count=cd_audio_read(a->runtime,samples,1024))!=0);
 /* Start with 100ms of real samples. If a demanding circuit falls behind,
    refill instead of repeatedly playing sub-millisecond bursts as ticks. */
 int queued=SDL_GetAudioStreamQueued(a->circuit_audio);
 if(a->circuit_audio_buffering && queued>=(int)(CD_AUDIO_RATE*sizeof(float)/10)) {
    a->circuit_audio_buffering=false;
    SDL_ResumeAudioStreamDevice(a->circuit_audio);
 }
}
