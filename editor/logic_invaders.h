/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Game state, movement, and collision logic for Logic Invaders. */
#ifndef CD_LOGIC_INVADERS_H
#define CD_LOGIC_INVADERS_H
/* Small, self-contained arcade state. No document or simulation dependencies. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#define LI_WIDTH 1024.f
#define LI_HEIGHT 768.f
#define LI_PLAYER_BOTTOM (LI_HEIGHT-60.f)
#define LI_PLAYER_TOP (LI_PLAYER_BOTTOM-LI_HEIGHT*.15f)
#define LI_ENEMIES 30
#define LI_SHOTS 112
#define LI_PARTICLES 160
#define LI_STARS 128
#define LI_PI 3.14159265358979323846f
enum { LI_AND, LI_OR, LI_NOT, LI_NAND, LI_NOR, LI_XOR, LI_XNOR };
enum { LI_FORMATION, LI_DIVE, LI_RETURN, LI_DEAD };
enum { LI_SND_PLAYER=1, LI_SND_ENEMY=2, LI_SND_EXPLOSION=4, LI_SND_SHIELD=8, LI_SND_WAVE=16 };
typedef struct {
    float x,y,from_x,from_y,aim,age,shot_at,angle;
    unsigned type,state,shield,shield_max;int turn;
} LiEnemy;
typedef struct {float x,y,vx,vy,age;bool alive,hostile,heavy;} LiShot;
typedef struct {float x,y,vx,vy,life,total;unsigned type;} LiParticle;
typedef struct {float x,y,phase,speed,depth;} LiStar;
typedef struct {
    bool active,focus_paused,game_over,quit_prompt,quit_yes;
    bool left_z,left_arrow,right_x,right_arrow,fire_space,fire_left_ctrl,fire_right_ctrl;
    bool up_quote,up_arrow,down_slash,down_arrow;
    unsigned score,lives,wave,sound_events;
    bool tap_pending;
    uint32_t rng;
    float time,player_x,player_y,fire_wait,auto_wait,wave_clear,respawn,shield,wave_wait,dive_wait,accumulator;
    unsigned particle_next;
    LiEnemy enemy[LI_ENEMIES];LiShot shot[LI_SHOTS];
    LiParticle particle[LI_PARTICLES];LiStar star[LI_STARS];
} LiGame;
/* Advance the game's random number generator. */
static uint32_t li_random(LiGame *g) {
    uint32_t x=g->rng?g->rng:0x9e3779b9u;
    x^=x<<13;x^=x>>17;x^=x<<5;g->rng=x;return x;
}
/* Generate a random value in the unit interval. */
static float li_unit(LiGame *g){return (float)(li_random(g)&0xffffffu)/16777216.f;}
/* Keep a game coordinate or value within the supplied limits. */
static float li_clamp(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
/* Clear the arcade controls state. */
static void li_controls_clear(LiGame *g) {
    g->left_z=g->left_arrow=g->right_x=g->right_arrow=false;
    g->fire_space=g->fire_left_ctrl=g->fire_right_ctrl=false;
    g->up_quote=g->up_arrow=g->down_slash=g->down_arrow=false;g->tap_pending=false;
}
/* Map a logic-gate enemy type to its rank. */
static unsigned li_rank(unsigned type){return type<=LI_NOT?1:type<=LI_NOR?2:3;}
/* Calculate the enemy's orientation for drawing and collision checks. */
static float li_enemy_angle(const LiEnemy *e){return LI_PI/2-e->angle;}
/* Calculate an enemy's half-size for collision checks. */
static void li_enemy_half_extent(const LiEnemy *e,float *x,float *y) {
    float angle=li_enemy_angle(e),c=fabsf(cosf(angle)),s=fabsf(sinf(angle));
    *x=26*c+13*s;*y=26*s+13*c;
}
/* Parse the numeric text used for the arcade wave. */
static unsigned li_wave_number(const LiGame *g){return (g->wave-1)%10+1;}
/* Set the requested arcade wave value. */
static unsigned li_wave_set(const LiGame *g){return (g->wave-1)/10;}
/* Calculate the duration of a dive at the current difficulty. */
static float li_dive_duration(unsigned type){return type==LI_AND||type==LI_OR?3.5f:type<=LI_NOR?2.75f:2.6f;}
/* Calculate the enemy shot interval at the current difficulty. */
static float li_fire_interval(unsigned type){return type==LI_AND||type==LI_OR?1.f:type==LI_NOT?.85f:.68f;}
/* Calculate projectile speed for the current difficulty. */
static float li_bullet_speed(const LiGame *g,unsigned type) {
    return (205+li_rank(type)*12+(li_wave_number(g)-1)*3)*(1+fminf(li_wave_set(g)*.08f,.56f));
}
/* Find an available projectile slot. */
static void li_slot(const LiGame *g,unsigned index,float *x,float *y) {
    *x=224.f+(float)(index%10)*64.f+115.f*sinf(g->time*.48f);
    *y=138.f+(float)(index/10)*72.f+4.f*sinf(g->time*.8f);
}
/* Return the movement priority assigned to a gate type. */
static unsigned li_priority(unsigned type){return type>=LI_XOR?3:type>=LI_NAND?2:type==LI_NOT?1:0;}
/* Set up enemy positions and timing for the next wave. */
static void li_wave(LiGame *g) {
    static const unsigned mix[10][7]={
        {14,14,2,0,0,0,0},{13,13,4,0,0,0,0},
        {9,9,10,1,1,0,0},{8,8,10,2,2,0,0},
        {6,6,10,4,4,0,0},{4,4,10,6,6,0,0},
        {3,3,10,7,7,0,0},{2,2,10,8,8,0,0},
        {0,0,0,14,14,2,0},{0,0,0,4,4,11,11}};
    unsigned types[LI_ENEMIES],ids[LI_ENEMIES],used=0;
    for(unsigned t=0;t<7;t++)for(unsigned k=0;k<mix[li_wave_number(g)-1][t];k++)types[used++]=t;
    for(unsigned i=LI_ENEMIES-1;i>0;i--){unsigned j=li_random(g)%(i+1),temp=types[i];types[i]=types[j];types[j]=temp;}
    for(unsigned i=1;i<LI_ENEMIES;i++){unsigned type=types[i],j=i;while(j&&li_priority(types[j-1])<li_priority(type)){types[j]=types[j-1];j--;}types[j]=type;}
    memset(g->shot,0,sizeof g->shot);
    for(unsigned i=0;i<LI_ENEMIES;i++) {
        LiEnemy *e=&g->enemy[i];memset(e,0,sizeof *e);e->type=types[i];ids[i]=i;
        li_slot(g,i,&e->x,&e->y);
    }
    if(li_wave_set(g)>0) {
        for(unsigned i=LI_ENEMIES-1;i>0;i--){unsigned j=li_random(g)%(i+1),temp=ids[i];ids[i]=ids[j];ids[j]=temp;}
        for(unsigned i=0;i<9;i++)g->enemy[ids[i]].shield=g->enemy[ids[i]].shield_max=1;
        if(li_wave_set(g)>=2){unsigned strong=0;for(unsigned i=0;i<LI_ENEMIES&&strong<3;i++){
            LiEnemy *e=&g->enemy[ids[i]];if(e->type>=LI_XOR){e->shield=e->shield_max=2;strong++;}
        }}
    }
    g->wave_clear=0;g->wave_wait=g->wave==1?1.8f:.75f;g->dive_wait=.5f;
    g->tap_pending=false;g->auto_wait=.4f;
}
/* Start the arcade and initialise its state. */
static void li_start(LiGame *g,uint32_t seed) {
    memset(g,0,sizeof *g);g->active=true;g->rng=seed?seed:1;
    g->lives=3;g->wave=1;g->player_x=LI_WIDTH/2;g->player_y=LI_PLAYER_BOTTOM;g->shield=2.5f;
    for(unsigned i=0;i<LI_STARS;i++) {
        LiStar *s=&g->star[i];s->x=li_unit(g)*LI_WIDTH;s->y=li_unit(g)*LI_HEIGHT;
        s->phase=li_unit(g)*2*LI_PI;s->speed=.6f+li_unit(g)*1.7f;
        s->depth=li_unit(g);
    }
    li_wave(g);
}
/* Create particle effects at an impact position. */
static void li_sparks(LiGame *g,float x,float y,unsigned type,unsigned count) {
    for(unsigned i=0;i<count;i++) {
        LiParticle *p=&g->particle[g->particle_next++%LI_PARTICLES];
        float angle=li_unit(g)*2*LI_PI,speed=35+li_unit(g)*145;
        p->x=x;p->y=y;p->vx=cosf(angle)*speed;p->vy=sinf(angle)*speed;
        p->life=p->total=.25f+li_unit(g)*.55f;p->type=type;
    }
}
/* Create a projectile if there is an available slot. */
static bool li_shoot(LiGame *g,float x,float y,float vx,float vy,bool hostile) {
    for(unsigned i=0;i<LI_SHOTS;i++)if(!g->shot[i].alive) {
        LiShot *s=&g->shot[i];s->x=x;s->y=y;s->vx=vx;s->vy=vy;
        s->age=0;s->hostile=hostile;s->heavy=false;s->alive=true;return true;
    }
    return false;
}
/* Find the player at the supplied pointer position. */
static void li_hit_player(LiGame *g) {
    if(g->shield>0||g->respawn>0||g->game_over)return;
    li_sparks(g,g->player_x,g->player_y,LI_AND,32);g->sound_events|=LI_SND_EXPLOSION;
    if(g->lives)g->lives--;
    if(!g->lives){g->game_over=true;return;}
    g->respawn=1.3f;g->shield=3.1f;g->player_x=LI_WIDTH/2;g->player_y=LI_PLAYER_BOTTOM;
    for(unsigned i=0;i<LI_SHOTS;i++)if(g->shot[i].hostile)g->shot[i].alive=false;
}
/* Evaluate the curved flight path at the requested position. */
static void li_bezier(float t,float ax,float ay,float bx,float by,float cx,float cy,
                      float dx,float dy,float *x,float *y) {
    float u=1-t;*x=u*u*u*ax+3*u*u*t*bx+3*u*t*t*cx+t*t*t*dx;
    *y=u*u*u*ay+3*u*u*t*by+3*u*t*t*cy+t*t*t*dy;
}
/* Advance the arcade enemy one simulation step. */
static void li_enemy_step(LiGame *g,unsigned index,float dt) {
    LiEnemy *e=&g->enemy[index];if(e->state==LI_DEAD)return;
    if(e->state==LI_FORMATION){li_slot(g,index,&e->x,&e->y);e->angle=0;return;}
    e->age+=dt;
    float oldx=e->x,oldy=e->y;
    if(e->state==LI_RETURN) {
        float tx,ty;li_slot(g,index,&tx,&ty);float t=li_clamp(e->age/1.15f,0,1);
        t=t*t*(3-2*t);e->x=e->from_x+(tx-e->from_x)*t;e->y=-40+(ty+40)*t;e->angle=0;
        if(e->age>=1.15f){e->state=LI_FORMATION;e->age=0;}
        return;
    }
    float rank=e->type<=LI_OR?1:e->type<=LI_NOR?2:3,duration=li_dive_duration(e->type);
    float speed=1+(li_wave_number(g)-1)*.015f;
    float t=e->age*speed;
    if(t<.6f) {
        li_bezier(t/.6f,e->from_x,e->from_y,e->from_x+e->turn*75,e->from_y-65,
                  e->from_x+e->turn*145,e->from_y+5,e->from_x+e->turn*85,e->from_y+85,&e->x,&e->y);
    } else {
        float u=li_clamp((t-.6f)/(duration-.6f),0,1);
        float start=e->from_x+e->turn*85;
        e->x=start+(e->aim-start)*u+e->turn*(55+rank*12)*sinf(u*2*LI_PI)*sinf(u*LI_PI);
        e->y=e->from_y+85+(LI_HEIGHT+44-e->from_y-85)*u;
    }
    e->angle=li_clamp(atan2f(e->x-oldx,fmaxf(.1f,e->y-oldy))*.65f,-.9f,.9f);
    if(t>=e->shot_at&&e->y>140&&e->y<g->player_y-120&&!g->game_over&&g->respawn<=0) {
        float angle=li_enemy_angle(e),sx=e->x+28*cosf(angle),sy=e->y+28*sinf(angle);
        float dx=g->player_x-sx,dy=g->player_y-sy,len=sqrtf(dx*dx+dy*dy);
        float bullet=li_bullet_speed(g,e->type);
        if(len>0) {
            bool heavy=e->type>=LI_XOR&&li_unit(g)<.24f;
            for(unsigned slot=0;slot<LI_SHOTS;slot++)if(!g->shot[slot].alive){
                if(li_shoot(g,sx,sy,li_clamp(dx/len*bullet,-bullet*.65f,bullet*.65f),fmaxf(bullet*.55f,dy/len*bullet),true)) {
                    g->shot[slot].heavy=heavy;g->sound_events|=LI_SND_ENEMY;
                }break;
            }
        }
        e->shot_at+=li_fire_interval(e->type);
    }
    if(t>=duration) {
        e->state=LI_RETURN;e->age=0;e->from_x=li_clamp(e->x,35,LI_WIDTH-35);e->y=-40;
    }
}
/* Advance the arcade fixed one simulation step. */
static void li_fixed_step(LiGame *g,float dt) {
    g->time+=dt;
    for(unsigned i=0;i<LI_STARS;i++) {
        g->star[i].y+=dt*(3+g->star[i].depth*12);
        if(g->star[i].y>LI_HEIGHT)g->star[i].y-=LI_HEIGHT;
    }
    for(unsigned i=0;i<LI_PARTICLES;i++) {
        LiParticle *p=&g->particle[i];if(p->life<=0)continue;
        p->life-=dt;p->x+=p->vx*dt;p->y+=p->vy*dt;
    }
    if(g->game_over)return;
    if(g->wave_clear>0){g->wave_clear=fmaxf(0,g->wave_clear-dt);if(g->wave_clear<=0){if(g->wave<UINT32_MAX)g->wave++;li_wave(g);}return;}
    g->shield=fmaxf(0,g->shield-dt);g->respawn=fmaxf(0,g->respawn-dt);
    g->fire_wait=fmaxf(0,g->fire_wait-dt);g->auto_wait=fmaxf(0,g->auto_wait-dt);
    if(g->respawn<=0) {
        int left=g->left_z||g->left_arrow,right=g->right_x||g->right_arrow;
        g->player_x=li_clamp(g->player_x+(right-left)*370*dt,26,LI_WIDTH-26);
        int up=g->up_quote||g->up_arrow,down=g->down_slash||g->down_arrow;
        g->player_y=li_clamp(g->player_y+(down-up)*260*dt,LI_PLAYER_TOP,LI_PLAYER_BOTTOM);
        if(g->wave_wait<=0&&g->fire_wait<=0&&(g->tap_pending||((g->fire_space||g->fire_left_ctrl||g->fire_right_ctrl)&&g->auto_wait<=0))) {
            unsigned shots=0;for(unsigned i=0;i<LI_SHOTS;i++)shots+=g->shot[i].alive&&!g->shot[i].hostile;
            if(shots<5&&li_shoot(g,g->player_x,g->player_y-19,0,-650,false)) {
                g->fire_wait=.14f;g->auto_wait=.40f;g->tap_pending=false;g->sound_events|=LI_SND_PLAYER;
            }
        }
    }
    unsigned alive=0,diving=0;
    for(unsigned i=0;i<LI_ENEMIES;i++){alive+=g->enemy[i].state!=LI_DEAD;diving+=g->enemy[i].state==LI_DIVE||g->enemy[i].state==LI_RETURN;}
    if(!alive){g->wave_clear=1.25f;g->wave_wait=0;g->sound_events|=LI_SND_WAVE;memset(g->shot,0,sizeof g->shot);li_controls_clear(g);return;}
    if(g->wave_wait>0)g->wave_wait=fmaxf(0,g->wave_wait-dt);
    else if(g->respawn<=0) {
        g->dive_wait-=dt;
        if(g->dive_wait<=0) {
            unsigned limit=2+(li_wave_number(g)-1)/3;if(limit>6)limit=6;
            if(diving<limit) {
                unsigned start=li_random(g)%LI_ENEMIES;
                for(unsigned k=0;k<LI_ENEMIES;k++) {
                    unsigned i=(start+k)%LI_ENEMIES;LiEnemy *e=&g->enemy[i];
                    if(e->state!=LI_FORMATION)continue;
                    e->state=LI_DIVE;e->age=0;e->from_x=e->x;e->from_y=e->y;
                    e->aim=li_clamp(g->player_x+(li_unit(g)-.5f)*140,30,LI_WIDTH-30);
                    e->turn=e->x>LI_WIDTH/2?-1:1;e->shot_at=.8f;break;
                }
            }
            g->dive_wait=fmaxf(.38f,1.1f-(li_wave_number(g)-1)*.05f)+li_unit(g)*.35f;
        }
    }
    for(unsigned i=0;i<LI_ENEMIES;i++)li_enemy_step(g,i,dt);
    for(unsigned i=0;i<LI_SHOTS;i++) {
        LiShot *s=&g->shot[i];if(!s->alive)continue;
        if(s->hostile&&s->heavy&&s->y<g->player_y-36) {
            float limit=s->vy*.65f,target=li_clamp((g->player_x-s->x)*.9f,-limit,limit);
            s->vx+=li_clamp(target-s->vx,-42*dt,42*dt);
        }
        float oldx=s->x,oldy=s->y;s->x+=s->vx*dt;s->y+=s->vy*dt;s->age+=dt;
        if(s->x<0||s->x>LI_WIDTH||s->y<70||s->y>LI_HEIGHT||s->age>6){s->alive=false;continue;}
        if(s->hostile) {
            if(g->respawn<=0&&g->shield<=0&&fabsf(s->x-g->player_x)<(s->heavy?16:12)&&fabsf(s->y-g->player_y)<(s->heavy?19:15)) {
                s->alive=false;li_hit_player(g);
            }
        } else {
            for(unsigned n=0;n<LI_ENEMIES;n++) {
                LiEnemy *e=&g->enemy[n];if(e->state==LI_DEAD||e->y<70)continue;
                /* Swept vertical shot bounds avoid skipping gates between ticks. */
                float ex,ey;li_enemy_half_extent(e,&ex,&ey);if(e->shield>0)ex=ey=32;
                if(fabsf((s->x+oldx)*.5f-e->x)<ex+1.5f&&s->y<=e->y+ey&&oldy>=e->y-ey) {
                    s->alive=false;
                    if(e->shield){e->shield--;li_sparks(g,e->x,e->y,LI_NOT,7);g->sound_events|=LI_SND_SHIELD;}
                    else {
                        unsigned points=10*li_rank(e->type)*(e->state==LI_FORMATION?1:2);
                        g->score=g->score>UINT32_MAX-points?UINT32_MAX:g->score+points;
                        li_sparks(g,e->x,e->y,e->type,13);e->state=LI_DEAD;g->sound_events|=LI_SND_EXPLOSION;
                    }break;
                }
            }
        }
        if(g->game_over)break;
    }
    if(g->respawn<=0&&g->shield<=0)for(unsigned i=0;i<LI_ENEMIES;i++) {
        LiEnemy *e=&g->enemy[i];
        float ex,ey;li_enemy_half_extent(e,&ex,&ey);
        if(e->state==LI_DIVE&&fabsf(e->x-g->player_x)<ex+10&&fabsf(e->y-g->player_y)<ey+13) {
            li_sparks(g,e->x,e->y,e->type,13);e->state=LI_DEAD;li_hit_player(g);break;
        }
    }
}
/* Update the arcade from the current state. */
static void li_update(LiGame *g,float dt) {
    if(!g->active||g->focus_paused||g->quit_prompt||!isfinite(dt)||dt<=0)return;
    g->accumulator+=fminf(dt,.1f);
    const float step=1.f/120;
    while(g->accumulator>=step){li_fixed_step(g,step);g->accumulator-=step;}
}
#endif
