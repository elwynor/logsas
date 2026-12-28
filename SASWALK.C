/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASWALK.C                                                              *
 *    Walking, swimming, climbing, doors and DRAG.                           *
 *                                                                           *
 *    Written by: Don Arnel, Logicom, Inc., 1992-1993                        *
 *    Converted by Elwynor Technologies: Rick Hadsall December 2026          *
 *                                                                           *
 * Copyright (C) 2026 Rick Hadsall.  All Rights Reserved.                    *
 *                                                                           *
 * This program is free software: you can redistribute it and/or modify      *
 * it under the terms of the GNU Affero General Public License as published  *
 * by the Free Software Foundation, either version 3 of the License, or      *
 * (at your option) any later version.                                       *
 *                                                                           *
 * This program is distributed in the hope that it will be useful,           *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of            *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the              *
 * GNU Affero General Public License for more details.                       *
 *                                                                           *
 * You should have received a copy of the GNU Affero General Public License  *
 * along with this program. If not, see <https://www.gnu.org/licenses/>.     *
 *                                                                           *
 *****************************************************************************/

#include <stddef.h>
#include <string.h>
#include "SASCORE.H"

#define EDGE         4              /* this close to the rim is too far */
#define POOL_HP      0
#define POOL_EN      2

#define MSG_NOWAY    80             /* CNTMOV                           */
#define MSG_CURRENT  81             /* RGHWTR                           */
#define MSG_NOSWIM   82
#define MSG_SINK     88             /* from the surface                 */
#define MSG_SINKMORE 89             /* already under                    */
#define MSG_BOTTOM   90
#define MSG_SPLASH   84
#define MSG_MUSTSWIM 91             /* UHSWIM                           */
#define MSG_HELD     92
#define MSG_THUD     96
#define MSG_FEET     97
#define MSG_FLOAT    98
#define MSG_TIRED    116            /* or the next: too burdened        */
#define MSG_LADEN    117

const signed char sasdirx[11]={0,0,0,1,-1,1,-1,1,-1,0,0};
const signed char sasdiry[11]={0,1,-1,0,0,1,1,-1,-1,0,0};
static const signed char dirz[11]={0,0,0,0,0,0,0,0,0,1,-1};
static const signed char part1[11]={0,1,2,3,4,1,1,2,2,9,10};
static const signed char part2[11]={0,0,0,0,0,3,4,3,4,0,0};

int
sascondition(                       /* 0 unhurt, 5 dying, 6 dead        */
const struct saschar *c,
const struct sasenv *env)
{
    int now=saspool(c,POOL_HP,0,env), most=saspool(c,POOL_HP,1,env), i;

    if (now >= most) {
        return(0);
    }
    for (i=1 ; i <= 4 ; i++) {
        if ((short)((most*(long)(100-20*i)+50)/100) < now) {
            return(i);
        }
    }
    return(now > 0 ? 5 : 6);
}

static int
onmap(
const struct sasworld *w,
int x,
int y,
int z)
{
    return(x >= 1 && x <= w->width && y >= 1 && y <= w->height
        && z >= -w->ground && z < w->levels-w->ground);
}

static int
rim(
const struct sasworld *w,
int x,
int y)
{
    return(x < EDGE+1 || x > w->width-EDGE || y < EDGE+1 || y > w->height-EDGE);
}

static int
terrain(
const struct sasworld *w,
int x,
int y,
int z)
{
    return(onmap(w,x,y,z) ? w->cell(w->ctx,x,y,z) : 0);
}

static int
water(
const struct sasworld *w,
int x,
int y,
int z)
{
    return(terrain(w,x,y,z) && (w->flags(w->ctx,x,y,z)&TF_WATER));
}

static int
surface(                            /* water with air over it           */
const struct sasworld *w,
int x,
int y,
int z)
{
    return(water(w,x,y,z) && !terrain(w,x,y,z+1));
}

static int
bottom(                             /* water with no water under it     */
const struct sasworld *w,
int x,
int y,
int z)
{
    return(water(w,x,y,z) && !water(w,x,y,z-1));
}

static int
enterable(
const struct sasworld *w,
int x,
int y,
int z)
{
    return(onmap(w,x,y,z) && !rim(w,x,y)
        && !(terrain(w,x,y,z) > 0 && (w->flags(w->ctx,x,y,z)&TF_SOLID)));
}

static int
twostep(                            /* a then b from x,y,z              */
const struct sasworld *w,
int a,
int b,
int x,
int y,
int z)
{
    x+=sasdirx[a];
    y+=sasdiry[a];
    z+=dirz[a];
    if (!enterable(w,x,y,z)) {
        return(0);
    }
    return(b <= 0 || enterable(w,x+sasdirx[b],y+sasdiry[b],z+dirz[b]));
}

int
sascanmove(                         /* diagonals need one way round     */
const struct sasworld *w,
int dir,
int x,
int y,
int z)
{
    int a, b;

    if (dir < 1 || dir > DIR_DOWN) {
        return(0);
    }
    a=part1[dir];
    b=part2[dir];
    if (a == DIR_UP) {
        if (water(w,x,y,z) ? surface(w,x,y,z)
          : terrain(w,x,y,z) != T_STAIRSUP) {
            return(0);
        }
    }
    if (a == DIR_DOWN) {
        if (bottom(w,x,y,z) || terrain(w,x,y,z) != T_STAIRSDOWN) {
            return(0);
        }
    }
    if (twostep(w,a,b,x,y,z)) {
        return(1);
    }
    return(b > 0 && twostep(w,b,a,x,y,z));
}

int
sasfacing(                          /* diagonals turn a quarter at most */
int facing,
int dir)
{
    switch (dir) {
    case 1: case 2: case 3: case 4:
        return(dir);
    case 5:
        return(facing == 2 ? 3 : facing == 4 ? 1 : facing);
    case 6:
        return(facing == 2 ? 4 : facing == 3 ? 1 : facing);
    case 7:
        return(facing == 1 ? 3 : facing == 4 ? 2 : facing);
    case 8:
        return(facing == 1 ? 4 : facing == 3 ? 2 : facing);
    }
    return(facing);
}

static void
say(
struct sasmove *m,
int msg)
{
    if (m->nmsg < (short)(sizeof(m->msg)/sizeof(m->msg[0]))) {
        m->msg[m->nmsg++]=(short)msg;
    }
}

static void
stand(
struct saschar *c,
int dir,
int x,
int y,
int z)
{
    c->x=(short)x;
    c->y=(short)y;
    c->z=(short)z;
    c->facing=(short)sasfacing(c->facing,dir);
}

void
sasfall(                            /* from x,y,z until something holds */
struct saschar *c,
const struct sasworld *w,
int x,
int y,
int z,
const struct sasenv *env,
struct sasmove *m)
{
    int n=0, dmg=0, pct=0, wet;

    while (z > -w->ground && !terrain(w,x,y,z)) {
        z--;
        n++;
    }
    if (env->effect(c,EFF_FLOAT)) {
        say(m,MSG_FLOAT);
        n=0;
    }
    m->fell=(short)n;
    stand(c,0,x,y,z);
    wet=water(w,x,y,z);
    if (wet) {
        say(m,MSG_SPLASH);
        dmg=sasdice(n > 2 ? n-2 : 0,4,env);
        pct=n*10;
    }
    else if (n > 0) {
        say(m,MSG_THUD);
        dmg=sasdice(n,6,env);
        pct=n*30;
    }
    if (n > 0) {
        say(m,MSG_FEET);
        sashurt(c,POOL_HP,dmg,env);     /* as shipped: 0 takes all      */
        if (env->roll(1,100) <= pct) {
            sasafflict(c,AFF_STUN,0,n+3,0,0);
        }
    }
}

void
saswalk(
struct saschar *c,
const struct sasworld *w,
const short dirs[NSTEP],
int swimming,                       /* this is a SWIM command           */
const struct sasenv *env,
struct sasmove *m)
{
    int x=c->x, y=c->y, z=c->z, wet=water(w,x,y,z);
    int most=1, i=0, dir=c->facing, fall=0, t, n;

    memset(m,0,sizeof(*m));
    m->fell=-1;
    if (saspool(c,POOL_EN,0,env) > 0) {
        most=4-sasload(c,env);
        most=most > NSTEP ? NSTEP : most < 1 ? 1 : most;
    }
    if (most < NSTEP && dirs[most] > 0) {
        say(m,saspool(c,POOL_EN,0,env) > 0 ? MSG_TIRED : MSG_LADEN);
    }
    while (i < most && dirs[i] > 0) {
        dir=dirs[i];
        if (terrain(w,x,y,z) && (w->flags(w->ctx,x,y,z)&TF_WEB)
          && env->roll(1,100) <= i*10+60) {
            say(m,MSG_HELD);
            break;
        }
        if (water(w,x,y,z) && !swimming) {
            if (!bottom(w,x,y,z) || dir == DIR_UP) {
                say(m,MSG_MUSTSWIM);
                break;
            }
            if (dir != DIR_DOWN && env->roll(1,100) <= 60) {
                say(m,MSG_HELD);
                break;
            }
        }
        if (!sascanmove(w,dir,x,y,z)) {
            if (dir == DIR_UP || dir == DIR_DOWN) {
                say(m,MSG_NOWAY);
                break;
            }
            n=(dir <= DIR_DOWN) ? dir : 0;
            if (rim(w,x+sasdirx[n],y+sasdiry[n])) {
                say(m,water(w,x+sasdirx[n],y+sasdiry[n],z) ? MSG_CURRENT
                    : MSG_NOSWIM);
                break;
            }
            m->obstacle=(short)terrain(w,x+sasdirx[n],y+sasdiry[n],z);
            if (env->roll(1,100) <= 30) {   /* walked into it hard      */
                sasafflict(c,AFF_STUN,0,env->roll(2,3),0,0);
            }
            break;
        }
        i++;
        x+=sasdirx[dir];
        y+=sasdiry[dir];
        z+=dirz[dir];
        t=terrain(w,x,y,z);
        if (t == T_OPENDOOR) {
            m->doors++;
        }
        if (t == 0 || (!wet && water(w,x,y,z))) {
            fall=1;
            break;
        }
    }
    m->steps=(short)i;
    c->facing=(short)sasfacing(c->facing,dir);
    if (i > 0) {
        n=sasload(c,env);
        if (n > 2) {
            sashurt(c,POOL_EN,(n-2)*i,env);
        }
        n=sascondition(c,env);
        if (n > 2) {
            sashurt(c,POOL_EN,(n-2)*i,env);
        }
    }
    if (fall) {
        sasfall(c,w,x,y,z,env,m);
    }
    else {
        stand(c,dir,x,y,z);
    }
}

void
sassink(                            /* the clock: sink, or fall         */
struct saschar *c,
const struct sasworld *w,
int swimming,                       /* swimming, or cannot sink         */
const struct sasenv *env,
struct sasmove *m)
{
    int x=c->x, y=c->y, z=c->z;

    memset(m,0,sizeof(*m));
    m->fell=-1;
    if (water(w,x,y,z) && !swimming) {
        if (!bottom(w,x,y,z)) {
            say(m,surface(w,x,y,z) ? MSG_SINK : MSG_SINKMORE);
            stand(c,0,x,y,z-1);
            if (bottom(w,x,y,z-1)) {
                say(m,MSG_BOTTOM);
            }
        }
    }
    else if (!terrain(w,x,y,z)) {
        sasfall(c,w,x,y,z,env,m);
    }
}

#undef POOL_EN

/*
 *  the CLIMB, SWIM and DIVE commands: what they ask for.  The
 *  step itself is taken by SASWALK.C.
 */

#define CLS_THIEF     4
#define POOL_EN       2

#define MSG_NOSWIMMING 83           /* SWIMWH: you can't swim here      */
#define MSG_BOTHHANDS 139           /* climbing needs them empty        */
#define MSG_HEAVY     114           /* HVYLOAD                          */
#define MSG_NOCLIMB   115           /* NOCLIM                           */
#define MSG_WORNOUT   118           /* TEXSWM                           */

static const signed char besidex[5]={0,0,0,1,-1};
static const signed char besidey[5]={0,1,-1,0,0};

static int
there(                              /* terrain at x,y,z, 0 = none       */
const struct sasworld *w,
int x,
int y,
int z)
{
    return(w->cell(w->ctx,x,y,z));
}

static int
marked(
const struct sasworld *w,
int x,
int y,
int z,
int mask)
{
    return(there(w,x,y,z) > 0 && (w->flags(w->ctx,x,y,z)&mask) != 0);
}

static void
climbto(                            /* if hands and load allow          */
const struct saschar *c,
int dir,
int x,
int y,
int z,
const struct sasenv *env,
struct sasorder *o)
{
    if (c->equip[0].item != 0 || c->equip[1].item != 0) {
        o->msg=MSG_BOTHHANDS;
    }
    else if (sasload(c,env) > (c->cls == CLS_THIEF ? 2 : 1)) {
        o->msg=MSG_HEAVY;
    }
    else {
        o->dir=(short)dir;
        o->x=(short)x;
        o->y=(short)y;
        o->z=(short)z;
    }
}

int                                 /* 0 = not understood               */
sasclimb(                           /* "climb up" or "climb down"       */
const struct sasworld *w,
const struct saschar *c,
const char *args,
const struct sasenv *env,
struct sasorder *o)                 /* a message, or where to           */
{
    const char *p=args;
    int d, x, y;

    memset(o,0,sizeof(*o));
    if (sascmdend(p)) {
        return(0);
    }
    if (sasstarts(&p,"up") && sascmdend(p)) {
        for (d=1 ; d <= 4 ; d++) {
            x=c->x+besidex[d];
            y=c->y+besidey[d];
            if (marked(w,x,y,c->z,TF_CLIMB) && there(w,x,y,c->z+1)) {
                climbto(c,d,x,y,c->z+1,env,o);
                return(1);
            }
        }
    }
    else {
        if (!sasstarts(&p,"down") || !sascmdend(p)) {
            return(0);
        }
        if (marked(w,c->x,c->y,c->z-1,TF_CLIMB)) {
            for (d=1 ; d <= 4 ; d++) {
                x=c->x+besidex[d];
                y=c->y+besidey[d];
                if (!there(w,x,y,c->z) && there(w,x,y,c->z-1)) {
                    climbto(c,d,x,y,c->z-1,env,o);
                    return(1);
                }
            }
        }
    }
    o->msg=MSG_NOCLIMB;
    return(1);
}

static void
stroke(                             /* swim on, or stay afloat          */
const struct saschar *c,
int dir,
const struct sasenv *env,
struct sasorder *o)
{
    o->swimming=1;
    if (dir == 0) {
        return;
    }
    if (saspool(c,POOL_EN,0,env) > 0) {
        o->dir=(short)dir;
    }
    else {
        o->msg=MSG_WORNOUT;
        o->swimming=0;
    }
}

int                                 /* 0 = not understood               */
sasswim(                            /* "swim", or one direction         */
const struct sasworld *w,
const struct saschar *c,
const char *args,
const struct sasenv *env,
struct sasorder *o)
{
    const char *p=args;
    int dir;

    memset(o,0,sizeof(*o));
    if (!marked(w,c->x,c->y,c->z,TF_WATER)) {
        o->msg=MSG_NOSWIMMING;
        return(1);
    }
    if (sascmdend(p)) {
        stroke(c,0,env,o);
        return(1);
    }
    dir=sasdirword(&p);
    if (dir <= 0 || !sascmdend(p)) {
        return(0);
    }
    stroke(c,dir,env,o);
    return(1);
}

int                                 /* 0 = not understood               */
sasdive(
const struct sasworld *w,
const struct saschar *c,
const struct sasenv *env,
struct sasorder *o)
{
    memset(o,0,sizeof(*o));
    if (!marked(w,c->x,c->y,c->z,TF_WATER)) {
        return(0);
    }
    stroke(c,DIR_DOWN,env,o);
    return(1);
}

/*
 *  opened doors swinging shut.
 */

#define T_SECRETSHUT 55
#define T_SECRETOPEN 56

int
sasdoorshut(                        /* what an open door shuts to       */
int terrain)
{
    if (terrain >= 4 && terrain <= 9) {
        return(terrain+6);
    }
    return(terrain == T_SECRETOPEN ? T_SECRETSHUT : 0);
}

int                                 /* 1 = now being timed              */
sasdooropen(
struct sasdoors *d,
int x,
int y,
int z,
int terrain)
{
    int i;

    for (i=0 ; i < NDOORS ; i++) {
        if (d->door[i].terrain > 0 && d->door[i].x == x && d->door[i].y == y
          && d->door[i].z == z) {
            return(0);
        }
    }
    for (i=0 ; i < NDOORS ; i++) {
        if (d->door[i].terrain == 0) {
            d->door[i].terrain=(short)terrain;
            d->door[i].x=(short)x;
            d->door[i].y=(short)y;
            d->door[i].z=(short)z;
            d->door[i].timer=DOORTIME;
            return(1);
        }
    }
    return(0);
}

/*
 *  As shipped: a door that is due while it cannot shut is forgotten, and
 *  stays open until somebody goes through it again.  A secret door does not
 *  wait for people to move away, only for the doorway itself to be clear.
 */
void
sasdoortick(
struct sasdoors *d,
const struct sasfloor *f,
const struct sasdoorhost *h)
{
    int i, x, y, z, shut;

    for (i=0 ; i < NDOORS ; i++) {
        if (d->door[i].terrain <= 0 || --d->door[i].timer > 0) {
            continue;
        }
        shut=sasdoorshut(d->door[i].terrain);
        d->door[i].terrain=0;
        x=d->door[i].x;
        y=d->door[i].y;
        z=d->door[i].z;
        if (shut > 0
          && (shut == T_SECRETSHUT || !h->nearby(h->ctx,x,y,z))
          && !h->occupied(h->ctx,x,y,z)
          && sasfloorat(f,x,y,z,0) < 0) {
            h->shut(h->ctx,x,y,z,shut);
        }
    }
}

/*
 *  DRAG something one square, up or down.
 */

#define MSG_NEEDBH    139           /* both hands                       */
#define MSG_TOOHEAVY  147
#define MSG_NOTHERE   150

static int                          /* 1 = one step, and nothing more   */
onestep(
const char *p,
short dirs[NSTEP])
{
    short typed[NTYPED];
    char word[SASWORD];
    int d=sasdirpeek(p);

    memset(dirs,0,NSTEP*sizeof(dirs[0]));
    if (d == DIR_UP || d == DIR_DOWN) {
        dirs[0]=(short)d;
        return(sascmdend(sasword(p,word)));
    }
    if (sasdirections(&p,typed) != 1 || !sascmdend(p)
      || typed[0] == DIR_UP || typed[0] == DIR_DOWN) {
        return(0);
    }
    dirs[0]=typed[0];
    return(1);
}

int                                 /* 0 = not understood               */
sasdraglift(                        /* "drag the corpse north"          */
const struct sasfloor *f,
struct saschar *c,
const char *args,
const struct sasenv *env,
struct sasdragged *o)
{
    const char *way;
    char word[SASWORD];
    struct sasslot *hand=&c->equip[0];
    long lift;
    int i;

    memset(o,0,sizeof(*o));
    sasstarts(&args,"the");
    for (way=args ; !sascmdend(way) && sasdirpeek(way) <= 0 ; ) {
        way=sasword(way,word);
    }
    if (sascmdend(way)) {
        return(0);                  /* no direction                     */
    }
    sascopyname(args,way,o->name);
    i=sasfloornamed(f,c->x,c->y,c->z,o->name);
    if (i < 0) {
        o->msg=MSG_NOTHERE;
        return(1);
    }
    if (c->equip[0].item != 0 || c->equip[1].item != 0) {
        o->msg=MSG_NEEDBH;
        return(1);
    }
    *hand=f->pile[i].slot;
    hand->qty=1;
    lift=(short)(sasability(c,0,env)*12);
    if (lift*10 < sasunitweight(hand,env)) {
        o->msg=MSG_TOOHEAVY;
        memset(hand,0,sizeof(*hand));
        return(1);
    }
    if (!onestep(way,o->dirs)) {
        memset(hand,0,sizeof(*hand));
        return(0);
    }
    o->walk=1;                      /* carried while the step is taken  */
    o->pile=(short)i;
    return(1);
}

void
sasdragdown(                        /* after the step: put it down      */
struct sasfloor *f,
struct saschar *c,
struct sasdragged *o)
{
    sasfloortake(f,o->pile,1);      /* as shipped: a fixed thing stays, */
    o->slot=c->equip[0];            /* and a copy goes along            */
    o->x=c->x;
    o->y=c->y;
    o->z=c->z;
    memset(&c->equip[0],0,sizeof(c->equip[0]));
}
