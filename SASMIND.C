/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASMIND.C                                                              *
 *    What creatures do, and the round.                                      *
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



#include <string.h>
#include "SASCORE.H"

#define ANGERED  (MIND_ROUSED|MIND_AFTER)
#include <stdlib.h>

static const struct sascrtdef *
kindof(
const struct saschar *c,
const struct sasmindenv *m)
{
    return(m->env->creature(c));
}

static int
together(                            /* standing on one square           */
const struct saschar *a,
const struct saschar *b)
{
    return(a->x == b->x && a->y == b->y && a->z == b->z);
}

int
sashurtlevel(                        /* 0 whole ... 5 near death, 6 dead */
const struct saschar *c,
const struct sasenv *env)
{
    static const short mark[4]={80,60,40,20};
    int now=saspool(c,0,0,env), full=saspool(c,0,1,env), i;

    if (now >= full) {
        return(0);
    }
    for (i=0 ; i < 4 ; i++) {
        if ((int)(((saslong)full*mark[i]+50)/100) < now) {
            return(i+1);
        }
    }
    return(now > 0 ? 5 : 6);
}

static int
up(                                  /* in a band and able to act        */
const struct saschar *c,
const struct sasmindenv *m)
{
    const struct sasmind *r;

    if (m->gone(m->ctx,c)) {
        return(0);
    }
    r=m->mind(m->ctx,c);
    return((r->flags&MIND_BAND) && !(r->flags&MIND_OUT));
}

struct saschar *
sasfollower(                         /* the next one of the same band    */
const struct saschar *c,
const struct sasmindenv *m)
{
    struct saschar *p;
    const struct sasmind *r;
    int n=c->kind-1;

    for ( ; ; n--) {
        if ((p=m->find(m->ctx,n)) == NULL) {
            return(NULL);
        }
        r=m->mind(m->ctx,p);
        if (!(r->flags&MIND_BAND) || (r->flags&MIND_HEAD)) {
            return(NULL);
        }
        if (!(r->flags&MIND_OUT) && !m->gone(m->ctx,p)) {
            return(p);
        }
    }
}

void
sasmindcalm(                         /* forget the foe                   */
struct sasmind *r)
{
    r->foe=0;
    r->flags&=(short)~(MIND_FLEEING|MIND_ROUSED|MIND_ONCORPSE|MIND_AFTER
        |MIND_SELL|MIND_QUOTE);
}

static void
setfoe(
struct saschar *c,
const struct saschar *foe,
int mood,
const struct sasmindenv *m)
{
    struct sasmind *r=m->mind(m->ctx,c);

    sasmindcalm(r);
    r->foe=(short)(foe->kind >= 0 ? foe->kind+1 : foe->kind);
    r->flags|=(short)mood;
}

static void
rouse(                               /* it, and all its band with it     */
struct saschar *c,
const struct saschar *foe,
int mood,
const struct sasmindenv *m)
{
    struct saschar *p;

    if ((m->mind(m->ctx,c)->flags&mood) == mood) {
        return;
    }
    if (up(c,m)) {                   /* those made before it take no heed*/
        for (p=c ; p != NULL ; p=sasfollower(p,m)) {
            setfoe(p,foe,mood,m);
        }
    }
    else {
        setfoe(c,foe,mood,m);
    }
}

void
sasmindsummon(                       /* a customer calls it over         */
struct saschar *c,
const struct saschar *who,
int errand,
const struct sasmindenv *m)
{
    rouse(c,who,MIND_AFTER|errand,m);
}

void
sasmindscent(                        /* off to where one fell            */
struct saschar *c,
const struct saschar *t,
const struct sasmindenv *m)
{
    rouse(c,t,MIND_ONCORPSE|MIND_AFTER,m);
}

static int
frightened(                          /* does it run from this one?       */
struct saschar *c,
const struct saschar *foe,
const struct sasmindenv *m)
{
    const struct sascrtdef *def=kindof(c,m);
    int n;

    if (!m->sees(m->ctx,c,foe)) {
        return(0);
    }
    if (m->mind(m->ctx,c)->flags&MIND_FLEEING) {
        return(1);
    }
    if (sashurtlevel(c,m->env) >= def->unk32[8]) {
        n=m->env->roll(1,100);
        if (n <= (def->unk32[7] < 0 ? 0 : def->unk32[7])) {
            rouse(c,foe,MIND_FLEEING,m);
            return(1);
        }
    }
    if (c->cls == -1 && m->env->effect(foe,0x0F)) {
        rouse(c,foe,MIND_FLEEING,m);
        return(1);
    }
    return(0);
}

void
sasmindstruck(                       /* someone has gone for a creature  */
struct saschar *c,
const struct saschar *foe,
const struct sasmindenv *m)
{
    if (c->kind >= 0 || frightened(c,foe,m)) {
        return;
    }
    rouse(c,foe,ANGERED,m);
    c->facing=(short)m->heading(m->ctx,c,foe);
}

static struct saschar *
quarry(                              /* the foe, if still to be had      */
struct saschar *c,
const struct sasmindenv *m)
{
    struct sasmind *r=m->mind(m->ctx,c);
    struct saschar *t;

    if (r->foe == 0) {
        return(NULL);
    }
    t=m->find(m->ctx,r->foe > 0 ? r->foe-1 : r->foe);
    if (t != NULL && (!m->gone(m->ctx,t) || (r->flags&MIND_ONCORPSE))) {
        return(t);
    }
    sasmindcalm(r);
    return(NULL);
}

static int
within(                              /* may this attack be made on it?   */
struct saschar *c,
const struct saschar *t,
saslong special,
const struct sasmindenv *m)
{
    if (together(c,t)) {
        return(!(special&SPA_FARONLY));
    }
    return((special&(SPA_FAR|SPA_FARONLY)) && m->sees(m->ctx,c,t));
}

static int
ways(                                /* its own attacks; 1 if any made   */
struct saschar *c,
struct saschar *t,
const struct sascrtdef *def,
const struct sasmindenv *m)
{
    const struct sasprofile *p;
    struct sasmind *r=m->mind(m->ctx,c);
    short avail[NATTACK];
    int i, n=0, hits, any, did=0, a, limit;

    if (def->profile >= NSASPROFILE) {
        return(0);
    }
    p=&sasprofiles[def->profile];
    hits=(def->nattacks > 5 ? 5 : def->nattacks);
    limit=(def->unk2a[0] < 0 ? 0 : def->unk2a[0]);
    any=(m->env->roll(1,100) <= limit);
    if (any) {
        hits=m->env->roll(1,hits);
    }
    memset(avail,0,sizeof(avail));
    for (i=0 ; i < NATTACK ; i++) {
        if (p->most[i] <= 0 && p->msg[i] <= 0 && p->special[i] <= 0) {
            continue;
        }
        if (i >= 5) {
            limit=(def->unk2a[1] < 0 ? 0 : def->unk2a[1]);
            if (m->env->roll(1,100) > limit) {
                continue;
            }
        }
        avail[n++]=(short)i;
        if (!any && i == 5) {
            hits++;
        }
    }
    if (n == 0) {
        return(0);
    }
    for (i=0 ; i < hits && !m->gone(m->ctx,t) ; i+=2) {
        if (any) {
            if (n == 1 && avail[0] == 5 && r->cool > 0) {
                break;              /* nothing to choose from          */
            }
            do {
                a=avail[m->env->roll(1,n)-1];
            } while (a == 5 && r->cool > 0);
        }
        else {
            a=avail[i];
            if (a == 5 && r->cool > 0) {
                continue;
            }
        }
        if (within(c,t,p->special[a],m)) {
            m->special(m->ctx,c,t,a);
            did=1;
            if (a == 5) {
                r->cool=def->unk2a[2];
            }
        }
    }
    return(did);
}

static int
strike(                              /* 0 if nothing could be done       */
struct saschar *c,
struct saschar *t,
const struct sasmindenv *m)
{
    struct sasmind *r=m->mind(m->ctx,c);
    const struct sascrtdef *def=kindof(c,m);
    int item, hand=0;

    if (!(r->flags&MIND_ROUSED) || (t->state&2) || m->env->effect(t,0x16)) {
        return(0);
    }
    item=m->weapon(m->ctx,c,&hand);
    if (item > 0) {
        if (!together(c,t) || m->launcher(m->ctx,item)) {
            if (!m->launcher(m->ctx,item) || !m->sees(m->ctx,c,t)) {
                return(0);
            }
            if (together(c,t)) {    /* too close to shoot: back away   */
                m->flee(m->ctx,c,t->x,t->y,t->z);
                return(1);
            }
        }
        if (!m->launcher(m->ctx,item)) {
            m->swing(m->ctx,c,t,hand);
        }
        else if (!m->bow(m->ctx,item)) {
            r->draw=(short)item;    /* thrown: to be picked up again   */
            m->hurl(m->ctx,c,t,hand);
        }
        else {
            m->nock(m->ctx,c,hand);
            c->state|=4;
            m->shoot(m->ctx,c,t,hand);
        }
    }
    else if (c->race < 1 && def->profile > 0) {
        if (!ways(c,t,def,m)) {
            return(0);
        }
    }
    else if (c->equip[0].item <= 0 || c->equip[1].item <= 0) {
        if (!together(c,t)) {
            return(0);
        }
        m->punch(m->ctx,c,t);
    }
    if (c->align == 0 && t->align == 0 && sashurtlevel(t,m->env) > 1) {
        sasmindcalm(r);             /* the good spare the good, once   */
    }                               /* they have made their point      */
    return(1);
}

void
sasmindturn(                         /* one creature, once a round       */
struct saschar *c,
const struct sasmindenv *m)
{
    struct sasmind *r;
    struct saschar *t;
    int i;

    if (m->gone(m->ctx,c)) {
        return;
    }
    r=m->mind(m->ctx,c);
    if (r->count >= 15) {
        r->count=4;
        for (i=0 ; i < NHANDS ; i++) {
            if ((r->flags&(i == 0 ? SASM_HAND0 : SASM_HAND1))
              && c->equip[i].item == 0) {
                m->arm(m->ctx,c,i);
            }
        }
        r->draw=0;
    }
    if (r->cool > 0) {
        r->cool--;
    }
    if (r->count < 5 && !m->stunned(m->ctx,c)) {
        if (m->burning(m->ctx,c->x,c->y,c->z)
          && !(kindof(c,m)->flags&CRT_FIREPROOF)) {
            m->flee(m->ctx,c,c->x,c->y,c->z);
        }
        else if (r->draw > 0 && m->retrieve(m->ctx,c,r->draw)) {
            r->draw=0;
        }
        else if ((t=quarry(c,m)) != NULL) {
            if (frightened(c,t,m)) {
                m->flee(m->ctx,c,t->x,t->y,t->z);
            }
            else if (!strike(c,t,m)) {
                if (r->flags&MIND_AFTER) {
                    m->pursue(m->ctx,c,t);
                }
                else {
                    m->wander(m->ctx,c);
                }
            }
        }
        else {
            m->wander(m->ctx,c);
        }
    }
    r->count++;
    r->flags&=(short)~0x200;
}

/***************************************************************************
 *                                                                         *
 *   SASMIND.C                                                             *
 *                                                                         *
 *   Swords & Sorcery by Logicom                                           *
 *                                                                         *
 *   How a creature gets about: where it may step, how it runs from a foe, *
 *   how it strays when it has none, and who of its band comes with it      *
 *                                                                         *
 ***************************************************************************/

#define MAXRUN       12              /* squares planned for a flight       */
#define NDIRS        10              /* eight ways flat, then up and down  */
#define RUN_UP        9
#define RUN_DOWN     10
#define WEBHOLD      70              /* percent stuck fast in a web        */

#define DOOR_FIRST   10              /* shut doors, and how far down the   */
#define DOOR_LAST    15              /* same ones are numbered open        */
#define DOOR_OPENS    6
#define MAXSEEN       7              /* to choose a victim from          */
#define EFF_SANCTUARY 0x16

static const signed char dirz[11]={0,0,0,0,0,0,0,0,0,1,-1};

struct opening {                     /* the world as one creature finds it */
    const struct sasworld *w;
};

static int
dooropen(                            /* what a shut door becomes, or 0     */
int terrain)
{
    return(terrain >= DOOR_FIRST && terrain <= DOOR_LAST
      ? terrain-DOOR_OPENS : 0);
}

static int
opencell(void *ctx, int x, int y, int z)
{
    const struct sasworld *w=((struct opening *)ctx)->w;

    return(w->cell(w->ctx,x,y,z));
}

static int
openflags(void *ctx, int x, int y, int z)
{
    const struct sasworld *w=((struct opening *)ctx)->w;
    int f=w->flags(w->ctx,x,y,z);

    if (dooropen(w->cell(w->ctx,x,y,z))) {
        f&=~TF_SOLID;
    }
    return(f);
}

static int
onland(
const struct sasworld *w,
int x,
int y,
int z)
{
    return(x >= 1 && x <= w->width && y >= 1 && y <= w->height
      && z >= -w->ground && z < w->levels-w->ground
      && w->cell(w->ctx,x,y,z) > 0);
}

static int
marked(                              /* terrain there, of this sort?       */
const struct sasworld *w,
int x,
int y,
int z,
int flag)
{
    return(onland(w,x,y,z) && (w->flags(w->ctx,x,y,z)&flag));
}

int
sashomely(                              /* the terrain there, if it will go   */
const struct saschar *c,
int x,
int y,
int z,
const struct sasroamenv *r)
{
    const struct sascrtdef *def=r->m->env->creature(c);
    const struct sasnpc *h=r->home(r->ctx,c);
    int roam=(r->m->mind(r->m->ctx,c)->flags&MIND_LOOSE), t, i, wet;

    if (!roam && h != NULL) {
        if ((h->val[7] != 0 && h->val[7] > x)
          || (h->val[8] != 0 && h->val[8] < x)
          || (h->val[9] != 0 && h->val[9] > y)
          || (h->val[10] != 0 && h->val[10] < y)
          || (h->val[11] != 0 && h->val[11] > z)
          || (h->val[12] != 0 && h->val[12] < z)) {
            return(0);
        }
    }
    if (!onland(r->w,x,y,z)) {
        return(0);                   /* nothing steps out onto thin air    */
    }
    t=r->w->cell(r->w->ctx,x,y,z);
    wet=(r->w->flags(r->w->ctx,x,y,z)&TF_WATER);
    if ((!wet && (def->flags&CRT_WATERONLY))
      || (wet && !(def->flags&CRT_AIRLESS))) {
        return(0);
    }
    if (!marked(r->w,c->x,c->y,c->z,TF_FIRE)
      && marked(r->w,x,y,z,TF_FIRE) && !(def->flags&CRT_FIREPROOF)) {
        return(0);
    }
    if (roam || h == NULL) {
        return(t);
    }
    for (i=0 ; i < NPCITEMS && h->item[i] > 0 ; i++) {
        if (h->item[i] == t) {
            return((h->last&NPC_SHUNS) ? 0 : t);
        }
    }
    if (i == 0) {
        return(t);
    }
    return((h->last&NPC_SHUNS) ? t : 0);
}

short sasfrozen;

int
sasstepto(                           /* one square, 0 if it cannot         */
struct saschar *c,
int dir,
int really,                          /* 0 = only trying out a way          */
const struct sasroamenv *r)
{
    struct opening o;
    struct sasworld w;
    const struct sascrtdef *def=r->m->env->creature(c);
    int x, y, z, t, can;

    if (sasfrozen) {
        c->facing=0;
        return(0);
    }
    o.w=r->w;
    w=*r->w;
    if (def->flags&CRT_OPENS) {
        w.ctx=&o;
        w.cell=opencell;
        w.flags=openflags;
    }
    can=(dir >= 1 && dir <= NDIRS && sascanmove(&w,dir,c->x,c->y,c->z));
    x=c->x+(can ? sasdirx[dir] : 0);
    y=c->y+(can ? sasdiry[dir] : 0);
    z=c->z+(can ? dirz[dir] : 0);
    t=(can ? sashomely(c,x,y,z,r) : 0);
    if (t == 0
      || (marked(r->w,c->x,c->y,c->z,TF_WEB)
      && r->m->env->roll(1,100) <= WEBHOLD)) {
        c->facing=0;
        return(0);
    }
    c->x=(short)x;
    c->y=(short)y;
    c->z=(short)z;
    c->facing=(short)dir;
    if (really && dooropen(t)) {
        r->opened(r->ctx,x,y,z,dooropen(t));
    }
    return(1);
}

void
sasfollow(                           /* the band comes where it went       */
const struct saschar *c,
const struct sasroamenv *r)
{
    const struct sasmind *m=r->m->mind(r->m->ctx,c);
    struct saschar *p;

    if (!(m->flags&MIND_BAND) || (m->flags&MIND_OUT)
      || r->m->gone(r->m->ctx,c)) {
        return;
    }
    for (p=sasfollower(c,r->m) ; p != NULL ; p=sasfollower(p,r->m)) {
        p->x=c->x;
        p->y=c->y;
        p->z=c->z;
        p->facing=c->facing;
    }
}

static int
apart(                               /* squares between, as a king walks   */
int x,
int y,
const struct saschar *c)
{
    int dx=abs(c->x-x), dy=abs(c->y-y);

    return(dx > dy ? dx : dy);
}

static int
here(
const struct saschar *c,
int x,
int y,
int z)
{
    return(c->x == x && c->y == y && c->z == z);
}

/*
 *  A flight is planned by trying each way in turn and running it out, stairs
 *  taken wherever they lead further off.  The last one found that ends
 *  further from the foe than it began is then run for real.  As shipped,
 *  taking stairs runs the part planned so far a second time.
 */
void
sasflee(
struct saschar *c,
int fx,
int fy,
int fz,
const struct sasroamenv *r)
{
    short plan[MAXRUN], best[MAXRUN];
    int n=0, nbest=0, dir=0, first=0, last=0, left, i, stair;
    int sx=c->x, sy=c->y, sz=c->z;

    left=r->m->env->creature(c)->unk26;
    if (left > MAXRUN) {
        left=MAXRUN;
    }
    memset(plan,0,sizeof(plan));
    memset(best,0,sizeof(best));
    do {
        if (dir == 0) {              /* starting out, or off the stairs    */
            for (i=0 ; i < n ; i++) {
                sasstepto(c,plan[i],1,r);
            }
            nbest=0;
            sx=c->x;
            sy=c->y;
            sz=c->z;
            first=dir=r->m->env->roll(1,NDIRS);
            left-=n;
        }
        else {
            if (apart(fx,fy,c) > abs(sx-fx) && apart(fx,fy,c) > abs(sy-fy)) {
                memcpy(best,plan,sizeof(best));
                nbest=n;
            }
            c->x=(short)sx;
            c->y=(short)sy;
            c->z=(short)sz;
            dir=(dir+1 > NDIRS ? 1 : dir+1);
            if (dir == first) {
                break;
            }
        }
        n=0;
        memset(plan,0,sizeof(plan));
        while (n < left) {
            for (stair=RUN_UP ; stair <= RUN_DOWN ; stair++) {
                if (last == (stair == RUN_UP ? RUN_DOWN : RUN_UP)
                  || !sasstepto(c,stair,0,r) || here(c,fx,fy,fz)) {
                    continue;
                }
                if (abs(c->z-fz) > abs(sz-fz)) {
                    plan[n++]=(short)stair;
                    last=stair;
                    dir=0;
                    break;
                }
                c->z=(short)sz;
            }
            if (dir == 0) {
                break;
            }
            if (!sasstepto(c,dir,0,r) || here(c,fx,fy,fz)) {
                break;
            }
            plan[n++]=(short)dir;
        }
    } while (left > 0);
    for (i=0 ; i < nbest ; i++) {
        sasstepto(c,best[i],1,r);
    }
    sasfollow(c,r);
}

int                                  /* 1..10, 0 = it is there           */
sasway(                              /* stairs first, if they lead to it */
const struct saschar *c,
int x,
int y,
int z,
const struct sasworld *w)
{
    int here=onland(w,c->x,c->y,c->z), wet;

    wet=here && (w->flags(w->ctx,c->x,c->y,c->z)&TF_WATER);
    if (c->z < z && (wet ? onland(w,c->x,c->y,c->z+1)
      : here && w->cell(w->ctx,c->x,c->y,c->z) == T_STAIRSUP)) {
        return(RUN_UP);
    }
    if (c->z > z
      && !(wet && !marked(w,c->x,c->y,c->z-1,TF_WATER))
      && here && w->cell(w->ctx,c->x,c->y,c->z) == T_STAIRSDOWN) {
        return(RUN_DOWN);
    }
    return(sasheading(c->x,c->y,x,y));
}

/*
 *  Other ways to try when the straight one is shut.  The diagonals choose by
 *  which of the two distances is the longer.
 */
static const signed char detour[4][4]={ {5,6,3,4}, {7,8,3,4},
    {5,7,1,2}, {6,8,1,2} };
static const signed char aside[4][2]={ {3,1}, {1,4}, {3,2}, {2,4} };

static int
sidestep(
struct saschar *c,
int way,
int x,
int y,
const struct sasroamenv *r)
{
    int i, a, b, longer;

    if (way >= 1 && way <= 4) {
        for (i=0 ; i < 4 ; i++) {
            if (sasstepto(c,detour[way-1][i],1,r)) {
                return(1);
            }
        }
        return(0);
    }
    if (way < 5 || way > 8) {
        return(1);                   /* a failed stair still counts      */
    }
    longer=(abs(c->x-x) >= abs(c->y-y));
    a=aside[way-5][longer];
    b=aside[way-5][!longer];
    return(sasstepto(c,a,1,r) || sasstepto(c,b,1,r));
}

int
sasclosein(                          /* toward a spot; squares covered,  */
struct saschar *c,                   /* 0 if it cannot                   */
int x,
int y,
int z,
const struct sasroamenv *r)
{
    int n=0, way, left;

    if (here(c,x,y,z)) {
        return(1);
    }
    if (!sashomely(c,x,y,z,r)) {
        return(0);
    }
    left=r->m->env->creature(c)->unk26;
    while (left > 0 && !here(c,x,y,z)) {
        way=sasway(c,x,y,z,r->w);
        if (!sasstepto(c,way,1,r) && !sidestep(c,way,x,y,r)) {
            break;
        }
        n++;
        left--;
    }
    return(n);
}

void
saschase(                            /* after a foe it could not strike  */
struct saschar *c,
struct saschar *t,
const struct sasroamenv *r)
{
    struct sasmind *m=r->m->mind(r->m->ctx,c);

    if (here(c,t->x,t->y,t->z)) {
        if ((m->flags&MIND_ONCORPSE) && r->atbody != NULL) {
            r->atbody(r->ctx,c,t);
        }
        sasmindcalm(m);
    }
    else if (r->m->sees(r->m->ctx,c,t)) {
        if (sasclosein(c,t->x,t->y,t->z,r)) {
            sasfollow(c,r);
        }
        else {
            sasmindcalm(m);
        }
    }
    else {
        if (r->m->env->creature(c)->flags&CRT_TRACKS) {
            c->facing=(short)sasway(c,t->x,t->y,t->z,r->w);
        }
        if (sasstepto(c,c->facing,1,r)) {
            sasfollow(c,r);
        }
        else {
            sasmindcalm(m);
        }
    }
}

static const short grudge[4][4]={    /* percent, by the two alignments   */
    {  0,100,100,100},
    { 50,  0, 50, 50},
    { 95, 75, 50, 95},
    {100,100,100, 25}
};

/*
 *  Who it goes for unprovoked: any it can see, on ground it would walk, not
 *  of its own class, that its alignment takes against.  One of those is
 *  picked and the two are at it.
 */
int
saspounce(
struct saschar *c,
const struct sasroamenv *r)
{
    struct saschar *seen[MAXSEEN], *t;
    int i, n=0, odds;

    if (!(r->m->mind(r->m->ctx,c)->flags&MIND_WATCHED)) {
        return(0);
    }
    for (i=0 ; n < MAXSEEN && (t=r->each(r->ctx,i)) != NULL ; i++) {
        if (t == c || (t->state&2) || r->m->env->effect(t,EFF_SANCTUARY)
          || t->cls == c->cls) {
            continue;
        }
        odds=grudge[c->align&3][t->align&3];
        if (r->m->env->roll(1,100) > odds || !r->m->sees(r->m->ctx,c,t)
          || !sashomely(c,t->x,t->y,t->z,r)) {
            continue;
        }
        seen[n++]=t;
    }
    if (n == 0) {
        return(0);
    }
    t=seen[r->m->env->roll(1,n)-1];
    if (t->kind < 0) {
        r->m->mind(r->m->ctx,t)->count=0;
    }
    r->m->mind(r->m->ctx,c)->count=0;
    sasmindstruck(t,c,r->m);
    sasmindstruck(c,t,r->m);
    c->facing=(short)sasway(c,t->x,t->y,t->z,r->w);
    return(1);
}

void
sasdrift(                            /* nothing on its mind: it strays   */
struct saschar *c,
const struct sasroamenv *r)
{
    int chance=r->m->env->creature(c)->unk32[0];

    if (saspounce(c,r)
      || (r->forage != NULL && r->forage(r->ctx,c))) {
        return;
    }
    if (chance < 0) {
        chance=0;
    }
    if (c->facing == 0) {
        if (r->m->env->roll(1,100) <= chance) {
            c->facing=(short)r->m->env->roll(1,NDIRS);
        }
    }
    else if (r->m->env->roll(1,100) > chance) {
        c->facing=0;
    }
    if (c->facing > 0 && sasstepto(c,c->facing,1,r)) {
        sasfollow(c,r);
    }
    if (r->talk != NULL) {
        r->talk(r->ctx,c);
    }
}

/*
 *  making a monster or one of the townspeople.
 */

#define SLOT_SHIELD 4               /* equip[] places                   */
#define SLOT_ARMOUR 5
#define ITEM_SCROLL  55
#define ITEM_RING   134
#define NSPELLIDS    25

static const short classdie[]={0,20,8,16,12};

static const signed char conhp[2][26]={     /* others, then fighters    */
    {0,-3,-2,-2,-1,-1,-1,0,0,0,0,0,0,0,0,1,2,2,2,2,2,2,2,2,2,2},
    {0,-3,-2,-2,-1,-1,-1,0,0,0,0,0,0,0,0,1,2,3,4,5,5,6,6,6,7,7}
};

static const saslong ages[]={0,250000L,500000L,750000L,1000000L};

static const struct {               /* drinks come in a container       */
    short drink, container;
} vessels[]={
    {56,50},{58,52},{59,51},{60,50},{61,46},{62,48},{63,47},{64,49}
};

void
sasmkitem(                          /* put qty of an item in a slot     */
struct sasslot *s,
int item,
int qty,
const struct sasenv *env)
{
    int i, origin=0, pct;
    saslong v;

    if (item <= 0 || item >= NSASITEM || qty <= 0) {
        return;
    }
    memset(s,0,sizeof(*s));
    if (item == ITEM_SCROLL) {
        s->charges=(short)env->roll(1,NSPELLIDS);
    }
    else if (item == ITEM_RING) {
        s->charges=1;
    }
    for (i=0 ; i < (int)(sizeof(vessels)/sizeof(vessels[0])) ; i++) {
        if (vessels[i].drink == item) {
            origin=item;
            item=vessels[i].container;
            break;
        }
    }
    s->item=(short)item;
    v=sasitems[item].value;
    s->use=sasitems[item].use;
    s->flags=sasitems[item].flags;
    s->qty=(short)qty;
    s->origin=(short)origin;
    if (sasitems[item].category == IT_TREASURE) {
        if (env->roll(1,100) <= 50) {
            pct=env->roll(1,4)*10;
            v-=(saslong)((v*(long)pct+50)/100);
            if (v < 1) {
                v=1;
            }
        }
        else {
            pct=env->roll(1,6)*10;
            v+=(saslong)((v*(long)pct+50)/100);
        }
    }
    s->value=v;
}

static int
chance(                             /* one percentage roll              */
int pct,
const struct sasenv *env)
{
    return(env->roll(1,100) <= (pct < 0 ? 0 : pct));
}

static int
pick(                               /* one of the leading entries       */
struct sasslot *s,
const short *list,
int size,
const struct sasenv *env)
{
    int n;

    for (n=0 ; n < size && list[n] != 0 ; n++) {
    }
    if (n == 0) {
        return(0);
    }
    sasmkitem(s,list[env->roll(1,n)-1],1,env);
    return(1);
}

static int
hitpoints(
const struct saschar *c,
const struct sascrtdef *d,
const struct sasenv *env)
{
    int i, con, die, hp=0;

    if (d->race < 1) {
        if (d->dice8[0] > 0) {
            hp=sasdice(env->roll(d->dice8[0],d->dice8[1]),8,env);
        }
        if (d->dicemore[0] > 0) {
            hp+=sasdice(d->dicemore[0],d->dicemore[1],env);
        }
        return((short)hp);
    }
    for (i=1 ; i <= c->level ; i++) {
        die=(c->cls >= 0 && c->cls <= 4) ? classdie[c->cls] : 0;
        if (i > 1) {                /* the first level is not rolled    */
            die=env->roll(1,die);
        }
        /* as shipped: abilities are not set yet, so con counts for 0   */
        con=sasability(c,4,env);
        con=con < 0 ? 0 : con > 25 ? 25 : con;
        die+=conhp[c->cls == 1][con];
        hp+=die < 1 ? 1 : die;
    }
    return((short)hp);
}

static void
plainname(                          /* table name without its marks     */
const char *from,
char *to,
int size)
{
    int len=0;

    for (; *from != '\0' && len < size-1 ; from++) {
        if (strchr("<>[]",*from) == NULL) {
            to[len++]=*from;
        }
    }
    to[len]='\0';
}

static void
loot(
struct saschar *c,
const struct sasenv *env)
{
    int want, done, used=0, item, qty, i;

    want=env->roll(0,5);
    for (done=0 ; done < want ; done++) {
        qty=1;
        item=env->roll(1,NSASITEM-1);
        if (item == 1 || item == 2) {       /* nuggets                  */
            qty=env->roll(1,3);
        }
        else if (item != ITEM_RING) {
            switch (sasitems[item].category) {
            case 7:
            case 9:
                break;
            case IT_TREASURE:       /* dear ones are rarely found       */
                if (sasitems[item].value > 100 && env->roll(1,100) < 95) {
                    item=0;
                }
                break;
            default:
                item=0;
            }
        }
        if (item <= 0) {
            continue;
        }
        for (i=0 ; i < NPACK && c->pack[i].item != item ; i++) {
        }
        if (i == NPACK) {
            sasmkitem(&c->pack[used++],item,qty,env);
        }
    }
}

int
sasarrivals(                        /* how many of an entry turn up     */
const struct sasnpc *e,
const struct sasenv *env)
{
    int chance=e->val[1] < 0 ? 0 : e->val[1], n=1;

    if (e->val[3] >= e->val[0]) {
        return(0);
    }
    if (env->roll(1,100) <= chance && e->val[2] > 1) {
        n=env->roll(2,e->val[2]);
        if (e->val[3]+n > e->val[0]) {
            n=e->val[0]-e->val[3];
        }
    }
    return(n);
}

int                                 /* SASM_HAND0 | SASM_HAND1          */
sasmkmonster(                       /* caller sets place, kind and id   */
struct saschar *c,
int crtno,                          /* 1-based creature number          */
const struct sasenv *env)
{
    const struct sascrtdef *d;
    int i, v, hp, hands=0;

    memset(c,0,PLRSIZ-UIDLEN);
    if (crtno < 1 || crtno > NCREATURE) {
        return(0);
    }
    d=&sascrtdefs[crtno-1];
    c->kind=-1;                     /* bonuses do not count meanwhile   */
    plainname(sascreatures[crtno-1].one,c->name,sizeof(c->name));
    c->align=d->align;
    c->age=ages[d->agegroup < 0 ? env->roll(0,4)
        : d->agegroup > 4 ? 4 : d->agegroup];
    c->sex=d->sex;
    c->race=d->race;
    c->cls=d->cls;
    c->level=d->level;
    hp=hitpoints(c,d,env);
    for (i=0 ; i < NABILITY ; i++) {
        v=d->ability[i] > 0 ? d->ability[i] : sasdice(8,3,env);
        c->ability[i]=(short)v;
    }
    if (hp != 0) {
        c->pool[0][0]=c->pool[0][1]=(short)hp;
    }
    for (i=0 ; i < NHANDS ; i++) {
        if (chance(d->handpct[i],env) && pick(&c->equip[i],d->hand[i],5,env)) {
            hands|=i == 0 ? SASM_HAND0 : SASM_HAND1;
        }
    }
    if (chance(d->armourpct,env)) {
        pick(&c->equip[SLOT_ARMOUR],d->armour,3,env);
    }
    if (chance(d->shieldpct,env)) {
        pick(&c->equip[SLOT_SHIELD],d->shield,3,env);
    }
    for (i=0 ; i < NHANDS ; i++) {  /* a bow: other hand free, arrows   */
        v=c->equip[i].item;
        if (v > 0 && v < NSASITEM && sasitems[v].category == IT_BOW) {
            memset(&c->equip[1-i],0,sizeof(struct sasslot));
            sasmkitem(&c->ammo[0],ITEM_ARROW,env->roll(3,12),env);
            break;
        }
    }
    if (d->flags&CF_LOOT) {
        loot(c,env);
    }
    return(hands);
}

/*
 *  what a round brings on whoever is in the game, beyond the
 *  blows: afflictions run on, an old heart gives out, those held under
 *  water drown, those standing in flames burn.
 */

#define AGE_LAST        4           /* the oldest age group             */
#define BREATH_WARN     8           /* rounds under water               */
#define BREATH_MOST    10
#define MSG_BREATH     87
#define MSG_DIED      210
#define MSG_DROWNED   211
#define MSG_OLDAGE    212
#define MSG_HEART     213
#define POOL_HP         0
#define POOL_MP         1
#define POOL_EN         2

static int
twosixes(                           /* two six-sided dice               */
const struct sasenv *env)
{
    int n=env->roll(1,6);

    return(n+env->roll(1,6));
}

static int
dies(
struct sasround *o,
int msg)
{
    o->death=(short)msg;
    return(1);
}

int                                 /* 1 = it dies, o->death says why   */
sasround(
const struct sasworld *w,           /* with what spells have laid       */
struct saschar *c,
const struct sasenv *env,
struct sasround *o)
{
    const struct sascrtdef *def=NULL;

    memset(o,0,sizeof(*o));
    sasafftick(c,env);
    if (c->kind < 0) {
        def=env->creature(c);
    }
    else if (sasagegroup(c) == AGE_LAST && twosixes(env) == 2) {
        o->pain=MSG_HEART;
        sashurt(c,POOL_HP,c->pool[POOL_HP][1]/2,env);
        if (saspool(c,POOL_HP,0,env) <= 0 || twosixes(env) == 2) {
            c->state|=ST_LOST;      /* there is no bringing them back   */
            return(dies(o,MSG_OLDAGE));
        }
    }
    if ((def == NULL || !(def->flags&(CRT_AIRLESS)))
      && sassubmerged(w,c->x,c->y,c->z)) {
        if (++c->breath > BREATH_MOST) {
            return(dies(o,MSG_DROWNED));
        }
        if (c->breath == BREATH_WARN) {
            o->warn=MSG_BREATH;
        }
    }
    else {
        c->breath=0;
    }
    if (w->cell(w->ctx,c->x,c->y,c->z) > 0
      && (w->flags(w->ctx,c->x,c->y,c->z)&TF_FIRE)
      && (def == NULL || !(def->flags&CRT_FIREPROOF))) {
        sasburn(c,env);
    }
    if (saspool(c,POOL_HP,0,env) <= 0) {
        return(dies(o,MSG_DIED));
    }
    return(0);
}

void
sasperiod(                          /* what a round gives back to the living */
struct saschar *c,
int memorised,                      /* spells it has memorised          */
const struct sasperiod *p,
const struct sasenv *env)
{
    if (c->kind >= 0 && p->xpaward > 0 && p->round%p->xpevery == 0) {
        c->xp+=p->xpaward;          /* a player, for being there        */
    }
    if (p->hpevery > 0 && p->round%p->hpevery == 0) {
        if (!sasrestore(c,POOL_HP,1,env)) {
            sasrestore(c,POOL_EN,1,env);
        }
    }
    if (memorised == 0 && p->round%p->mpevery == 0) {
        sasrestore(c,POOL_MP,1,env);
    }
}

/*
 *  who goes first in a round.  Everyone in the game, creatures
 *  and players alike, takes one turn: the quick before the slow, and now
 *  and then a lucky one out of order.
 */

#define ABIL_LUCK       5
#define ABIL_SPEED      6

int                                 /* 1 = fortune smiles               */
sasfortune(
int luck,
const struct sasenv *env)
{
    int n=env->roll(1,6);

    n+=env->roll(1,6);
    if (n == 2) {
        return(0);
    }
    if (n == 12) {
        return(1);
    }
    if (luck < 0) {
        luck=0;
    }
    return(env->roll(1,luck+100) <= luck);
}

void
sasplace(                           /* put one more into the order      */
struct sasranking *o,
struct sasturn *list,               /* empty places have who == 0       */
int max,
int who,
const struct saschar *c,
const struct sasenv *env)
{
    int pos;

    if (sasfortune(sasability(c,ABIL_LUCK,env),env)) {
        pos=env->roll(0,o->lucky++);    /* speed is left as it was      */
    }
    else {
        o->speed=(short)sasability(c,ABIL_SPEED,env);
        for (pos=o->lucky ; pos < max && list[pos].who != 0
          && list[pos].speed >= o->speed ; pos++) {
        }
    }
    if (pos >= max) {
        return;
    }
    if (list[pos].who != 0) {
        memmove(&list[pos+1],&list[pos],(max-(pos+1))*sizeof(*list));
    }
    list[pos].who=(short)who;
    list[pos].speed=o->speed;
}
