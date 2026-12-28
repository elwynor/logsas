/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASSHOP.C                                                              *
 *    The townspeople: shops and talk.                                       *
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
#include <stdio.h>
#include <string.h>
#include "SASCORE.H"

#define SHOP_JUNK     4             /* buys anything, sells it on       */
#define SHOP_TANNER   7
#define IT_CORPSE_   130
#define IT_ARROWS    129            /* a bundle of them                 */

#define MSG_CANTPAY  398
#define MSG_NOSTOCK  399
#define MSG_NOCOUNTER 400
#define MSG_CANTCOME 401
#define MSG_COMING   402
#define MSG_BUSY     403
#define MSG_NOTTHERE 404
#define MSG_NOCORPSE 405
#define MSG_NOHIDE   406
#define MSG_HIDEFEE  407
#define MSG_CANTTAN  408
#define MSG_NODEAL   394
#define MSG_NOIDEA   395
#define MSG_WORTH    396
#define MSG_NOVALUE  397

#define SAY_HELLO      0            /* what kind of answer              */
#define SAY_BOUGHT     1
#define SAY_SOLD       2
#define SAY_CANNOT     3
#define SAY_WHAT       4

static const unsigned char goods[NSHOP][NSTOCK]={
    {0},
    {58,59,60,56},
    {94,96,99,125,126,129,107,108,109,111,112,113,115,118,120,121},
    {71,72,73,74,77,79,81,80,82,83,84,85},
    {0},
    {13,7,29,23,38,3,10},
    {61,63,64,62},
    {0}
};

void
sasshopstock(                       /* fill the shelves                 */
struct sasshops *s,
const struct sasenv *env)
{
    int shop, i;

    memset(s,0,sizeof(*s));
    for (shop=1 ; shop < NSHOP ; shop++) {
        for (i=0 ; i < NSTOCK ; i++) {
            if (goods[shop][i] > 0) {
                sasmkitem(&s->stock[shop][i],goods[shop][i],1,env);
            }
        }
    }
}

/*
 *  SHOPS.SAV: for each shop its number and a count (two bytes each), then
 *  that many 20-byte slots; a zero number ends the file.
 */
int                                 /* 0 = not read, stock as far as got*/
sasshopload(
struct sasshops *s,
const char *path)
{
    FILE *fp;
    short shop, count;
    int i, ok=1;

    memset(s,0,sizeof(*s));
    if ((fp=sasfile(path,"rb")) == NULL) {
        return(0);
    }
    while (ok) {
        if (fread(&shop,sizeof(shop),1,fp) != 1) {
            ok=0;
        }
        else if (shop == 0) {
            break;
        }
        else if (shop < 0 || shop >= NSHOP
          || fread(&count,sizeof(count),1,fp) != 1 || count > NSTOCK) {
            ok=0;
        }
        else {
            for (i=0 ; i < count && ok ; i++) {
                ok=(fread(&s->stock[shop][i],sizeof(struct sasslot),1,fp) == 1);
            }
        }
    }
    fclose(fp);
    return(ok);
}

int
sasshopsave(
const struct sasshops *s,
const char *path)
{
    FILE *fp;
    short shop, count=NSTOCK;
    int ok=1;

    if ((fp=sasfile(path,"wb")) == NULL) {
        return(0);
    }
    for (shop=1 ; shop < NSHOP && ok ; shop++) {
        ok=fwrite(&shop,sizeof(shop),1,fp) == 1
            && fwrite(&count,sizeof(count),1,fp) == 1
            && fwrite(s->stock[shop],sizeof(struct sasslot),NSTOCK,fp)
                == NSTOCK;
    }
    shop=0;
    ok=ok && fwrite(&shop,sizeof(shop),1,fp) == 1;
    return(fclose(fp) == 0 && ok);
}

void
sasshopopen(                        /* as saved, or else freshly filled */
struct sasshops *s,
const char *path,
const struct sasenv *env)
{
    if (!sasshopload(s,path)) {
        sasshopstock(s,env);
    }
}

static void
answer(                             /* something in their own words     */
const struct sasmerchant *m,
int kind,
const struct sasenv *env,
struct sasdeal *o)
{
    static const short first[5]={379,385,382,388,391};

    if (m->def->unk32[2+kind] > 0) {
        o->reply=(short)(first[kind]+env->roll(1,3)-1);
    }
}

static int                          /* the item inside, else the thing  */
what(
const struct sasslot *s)
{
    return((sasitems[s->origin].use&USE_DOUSABLE) && s->origin != 0
        ? s->origin : s->item);
}

static saslong
price(
const struct sasslot *s)
{
    return((s->use&USE_WORTHLESS) ? 0 : (saslong)sasitems[what(s)].value);
}

static int
counter(                            /* one beside the customer?         */
const struct sasmerchant *m,
const struct saschar *c,
short *x,
short *y,
struct sasdeal *o)
{
    if (!sasbeside(m->world,c,TERR_COUNTER,x,y)) {
        o->msg=MSG_NOCOUNTER;
        return(0);
    }
    return(1);
}

static int                          /* put what was asked for in temp   */
pick(
const struct sasmerchant *m,
struct sasshops *s,
const char *word,
const struct sasenv *env,
struct sasslot *temp)
{
    int shop=m->def->unk7a[2], item=m->def->unk7a[3], i;
    struct sasslot one;

    if (shop > 0) {
        for (i=0 ; i < NSTOCK ; i++) {
            if (s->stock[shop][i].item > 0
              && sasslotis(&s->stock[shop][i],word)) {
                *temp=s->stock[shop][i];
                return(1);
            }
        }
    }
    else if (item > 0) {            /* one who has a single thing       */
        memset(&one,0,sizeof(one));
        one.item=(short)item;
        if (sasslotis(&one,word)) {
            sasmkitem(temp,item,1,env);
            return(1);
        }
    }
    return(0);
}

static void
handover(                           /* paid for and put down            */
const struct sasmerchant *m,
struct saschar *c,
struct sasslot *temp,
int x,
int y,
int z,
const struct sasenv *env,
struct sasdeal *o)
{
    saslong cost=price(temp);

    o->item=(short)what(temp);
    o->price=cost;
    if (c->gold < cost) {
        o->msg=MSG_CANTPAY;
        return;
    }
    if (temp->item == IT_ARROWS) {
        temp->item=ITEM_ARROW;
        temp->qty=12;
    }
    else {
        temp->qty=1;
    }
    o->given=temp->item;
    sasdropper=c;
    sasdropit(m->floor,m->world,x,y,z,temp,1,env,&o->drop);
    sasdropper=NULL;
    c->gold-=cost;
    answer(m,SAY_SOLD,env,o);
}

static void
sellto(                             /* "SELL": they sell to you         */
const struct sasmerchant *m,
struct sasshops *s,
struct saschar *c,
const char *word,
const struct sasenv *env,
struct sasdeal *o)
{
    struct sasslot temp;
    short x, y;

    memset(&temp,0,sizeof(temp));
    if (!pick(m,s,word,env,&temp)) {
        answer(m,SAY_CANNOT,env,o);
        return;
    }
    if (m->def->unk7a[2] != 0) {
        /* no counter: nothing is said, unlike buying and prices */
        if (sasbeside(m->world,c,TERR_COUNTER,&x,&y)) {
            handover(m,c,&temp,x,y,c->z,env,o);
        }
        return;
    }
    if (m->busy) {
        o->msg=MSG_BUSY;
    }
    else if (m->self->x == c->x && m->self->y == c->y && m->self->z == c->z) {
        handover(m,c,&temp,m->self->x,m->self->y,m->self->z,env,o);
    }
    else if (m->reach != NULL && m->reach(m->ctx,c->x,c->y,c->z)) {
        o->msg=MSG_COMING;
        o->come=COME_SELL;
    }
    else {
        o->msg=MSG_CANTCOME;
    }
}

static void
buyfrom(                            /* "BUY" or "APPRAISE"              */
const struct sasmerchant *m,
struct sasshops *s,
struct saschar *c,
const char *word,                   /* as typed                         */
int asking,
const struct sasenv *env,
struct sasdeal *o)
{
    int shop=m->def->unk7a[2], i, item, pct=0, cat;
    struct sasslot *thing;
    saslong value=-1;
    short x, y;

    if (shop <= 0) {
        answer(m,SAY_CANNOT,env,o);
        return;
    }
    if (!counter(m,c,&x,&y,o)) {
        return;
    }
    if ((i=sasfloornamed(m->floor,x,y,c->z,word)) < 0) {
        o->msg=MSG_NOTTHERE;
        return;
    }
    thing=&m->floor->pile[i].slot;
    item=what(thing);
    cat=sasitems[item].category;
    if (shop == 6 && cat == 9) {
        pct=40;
    }
    else if (shop == 5 && cat == 8) {
        pct=95;
    }
    else if ((shop == 2 && (cat == 1 || cat == 2))
      || (shop == 3 && cat == 3)) {
        pct=40;
    }
    else if (shop == SHOP_JUNK) {   /* 30%, unless marked for full price */
        value=price(thing);
        if (!(thing->use&USE_FULLPRICE)) {
            pct=30;
        }
    }
    if (pct > 0) {
        value=(saslong)((price(thing)*pct+50)/100);
    }
    o->item=(short)item;
    o->price=value;
    if (value > 0) {
        if (asking) {
            o->msg=MSG_WORTH;
            return;
        }
        if (shop == SHOP_JUNK && !(thing->use&USE_FULLPRICE)) {
            memmove(&s->stock[shop][1],&s->stock[shop][0],
                (NSTOCK-1)*sizeof(struct sasslot));
            s->stock[shop][0]=*thing;
            s->stock[shop][0].owner=0;
        }
        sasfloortake(m->floor,i,1);
        o->taken=1;
        c->gold+=value;
        answer(m,SAY_BOUGHT,env,o);
    }
    else if (value == 0) {
        o->msg=MSG_NOVALUE;
    }
    else {
        o->msg=(short)(asking ? MSG_NOIDEA : MSG_NODEAL);
        o->plural=1;
    }
}

static void
pricelist(
const struct sasmerchant *m,
const struct sasshops *s,
const struct saschar *c,
const struct sasenv *env,
struct sasdeal *o)
{
    int shop=m->def->unk7a[2], i, n=0;
    short x, y;

    if (shop == 0) {
        answer(m,SAY_CANNOT,env,o);
        return;
    }
    if (!counter(m,c,&x,&y,o)) {
        return;
    }
    for (i=0 ; i < NSTOCK ; i++) {
        n+=(s->stock[shop][i].item > 0);
    }
    if (n == 0) {
        o->msg=MSG_NOSTOCK;
        return;
    }
    for (i=0 ; i < n ; i++) {       /* a gap would hide the last ones   */
        if (s->stock[shop][i].item > 0) {
            o->line[o->nline].item=(short)what(&s->stock[shop][i]);
            o->line[o->nline].price=price(&s->stock[shop][i]);
            o->nline++;
        }
    }
    o->listed=1;
}

void
sastan(                             /* at the tanner, once together     */
const struct sasmerchant *m,
struct saschar *c,
int asking,                         /* only the price                   */
const struct sasenv *env,
struct sasdeal *o)
{
    int i, hide=0;
    struct sasslot *thing;
    saslong fee;

    i=sasflooritem(m->floor,m->self->x,m->self->y,m->self->z,IT_CORPSE_);
    if (i < 0) {
        o->msg=MSG_NOCORPSE;
        return;
    }
    thing=&m->floor->pile[i].slot;
    if (m->hide != NULL) {
        hide=m->hide(m->ctx,thing->owner);
    }
    if (hide <= 0) {
        o->msg=MSG_NOHIDE;
        return;
    }
    fee=(saslong)sasitems[hide].value/3;
    o->item=(short)hide;
    o->price=fee;
    if (asking) {
        o->msg=MSG_HIDEFEE;
    }
    else if (c->gold < fee) {
        o->msg=MSG_CANTTAN;
    }
    else {
        sasmkitem(thing,hide,1,env);
        c->gold-=fee;
        o->tanned=1;
        answer(m,SAY_SOLD,env,o);
    }
}

void
sasshoparrive(                      /* walked over, as was asked        */
const struct sasmerchant *m,
struct saschar *c,
int errand,                         /* MIND_SELL, MIND_TAN, MIND_QUOTE  */
const struct sasenv *env,
struct sasdeal *o)
{
    struct sasslot temp;

    memset(o,0,sizeof(*o));
    if (errand&MIND_SELL) {         /* the one thing they carry         */
        memset(&temp,0,sizeof(temp));
        sasmkitem(&temp,m->def->unk7a[3],1,env);
        handover(m,c,&temp,c->x,c->y,c->z,env,o);
    }
    else if (errand&MIND_TAN) {
        sastan(m,c,(errand&MIND_QUOTE) != 0,env,o);
    }
}

static void
tanner(
const struct sasmerchant *m,
struct saschar *c,
int asking,
const struct sasenv *env,
struct sasdeal *o)
{
    if (m->def->unk7a[2] != SHOP_TANNER) {
        answer(m,SAY_CANNOT,env,o);
        return;
    }
    if (m->busy) {
        o->msg=MSG_BUSY;
    }
    else if (m->self->x == c->x && m->self->y == c->y && m->self->z == c->z) {
        sastan(m,c,asking,env,o);
    }
    else if (m->reach != NULL && m->reach(m->ctx,c->x,c->y,c->z)) {
        o->msg=MSG_COMING;
        o->come=(short)(asking ? COME_QUOTE : COME_TAN);
    }
    else {
        o->msg=MSG_CANTCOME;
    }
}

static void
rest(                               /* the words up to the end          */
const char *p,
char name[NAMBUF])
{
    const char *end=p;
    char word[SASWORD];

    while (!sascmdend(end)) {
        end=sasword(end,word);
    }
    sascopyname(p,end,name);
}

void
sasshopsay(                         /* "<name>, words" to a townsperson */
const struct sasmerchant *m,
struct sasshops *s,
struct saschar *c,
const char *words,
const struct sasenv *env,
struct sasdeal *o)
{
    const char *p=words;
    char name[NAMBUF];

    memset(o,0,sizeof(*o));
    if (sasstarts(&p,"hi") || sasstarts(&p,"hello")) {
        answer(m,SAY_HELLO,env,o);
        return;
    }
    if (sasstarts(&p,"show")) {
        if (sasstarts(&p,"prices")) {
            pricelist(m,s,c,env,o);
            return;
        }
    }
    else {
        if (sasstarts(&p,"buy") && !sascmdend(p)) {
            rest(p,name);
            buyfrom(m,s,c,name,0,env,o);
            return;
        }
        if (sasstarts(&p,"sell") && !sascmdend(p)) {
            rest(p,name);
            sellto(m,s,c,name,env,o);
            return;
        }
        if (sasstarts(&p,"appraise") && !sascmdend(p)) {
            if (sasstarts(&p,"hide")) {
                tanner(m,c,1,env,o);
            }
            else {
                rest(p,name);
                buyfrom(m,s,c,name,1,env,o);
            }
            return;
        }
        if (sasstarts(&p,"remove hide") && sascmdend(p)) {
            tanner(m,c,0,env,o);
            return;
        }
    }
    answer(m,SAY_WHAT,env,o);
}

/***************************************************************************
 *                                                                         *
 *   SASSHOP.C                                                             *
 *                                                                         *
 *   Swords & Sorcery by Logicom                                           *
 *                                                                         *
 *   What a creature says of its own accord, and the noises it makes       *
 *                                                                         *
 ***************************************************************************/

#define HOW_TOLD      1              /* sasvoice.how bits                */
#define HOW_SHOUT     2
#define HOW_LEAD      4

static int
anything(const struct sasvoice *v)   /* does it have a word or a noise   */
{
    int i;

    for (i=0 ; i < NVOICE ; i++) {
        if (v->say[i] > 0 || v->noise[i] > 0) {
            return(1);
        }
    }
    return(0);
}

int                                  /* 1 = it has something to say now  */
sasvoiced(
struct saschar *c,
const struct sastalkenv *e)
{
    const struct sasvoice *v=&sasvoices[e->env->creature(c)->unk32[1]];
    struct sasmind *m=e->mind(e->ctx,c);
    int n, said, sound;

    if (!anything(v)) {
        return(0);
    }
    if (m->wait < 0 && ++m->wait < 0) {
        return(0);
    }
    if (m->step <= 0 && e->env->roll(1,100) > (v->chance < 0 ? 0 : v->chance)) {
        return(0);
    }
    if (v->random) {
        n=e->env->roll(1,NVOICE)-1;
    }
    else {
        n=m->step;
        if (++m->step >= NVOICE) {
            m->step=0;
        }
    }
    said=v->say[n];
    sound=v->noise[n];
    if (said == 0 && sound == 0 && !v->random) {
        m->step=0;
        return(0);
    }
    if (said < 0 || sound < 0) {     /* a pause, for as many turns       */
        m->wait=(short)((said < sound ? said : sound)+1);
        return(0);
    }
    m->wait=(short)n;                /* which one is to be spoken        */
    return(1);
}

void
sastalk(
struct saschar *c,
const struct sastalkenv *e)
{
    const struct sasvoice *v=&sasvoices[e->env->creature(c)->unk32[1]];
    int n;

    if (!sasvoiced(c,e)) {
        return;
    }
    n=e->mind(e->ctx,c)->wait;
    if (v->say[n] > 0) {
        e->say(e->ctx,c,v->say[n],
            (v->how[n]&HOW_TOLD) ? TALK_TOLD
            : (v->how[n]&HOW_SHOUT) ? TALK_SHOUTS : TALK_SAYS);
    }
    if (v->noise[n] > 0) {
        e->noise(e->ctx,c,v->noise[n],(v->how[n]&HOW_LEAD) != 0,
            v->nearest[n],v->farthest[n]);
    }
}
