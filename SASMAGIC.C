/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASMAGIC.C                                                             *
 *    Spells and incantations.                                               *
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

#define IT_SPELLBOOK   53
#define IT_SCROLL      55
#define IT_CORPSE_     130
#define IT_STATUE      131
#define MANA           1            /* pool number                      */

#define MSG_NOTMEMED  409
#define MSG_NOSPELLS  410
#define MSG_FAILS     412
#define MSG_CASTS     413           /* "casts <spell>"                  */
#define MSG_CRUMBLES  416
#define MSG_STUNG     415
#define MSG_COPIES    417

int                                 /* 1 = now memorised                */
sasincant(                          /* the words of a spell, spoken     */
struct saschar *c,
unsigned char *memorised,           /* 4 bytes, one bit a spell         */
const char *line,
const struct sasenv *env)
{
    const char *p;
    int i;

    if (c->cls != CLS_MAGE && c->cls != CLS_CLERIC) {
        return(0);
    }
    for (i=0 ; i < NSASSPELL ; i++) {
        p=line;
        if (sasbit(c->spells,i) && sasstarts(&p,sasspells[i].words)) {
            memorised[i/8]|=(unsigned char)(1<<(i%8));
            sashurt(c,MANA,sasspellcost(c,i),env);
            return(1);
        }
    }
    return(0);
}

int
sasspellkind(
int spell)
{
    switch (spell) {
    case 1:
    case 4:
        return(SPK_MISSILE);
    case 5:
    case 6:
    case 7:
    case 9:
    case 10:
    case 13:
    case 20:
        return(SPK_AREA);
    case 0:
    case 8:
    case 11:
    case 23:
    case 24:
        return(SPK_ALONE);
    }
    return(SPK_TOUCH);
}

int                                 /* 0 = not understood               */
sascastcmd(
const struct sasworld *w,
struct saschar *c,
unsigned char *memorised,
const char *args,                   /* the words after CAST             */
struct sascasting *o)
{
    const char *p=args, *q, *end;
    char word[SASWORD];
    int i, spell=-1, kind;

    memset(o,0,sizeof(*o));
    o->spell=-1;
    o->blow.looks=-1;
    if (memorised != NULL && c->cls != CLS_MAGE && c->cls != CLS_CLERIC) {
        return(0);
    }
    if (sascmdend(p)) {             /* plain CAST: the first one ready  */
        if (memorised == NULL) {
            return(0);
        }
        for (i=0 ; i < NSASSPELL && spell < 0 ; i++) {
            if (sasbit(memorised,i)) {
                spell=i;
            }
        }
        if (spell < 0) {
            o->blow.msg=MSG_NOSPELLS;
            return(1);
        }
    }
    else {
        for (i=0 ; i < NSASSPELL && spell < 0 ; i++) {
            q=p;
            if (sasstarts(&q,sasspells[i].name)) {
                spell=i;
                p=q;
            }
        }
        if (spell < 0) {
            return(0);
        }
        if (memorised != NULL && !sasbit(memorised,spell)) {
            o->blow.msg=MSG_NOTMEMED;
            return(1);
        }
    }
    if (w->cell(w->ctx,c->x,c->y,c->z) > 0
      && (w->flags(w->ctx,c->x,c->y,c->z)&TF_WATER)) {
        o->blow.msg=MSG_FAILS;
        return(1);
    }
    if (memorised != NULL) {        /* none: the Sysop, at will         */
        sasbitclear(memorised,spell);   /* spent, whatever comes of it  */
    }
    o->rest=p;
    kind=sasspellkind(spell);
    if (kind == SPK_ALONE && !sascmdend(p)) {
        return(0);
    }
    if ((kind == SPK_TOUCH || kind == SPK_MISSILE)
      && (sasstarts(&p,"at") || sasstarts(&p,"on")) && !sascmdend(p)) {
        for (end=p ; !sascmdend(end) ; ) {
            end=sasword(end,word);
        }
        sascopyname(p,end,o->aim);
    }
    o->spell=(short)spell;
    return(1);
}

static void
lasting(                            /* a spell laid on someone          */
struct saschar *c,
struct saschar *on,
struct saseffect *fx,
int spell,
int msg,
int ticks,
struct sascasting *o)
{
    if (!sasfxadd(fx,on,c,spell,ticks)) {
        o->blow.msg=MSG_FAILS;
        o->done=-1;
        return;
    }
    o->blow.them=(short)msg;
    o->done=1;
}

static void
burn(                               /* the thing in that hand goes      */
struct saschar *c,
int hand,
struct sascasting *o)
{
    o->blow.msg=MSG_CRUMBLES;
    o->burnt=c->equip[hand].item;
    memset(&c->equip[hand],0,sizeof(c->equip[hand]));
}

static void
transcribe(                         /* a scroll into the spell book     */
struct saschar *c,
const struct sasenv *env,
struct sascasting *o)
{
    int book, other, n;

    o->blow.others=MSG_COPIES;
    o->done=-1;
    book=(c->equip[0].item == IT_SPELLBOOK ? 0
        : c->equip[1].item == IT_SPELLBOOK ? 1 : -1);
    if (book >= 0) {
        other=!book;
        if (c->equip[other].item == IT_SCROLL) {
            n=c->equip[other].charges-1;
            if (n >= 0 && n < NSASSPELL && sasspellready(c,n)) {
                c->spells[n/8]|=(unsigned char)(1<<(n%8));
                o->learned=(short)(n+1);
            }
        }
        if (c->equip[other].item > 0) {
            burn(c,other,o);
            return;
        }
    }
    else if (c->equip[0].item != 0 || c->equip[1].item != 0) {
        /* without the book, what is in the hand still goes up */
        burn(c,c->equip[0].item == 0 ? 1 : 0,o);
        return;
    }
    o->blow.msg=MSG_STUNG;
    o->hurt=1;
    sashurt(c,0,1,env);
}

static void
missile(                            /* firebolt and spear of ice        */
struct saschar *c,
struct saschar *target,
int spell,
const struct sasenv *env,
struct sascasting *o)
{
    int bolt=(spell == 1), base, share=(short)(c->level+2)/3;

    o->sound=(short)(bolt ? SND_HISS : 0);
    if (target == NULL) {           /* aimed at nobody: it goes off here*/
        o->sound=(short)(bolt ? SND_HISS : SND_BANG);
        o->hurt=(short)(bolt ? env->roll(2,5) : env->roll(1,10));
        sashurt(c,0,o->hurt,env);
        o->blow.msg=(short)(bolt ? 420 : 423);
        o->done=-1;
        return;
    }
    if (bolt) {
        base=(short)(env->roll(2,5)*share);
    }
    else {
        base=(short)(env->roll(1,10)+share*2);
    }
    o->blow.damage=(short)sasdamage(c,target,base,HIT_HIT,env);
    o->blow.others=(short)(bolt ? 419 : 422);
    o->blow.them=o->blow.others;
    o->blow.msg=(short)(bolt ? 418 : 421);
    o->blow.severity=(short)sasseverity(target,o->blow.damage,env);
    saswound(c,target,HIT_HIT,env,&o->blow);
    o->done=1;
}

void
sascast(                            /* what sascastcmd() allowed        */
struct saschar *c,
int spell,
struct saschar *target,             /* found by the host, else NULL     */
struct saseffect *fx,
const struct sasenv *env,
struct sascasting *o)
{
    struct saschar *on=(target != NULL ? target : c);
    int i, kind, ticks=sasspelltime(c);

    switch (spell) {
    case 0:
        transcribe(c,env,o);
        break;
    case 1:
    case 4:
        missile(c,target,spell,env,o);
        break;
    case 2:
        lasting(c,on,fx,spell,424,ticks,o);
        break;
    case 3:
    case 12:
    case 14:
    case 22:
        lasting(c,on,fx,spell,MSG_CASTS,ticks,o);
        break;
    case 8:                         /* the host makes the others flee   */
        o->fear=1;
        o->done=1;
        break;
    case 11:
        lasting(c,c,fx,spell,0,ticks,o);
        break;
    case 15:
        lasting(c,on,fx,spell,425,ticks,o);
        break;
    case 16:
        lasting(c,on,fx,spell,427,0,o);
        sasrestore(on,0,(short)(c->level*5),env);
        break;
    case 17:
        lasting(c,on,fx,spell,426,ticks,o);
        break;
    case 18:
    case 19:
    case 21:
        lasting(c,on,fx,spell,427,0,o);
        kind=(spell == 18 ? 1 : (spell == 19 ? 2 : 4));
        for (i=0 ; i < NAFFL ; i++) {   /* a neighbour is passed over   */
            if (on->affl[i].type == kind) {
                sasaffdrop(on,i);
                o->cured=1;
            }
        }
        break;
    case 23:
    case 24:
        o->raise=(short)(spell == 23 ? IT_STATUE : IT_CORPSE_);
        o->done=(short)(target != NULL ? 1 : -1);
        break;
    default:
        o->area=1;                  /* the host's next job              */
    }
    if (o->done == 1) {             /* casting teaches                  */
        sasaward(c,(long)sasspellcost(c,spell)*10,env);
    }
}

/*
 *  What the %s's of a spell's message stand for, as sasblowwords(), with
 *  n the spell's name (413) and y the word "you".  Burnt things (416)
 *  give their bare name.
 */
const char *
sascastwords(
int msg,
int to)                             /* 0 you, 1 them, 2 onlookers       */
{
    switch (msg) {
    case 297:
    case 418:
    case 421:
        return("ts");
    case 298:
    case 300:
        return("t");
    case MSG_CASTS:
        return("n");
    case MSG_CRUMBLES:
        return("p");
    case MSG_COPIES:
        return("a");
    case 419:
    case 422:
        return(to == 1 ? "ay" : "at");
    }
    return("");
}

#undef MSG_FAILS

/*
 *  spells that fill an area: fire, walls and cones of it, ice
 *  storms and darkness.  What they lay over the ground lasts some ticks.
 */

#define MSG_FAILS     412
#define SPREAD          3           /* the ground covered: +/- this     */
#define CONE            5           /* steps a cone of flames goes      */

struct laying {                     /* one spell being laid             */
    const struct sasworld *w;       /* the ground alone                 */
    const struct sasareahost *h;
    struct sasarea *all;
    struct sasarea *a;              /* the one being filled             */
    int stops;                      /* TF_... that keeps it out         */
    int hits;                       /* tell the host who is caught      */
};

int                                 /* TF_FIRE, TF_WEB, TF_DARK or 0    */
sasareaflags(                       /* what spells add at a spot        */
const struct sasarea *all,
int x,
int y,
int z)
{
    const struct sasarea *a;
    int i;

    for (i=0, a=all ; i < NSASAREA ; i++, a++) {
        if (a->ticks > 0 && a->z == z
          && x >= a->x-SPREAD && x <= a->x+SPREAD
          && y >= a->y-SPREAD && y <= a->y+SPREAD
          && (a->rows[a->y+SPREAD-y]&(1<<(a->x+SPREAD-x+1)))) {
            if (a->flags&TF_FIRE) {
                return(TF_FIRE);
            }
            if (a->flags&TF_WEB) {
                return(TF_WEB);
            }
            return(a->flags&TF_DARK);
        }
    }
    return(0);
}

static int
shut(                               /* off the map, or kept out         */
const struct laying *l,
int x,
int y,
int z,
int mask)
{
    return(l->w->cell(l->w->ctx,x,y,z) <= 0
        || ((l->w->flags(l->w->ctx,x,y,z)
             |sasareaflags(l->all,x,y,z))&mask) != 0);
}

static int
clear(                              /* straight line, both ends checked */
const struct laying *l,
int x,
int y,
int tox,
int toy,
int z,
int mask)
{
    int sx=(tox < x ? -1 : 1), sy=(toy < y ? -1 : 1);
    int nx=(tox < x ? x-tox : tox-x)+1, ny=(toy < y ? y-toy : toy-y)+1;
    int part=0;

    if (x == tox && y == toy) {
        return(1);
    }
    while (nx > ny ? x != tox : y != toy) {
        if (nx > ny) {
            x+=sx;
            if ((part+=ny) >= nx) {
                y+=sy;
                part-=nx;
            }
        }
        else {
            y+=sy;
            if ((part+=nx) >= ny) {
                x+=sx;
                part-=ny;
            }
        }
        if (shut(l,x,y,z,mask)) {
            return(0);
        }
    }
    return(1);
}

static void
spot(                               /* one square of the spell          */
struct laying *l,
int x,
int y)
{
    struct sasarea *a=l->a;
    int row=a->y+SPREAD-y, col=a->x+SPREAD-x;

    if (row < 0 || row > 7 || col < 0 || col > 7
      || l->w->cell(l->w->ctx,x,y,a->z) <= 0
      || !clear(l,x,y,a->x,a->y,a->z,l->stops)
      || shut(l,x,y,a->z,l->stops)) {
        return;
    }
    if (row < 7) {
        a->rows[row]|=(unsigned char)(1<<(col+1));
    }
    else {                          /* as shipped: a row too far runs   */
        a->flags|=(unsigned char)(1<<(col+1));  /* into the flags       */
    }
    if (l->hits && l->h != NULL && l->h->at != NULL) {
        l->h->at(l->h->ctx,x,y,a->z,(a->flags&TF_FIRE) != 0);
    }
}

static void
run(                                /* count squares in a row           */
struct laying *l,
int x,
int y,
int dir,
int count)
{
    for ( ; count > 0 ; count--) {
        spot(l,x,y);
        x+=sasdirx[dir];
        y+=sasdiry[dir];
    }
}

static void
wall(                               /* across the way it is facing      */
struct laying *l,
int x,
int y,
int dir,
int half)
{
    int i, sx, sy;                  /* one side; the other is opposite  */

    switch (dir) {
    case 3:
    case 4:
        sx=0;
        sy=1;
        break;
    case 5:
    case 8:
        sx=-1;
        sy=1;
        break;
    case 6:
    case 7:
        sx=-1;
        sy=-1;
        break;
    default:
        sx=-1;
        sy=0;
    }
    spot(l,x,y);
    for (i=1 ; i <= half ; i++) {
        spot(l,x+sx*i,y+sy*i);
        spot(l,x-sx*i,y-sy*i);
    }
}

static void
disc(                               /* a square block around the centre */
struct laying *l,
int r)
{
    int x, y;

    r=(r < 0 ? 0 : (r > SPREAD ? SPREAD : r));
    for (y=l->a->y-r ; y <= l->a->y+r ; y++) {
        for (x=l->a->x-r ; x <= l->a->x+r ; x++) {
            spot(l,x,y);
        }
    }
}

static void
cone(
struct laying *l,
int x,
int y,
int dir)
{
    int i;

    for (i=0 ; i < CONE ; i++) {
        switch (dir) {
        case 3:
        case 4:
            wall(l,x,y,dir,i);
            x+=sasdirx[dir];
            continue;
        case 5:
        case 7:
            run(l,x,y,3,CONE-i);
            break;
        case 6:
        case 8:
            run(l,x,y,4,CONE-i);
            break;
        default:
            wall(l,x,y,dir,i);
        }
        y+=sasdiry[dir];
    }
}

static int                          /* 0 = nothing can be laid there    */
start(
struct laying *l,
const struct saschar *c,
int x,
int y)
{
    int i;

    if (shut(l,x,y,c->z,l->stops)) {
        return(0);
    }
    for (i=0 ; i < NSASAREA && l->all[i].ticks != 0 ; i++) {
    }
    if (i == NSASAREA) {
        return(0);
    }
    l->a=&l->all[i];
    memset(l->a->rows,0,sizeof(l->a->rows));
    l->a->x=(short)x;
    l->a->y=(short)y;
    l->a->z=c->z;
    l->a->ticks=(short)(c->level*2+10);
    l->a->level=c->level;
    l->a->flags=(unsigned short)l->w->flags(l->w->ctx,x,y,c->z);
    return(1);
}

void
sascastarea(                        /* for a casting marked area        */
const struct sasworld *w,           /* the ground alone                 */
struct sasarea *all,
struct saschar *c,
const struct sasareahost *h,
const struct sasenv *env,
struct sascasting *o)
{
    struct laying l;
    const char *p=o->rest;
    short dirs[NTYPED];
    int i, n, dir=0, spell=o->spell, x=c->x, y=c->y, r;

    l.w=w;
    l.h=h;
    l.all=all;
    l.a=NULL;
    l.stops=TF_SOLID|TF_WATER;
    if (spell == 7 || spell == 20) {
        l.stops=TF_SOLID;           /* dark can lie over water          */
    }
    l.hits=0;
    if (spell == 6 || spell == 9) { /* one direction, or none           */
        dir=sasdirword(&p);
        if (dir > 8 || !sascmdend(p)) {
            dir=0;
        }
        if (dir == 0 && spell == 6) {
            dir=env->roll(1,8);     /* it goes up around the caster     */
        }
        else {
            x+=sasdirx[dir];
            y+=sasdiry[dir];
        }
    }
    else {                          /* thrown up to four squares off    */
        n=sasdirections(&p,dirs);
        if (n <= 4 && sascmdend(p)) {
            for (i=0 ; i < n ; i++) {
                x+=sasdirx[dirs[i]];
                y+=sasdiry[dirs[i]];
                if (shut(&l,x,y,c->z,TF_OPAQUE)) {
                    break;
                }
            }
        }
    }
    if (!start(&l,c,x,y)) {
        o->blow.msg=MSG_FAILS;
        o->done=-1;
        return;
    }
    r=(short)(c->level+2)/3-1;
    switch (spell) {
    case 5:                         /* fireball                         */
        l.a->flags|=TF_FIRE;
        l.stops=0;
        l.hits=1;
        spot(&l,x,y);
        o->sound=SND_ROAR;
        break;
    case 6:                         /* wall of flames                   */
        l.a->flags|=TF_FIRE;
        l.hits=1;
        wall(&l,x,y,dir,1);
        o->sound=SND_ROAR;
        break;
    case 9:                         /* cone of flames: gone in a tick   */
        l.a->flags|=TF_FIRE;
        l.a->ticks=1;
        l.hits=1;
        cone(&l,x,y,dir);
        o->sound=SND_ROAR;
        x=c->x;
        y=c->y;
        break;
    case 10:                        /* ice storm                        */
        l.a->flags|=TF_WEB;
        disc(&l,r);
        break;
    case 13:                        /* fireblast                        */
        l.a->flags|=TF_FIRE;
        l.hits=1;
        disc(&l,r);
        o->sound=SND_ROAR;
        break;
    default:                        /* darkness, cloak of darkness      */
        l.a->flags|=TF_DARK|TF_OPAQUE;
        disc(&l,r);
    }
    o->sx=(short)x;
    o->sy=(short)y;
    o->done=1;
    sasaward(c,(long)sasspellcost(c,spell)*10,env);
}

int                                 /* how much it did                  */
sasburn(                            /* standing in flames               */
struct saschar *c,
const struct sasenv *env)
{
    int i, n=0;

    for (i=0 ; i < 3 ; i++) {
        n+=env->roll(1,2);
    }
    sashurt(c,0,n,env);
    return(n);
}

void
sasareatick(                        /* spells on the ground wear off    */
struct sasarea *all)
{
    int i;

    for (i=0 ; i < NSASAREA ; i++) {
        if (all[i].ticks > 0 && --all[i].ticks <= 0) {
            memset(&all[i],0,sizeof(all[i]));
        }
    }
}

/*
 *  who may use which spell, what it costs, and the spells in
 *  force.  The table is in SASTABLE.C.
 */

int
sasspellclass(                      /* spell open to this class?        */
const struct saschar *c,
int spell)
{
    int flags=sasspells[spell].flags;

    if ((flags&SPL_MAGE) && c->cls != CLS_MAGE) {
        return(0);
    }
    if ((flags&SPL_CLERIC) && c->cls != CLS_CLERIC) {
        return(0);
    }
    return(1);
}

int
sasspellready(                      /* class fits and level is near     */
const struct saschar *c,
int spell)
{
    return(sasspellclass(c,spell)
        && sasspells[spell].level < (short)(c->level+3));
}

int
sasspellcost(                       /* magic points                     */
const struct saschar *caster,
int spell)
{
    int cost=sasspells[spell].cost;

    if (sasspells[spell].flags&SPL_GROWS) {
        cost+=caster->level/4;
    }
    return((short)cost);
}

int
sasspelltime(                       /* ticks a lasting spell stays      */
const struct saschar *caster)
{
    return((short)((short)(caster->level+2)/3*2+8));
}

int
sasbit(                             /* spell known, or memorised        */
const unsigned char *bits,
int n)
{
    return((bits[n/8]&(1<<(n%8))) != 0);
}

int
sasheld(                            /* how many spells are memorised    */
const struct saschar *c,
const unsigned char *bits)
{
    int i, n=0;

    if (c->cls != 2 && c->cls != 3) {
        return(0);
    }
    for (i=0 ; i < NSASSPELL ; i++) {
        n+=sasbit(bits,i);
    }
    return(n);
}

void
sasbitclear(                        /* a cast spell is forgotten        */
unsigned char *bits,
int n)
{
    bits[n/8]&=(unsigned char)~(1<<(n%8));
}

static int
fxfind(                             /* entry holding spell on who, or -1*/
const struct saseffect *fx,
const struct saschar *who,
int spell)
{
    int i;

    for (i=0 ; i < NSASFX ; i++) {
        if (fx[i].who == who && fx[i].spell == spell) {
            return(i);
        }
    }
    return(-1);
}

int
sasfxon(                            /* is the spell in force on who?    */
const struct saseffect *fx,
const struct saschar *who,
int spell)
{
    return(fxfind(fx,who,spell) >= 0);
}

int                                 /* 0 = the spell fails              */
sasfxadd(
struct saseffect *fx,
const struct saschar *who,
const struct saschar *caster,
int spell,
int ticks)                          /* 0 = acts at once                 */
{
    int i;

    if (ticks == 0) {
        return(1);
    }
    i=fxfind(fx,who,spell);         /* cast again: the time starts over */
    if (i < 0) {
        for (i=0 ; i < NSASFX && fx[i].spell != 0 ; i++) {
        }
        if (i == NSASFX) {
            return(0);
        }
    }
    if (ticks > 0) {
        fx[i].spell=(short)spell;
        fx[i].ticks=(short)ticks;
        fx[i].level=caster->level;
        fx[i].who=who;
    }
    return(1);
}

int                                 /* how many wore off                */
sasfxtick(                          /* over() is told about each one    */
struct saseffect *fx,
void (*over)(const struct saseffect *e))
{
    int i, n=0;

    for (i=0 ; i < NSASFX ; i++) {
        if (fx[i].who != NULL && (short)--fx[i].ticks <= 0) {
            if (over != NULL) {
                over(&fx[i]);
            }
            memset(&fx[i],0,sizeof(fx[i]));
            n++;
        }
    }
    return(n);
}

void
sasfxdrop(                          /* end everything on who            */
struct saseffect *fx,
const struct saschar *who)
{
    int i;

    for (i=0 ; i < NSASFX ; i++) {
        if (fx[i].who == who) {
            memset(&fx[i],0,sizeof(fx[i]));
        }
    }
}
