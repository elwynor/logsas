/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASFLOOR.C                                                             *
 *    Things on the ground, the slain, what is kept.                         *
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

#define T_VOID       36             /* whatever lands there is gone     */
#define T_OCEANBED   79
#include <stdio.h>

static const short breakpct[6]={0,1,5,30,75,99};    /* by hardness      */

const struct saschar *sasdropper;
void (*sasdropnews)(const struct sasslot *s, const struct sasdrop *d);

static const struct saspile *
at(                                 /* the list, then nothing           */
const struct sasfloor *f,
int i)
{
    static const struct saspile none={0};

    return(i >= 0 && i < f->n ? &f->pile[i] : &none);
}

/*
 *  The search as shipped, step for step: it narrows by x, then y, then z, and
 *  when walking back over equal y or z it does not recheck the columns before.
 *  Where it lands decides where new things go, so it is kept as it was.
 */
int
sasfloorfind(
const struct sasfloor *f,
int x,
int y,
int z)
{
    int lo=0, hi=f->n-1, c=f->n, m;

    while (lo <= hi) {
        c=lo+(hi-lo)/2;
        if (at(f,c)->x > x) {
            if (c == lo) {
                break;
            }
            hi=c-1;
        }
        else if (at(f,c)->x < x) {
            if (c == hi) {
                c++;
                break;
            }
            lo=c+1;
        }
        else {
            while (c > 0) {
                c--;
                if (at(f,c)->x != x) {
                    c++;
                    break;
                }
            }
            break;
        }
    }
    if (at(f,c)->x != x || at(f,c)->y > y) {
        return(c);
    }
    if (at(f,c)->y < y) {
        lo=c;
        while (lo <= hi) {
            c=m=lo+(hi-lo)/2;
            if (at(f,m)->x != x || at(f,m)->y > y) {
                if (m == lo) {
                    break;
                }
                hi=m-1;
            }
            else if (at(f,m)->y < y) {
                if (m == hi) {
                    c++;
                    break;
                }
                lo=m+1;
            }
            else {
                while (c > 0) {
                    c--;
                    if (at(f,c)->y != y) {
                        c++;
                        break;
                    }
                }
                break;
            }
        }
    }
    if (at(f,c)->y != y || at(f,c)->z >= z) {
        return(c);
    }
    lo=c;
    while (lo <= hi) {
        c=m=lo+(hi-lo)/2;
        if (at(f,m)->y != y || at(f,m)->z > z) {
            if (m == lo) {
                break;
            }
            hi=m-1;
        }
        else if (at(f,m)->z < z) {
            if (m == hi) {
                c++;
                break;
            }
            lo=m+1;
        }
        else {
            while (c > 0) {
                c--;
                if (at(f,c)->z != z) {
                    c++;
                    break;
                }
            }
            break;
        }
    }
    return(c);
}

static int
alike(                              /* can the two be one stack         */
const struct sasslot *a,
const struct sasslot *b)
{
    return(a->item == b->item && a->value == b->value
        && a->charges == b->charges && a->owner == b->owner
        && a->origin == b->origin && a->use == b->use && a->flags == b->flags
        && a->qty+b->qty > 0);        /* as shipped: may wrap */
}

int                                 /* 0 = no room                      */
sasfloorput(
struct sasfloor *f,
int x,
int y,
int z,
const struct sasslot *s)
{
    int i, same=0;

    if (f->n >= f->max) {
        return(0);
    }
    i=sasfloorfind(f,x,y,z);
    if (i < f->n) {
        while (at(f,i)->x == x && at(f,i)->y == y && at(f,i)->z == z) {
            if (alike(&f->pile[i].slot,s)) {
                f->pile[i].slot.qty=(short)(f->pile[i].slot.qty+s->qty);
                return(1);
            }
            same++;
            i++;
        }
        if (same >= NPERCELL) {
            return(0);
        }
        memmove(&f->pile[i+1],&f->pile[i],(f->n-i)*sizeof(f->pile[0]));
    }
    f->pile[i].slot=*s;
    f->pile[i].x=(short)x;
    f->pile[i].y=(short)y;
    f->pile[i].z=(short)z;
    f->n++;
    return(1);
}

static int
water(
const struct sasworld *w,
int x,
int y,
int z)
{
    return(z >= -w->ground && w->cell(w->ctx,x,y,z)
        && (w->flags(w->ctx,x,y,z)&TF_WATER));
}

static int
burning(
const struct sasslot *s)
{
    return((s->use&USE_LIGHT) && (s->use&USE_LIT));
}

static void
letgo(                              /* let go of s at x,y,z             */
struct sasfloor *f,
const struct sasworld *w,
int x,
int y,
int z,
struct sasslot *s,
int gentle,                         /* set down: cannot break           */
const struct sasenv *env,
struct sasdrop *d)
{
    int t, h;

    memset(d,0,sizeof(*d));
    d->x=(short)x;
    d->y=(short)y;
    d->z=(short)z;
    if (s->item <= 0 || s->qty <= 0) {
        return;
    }
    if (s->use&USE_VANISH) {
        d->result=DROP_GONE;
        return;
    }
    while (!(t=w->cell(w->ctx,x,y,z)) && z > -w->ground) {
        z--;
    }
    d->z=(short)z;
    if (t == T_VOID) {
        d->result=DROP_GONE;
        return;
    }
    d->splash=(short)(water(w,x,y,z) && !(z+1 < w->levels-w->ground
        && w->cell(w->ctx,x,y,z+1)));
    if (water(w,x,y,z)) {
        gentle=1;
        d->sank=1;
        while (water(w,x,y,z-1)) {
            z--;
        }
        d->z=(short)z;
        if (burning(s)) {
            t=w->cell(w->ctx,x,y,z);
            s->origin=(t == T_OCEANBED) ? 57 : 56;
        }
    }
    if (!gentle) {
        if (s->use&USE_FRAGILE) {
            h=w->hardness(w->ctx,x,y,z);
            if (env->roll(1,100) <= breakpct[h >= 0 && h < 6 ? h : 0]) {
                d->result=DROP_BROKE;
                return;
            }
        }
        if (burning(s) && s->origin > 0 && s->origin < NSASITEM
          && (sasitems[s->origin].use&USE_DOUSABLE)) {
            s->origin=0;
            d->doused=1;
        }
    }
    if (sasfloorput(f,x,y,z,s)) {
        d->result=DROP_LANDED;
        d->corpse=(short)(s->item < NSASITEM
            && sasitems[s->item].category == IT_CORPSE);
    }
}

void
sasdropit(                          /* let go, and have it told         */
struct sasfloor *f,
const struct sasworld *w,
int x,
int y,
int z,
struct sasslot *s,
int gentle,                         /* set down: cannot break           */
const struct sasenv *env,
struct sasdrop *d)
{
    letgo(f,w,x,y,z,s,gentle,env,d);
    if (sasdropnews != NULL) {
        sasdropnews(s,d);
    }
}

static int
here(
const struct sasfloor *f,
int i,
int x,
int y,
int z)
{
    return(at(f,i)->x == x && at(f,i)->y == y && at(f,i)->z == z);
}

/*
 *  As shipped: if anything seen is there, the answer is the first thing on the
 *  spot, which may itself be a hidden one.
 */
int                                 /* -1 = nothing                     */
sasfloorat(
const struct sasfloor *f,
int x,
int y,
int z,
int hidden)                         /* count the hidden ones too        */
{
    int first=sasfloorfind(f,x,y,z), i;

    for (i=first ; i < f->n && here(f,i,x,y,z) ; i++) {
        if (hidden || !(f->pile[i].slot.use&USE_HIDDEN)) {
            return(first);
        }
    }
    return(-1);
}

int                                 /* first of one kind, or -1         */
sasflooritem(
const struct sasfloor *f,
int x,
int y,
int z,
int item)
{
    int i=sasfloorat(f,x,y,z,1);

    for (; i >= 0 && i < f->n && here(f,i,x,y,z) ; i++) {
        if (f->pile[i].slot.item == item) {
            return(i);
        }
    }
    return(-1);
}

int                                 /* this player\x27s corpse, or -1     */
sasfloorcorpse(
const struct sasfloor *f,
int x,
int y,
int z,
saslong owner)
{
    int i=sasfloorat(f,x,y,z,1), item;

    for (; i >= 0 && i < f->n && here(f,i,x,y,z) ; i++) {
        item=f->pile[i].slot.item;
        if (item > 0 && item < NSASITEM && sasitems[item].category == IT_CORPSE
          && f->pile[i].slot.owner == owner) {
            return(i);
        }
    }
    return(-1);
}

static int
called(                             /* does the text name this thing    */
const char *word,
int item)
{
    if (item > 0 && item < NSASITEM
      && (sasabbrev(sasmeant(word,0),sasitems[item].one)
        || sasabbrev(sasmeant(word,1),sasitems[item].many))) {
        sasit=(short)item;          /* "it" now means this              */
        return(1);
    }
    return(0);
}

static int
answers(
const char *word,
const struct sasslot *s)
{
    if (s->item <= 0) {
        return(0);
    }
    if (called(word,s->item)) {
        return(1);
    }
    /* a lit torch also answers to the name of the unlit one */
    return(s->origin > 0 && s->origin < NSASITEM
        && (sasitems[s->origin].use&USE_DOUSABLE) && called(word,s->origin));
}

static int
named(
const struct sasfloor *f,
int x,
int y,
int z,
const char *word,
int nth,
int hidden)
{
    int i=sasfloorat(f,x,y,z,hidden);
    short sofar=0;

    for (; i >= 0 && i < f->n && here(f,i,x,y,z) ; i++) {
        if (!hidden && (f->pile[i].slot.use&USE_HIDDEN)) {
            continue;
        }
        if (answers(word,&f->pile[i].slot)) {
            sofar=(short)(sofar+f->pile[i].slot.qty);
            if ((short)nth <= sofar) {
                return(i);
            }
        }
    }
    return(-1);
}

int
sasfloornamed(                      /* "torch", "gold#3"; -1 if none    */
const struct sasfloor *f,
int x,
int y,
int z,
const char *text)
{
    char word[NAMBUF];
    int nth, i;

    sasclean(text,word,&nth);
    i=named(f,x,y,z,word,nth,0);
    return(i >= 0 ? i : named(f,x,y,z,word,nth,1));
}

void
sasfloortake(                       /* qty 0 = all of it                */
struct sasfloor *f,
int i,
int qty)
{
    if (i < 0 || i >= f->n || (f->pile[i].slot.use&USE_FIXED)) {
        return;
    }
    if (qty && f->pile[i].slot.qty != (short)qty) {
        f->pile[i].slot.qty=(short)(f->pile[i].slot.qty-qty);
        return;
    }
    f->n--;
    if (f->n > i) {
        memmove(&f->pile[i],&f->pile[i+1],(f->n-i)*sizeof(f->pile[0]));
    }
    memset(&f->pile[f->n],0,sizeof(f->pile[0]));
}

#define CAT_DRINK    6              /* put down lit, taken up unlit     */
#define TREASURE_LO  65             /* the kinds the game hides         */
#define TREASURE_HI  69

static int                          /* GET_... before weights are asked */
handful(
const struct saschar *c,
const struct sasslot *s,
const char *word,                   /* the name as typed                */
int *asked,
int numbered)
{
    int item=s->item;

    if (c->equip[0].item > 0 && c->equip[1].item > 0) {
        return(GET_HANDSFULL);
    }
    /* "coins" without a number means a handful */
    if (!numbered && sasnamehit(sasmeant(word,1),sasitems[item].many)) {
        *asked=sasitems[item].handful;
    }
    if ((short)*asked > s->qty) {
        return(GET_NOTTHERE);
    }
    if (sasitems[item].handful < (short)*asked) {
        return(GET_TOOMANY);
    }
    return(GET_OK);
}

void
sastohand(                          /* into the free hand               */
struct saschar *c,
const struct sasslot *s,
int asked,
struct sasgot *g)
{
    struct sasslot *hand;
    int item=s->item;

    g->hand=(short)(c->equip[0].item ? 1 : 0);
    g->qty=(short)asked;
    hand=&c->equip[g->hand];
    *hand=*s;
    hand->qty=(short)asked;
    if (sasitems[item].category == CAT_DRINK) {
        hand->use&=~USE_LIT;
    }
    if (item >= TREASURE_LO && item <= TREASURE_HI) {
        hand->use&=~USE_HIDDEN;
        g->treasure=(short)item;
    }
}

void
sasgrab(                            /* take up thing i                  */
struct sasfloor *f,
int i,
struct saschar *c,
const char *word,                   /* the name as typed                */
int asked,                          /* how many                         */
int numbered,                       /* the player gave the number       */
const struct sasenv *env,
struct sasgot *g)
{
    struct sasslot *s;
    int lift;
    long pounds;

    memset(g,0,sizeof(*g));
    if (i < 0 || i >= f->n) {
        g->result=GET_NOTTHERE;
        return;
    }
    s=&f->pile[i].slot;
    if ((g->result=(short)handful(c,s,word,&asked,numbered)) != GET_OK) {
        return;
    }
    pounds=(short)((long)sasunitweight(s,env)*(short)asked/10);
    lift=(short)(sasability(c,0,env)*12);
    if (lift/2 < pounds) {
        g->result=GET_TOOHEAVY;
        return;
    }
    if ((short)(sasweight(c,env)+pounds) > lift) {
        g->result=GET_TOOMUCH;
        return;
    }
    sastohand(c,s,asked,g);
    sasfloortake(f,i,asked);
}

void
sasfetch(                           /* out of a sack or locker          */
struct sasslot *from,
struct saschar *c,
const char *word,
int asked,
int numbered,
struct sasgot *g)
{
    memset(g,0,sizeof(*g));
    if ((g->result=(short)handful(c,from,word,&asked,numbered)) != GET_OK) {
        return;
    }
    sastohand(c,from,asked,g);
    if (from->qty == (short)asked) { /* as shipped, no weight is checked */
        memset(from,0,sizeof(*from));
    }
    else {
        from->qty=(short)(from->qty-asked);
    }
}

int
sasslotis(                          /* does word name what is in it?    */
const struct sasslot *s,
const char *word)                   /* cleaned                          */
{
    return(answers(word,s));
}

int                                 /* item number, 0 = no such thing   */
sasitemfind(                        /* "long bow", "bow#2"              */
const char *text)
{
    char word[NAMBUF];
    int nth, i, n=0;

    sasclean(text,word,&nth);
    for (i=1 ; i < NSASITEM ; i++) {
        if (called(word,i) && ++n == nth) {
            return(i);
        }
    }
    return(0);
}

int                                 /* hand holding it, -1 = neither    */
sashandof(
const struct saschar *c,
const char *word)                   /* cleaned                          */
{
    int i;

    for (i=0 ; i < 2 ; i++) {
        if (answers(word,&c->equip[i])) {
            return(i);
        }
    }
    return(-1);
}

int                                 /* slot holding "name#n", -1 = none */
sasslotnamed(
const struct sasslot *s,
int n,
const char *text)
{
    char word[NAMBUF];
    int nth, i;
    short sofar=0;

    sasclean(text,word,&nth);
    for (i=0 ; i < n ; i++) {
        if (answers(word,&s[i])) {
            sofar=(short)(sofar+s[i].qty);
            if ((short)nth <= sofar) {
                return(i);
            }
        }
    }
    return(-1);
}

/*
 *  Swords & Sorcery: what lies about, kept over a shutdown
 *
 *  The file is the version in eight characters, then one 26-byte record for
 *  each thing: where it lies and what it is.
 */

#define TAGLEN 8

static saslong
worth(                              /* hidden in it: the thing inside   */
const struct sasslot *s)
{
    int item=s->item;

    if (s->use&USE_WORTHLESS) {
        return(0);
    }
    if (s->origin != 0 && (sasitems[s->origin].use&USE_DOUSABLE)) {
        item=s->origin;
    }
    return((saslong)sasitems[item].value);
}

int
sasfloorsave(                       /* things of no worth are let go    */
const struct sasfloor *f,
const char *path,
const char *tag)
{
    FILE *fp;
    char head[TAGLEN+1];
    int i;

    if (path[0] == '\0' || (fp=sasfile(path,"wb")) == NULL) {
        return(0);
    }
    sasfmt(head,sizeof(head),"%-8.8s",tag);
    if (fwrite(head,TAGLEN,1,fp) == 1) {
        for (i=0 ; i < f->n ; i++) {
            if (worth(&f->pile[i].slot) > 0
              && fwrite(&f->pile[i],sizeof(f->pile[i]),1,fp) != 1) {
                break;
            }
        }
    }
    fclose(fp);
    return(1);
}

int                                 /* 1 = a file of this version read  */
sasfloorload(
struct sasfloor *f,
const char *path,
const char *tag)
{
    FILE *fp;
    char head[TAGLEN+1];
    int ok=0;

    f->n=0;
    if (path[0] == '\0' || (fp=sasfile(path,"rb")) == NULL) {
        return(0);
    }
    memset(head,0,sizeof(head));
    if (fread(head,TAGLEN,1,fp) == 1
      && strncmp(head,tag,strlen(tag)) == 0) {
        ok=1;
        while (f->n < f->max
          && fread(&f->pile[f->n],sizeof(f->pile[0]),1,fp) == 1) {
            f->n++;
        }
    }
    fclose(fp);
    return(ok);
}

/*
 *  the slain: what they let go of and what is left lying.
 */

#define IT_REMAINS  130             /* corpse, figure, frozen, bones    */
#define CLS_MAGE      2             /* classes that memorise            */
#define CLS_CLERIC    3
#define CRT_CORPSE 0x80             /* sascrtdef flag: leaves a body    */

static void
drop(                               /* gently, to where they fell       */
const struct sasworld *w,
struct sasfloor *f,
const struct saschar *c,
struct sasslot *s,
const struct sasslain *h,
const struct sasenv *env)
{
    struct sasdrop d;

    sasdropper=c;
    sasdropit(f,w,c->x,c->y,c->z,s,1,env,&d);
    sasdropper=NULL;
    if (s->item > 0 && s->qty > 0 && h->dropped != NULL) {
        h->dropped(h->ctx,s,&d);
    }
    if (d.result != DROP_NOTHING) {
        memset(s,0,sizeof(*s));
    }
}

int                                 /* AFF_..., the way they ended      */
sasslain(                           /* the caller tells them first      */
const struct sasworld *w,
struct sasfloor *f,
struct saschar *c,
int how,                            /* AFF_DEAD, STONE, FROZEN or GONE  */
const struct sasslain *h,
const struct sasenv *env)
{
    struct sasslot body;
    int i;

    sasaffclear(c);
    if (h->memorised != NULL
      && (c->cls == CLS_MAGE || c->cls == CLS_CLERIC)) {
        memset(h->memorised,0,4);
    }
    if (w->cell(w->ctx,c->x,c->y,c->z) > 0
      && (w->flags(w->ctx,c->x,c->y,c->z)&TF_FIRE)) {
        how=AFF_GONE;
    }
    if (how != AFF_STONE && how != AFF_FROZEN && how != AFF_GONE) {
        how=AFF_DEAD;
    }
    if (how == AFF_DEAD) {          /* stone and ice keep hold          */
        drop(w,f,c,&c->equip[0],h,env);
        drop(w,f,c,&c->equip[1],h,env);
    }
    sasafflict(c,how,0,-1,0,0);
    if (c->kind >= 0 || (h->def != NULL && (h->def->flags&CRT_CORPSE))) {
        memset(&body,0,sizeof(body));
        sasmkitem(&body,IT_REMAINS+(how-AFF_DEAD),1,env);
        body.owner=c->id;
        drop(w,f,c,&body,h,env);
    }
    else if (how == AFF_DEAD) {
        sasspill(w,f,c,env,h->dropped,h->ctx);
    }
    c->rounds=(short)h->rounds;
    if (c->kind >= 0) {
        for (i=0 ; i < NPOOL ; i++) {
            sashurt(c,i,0,env);
        }
        c->xp=0;                    /* what was not yet a level         */
    }
    return(how);
}

#undef IT_REMAINS

/***************************************************************************
 *                                                                         *
 *   SASFLOOR.C                                                             *
 *                                                                         *
 *   Swords & Sorcery by Logicom                                           *
 *                                                                         *
 *   What a creature makes of the things and the dead lying about          *
 *                                                                         *
 ***************************************************************************/

#define CAT_BODY     10
#define IT_REMAINS  130              /* a corpse; other remains differ   */
#define BIGGEST       2              /* largest thing it will pocket     */

static int
onspot(
const struct sasfloor *f,
int i,
const struct saschar *c)
{
    return(i < f->n && f->pile[i].x == c->x && f->pile[i].y == c->y
        && f->pile[i].z == c->z);
}

static int
departed(const struct saschar *t)
{
    return(sasafflicted(t,AFF_DEAD) || sasafflicted(t,AFF_GONE)
        || sasafflicted(t,AFF_FROZEN) || sasafflicted(t,AFF_STONE));
}

static int                          /* t's remains where t fell, or -1  */
remains(
const struct sasfloor *f,
const struct saschar *t)
{
    int i=sasfloorat(f,t->x,t->y,t->z,1);

    for ( ; i >= 0 && onspot(f,i,t) ; i++) {
        const struct sasslot *s=&f->pile[i].slot;

        if (sasitems[s->item].category == CAT_BODY && s->owner == t->id) {
            return(i);
        }
    }
    return(-1);
}

static int
lootworth(const struct sasslot *s)       /* 0 = not worth stooping for       */
{
    if (s->use&1) {
        return(0);
    }
    if (s->origin > 0 && s->origin < NSASITEM
      && (sasitems[s->origin].use&0x200)) {
        return(sasitems[s->origin].value);
    }
    return(sasitems[s->item].value);
}

static int                          /* 0 = no room in the pack          */
pocket(
struct saschar *c,
const struct sasslot *s,
int qty)
{
    int i;

    for (i=0 ; i < NPACK ; i++) {
        if (c->pack[i].item == 0) {
            c->pack[i]=*s;
            c->pack[i].qty=(short)qty;
            return(1);
        }
        if (sasalikebutqty(s,&c->pack[i])) {
            c->pack[i].qty=(short)(c->pack[i].qty+qty);
            return(1);
        }
    }
    return(0);
}

int                                 /* 1 = it is off to where one fell  */
sasscent(
struct saschar *c,
const struct saslootenv *e)
{
    struct saschar *t;
    int i, k;

    if (!(e->env->creature(c)->flags&CRT_CARRION)
      || e->env->roll(1,100) > 25) {
        return(0);
    }
    for (i=0 ; (t=e->player(e->ctx,i)) != NULL ; i++) {
        if (!departed(t)) {
            continue;
        }
        k=remains(e->f,t);
        if (k >= 0 && e->f->pile[k].slot.item == IT_REMAINS
          && e->would(e->ctx,c,t->x,t->y,t->z)) {
            e->scent(e->ctx,c,t);
            return(1);
        }
    }
    return(0);
}

void
sasdevour(                          /* there is no raising them after   */
struct saschar *c,
struct saschar *t,
const struct saslootenv *e)
{
    int k;

    if (!departed(t) || (k=remains(e->f,t)) < 0) {
        return;
    }
    e->f->pile[k].slot.owner=0;
    if (t->kind >= 0) {
        t->state|=ST_LOST;
    }
    e->strip(e->ctx,t);
    e->devoured(e->ctx,c,t,e->f->pile[k].slot.item);
}

int                                 /* 1 = it took something            */
sasscavenge(
struct saschar *c,
const struct saslootenv *e)
{
    struct sasfloor *f=e->f;
    struct saschar *t;
    int i, item, qty;

    if (!(e->env->creature(c)->flags&CRT_GATHERS) || c->align == 0
      || e->env->roll(1,100) > 75) {
        return(0);
    }
    i=sasfloorat(f,c->x,c->y,c->z,0);   /* hidden ones too, if any show */
    for ( ; i >= 0 && onspot(f,i,c) ; i++) {
        struct sasslot *s=&f->pile[i].slot;

        item=s->item;
        if (item <= 0) {
            continue;
        }
        if (item == IT_REMAINS && (t=e->body(e->ctx,s->owner)) != NULL
          && e->strip(e->ctx,t)) {
            return(1);
        }
        s=&f->pile[i].slot;
        if (lootworth(s) <= 0 || sasitems[s->item].size > BIGGEST) {
            continue;
        }
        qty=(sasitems[item].handful >= s->qty ? s->qty
            : sasitems[item].handful);
        if (pocket(c,s,qty)) {
            e->took(e->ctx,c,item);
            sasfloortake(f,i,qty);
        }
        return(1);                   /* a full pack spends the turn too  */
    }
    return(0);
}

/*****************************************************************************
 *
 *  SASFLOOR.C                                      Swords & Sorcery
 *
 *  New things turning up about the world.
 *
 ****************************************************************************/

#define ROOMFOR     4               /* a quarter of the floor at most   */
#define APART       4               /* nothing lands this near anyone   */
#define CHEAP     100               /* dearer loose things are rare     */
#define RARE       95

#define CAT_WEAPON  7               /* never in the water               */
#define CAT_DEAR    8               /* rarer the dearer                 */
#define CAT_PLAIN   9

static const struct {               /* the hidden deposits              */
    short item, z, xlo, ylo, xhi, yhi, most, atonce;
} deposit[NDEPOSIT]={
    {65,0, 1,  1,192,160,450,50},
    {65,0,90, 30, 90, 30, 50,50},
    {66,0, 1,  1,192,160,100,25},
    {67,0, 1,  1,192,160, 50, 5},
    {68,0, 1,125,192,160, 10, 1},
    {69,0, 1,  1,192,160, 50, 5}
};

static int                          /* 1 = someone is close by          */
watched(
const struct saschar *(*each)(void *ctx, int i),
void *ctx,
int x,
int y,
int z)
{
    const struct saschar *c;
    int i;

    for (i=0 ; (c=each(ctx,i)) != NULL ; i++) {
        if (c->z == z && sasdistance(x,y,c->x,c->y) <= APART) {
            return(1);
        }
    }
    return(0);
}

static int                          /* 1 = a deposit lies hidden there  */
buried(
const struct sasfloor *f,
int x,
int y,
int z)
{
    int i=sasfloorat(f,x,y,z,1), d, total=0;

    if (i < 0) {
        return(0);
    }
    for ( ; i < f->n && f->pile[i].x == x && f->pile[i].y == y
      && f->pile[i].z == z ; i++) {
        for (d=0 ; d < NDEPOSIT ; d++) {
            if (deposit[d].item == f->pile[i].slot.item
              && (f->pile[i].slot.use&USE_HIDDEN)) {
                total+=f->pile[i].slot.qty;
            }
        }
    }
    return((short)total != 0);
}

/*
 *  As shipped: two deposits are of one kind, and what is found always
 *  counts against the first, so the second is laid only once.
 */
void
sasfound(                           /* treasure has come to hand        */
short lying[NDEPOSIT],
int item,
int qty)
{
    int i;

    for (i=0 ; i < NDEPOSIT ; i++) {
        if (deposit[i].item == item) {
            lying[i]=(short)(lying[i]-qty);
            return;
        }
    }
}

static void
loose(                              /* one thing, somewhere             */
struct sasfloor *f,
const struct sasworld *w,
const struct saschar *(*each)(void *ctx, int i),
void *ctx,
const struct sasenv *env)
{
    struct sasslot s;
    struct sasdrop d;
    int x, y, z, item, category;

    x=env->roll(1,w->width);
    y=env->roll(1,w->height);
    z=env->roll(-w->ground,w->levels-w->ground);
    if (w->cell(w->ctx,x,y,z) <= 0 || watched(each,ctx,x,y,z)) {
        return;
    }
    item=env->roll(1,NSASITEM-1);
    memset(&s,0,sizeof(s));
    sasmkitem(&s,item,1,env);
    if (item > 2) {
        category=sasitems[item].category;
        if (category == CAT_WEAPON) {
            if (w->flags(w->ctx,x,y,z)&TF_WATER) {
                return;
            }
        }
        else if (category == CAT_DEAR) {
            if (!(s.use&USE_VANISH) && !(s.use&0x01)
              && sasitems[s.item].value > CHEAP
              && env->roll(1,100) < RARE) {
                return;
            }
        }
        else if (category != CAT_PLAIN) {
            return;
        }
    }
    sasdropit(f,w,x,y,z,&s,1,env,&d);
}

static void
deposits(                           /* top up what is hidden            */
struct sasfloor *f,
const struct sasworld *w,
short lying[NDEPOSIT],
const struct sasenv *env)
{
    struct sasslot s;
    struct sasdrop d;
    int i, x, y, z, t, qty, most;

    for (i=0 ; i < NDEPOSIT ; i++) {
        if (lying[i] >= deposit[i].most) {
            continue;
        }
        x=env->roll(deposit[i].xlo,deposit[i].xhi);
        y=env->roll(deposit[i].ylo,deposit[i].yhi);
        z=deposit[i].z;
        t=w->cell(w->ctx,x,y,z);
        if ((t != 0x16 && t != 0x17 && t != 0x1a) || buried(f,x,y,z)) {
            continue;
        }
        most=deposit[i].atonce;
        if (lying[i]+most > deposit[i].most) {
            most=deposit[i].most-lying[i];
        }
        qty=env->roll(1,most);
        lying[i]=(short)(lying[i]+qty);
        memset(&s,0,sizeof(s));
        sasmkitem(&s,deposit[i].item,qty,env);
        s.use|=USE_HIDDEN;
        sasdropit(f,w,x,y,z,&s,1,env,&d);
    }
}

void
sasstrew(                           /* now and then                     */
struct sasfloor *f,
const struct sasworld *w,
short lying[NDEPOSIT],              /* hidden and not yet found         */
const struct saschar *(*each)(void *ctx, int i),  /* NULL ends          */
void *ctx,
const struct sasenv *env)
{
    int dice;

    if (f->max/ROOMFOR <= f->n) {
        return;
    }
    dice=sasdice(2,6,env);
    if (dice == 2 || dice == 12) {
        loose(f,w,each,ctx,env);
    }
    else {
        deposits(f,w,lying,env);
    }
}
