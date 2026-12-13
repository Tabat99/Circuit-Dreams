/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Editor bridge. Game input is consumed before any editor shortcuts. */
static bool invaders_animating(App *a) {
    return a->invaders.active&&!a->invaders.focus_paused&&!a->invaders.quit_prompt&&
        !(SDL_GetWindowFlags(a->window)&(SDL_WINDOW_MINIMIZED|SDL_WINDOW_HIDDEN));
}
static void invaders_leave(App *a,bool escape);
/* Load the arcade feature settings and locate its score file. */
static void invaders_preferences(App *a) {
    LiArcade *s=&a->arcade;
    if(!s->initialized){s->initialized=true;s->audio.enabled=true;s->new_row=-1;}
    LiFeatures features;s->settings_error[0]=0;
    li_features_sync(a->designator_settings_path,-1,&features,s->settings_error,sizeof s->settings_error);
    s->enabled=features.enabled;
    if(s->audio.enabled!=features.sound){li_audio_stop(&s->audio);s->audio.enabled=features.sound;}
    const char *path=a->designator_settings_path,*slash=strrchr(path,'/'),*back=strrchr(path,'\\');
    if(!slash||(back&&back>slash))slash=back;
    if(slash){size_t length=(size_t)(slash-path)+1;if(length+15<sizeof s->score_path){memcpy(s->score_path,path,length);memcpy(s->score_path+length,"highscores.ini",15);}}
}
/* Toggle audio and persist the new arcade preference. */
static void invaders_toggle_sound(App *a) {
    LiArcade *s=&a->arcade;li_audio_toggle(&s->audio);
    LiFeatures features;s->settings_error[0]=0;
    li_features_sync(a->designator_settings_path,s->audio.enabled?1:0,&features,s->settings_error,sizeof s->settings_error);
    s->enabled=features.enabled;
}
/* Start a new Logic Invaders session. */
static void invaders_begin(App *a) {
    LiArcade *s=&a->arcade;invaders_preferences(a);
    if(!s->enabled){invaders_leave(a,false);return;}
    if(!s->scores_loaded){s->scores_loaded=true;if(*s->score_path)li_scores_load(&s->scores,s->score_path,s->error,sizeof s->error);}
    li_start(&a->invaders,(uint32_t)SDL_GetPerformanceCounter());s->page=0;s->scored=false;s->leave_after=false;s->close_after=false;s->new_row=-1;s->name_length=0;
    a->invaders_last=SDL_GetPerformanceCounter();li_audio_open(&s->audio);SDL_StopTextInput(a->window);
}
/* Complete the pending Logic Invaders operation. */
static void invaders_finish(App *a,bool leaving) {
    LiArcade *s=&a->arcade;LiGame *g=&a->invaders;
    g->quit_prompt=false;g->game_over=true;li_controls_clear(g);s->scored=true;s->leave_after=leaving;
    if(li_score_position(&s->scores,g->score)>=0){s->page=1;s->name_length=0;memset(s->name,0,sizeof s->name);SDL_StartTextInput(a->window);}
    else if(leaving)invaders_leave(a,false);
    else s->page=2;
}
/* Record the final score under the chosen player name. */
static void invaders_commit_score(App *a) {
    LiArcade *s=&a->arcade;
    if(s->name_length!=3){SDL_strlcpy(s->error,"Enter three characters before saving",sizeof s->error);return;}
    s->new_row=li_score_insert(&s->scores,s->name,a->invaders.score,a->invaders.wave);
    s->error[0]=0;if(s->new_row>=0)li_scores_save(&s->scores,s->score_path,s->error,sizeof s->error);
    s->page=2;SDL_StopTextInput(a->window);
}
/* Prepare display text for the invaders name. */
static void invaders_name_text(App *a,const char *text) {
    LiArcade *s=&a->arcade;
    if(!strcmp(s->error,"Enter three characters before saving"))s->error[0]=0;
    for(const unsigned char *p=(const unsigned char*)text;*p&&s->name_length<3;p++)if(*p>=32&&*p<=126){
        unsigned char c=*p;s->name[s->name_length++]=(char)(c>='a'&&c<='z'?c-32:c);s->name[s->name_length]=0;
    }
}
/* Advance the game and service arcade audio. */
static void invaders_tick(App *a,Uint64 now) {
    double dt=a->invaders_last?(double)(now-a->invaders_last)/(double)SDL_GetPerformanceFrequency():0;
    a->invaders_last=now;
    if(invaders_animating(a))li_update(&a->invaders,(float)dt);
    if(a->invaders.active&&a->invaders.game_over&&!a->arcade.scored)invaders_finish(a,false);
    li_audio_service(&a->arcade.audio,a->invaders.sound_events,a->invaders.active&&!a->invaders.focus_paused&&!a->invaders.quit_prompt);
    a->invaders.sound_events=0;
}
/* Check whether the arcade session has reached its idle condition. */
static bool invaders_idle(const App *a) {
    return !a->splash_visible&&!a->modal&&!a->help&&!a->dialog_pending&&!a->speed_edit&&
        !a->file_menu&&!a->panning&&!a->banding&&!a->group_drag&&a->drag<0&&a->drag_wire<0&&
        !a->speed_drag&&a->push_node<0;
}
/* Map an SDL key to an arcade control flag. */
static unsigned invaders_control_bit(SDL_Keycode key) {
    switch(key){case SDLK_Z:return 1;case SDLK_LEFT:return 2;case SDLK_X:return 4;case SDLK_RIGHT:return 8;
    case SDLK_APOSTROPHE:return 2048;case SDLK_UP:return 4096;case SDLK_SLASH:return 8192;case SDLK_DOWN:return 16384;
    case SDLK_Q:return 32768;case SDLK_Y:return 256;case SDLK_RETURN:return 512;case SDLK_KP_ENTER:return 1024;
    case SDLK_SPACE:return 16;case SDLK_LCTRL:return 32;case SDLK_RCTRL:return 64;case SDLK_ESCAPE:return 128;default:return 0;}
}
/* Close the Logic Invaders and restore the previous editor state. */
static void invaders_leave(App *a,bool escape) {
    LiGame *g=&a->invaders;
    a->invaders_release=(g->left_z?1u:0u)|(g->left_arrow?2u:0u)|(g->right_x?4u:0u)|(g->right_arrow?8u:0u)|
        (g->fire_space?16u:0u)|(g->fire_left_ctrl?32u:0u)|(g->fire_right_ctrl?64u:0u)|(escape?128u:0u)|
        (g->up_quote?2048u:0u)|(g->up_arrow?4096u:0u)|(g->down_slash?8192u:0u)|(g->down_arrow?16384u:0u);
    const bool *keys=SDL_GetKeyboardState(NULL);
    if(keys) {
        if(keys[SDL_SCANCODE_APOSTROPHE])a->invaders_release|=2048;
        if(keys[SDL_SCANCODE_UP])a->invaders_release|=4096;
        if(keys[SDL_SCANCODE_SLASH])a->invaders_release|=8192;
        if(keys[SDL_SCANCODE_DOWN])a->invaders_release|=16384;
        if(keys[SDL_SCANCODE_Q])a->invaders_release|=32768;
        if(keys[SDL_SCANCODE_Z])a->invaders_release|=1;
        if(keys[SDL_SCANCODE_LEFT])a->invaders_release|=2;
        if(keys[SDL_SCANCODE_X])a->invaders_release|=4;
        if(keys[SDL_SCANCODE_RIGHT])a->invaders_release|=8;
        if(keys[SDL_SCANCODE_SPACE])a->invaders_release|=16;
        if(keys[SDL_SCANCODE_LCTRL])a->invaders_release|=32;
        if(keys[SDL_SCANCODE_RCTRL])a->invaders_release|=64;
    }
    li_audio_stop(&a->arcade.audio);SDL_StopTextInput(a->window);a->arcade.page=0;
    a->invaders.active=false;a->invaders_armed=false;
    li_controls_clear(&a->invaders);
    if(a->arcade.close_after){a->arcade.close_after=false;SDL_Event quit={0};quit.type=SDL_EVENT_QUIT;SDL_PushEvent(&quit);}
    /* running, document, selection, view and histories were never changed. */
}
/* Handle input for the Logic Invaders view. */
static bool invaders_event(App *a,SDL_Event *e) {
    LiGame *g=&a->invaders;
    if(g->active) {
        if(e->type==SDL_EVENT_QUIT){
            if(!a->arcade.scored&&li_score_position(&a->arcade.scores,g->score)>=0) {
                a->arcade.close_after=true;li_audio_stop(&a->arcade.audio);g->sound_events=0;invaders_finish(a,true);return true;
            }
            bool pending=a->arcade.close_after;invaders_leave(a,false);return pending;
        }
        if(e->type==SDL_EVENT_WINDOW_FOCUS_LOST||e->type==SDL_EVENT_WINDOW_MINIMIZED) {
            g->focus_paused=true;li_controls_clear(g);g->accumulator=0;li_audio_stop(&a->arcade.audio);return true;
        }
        if(e->type==SDL_EVENT_WINDOW_FOCUS_GAINED||e->type==SDL_EVENT_WINDOW_RESTORED) {
            g->focus_paused=e->type==SDL_EVENT_WINDOW_RESTORED&&!(SDL_GetWindowFlags(a->window)&SDL_WINDOW_INPUT_FOCUS);a->invaders_last=SDL_GetPerformanceCounter();return true;
        }
        if(g->game_over&&!a->arcade.scored)invaders_finish(a,false);
        if(a->arcade.page==1) {
            if(e->type==SDL_EVENT_TEXT_INPUT&&!g->focus_paused)invaders_name_text(a,e->text.text);
            if(e->type==SDL_EVENT_KEY_DOWN&&!g->focus_paused&&!e->key.repeat) {
                SDL_Keycode key=e->key.key;
                if(key==SDLK_RETURN||key==SDLK_KP_ENTER)invaders_commit_score(a);
                else if(key==SDLK_ESCAPE){a->arcade.page=2;if(!strcmp(a->arcade.error,"Enter three characters before saving"))a->arcade.error[0]=0;SDL_StopTextInput(a->window);}
                else if(key==SDLK_BACKSPACE||key==SDLK_DELETE){if(a->arcade.name_length)a->arcade.name[--a->arcade.name_length]=0;}
                else if(key==SDLK_V&&(e->key.mod&SDL_KMOD_CTRL)){char *text=SDL_GetClipboardText();if(text){invaders_name_text(a,text);SDL_free(text);}}
            }
            if(e->type==SDL_EVENT_KEY_DOWN||e->type==SDL_EVENT_KEY_UP||e->type==SDL_EVENT_TEXT_INPUT||e->type==SDL_EVENT_TEXT_EDITING||
                e->type==SDL_EVENT_MOUSE_BUTTON_DOWN||e->type==SDL_EVENT_MOUSE_BUTTON_UP||e->type==SDL_EVENT_MOUSE_MOTION||e->type==SDL_EVENT_MOUSE_WHEEL)return true;
        }
        if(e->type==SDL_EVENT_KEY_DOWN||e->type==SDL_EVENT_KEY_UP) {
            bool down=e->type==SDL_EVENT_KEY_DOWN;SDL_Keycode key=e->key.key;
            if(g->focus_paused)return true;
            if(down&&!e->key.repeat&&key==SDLK_Q){invaders_toggle_sound(a);return true;}
            if(a->arcade.page==2) {
                if(down&&!e->key.repeat&&(key==SDLK_ESCAPE||key==SDLK_RETURN||key==SDLK_KP_ENTER)){
                    if(key==SDLK_ESCAPE||a->arcade.leave_after){invaders_leave(a,false);a->invaders_release|=invaders_control_bit(key);}
                    else invaders_begin(a);
                }return true;
            }
            if(g->quit_prompt) {
                if(!down||e->key.repeat)return true;
                if(key==SDLK_Y||((key==SDLK_RETURN||key==SDLK_KP_ENTER)&&g->quit_yes)) {
                    invaders_finish(a,true);if(!g->active)a->invaders_release|=invaders_control_bit(key);
                } else if(key==SDLK_N||key==SDLK_ESCAPE||key==SDLK_RETURN||key==SDLK_KP_ENTER) {
                    g->quit_prompt=false;g->accumulator=0;a->invaders_last=SDL_GetPerformanceCounter();
                } else if(key==SDLK_LEFT||key==SDLK_RIGHT||key==SDLK_TAB)g->quit_yes=!g->quit_yes;
                return true;
            }
            if(down&&key==SDLK_ESCAPE&&!e->key.repeat) {
                g->quit_prompt=true;g->quit_yes=false;g->accumulator=0;li_controls_clear(g);li_audio_stop(&a->arcade.audio);g->sound_events=0;return true;
            }
            bool *fire=key==SDLK_SPACE?&g->fire_space:key==SDLK_LCTRL?&g->fire_left_ctrl:key==SDLK_RCTRL?&g->fire_right_ctrl:NULL;
            if(fire){if(down&&!e->key.repeat&&!*fire){g->tap_pending=true;g->auto_wait=.40f;}*fire=down;return true;}
            if(key==SDLK_Z)g->left_z=down;
            else if(key==SDLK_LEFT)g->left_arrow=down;
            else if(key==SDLK_X)g->right_x=down;
            else if(key==SDLK_RIGHT)g->right_arrow=down;
            else if(key==SDLK_APOSTROPHE)g->up_quote=down;
            else if(key==SDLK_UP)g->up_arrow=down;
            else if(key==SDLK_SLASH)g->down_slash=down;
            else if(key==SDLK_DOWN)g->down_arrow=down;
            return true;
        }
        if(g->quit_prompt&&!g->focus_paused&&e->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e->button.button==SDL_BUTTON_LEFT) {
            int width,height;SDL_GetRenderOutputSize(a->renderer,&width,&height);
            float scale=fminf(width/LI_WIDTH,height/LI_HEIGHT),sx,sy;SDL_GetRenderScale(a->renderer,&sx,&sy);
            float ox=floorf((width/scale-LI_WIDTH)/2),oy=floorf((height/scale-LI_HEIGHT)/2);
            float x=e->button.x*sx/scale-ox,y=e->button.y*sy/scale-oy;
            if(inside(x,y,LI_WIDTH/2-200,LI_HEIGHT/2+22,180,36))invaders_finish(a,true);
            else if(inside(x,y,LI_WIDTH/2+20,LI_HEIGHT/2+22,180,36)) {
                g->quit_prompt=false;g->accumulator=0;a->invaders_last=SDL_GetPerformanceCounter();
            }
        }
        return e->type==SDL_EVENT_TEXT_INPUT||e->type==SDL_EVENT_TEXT_EDITING||
            e->type==SDL_EVENT_MOUSE_BUTTON_DOWN||e->type==SDL_EVENT_MOUSE_BUTTON_UP||
            e->type==SDL_EVENT_MOUSE_MOTION||e->type==SDL_EVENT_MOUSE_WHEEL;
    }
    if(a->invaders_release) {
        if(e->type==SDL_EVENT_WINDOW_FOCUS_LOST)a->invaders_release=0;
        else if(e->type==SDL_EVENT_KEY_UP) {
            unsigned bit=invaders_control_bit(e->key.key);
            if(bit){a->invaders_release&=~bit;return true;}
        } else if(e->type==SDL_EVENT_KEY_DOWN||e->type==SDL_EVENT_TEXT_INPUT||e->type==SDL_EVENT_TEXT_EDITING)return true;
    }
    if(a->invaders_armed&&SDL_GetTicks()>a->invaders_deadline)a->invaders_armed=false;
    if(e->type==SDL_EVENT_KEY_DOWN&&!e->key.repeat&&e->key.key==SDLK_M&&
        (e->key.mod&SDL_KMOD_CTRL)&&(e->key.mod&SDL_KMOD_SHIFT)&&(e->key.mod&SDL_KMOD_ALT)&&invaders_idle(a)) {
        invaders_preferences(a);if(!a->arcade.enabled)return true;
        a->invaders_armed=true;a->invaders_word=0;a->invaders_deadline=SDL_GetTicks()+5000;return true;
    }
    if(!a->invaders_armed)return false;
    if(e->type==SDL_EVENT_QUIT||e->type==SDL_EVENT_WINDOW_FOCUS_LOST){a->invaders_armed=false;return false;}
    if(e->type==SDL_EVENT_KEY_DOWN) {
        SDL_Keycode k=e->key.key;
        if(e->key.repeat)return true;
        if(k==SDLK_LCTRL||k==SDLK_RCTRL||k==SDLK_LSHIFT||k==SDLK_RSHIFT||k==SDLK_LALT||k==SDLK_RALT)return true;
        if(k>='A'&&k<='Z')k+='a'-'A';
        const char *word="invaders";
        if((e->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_ALT|SDL_KMOD_GUI))||k!=(SDL_Keycode)word[a->invaders_word]) {
            a->invaders_armed=false;return true;
        }
        if(!word[++a->invaders_word]) {
            a->invaders_armed=false;invaders_begin(a);
        }
        return true;
    }
    if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN||e->type==SDL_EVENT_MOUSE_WHEEL)a->invaders_armed=false;
    return e->type==SDL_EVENT_KEY_UP||e->type==SDL_EVENT_TEXT_INPUT||e->type==SDL_EVENT_TEXT_EDITING||
        e->type==SDL_EVENT_MOUSE_BUTTON_DOWN||e->type==SDL_EVENT_MOUSE_BUTTON_UP||
        e->type==SDL_EVENT_MOUSE_WHEEL;
}
/* Set the renderer colour used by arcade primitives. */
static void invaders_rgb(unsigned type,int *r,int *g,int *b) {
    static const unsigned char palette[7][3]={{87,232,196},{111,223,111},{96,187,255},
        {255,219,96},{255,156,77},{243,127,225},{179,150,255}};
    type%=7;*r=palette[type][0];*g=palette[type][1];*b=palette[type][2];
}
/* Convert playfield coordinates into screen coordinates. */
static SDL_FPoint invaders_transform(float x,float y,float cx,float cy,float angle,float size) {
    float c=cosf(angle),s=sinf(angle);SDL_FPoint p={cx+(x*c-y*s)*size,cy+(x*s+y*c)*size};return p;
}
/* Draw a line in playfield coordinates. */
static void invaders_line(App *a,float cx,float cy,float angle,float size,float x,float y,float xx,float yy) {
    SDL_FPoint p=invaders_transform(x,y,cx,cy,angle,size),q=invaders_transform(xx,yy,cx,cy,angle,size);
    SDL_RenderLine(a->renderer,p.x,p.y,q.x,q.y);
}
/* Draw a circle at a playfield position. */
static void invaders_circle(App *a,float cx,float cy,float angle,float size,float x,float y,float radius) {
    SDL_FPoint points[21];
    for(unsigned i=0;i<21;i++){float t=2*LI_PI*i/20;points[i]=invaders_transform(x+cosf(t)*radius,y+sinf(t)*radius,cx,cy,angle,size);}
    SDL_RenderLines(a->renderer,points,21);
}
/* Draw a logic-gate enemy sprite. */
static void invaders_gate(App *a,const LiEnemy *e) {
    int r,g,b;invaders_rgb(e->type,&r,&g,&b);color(a,r,g,b);
    float size=1.0f,cx=e->x,cy=e->y,angle=li_enemy_angle(e);
    bool is_not=e->type==LI_NOT,is_and=e->type==LI_AND||e->type==LI_NAND;
    bool inverse=e->type==LI_NOT||e->type==LI_NAND||e->type==LI_NOR||e->type==LI_XNOR;
    bool xor_gate=e->type==LI_XOR||e->type==LI_XNOR;
    SDL_FPoint points[65];unsigned count=0;
    if(is_not) {
        points[count++]=invaders_transform(-12,-12,cx,cy,angle,size);
        points[count++]=invaders_transform(12,0,cx,cy,angle,size);
        points[count++]=invaders_transform(-12,12,cx,cy,angle,size);
        points[count++]=points[0];
    } else if(is_and) {
        points[count++]=invaders_transform(-14,-12,cx,cy,angle,size);
        for(unsigned i=0;i<=20;i++){float t=-LI_PI/2+LI_PI*i/20;points[count++]=invaders_transform(12*cosf(t),12*sinf(t),cx,cy,angle,size);}
        points[count++]=invaders_transform(-14,12,cx,cy,angle,size);points[count++]=points[0];
    } else {
        for(unsigned i=0;i<=16;i++) {
            float t=i/16.f,u=1-t;
            points[count++]=invaders_transform(u*u*-14+2*u*t*4+t*t*14,u*u*-12+2*u*t*-13,cx,cy,angle,size);
        }
        for(unsigned i=1;i<=16;i++) {
            float t=i/16.f,u=1-t;
            points[count++]=invaders_transform(u*u*14+2*u*t*4+t*t*-14,2*u*t*13+t*t*12,cx,cy,angle,size);
        }
        for(unsigned i=1;i<=16;i++) {
            float t=i/16.f,u=1-t;
            points[count++]=invaders_transform(-14+12*u*t,u*u*12-t*t*12,cx,cy,angle,size);
        }
    }
    SDL_RenderLines(a->renderer,points,(int)count);
    if(xor_gate) {
        count=0;for(unsigned i=0;i<=16;i++) {
            float t=i/16.f,u=1-t;points[count++]=invaders_transform(-19+12*u*t,u*u*12-t*t*12,cx,cy,angle,size);
        }SDL_RenderLines(a->renderer,points,(int)count);
    }
    if(is_not)invaders_line(a,cx,cy,angle,size,-23,0,-12,0);
    else for(int side=-1;side<=1;side+=2)invaders_line(a,cx,cy,angle,size,-24,side*6,-12,side*6);
    if(e->shield) {
        float light=e->shield_max==2?(e->shield==2?1.f:.43f):.65f;
        color(a,(int)(120*light),(int)(225*light),(int)(255*light));
        invaders_circle(a,cx,cy,0,1,0,0,32);
        if(e->shield==2)invaders_circle(a,cx,cy,0,1,0,0,29);
        color(a,r,g,b);
    }
    float tip=is_not||is_and?12:14;
    if(inverse){invaders_line(a,cx,cy,angle,size,tip,0,14,0);invaders_circle(a,cx,cy,angle,size,17,0,3);invaders_line(a,cx,cy,angle,size,20,0,26,0);}
    else invaders_line(a,cx,cy,angle,size,tip,0,24,0);
}
/* Prepare display text for the Logic Invaders. */
static void invaders_text(App *a,float x,float y,const char *value,float size,bool center) {
    float sx,sy;SDL_GetRenderScale(a->renderer,&sx,&sy);
    SDL_Rect viewport;SDL_GetRenderViewport(a->renderer,&viewport);
    bool viewport_set=SDL_RenderViewportSet(a->renderer);
    if(center)x-=(float)ed_text_columns(value,false)*4*size;
    /* Scale glyphs without scaling the letterbox viewport origin as well. */
    x+=viewport.x;y+=viewport.y;
    SDL_SetRenderViewport(a->renderer,NULL);
    SDL_SetRenderScale(a->renderer,sx*size,sy*size);
    cd_font_text(&a->font,a->renderer,x/size,y/size,value);
    SDL_SetRenderScale(a->renderer,sx,sy);
    SDL_SetRenderViewport(a->renderer,viewport_set?&viewport:NULL);
}
/* Draw the player's ship in the playfield. */
static void invaders_player(App *a,float x,float y,float size) {
    SDL_FPoint p[5]={{x,y-15*size},{x-12*size,y+12*size},{x,y+7*size},{x+12*size,y+12*size},{x,y-15*size}};
    color(a,160,247,232);SDL_RenderLines(a->renderer,p,5);
}
/* Draw the overlay panel for arcade status or scores. */
static void invaders_panel(App *a,float x,float y,float w,float h) {
    SDL_SetRenderDrawColor(a->renderer,4,8,17,245);SDL_FRect panel={x,y,w,h};SDL_RenderFillRect(a->renderer,&panel);
    color(a,78,136,151);SDL_RenderRect(a->renderer,&panel);
}
/* Draw the invaders scores. */
static void invaders_scores_draw(App *a) {
    LiArcade *s=&a->arcade;float x=LI_WIDTH/2-340,y=LI_HEIGHT/2-250;
    invaders_panel(a,x,y,680,500);color(a,211,240,237);
    if(s->page==1) {
        invaders_text(a,LI_WIDTH/2,y+40,"NEW HIGH SCORE!",2,true);
        char line[96];snprintf(line,sizeof line,"SCORE %u    WAVE %u",a->invaders.score,a->invaders.wave);
        color(a,169,198,217);invaders_text(a,LI_WIDTH/2,y+94,line,1.25f,true);
        invaders_text(a,LI_WIDTH/2,y+144,"Enter three letters, numbers or symbols",1,true);
        for(unsigned i=0;i<3;i++) {
            SDL_FRect field={LI_WIDTH/2-112+i*80.f,y+190,64,64};
            color(a,18,37,51);SDL_RenderFillRect(a->renderer,&field);color(a,80,176,182);SDL_RenderRect(a->renderer,&field);
            char letter[2]={i<s->name_length?s->name[i]:'_',0};color(a,222,245,240);invaders_text(a,field.x+32,field.y+27,letter,2,true);
            if(i==s->name_length&&((int)(a->invaders.time*2)%2)==0)SDL_RenderLine(a->renderer,field.x+12,field.y+53,field.x+52,field.y+53);
        }
        color(a,153,179,199);invaders_text(a,LI_WIDTH/2,y+296,"Lowercase letters become uppercase.",1,true);
        invaders_text(a,LI_WIDTH/2,y+344,"ENTER: SAVE    BACKSPACE: EDIT    ESC: SKIP",1,true);
    } else {
        invaders_text(a,LI_WIDTH/2,y+32,"HIGH SCORES",2,true);
        color(a,135,169,191);invaders_text(a,x+32,y+76,"RANK",1,false);invaders_text(a,x+98,y+76,"NAME",1,false);
        invaders_text(a,x+284,y+76,"SCORE",1,false);invaders_text(a,x+436,y+76,"WAVE",1,false);
        for(unsigned i=0;i<LI_SCORE_ROWS;i++) {
            float row=y+111+i*28.f;
            if((int)i==s->new_row){color(a,22,66,71);SDL_FRect mark={x+18,row-6,644,25};SDL_RenderFillRect(a->renderer,&mark);}
            char number[48];color(a,198,221,235);snprintf(number,sizeof number,"%2u",i+1);invaders_text(a,x+32,row,number,1,false);
            const LiScore *score=&s->scores.row[i];invaders_text(a,x+98,row,i<s->scores.count?score->name:"---",1,false);
            snprintf(number,sizeof number,i<s->scores.count?"%10u":"         -",score->score);invaders_text(a,x+244,row,number,1,false);
            snprintf(number,sizeof number,i<s->scores.count?"%4u":"   -",score->wave);invaders_text(a,x+436,row,number,1,false);
        }
        color(a,153,179,199);invaders_text(a,LI_WIDTH/2,y+424,s->leave_after?"ENTER / ESC: RETURN TO EDITOR":"ENTER: PLAY AGAIN    ESC: EDITOR    Q: SOUND",1,true);
    }
    if(*s->error){char error[80];snprintf(error,sizeof error,"%.76s",s->error);color(a,255,180,125);invaders_text(a,LI_WIDTH/2,y+468,error,1,true);}
}
/* Draw the Logic Invaders. */
static void draw_invaders(App *a) {
    LiGame *g=&a->invaders;
    bool viewport_set=SDL_RenderViewportSet(a->renderer);
    SDL_Rect viewport;SDL_GetRenderViewport(a->renderer,&viewport);
    SDL_Rect clip;bool clipped=SDL_RenderClipEnabled(a->renderer);SDL_GetRenderClipRect(a->renderer,&clip);
    float oldx,oldy;SDL_GetRenderScale(a->renderer,&oldx,&oldy);
    SDL_BlendMode blend;SDL_GetRenderDrawBlendMode(a->renderer,&blend);
    SDL_SetRenderViewport(a->renderer,NULL);SDL_SetRenderClipRect(a->renderer,NULL);
    SDL_SetRenderScale(a->renderer,1,1);color(a,4,8,17);SDL_RenderClear(a->renderer);
    int output_w,output_h;SDL_GetRenderOutputSize(a->renderer,&output_w,&output_h);
    float scale=fminf(output_w/LI_WIDTH,output_h/LI_HEIGHT);
    SDL_Rect game_view={(int)((output_w/scale-LI_WIDTH)/2),(int)((output_h/scale-LI_HEIGHT)/2),
        (int)LI_WIDTH,(int)LI_HEIGHT};
    SDL_SetRenderScale(a->renderer,scale,scale);SDL_SetRenderViewport(a->renderer,&game_view);
    SDL_SetRenderDrawBlendMode(a->renderer,SDL_BLENDMODE_BLEND);
    for(unsigned i=0;i<LI_STARS;i++) {
        LiStar *s=&g->star[i];float light=.3f+.7f*(.5f+.5f*sinf(g->time*s->speed+s->phase));
        int bright=(int)(65+150*light);
        color(a,(int)(bright*.72f),(int)(bright*.84f),bright);
        SDL_FRect dot={s->x,s->y,s->depth>.85f?1.7f:1.f,s->depth>.85f?1.7f:1.f};SDL_RenderFillRect(a->renderer,&dot);
        if(s->depth>.94f&&light>.88f){color(a,110,125,158);SDL_RenderLine(a->renderer,s->x-2,s->y,s->x+2,s->y);SDL_RenderLine(a->renderer,s->x,s->y-2,s->x,s->y+2);}
    }
    color(a,46,66,86);SDL_RenderLine(a->renderer,24,78,LI_WIDTH-24,78);
    char text[96];color(a,204,226,242);snprintf(text,sizeof text,"SCORE %07u",g->score);invaders_text(a,24,23,text,1.25f,false);
    color(a,143,170,193);snprintf(text,sizeof text,"LIVES %u",g->lives);invaders_text(a,24,51,text,1,false);
    for(unsigned i=0;i<g->lives;i++)invaders_player(a,109+i*22.f,54,.45f);
    color(a,171,243,230);invaders_text(a,LI_WIDTH/2,28,"LOGIC INVADERS",2,true);
    color(a,204,226,242);snprintf(text,sizeof text,"WAVE %02u",li_wave_number(g));invaders_text(a,LI_WIDTH-120,23,text,1.25f,false);
    color(a,104,136,163);snprintf(text,sizeof text,"SET %u",li_wave_set(g)+1);invaders_text(a,LI_WIDTH-230,26,text,1,false);
    invaders_text(a,LI_WIDTH-144,51,a->arcade.audio.enabled?(a->arcade.audio.unavailable?"Q: NO AUDIO":"Q: SOUND ON"):"Q: SOUND OFF",1,false);
    for(unsigned i=0;i<LI_ENEMIES;i++)if(g->enemy[i].state!=LI_DEAD)invaders_gate(a,&g->enemy[i]);
    for(unsigned i=0;i<LI_SHOTS;i++) {
        LiShot *s=&g->shot[i];if(!s->alive)continue;
        color(a,s->hostile?255:148,s->hostile?152:247,s->hostile?111:237);
        if(s->hostile) {
            if(s->heavy){color(a,245,147,232);for(int offset=-2;offset<=2;offset++)SDL_RenderLine(a->renderer,s->x+offset-s->vx*.035f,s->y-s->vy*.035f,s->x+offset,s->y);}
            else SDL_RenderLine(a->renderer,s->x-s->vx*.025f,s->y-s->vy*.025f,s->x,s->y);
        }
        else {SDL_FRect shot={s->x-1.25f,s->y-8,2.5f,10};SDL_RenderFillRect(a->renderer,&shot);}
    }
    for(unsigned i=0;i<LI_PARTICLES;i++) {
        LiParticle *p=&g->particle[i];if(p->life<=0)continue;
        int r,green,b;invaders_rgb(p->type,&r,&green,&b);
        SDL_SetRenderDrawColor(a->renderer,r,green,b,(Uint8)(255*li_clamp(p->life/p->total,0,1)));
        SDL_RenderLine(a->renderer,p->x,p->y,p->x-p->vx*.035f,p->y-p->vy*.035f);
    }
    if(!g->game_over&&g->respawn<=0&&(g->shield<=0||((int)(g->time*9)%2)==0)) {
        invaders_player(a,g->player_x,g->player_y,1);
        if(g->shield>0){color(a,54,112,126);invaders_circle(a,g->player_x,g->player_y,0,1,0,0,23);}
    }
    color(a,101,130,155);invaders_text(a,LI_WIDTH/2,LI_HEIGHT-18,"Z/X: LEFT/RIGHT    '/: UP/DOWN    ARROWS: MOVE    SPACE/CTRL: FIRE    Q: SOUND    ESC: QUIT",1,true);
    if(a->arcade.page==0&&(g->quit_prompt||g->focus_paused||g->game_over||g->wave_wait>0||g->wave_clear>0)) {
        SDL_SetRenderDrawColor(a->renderer,4,8,17,215);SDL_FRect panel={LI_WIDTH/2-270,LI_HEIGHT/2-56,540,125};SDL_RenderFillRect(a->renderer,&panel);
        color(a,224,238,249);
        if(g->quit_prompt) {
            SDL_SetRenderDrawColor(a->renderer,4,8,17,245);
            SDL_FRect dialog={LI_WIDTH/2-270,LI_HEIGHT/2-65,540,180};SDL_RenderFillRect(a->renderer,&dialog);
            color(a,83,139,153);SDL_RenderRect(a->renderer,&dialog);
            color(a,224,238,249);invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2-36,"QUIT LOGIC INVADERS?",1.75f,true);
            color(a,149,176,195);invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2-4,"The editor will return exactly as you left it.",1,true);
            for(unsigned i=0;i<2;i++) {
                SDL_FRect button={LI_WIDTH/2-200+i*220.f,LI_HEIGHT/2+22,180,36};
                bool selected=i==0?g->quit_yes:!g->quit_yes;
                color(a,selected?31:16,selected?94:31,selected?99:44);SDL_RenderFillRect(a->renderer,&button);
                color(a,selected?100:67,selected?216:101,selected?202:123);SDL_RenderRect(a->renderer,&button);
                color(a,224,238,249);invaders_text(a,button.x+90,button.y+13,i==0?"Yes - quit":"No - resume",1,true);
            }
            color(a,149,176,195);invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2+84,"Y / N    ARROWS + ENTER    ESC: RESUME",1,true);
        } else if(g->focus_paused) {
            invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2-24,"PAUSED",2,true);
            invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2+20,"Return to this window to continue",1,true);
        } else if(g->wave_clear>0) {
            invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2-24,"WAVE CLEARED",2,true);
            invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2+20,"Get ready for the next wave",1,true);
        } else if(g->game_over) {
            invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2-24,"GAME OVER",2,true);
            invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2+20,"ENTER: PLAY AGAIN    ESC: QUIT",1,true);
        } else {
            snprintf(text,sizeof text,"SET %u - WAVE %u",li_wave_set(g)+1,li_wave_number(g));invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2-24,text,2,true);
            invaders_text(a,LI_WIDTH/2,LI_HEIGHT/2+20,"Double points for gates destroyed in flight",1,true);
        }
    }
    if(a->arcade.page)invaders_scores_draw(a);
    if(*a->arcade.settings_error){char warning[104];snprintf(warning,sizeof warning,"%.100s",a->arcade.settings_error);
        color(a,255,180,125);invaders_text(a,LI_WIDTH/2,LI_HEIGHT-40,warning,1,true);}
    SDL_SetRenderScale(a->renderer,oldx,oldy);SDL_SetRenderViewport(a->renderer,viewport_set?&viewport:NULL);
    SDL_SetRenderClipRect(a->renderer,clipped?&clip:NULL);SDL_SetRenderDrawBlendMode(a->renderer,blend);
}
