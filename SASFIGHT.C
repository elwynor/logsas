/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASFIGHT.C                                                             *
 *    Blows, afflictions, kills and what they are worth.                     *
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
#include "SASCORE.H"

#define ATTR_ARMOUR 12              /* sasbonus() attributes            */
#define ATTR_TOHIT  13
#define ATTR_DAMAGE 14
#define CAT_WEAPON   1
#define CAT_ARMOUR   3
#define CAT_SHIELD   4
#define SLOT_HEAD    4
#define SLOT_BODY    5
#define WF_NOPARRY   1              /* weapon row flags                 */
#include <string.h>
#include <ctype.h>
#include <stdio.h>

int
sasdice(                            /* n rolls of a die                 */
int n,
int sides,
const struct sasenv *env)
{
    int total=0;

    while (n-- > 0) {
        total+=env->roll(1,sides);
    }
    return((short)total);
}

static int
category(
int item)
{
    return(item > 0 && item < NSASITEM ? sasitems[item].category : 0);
}

static const struct sasweapon *
weaponrow(
int item)
{
    int row=(item > 0 && item < NSASITEM) ? sasitems[item].sub : 0;

    return(&sasweapons[row >= 0 && row < NSASWEAPON ? row : 0]);
}

static int
armourrow(                          /* protection value of one item     */
int item)
{
    int row=sasitems[item].sub;

    return(row >= 0 && row < NSASARMOUR ? sasarmours[row].protect : 0);
}

int
sasafflicted(
const struct saschar *c,
int type)
{
    int i;

    for (i=0 ; i < NAFFL ; i++) {
        if (c->affl[i].type == type && c->affl[i].wait <= 0) {
            return(1);
        }
    }
    return(0);
}

static int
inhand(                             /* weapon in hand n, or 0           */
const struct saschar *c,
int n)
{
    int item=c->equip[n].item, cat=category(item);

    return(cat == CAT_WEAPON || cat == IT_BOW ? item : 0);
}

static int
noparry(
int item)
{
    return(item != 0
        && ((weaponrow(item)->unk0a&WF_NOPARRY) || category(item) == IT_BOW));
}

int
sasparryitem(                       /* the weapon a character parries by*/
const struct saschar *c)
{
    int use=inhand(c,0), main=use, other=inhand(c,1);

    if (other > 0 && (main == 0 || (noparry(main) && !noparry(other)))) {
        use=other;
    }
    return(use);
}

static int
shieldheld(
const struct saschar *c)
{
    int i;

    for (i=0 ; i < NHANDS ; i++) {
        if (category(c->equip[i].item) == CAT_SHIELD) {
            return(c->equip[i].item);
        }
    }
    return(0);
}

int
sasprotect(                         /* how well armoured, percent       */
const struct saschar *c,
const struct sasenv *env)
{
    int total=0;

    if (category(c->equip[SLOT_HEAD].item) == CAT_ARMOUR) {
        total+=armourrow(c->equip[SLOT_HEAD].item);
    }
    if (category(c->equip[SLOT_BODY].item) == CAT_ARMOUR) {
        total+=armourrow(c->equip[SLOT_BODY].item);
    }
    if (total == 0 && c->race < 1) {
        total=env->creature(c)->natarmour;
    }
    return((short)(total+sasbonus(c,ATTR_ARMOUR,env)));
}

static int
defence(                            /* 2d6, then pct in pct+100         */
int pct,
const struct sasenv *env)
{
    int r=sasdice(2,6,env);

    if (r == 2) {
        return(0);
    }
    if (r == 12) {
        return(1);
    }
    pct=(short)pct < 0 ? 0 : (short)pct;
    return(env->roll(1,pct+100) <= pct);
}

int                                 /* one of HIT_...                   */
sasattack(
const struct saschar *attacker,
const struct saschar *target,
int weapon,                         /* item, 0 = bare, below 0 = thrown */
const struct sasenv *env)
{
    int hit, edge, block=0, parry, item, pct;

    if (sasdice(2,6,env) == 2) {
        return(HIT_FUMBLE);
    }
    if (env->effect(target,EFF_AURA)) {
        return(HIT_AURA);
    }
    if (weapon < 0) {
        if (env->shelter(target)) {
            return(HIT_FUMBLE);
        }
        block=1;                    /* a thrown thing cannot be parried */
        weapon=-weapon;
    }
    hit=sasbonus(attacker,ATTR_TOHIT,env);
    edge=target->level-attacker->level;
    edge=((edge < 0 ? 0 : edge)+4)/5;
    parry=sasparryitem(target);
    if (!sasafflicted(target,AFF_STUN) && !sasafflicted(target,AFF_PARALYSIS)) {
        if (target->race >= 1
          && defence(sasability(target,1,env)-hit,env)) {
            return(HIT_DODGED);
        }
        item=shieldheld(target);
        if (item > 0) {
            block=armourrow(item)+edge;
            if (defence(block-hit,env)) {
                return(HIT_BLOCKED);
            }
        }
        if (weapon != 0 && parry != 0 && block == 0) {
            pct=edge;
            switch (sasitems[parry].size) {
            case 2:
                pct+=5;
                break;
            case 3:
                pct+=15;
                break;
            case 4:
            case 5:
                pct+=25;
                break;
            }
            if (defence(pct-hit,env)) {
                return(HIT_PARRIED);
            }
        }
    }
    pct=sasprotect(target,env);
    pct-=(sasability(attacker,0,env)-20)/5;
    if (defence(pct-hit,env)) {
        return(HIT_ARMOUR);
    }
    if (target->kind < 0 && env->creature(target)->needplus > 0
      && (weapon == 0
       || weaponrow(weapon)->add < env->creature(target)->needplus)) {
        return(HIT_NOHARM);
    }
    return(sasdice(2,6,env) == 12 ? HIT_CRIT : HIT_HIT);
}

int
sasweaponhit(                       /* as shipped: no roll, always most */
int item)
{
    const struct sasweapon *w=weaponrow(item);

    return((short)(w->dice*w->sides+w->add));
}

int
sasdamage(
const struct saschar *attacker,
const struct saschar *target,
int base,
int result,
const struct sasenv *env)
{
    int dmg, i;

    dmg=(short)(base+sasbonus(attacker,ATTR_DAMAGE,env));
    if (result == HIT_CRIT) {
        dmg=(short)(dmg*2);
    }
    i=category(target->equip[SLOT_BODY].item) == CAT_ARMOUR
        || category(target->equip[SLOT_HEAD].item) == CAT_ARMOUR;
    if (i) {                        /* worn armour soaks a share        */
        dmg=(short)(dmg-(short)((dmg*(long)sasprotect(target,env)+50)/100));
    }
    return(dmg < 0 ? 0 : dmg);
}

int
sasseverity(                        /* 0 none, 1..5 by share, 6 kills   */
const struct saschar *c,
int damage,
const struct sasenv *env)
{
    int hp=saspool(c,0,0,env), i;

    if (damage <= 0) {
        return(0);
    }
    for (i=1 ; i <= 4 ; i++) {
        if ((short)((hp*(long)(20*i)+50)/100) > damage) {
            return(i);
        }
    }
    return(damage < hp ? 5 : 6);
}

int
sashurt(                            /* take from a pool                 */
struct saschar *c,
int pool,
int amount,                         /* 0 all, below 0 leaves -amount    */
const struct sasenv *env)
{
    int have=saspool(c,pool,0,env), take;

    if (have <= 0) {
        return(0);
    }
    if (amount == 0 || amount > have) {
        take=have;
    }
    else if (amount < 0) {
        take=(-amount < have) ? have+amount : 0;
    }
    else {
        take=amount;
    }
    c->pool[pool][0]=(short)(c->pool[pool][0]-take);
    return(1);
}

#undef CAT_WEAPON

/*
 *  ATTACK, SHOOT and THROW: one blow at someone, with what it does.
 */

#define CLS_GOOD        0           /* alignment                        */

#define CAT_WEAPON      1
#define CAT_BOW         2
#define WF_TWOHAND      2           /* weapon row flags                 */
#define WF_MISSILE      4
#define ST_BIT2         2
#define WF_THROWN       1

#define MSG_HANDSFULL 137
#define MSG_NOSUCH    141
#define MSG_NOTNOCKED 187
#define MSG_NOBOW     188
#define MSG_TWOHANDS  140
#define MSG_SHIFTED   220           /* your alignment has changed       */
#define MSG_NOUSE     231           /* bare hands cannot hurt it        */
#define MSG_DROPPED   248           /* others are told 247              */
#define MSG_NOHARM    249
#define MSG_LOOKS     297
#define MSG_KILLED    298

/* first of the three messages (you, them, onlookers) by sasattack result,
 * for a weapon and for bare hands */
static const short armed[9]={250,MSG_NOHARM,256,253,259,262,265,265,265};
static const short bare[9]={244,MSG_NOUSE,241,235,238,244,232,232,232};

/* at range the three are not in any one order: you, them, onlookers */
static const short shot[9][3]={
    {282,281,280},{MSG_NOHARM,0,0},{279,278,277},{271,272,273},{276,275,274},
    {282,281,280},{268,269,270},{268,269,270},{268,269,270}};
static const short thrown[9][3]={
    {250,296,295},{MSG_NOHARM,0,0},{294,293,292},{286,287,288},{291,290,289},
    {250,296,295},{283,284,285},{283,284,285},{283,284,285}};

static const struct sasweapon *
row(
int item)
{
    int n=(item > 0 && item < NSASITEM ? sasitems[item].sub : 0);

    return(&sasweapons[n >= 0 && n < NSASWEAPON ? n : 0]);
}

static int
health(                             /* 0 unhurt .. 6 dead               */
const struct saschar *c,
const struct sasenv *env)
{
    if (saspool(c,0,0,env) >= saspool(c,0,1,env)) {
        return(0);
    }
    return(6-sashealth(c,env));
}

static int                          /* 1 = something was let go         */
fumble(
const struct sasworld *w,
struct sasfloor *f,
struct saschar *c,
int hand,
const struct sasenv *env,
struct sasswung *o)
{
    int n, item;

    if (sasdice(2,6,env) != 2) {
        n=(short)(20-c->level*2);
        if (env->roll(1,100) > (n < 0 ? 0 : n)) {
            return(0);
        }
    }
    item=c->equip[hand].item;       /* a bow often saves itself         */
    if (item > 0 && item < NSASITEM && sasitems[item].category == CAT_BOW
      && env->roll(1,100) <= 75) {
        hand=!hand;
        item=c->equip[hand].item;
    }
    sasdropper=c;
    sasdropit(f,w,c->x,c->y,c->z,&c->equip[hand],0,env,&o->drop);
    sasdropper=NULL;
    if (o->drop.result == DROP_NOTHING) {
        return(0);
    }
    memset(&c->equip[hand],0,sizeof(c->equip[hand]));
    o->dropped=(short)item;
    return(1);
}

void
saswound(                           /* damage done, and who dies of it  */
struct saschar *c,
struct saschar *target,
int result,
const struct sasenv *env,
struct sasswung *o)
{
    long xp;

    if (o->damage == 0) {
        return;
    }
    sashurt(target,0,o->damage,env);
    xp=saskillxp(c,target,env);
    if (saspool(target,0,0,env) <= 0) {
        o->killed=1;                /* the host calls sasdie()          */
        if (c->kind >= 0 && target->align == CLS_GOOD) {
            o->shifted=(short)saskillcredit(c,target);
        }
        sasaward(c,xp,env);
    }
    else if (result == HIT_CRIT && sasdice(2,6,env) == 12) {
        o->affliction=(short)env->roll(2,5);    /* ... applies this     */
    }
    else {
        o->looks=(short)health(target,env);
    }
}

/*
 *  What the %s's of a blow's message stand for, in order: a attacker,
 *  t target, w weapon "an axe", p bare name (parried with, or dropped),
 *  h his or her, s how bad.  Letters beyond the last %s are unused.
 */
const char *
sasblowwords(
int msg,
int to,                             /* 0 you, 1 them, 2 onlookers       */
int item)                           /* the weapon, 0 = bare             */
{
    if (to == 0) {
        return(msg == 232 || msg == 265 ? "s" : msg == MSG_DROPPED ? "p" : "tp");
    }
    if (to == 1) {
        return("awp");
    }
    if (msg == MSG_DROPPED-1) {
        return("ahp");
    }
    return(item != 0 ? "atwtp" : "att");
}

/*
 *  The same for shooting and throwing, where each message has its own
 *  order.  Messages 268 to 296, by number.
 */
const char *
sasshotwords(
int msg)
{
    static const char *const at[29]={
        "s","as","tas",    "t","aw","atw",     "atwt","aw","t",
        "atwt","aw","t",   "atw","aw","",      "ps","aw","atw",
        "t","aw","awt",    "awtt","aw","t",    "awtt","aw","t",
        "awt","aw"
    };

    if (msg >= 268 && msg <= 296) {
        return(at[msg-268]);
    }
    return(msg == MSG_DROPPED ? "p" : msg == MSG_DROPPED-1 ? "ahp"
      : msg == 249 ? "t" : "");
}

void
sasswing(                           /* "attack orc", the target found   */
const struct sasworld *w,
struct sasfloor *f,
struct saschar *c,
struct saschar *target,
const struct sasenv *env,
struct sasswung *o)
{
    const struct sasweapon *p;
    int item, hand, full, result, base, n;

    memset(o,0,sizeof(*o));
    o->looks=-1;
    c->state&=~ST_BIT2;
    item=sasparryitem(c);
    if (item > 0 && item < NSASITEM
      && (sasitems[item].category == CAT_WEAPON
      || sasitems[item].category == CAT_BOW)) {
        p=row(item);
    }
    else {
        item=0;
        p=NULL;
    }
    hand=(c->equip[0].item == item ? 0 : 1);
    full=(c->equip[0].item > 0 && c->equip[1].item > 0);
    if (item <= 0 || (p->unk0a&WF_MISSILE)) {       /* bare hands       */
        if (full) {
            o->msg=MSG_HANDSFULL;
            return;
        }
        result=sasattack(c,target,0,env);
        if (result == HIT_HIT || result == HIT_CRIT) {
            n=(sasability(c,0,env)+24)/25;
            base=sasdice(n < 1 ? 1 : n,3,env);
            o->damage=(short)sasdamage(c,target,base,result,env);
        }
        o->msg=bare[result];
    }
    else {
        if ((p->unk0a&WF_TWOHAND) && full) {
            o->msg=MSG_TWOHANDS;
            o->item=(short)item;
            return;
        }
        o->item=(short)item;
        result=sasattack(c,target,item,env);
        if (result == HIT_FUMBLE && fumble(w,f,c,hand,env,o)) {
            o->msg=MSG_DROPPED;
            o->others=MSG_DROPPED-1;
            return;
        }
        if (result == HIT_HIT || result == HIT_CRIT) {
            base=(short)(p->dice*p->sides+p->add);  /* always the most  */
            o->damage=(short)sasdamage(c,target,base,result,env);
        }
        if (result == HIT_PARRIED) {
            o->parry=(short)sasparryitem(target);
        }
        o->msg=armed[result];
    }
    o->result=(short)result;
    if (o->damage != 0) {
        o->severity=(short)sasseverity(target,o->damage,env);
    }
    if (result != HIT_NOHARM) {
        o->them=(short)(o->msg+1);
        o->others=(short)(o->msg+2);
        saswound(c,target,result,env,o);
    }
}

static int                          /* 1 = the thing in hand fumbled    */
missile(                            /* a shot or a throw, up to landing */
const struct sasworld *w,
struct sasfloor *f,
struct saschar *c,
struct saschar *target,
int hand,
const short table[9][3],
const struct sasenv *env,
struct sasswung *o)
{
    const struct sasweapon *p;
    int result, base;

    o->item=c->equip[hand].item;
    p=row(o->item);
    result=sasattack(c,target,-o->item,env);
    o->result=(short)result;
    if (result == HIT_FUMBLE && fumble(w,f,c,hand,env,o)) {
        o->msg=MSG_DROPPED;
        o->others=MSG_DROPPED-1;
        return(1);
    }
    if (result == HIT_HIT || result == HIT_CRIT) {
        base=(short)(p->dice*p->sides+p->add);
        o->damage=(short)sasdamage(c,target,base,result,env);
    }
    o->msg=table[result][0];
    o->them=table[result][1];
    o->others=table[result][2];
    if (o->damage != 0) {
        o->severity=(short)sasseverity(target,o->damage,env);
    }
    saswound(c,target,result,env,o);
    return(0);
}

void
sasshoot(                           /* "shoot orc", the target found    */
const struct sasworld *w,
struct sasfloor *f,
struct saschar *c,
struct saschar *target,
const struct sasenv *env,
struct sasswung *o)
{
    int hand;

    memset(o,0,sizeof(*o));
    o->looks=-1;
    c->state&=~ST_BIT2;
    for (hand=0 ; hand < 2 ; hand++) {
        if (c->equip[hand].item > 0 && c->equip[hand].item < NSASITEM
          && sasitems[c->equip[hand].item].category == CAT_BOW) {
            break;
        }
    }
    if (hand == 2) {
        o->msg=MSG_NOBOW;
    }
    else if (!(c->state&ST_NOCKED)) {
        o->msg=MSG_NOTNOCKED;
    }
    else if (!missile(w,f,c,target,hand,shot,env,o)) {
        /* whatever the other hand holds is what was let fly */
        memset(&c->equip[!hand],0,sizeof(c->equip[0]));
    }
}

static int
underwater(
const struct sasworld *w,
int x,
int y,
int z)
{
    return(w->cell(w->ctx,x,y,z) > 0 && (w->flags(w->ctx,x,y,z)&TF_WATER));
}

static void
land(                               /* out of the hand, to x,y,z        */
const struct sasworld *w,
struct sasfloor *f,
struct saschar *c,
int hand,
int x,
int y,
int z,
const struct sasenv *env,
struct sasswung *o)
{
    struct sasslot s=c->equip[hand];

    memset(&c->equip[hand],0,sizeof(c->equip[hand]));
    o->landed=s.item;
    sasdropper=c;
    sasdropit(f,w,x,y,z,&s,0,env,&o->drop);
    sasdropper=NULL;
}

void
sasthrow(                           /* "throw x at orc", both found     */
const struct sasworld *w,
struct sasfloor *f,
struct saschar *c,
struct saschar *target,
int hand,                           /* from sasthrowcmd()               */
const struct sasenv *env,
struct sasswung *o)
{
    int item=c->equip[hand].item;

    memset(o,0,sizeof(*o));
    o->looks=-1;
    c->state&=~ST_BIT2;
    if (underwater(w,c->x,c->y,c->z)) {
        land(w,f,c,hand,c->x,c->y,c->z,env,o);
    }
    else if (item > 0 && item < NSASITEM
      && (sasitems[item].category == CAT_WEAPON
      || sasitems[item].category == CAT_BOW)
      && (row(item)->unk0a&WF_THROWN)) {
        if (!missile(w,f,c,target,hand,thrown,env,o)) {
            if (o->result == HIT_HIT || o->result == HIT_CRIT) {
                memset(&c->equip[hand],0,sizeof(c->equip[hand]));
            }
            else {
                land(w,f,c,hand,target->x,target->y,c->z,env,o);
            }
        }
    }
    else {                          /* not a weapon: just lobbed over   */
        land(w,f,c,hand,target->x,target->y,c->z,env,o);
    }
}

int                                 /* 0 = not understood               */
sasthrowcmd(
const struct sasworld *w,
struct sasfloor *f,
struct saschar *c,
const char *args,                   /* the words after THROW            */
const struct sasenv *env,
struct sasthrowing *o)
{
    const char *p=args, *q, *end=NULL, *rest=NULL;
    char word[SASWORD], name[NAMBUF];
    int dir=0, side, x, y;

    memset(o,0,sizeof(*o));
    o->put.looks=-1;
    sasstarts(&p,"the");
    for (q=p ; !sascmdend(q) ; ) {  /* "... at someone"                 */
        const char *next=sasword(q,word);

        if (sassame(word,"at")) {
            end=q;
            rest=next;
            break;
        }
        q=next;
    }
    if (end != NULL) {
        if (sascmdend(rest)) {
            return(0);
        }
        o->at=rest;
    }
    else {
        if (sascmdend(p)) {
            return(0);
        }
        for (q=p ; !sascmdend(q) ; ) {
            const char *next=q;

            dir=sasdirword(&next);
            if (dir > 0) {
                end=q;
                rest=next;
                break;
            }
            q=sasword(q,word);
        }
        if (end == NULL) {
            const char *after=p;

            dir=c->facing;
            for (end=p ; !sascmdend(end) ; ) {
                end=sasword(end,word);
            }
            sascopyname(p,end,o->name);
            /* a double space inside the name is not understood */
            if (!sasstarts(&after,o->name) || !sascmdend(after)) {
                return(0);
            }
        }
        else if (!sascmdend(rest)) {
            return(0);
        }
    }
    sascopyname(p,end,o->name);
    sasclean(o->name,name,NULL);
    o->hand=(short)sasnamedhand(c,name,&side);
    if (o->at != NULL) {
        if (o->hand < 0) {
            o->put.msg=MSG_NOSUCH;
        }
        return(1);
    }
    if (o->hand < 0) {
        return(0);                  /* only AT says there is no such    */
    }
    x=c->x+sasdirx[dir >= 0 && dir < 9 ? dir : 0];
    y=c->y+sasdiry[dir >= 0 && dir < 9 ? dir : 0];
    if (w->cell(w->ctx,x,y,c->z) > 0
      && (w->flags(w->ctx,x,y,c->z)&TF_SOLID)) {
        x=c->x;
        y=c->y;
    }
    land(w,f,c,o->hand,x,y,c->z,env,&o->put);
    return(1);
}

/*
 *  afflictions, death, and what a creature's attack does.
 */

void (*sastold)(struct saschar *c, int type);   /* set by the game   */

#define RACE_UNPARALYSED 3
#define ATTR_SAVE        5          /* sasbonus() attribute             */

static int
inforce(                            /* entry of this type now running   */
const struct saschar *c,
int type)
{
    int i;

    for (i=0 ; i < NAFFL ; i++) {
        if (c->affl[i].type == type && c->affl[i].wait <= 0) {
            return(i);
        }
    }
    return(-1);
}

int                                 /* 1 = it takes hold at once        */
sasafflict(
struct saschar *c,
int type,
int wait,                           /* ticks before it takes hold       */
int time,
int amount,
int every)
{
    struct sasaffl *a;
    int i;

    if (wait > 0) {
        wait++;
    }
    i=inforce(c,type);
    if (i >= 0) {
        a=&c->affl[i];
        if (type != AFF_PARALYSIS && type != AFF_STUN) {
            a->time=(short)(a->time+time);
            if (a->amount < amount) {
                a->amount=(short)amount;
            }
        }
        return(0);
    }
    memmove(&c->affl[1],&c->affl[0],(NAFFL-1)*sizeof(c->affl[0]));
    a=&c->affl[0];
    a->type=(short)type;
    a->wait=(short)wait;
    a->time=(short)time;
    a->amount=(short)amount;
    a->every=(short)every;
    a->count=0;
    if (wait == 0 && sastold != NULL) {
        sastold(c,type);
    }
    return(wait == 0);
}

void
sasaffdrop(
struct saschar *c,
int i)
{
    if (i >= 0 && i < NAFFL) {
        memmove(&c->affl[i],&c->affl[i+1],(NAFFL-1-i)*sizeof(c->affl[0]));
        memset(&c->affl[NAFFL-1],0,sizeof(c->affl[0]));
    }
}

void
sasaffclear(                        /* as shipped: misses every other   */
struct saschar *c)                  /* neighbour as the list moves up   */
{
    int i;

    for (i=0 ; i < NAFFL ; i++) {
        if (c->affl[i].type > 0) {
            sasaffdrop(c,i);
        }
    }
}

unsigned                            /* 1<<type for each now taking hold */
sasafftick(
struct saschar *c,
const struct sasenv *env)
{
    unsigned began=0;
    int i;

    for (i=0 ; i < NAFFL ; i++) {
        struct sasaffl *a=&c->affl[i];

        if (a->type == 0) {
            break;
        }
        if (a->wait > 0) {
            if (a->wait == 1) {
                began|=1u<<(a->type&15);
                if (sastold != NULL) {
                    sastold(c,a->type);
                }
            }
            a->wait--;
            continue;
        }
        if (a->count > 0) {
            a->count--;
            continue;
        }
        a->count=a->every;
        if (a->type == AFF_POISON) {
            sashurt(c,0,a->amount,env);
            if (--a->amount <= 0) {
                a->time=0;
            }
        }
        else if (a->type == AFF_DISEASE) {
            sashurt(c,0,a->amount++,env);
        }
        if (a->time > 0) {
            a->time--;
        }
        if (a->time == 0) {
            sasaffdrop(c,i);        /* and the next one waits a tick    */
        }
    }
    return(began);
}

void
sasdie(                             /* room and belongings: the caller  */
struct saschar *c,
int how,                            /* AFF_DEAD, STONE, FROZEN or GONE  */
const struct sasenv *env)
{
    int i;

    sasaffclear(c);
    if (how != AFF_STONE && how != AFF_FROZEN && how != AFF_GONE) {
        how=AFF_DEAD;
    }
    sasafflict(c,how,0,-1,0,0);
    if (c->kind >= 0) {
        for (i=0 ; i < 3 ; i++) {
            sashurt(c,i,0,env);
        }
        c->xp=0;
    }
}

static const struct sasaffvar *     /* the row, if the target catches it*/
caught(
const struct sasprofile *p,
struct saschar *target,
int type,
const struct sasenv *env)
{
    const struct sasaffvar *v;
    int n=p->variant[type-1], r, pct;

    if (n <= 0 || n >= sasnaffvar[type]) {
        return(NULL);
    }
    v=&sasaffvars[type][n];
    r=env->roll(1,100);
    if (r > (v->chance < 0 ? 0 : v->chance)) {
        return(NULL);
    }
    if (!(v->flags&AFV_NOSAVE)) {
        r=sasdice(2,6,env);         /* the saving throw                 */
        if (r == 12) {
            return(NULL);
        }
        if (r != 2) {
            pct=sasability(target,ATTR_SAVE,env);
            pct=(short)pct < 0 ? 0 : (short)pct;
            if (env->roll(1,pct+100) <= pct) {
                return(NULL);
            }
        }
    }
    return(v);
}

static void
suffer(
struct saschar *target,
struct sasblow *blow,
int type,
int wait,
int time,
int amount,
int every)
{
    sasafflict(target,type,wait,time,amount,every);
    blow->took|=(unsigned short)(1u<<type);
}

static void
finish(                             /* the target has no hit points     */
struct saschar *attacker,
struct saschar *target,
int how,
struct sasblow *blow,
const struct sasenv *env)
{
    sasdie(target,how,env);
    saskillcredit(attacker,target);
    blow->took|=(unsigned short)(1u<<how);
}

void
sascreatureblow(
struct saschar *attacker,           /* a creature with a profile        */
struct saschar *target,
int attack,                         /* 0 to NATTACK-1                   */
const struct sasenv *env,
struct sasblow *blow)
{
    const struct sasprofile *p;
    const struct sasaffvar *v;
    int row=env->creature(attacker)->profile, result=0, n;
    saslong spa;

    memset(blow,0,sizeof(*blow));
    if (row < 0 || row >= NSASPROFILE || attack < 0 || attack >= NATTACK) {
        return;
    }
    p=&sasprofiles[row];
    spa=p->special[attack];
    if (spa&SPA_SURE) {
        result=sasdice(2,6,env) == 12 ? HIT_CRIT : HIT_HIT;
    }
    if (spa&SPA_SPELL) {
        blow->spell=1;              /* cast by the caller               */
    }
    else {
        result=sasattack(attacker,target,0,env);
    }
    blow->result=(short)result;
    if (result != HIT_HIT && result != HIT_CRIT) {
        return;
    }
    if (p->least[attack] > 0) {
        n=env->roll(p->least[attack],p->most[attack]);
        blow->damage=(short)sasdamage(attacker,target,n,result,env);
        sashurt(target,0,blow->damage,env);     /* as shipped: 0 = all  */
    }
    if (saspool(target,0,0,env) <= 0) {
        finish(attacker,target,AFF_DEAD,blow,env);
        return;
    }
    if ((spa&SPA_POISON) && (v=caught(p,target,AFF_POISON,env)) != NULL) {
        suffer(target,blow,AFF_POISON,v->wait,-1,env->roll(v->lo,v->hi),5);
    }
    if ((spa&SPA_DISEASE) && (v=caught(p,target,AFF_DISEASE,env)) != NULL) {
        suffer(target,blow,AFF_DISEASE,v->wait,-1,env->roll(v->lo,v->hi),5);
    }
    if ((spa&(SPA_PARALYSE|SPA_GRIP))
      && (v=caught(p,target,AFF_PARALYSIS,env)) != NULL) {
        n=env->roll(v->lo,v->hi);
        if ((spa&SPA_GRIP) || target->race != RACE_UNPARALYSED) {
            suffer(target,blow,AFF_PARALYSIS,0,n,0,0);
        }
    }
    if ((spa&SPA_STONE) && caught(p,target,AFF_STONE,env) != NULL) {
        finish(attacker,target,AFF_STONE,blow,env);
    }
    if ((spa&SPA_STUN) && (v=caught(p,target,AFF_STUN,env)) != NULL) {
        suffer(target,blow,AFF_STUN,0,env->roll(v->lo,v->hi),0,0);
    }
    if ((spa&SPA_KILL) && caught(p,target,AFF_DEAD,env) != NULL) {
        finish(attacker,target,AFF_DEAD,blow,env);
    }
}

#define NTEMPLE          3
#define ALIGN_FALLEN     3
#define ABILITY_ALWAYS   4          /* constitution always suffers      */
#define ABILITY_LEAST    5          /* this low and there is no return  */
#define POOL_HP          0
#define POOL_MP          1
#define POOL_EN          2

int
sasrestore(                         /* give back n points, below 0 all  */
struct saschar *c,
int pool,
int n,
const struct sasenv *env)
{
    int have=saspool(c,pool,0,env), max=saspool(c,pool,1,env);

    if (n == 0 || have >= max) {
        return(0);
    }
    if (n < 0) {
        c->pool[pool][0]=(short)(c->pool[pool][0]+max-have);
    }
    else {
        if ((short)(have+n) > max) {
            n-=(short)(have+n)-max;
        }
        c->pool[pool][0]=(short)(c->pool[pool][0]+n);
    }
    return(1);
}

static void
wither(                             /* a pool keeps 90% of its maximum  */
struct saschar *c,
int pool,
const struct sasenv *env)
{
    int max=saspool(c,pool,1,env);
    int keep=(short)((max*90L+50)/100);

    if (keep == 0
      || (pool == POOL_MP && c->cls != 2 && c->cls != 3)) {
        return;
    }
    c->pool[pool][1]=(short)(c->pool[pool][1]+keep
        -saspool(c,pool,1,env));
    c->pool[pool][0]=c->pool[pool][1];
}

static int
lost(
struct saschar *c)
{
    c->state|=ST_LOST;
    return(0);
}

void
sasrevive(                          /* brought back where it lies       */
struct saschar *c,
const struct sasenv *env)
{
    sasrestore(c,POOL_HP,-1,env);
    sashurt(c,POOL_HP,(short)saspool(c,POOL_HP,0,env)/2,env);
    sasrestore(c,POOL_EN,-1,env);
    sashurt(c,POOL_EN,-1,env);      /* one point of energy              */
    sasrestore(c,POOL_MP,-1,env);
    sashurt(c,POOL_MP,0,env);       /* and no magic                     */
    c->state&=~ST_DROPPED;
    sasaffclear(c);
}

int                                 /* 0 = gone for good                */
sasraise(
struct saschar *c,
const struct sasenv *env,
int *temple)                        /* out: 1 to 3, where they wake     */
{
    int i;

    if ((c->state&ST_LOST) || c->align == ALIGN_FALLEN) {
        return(lost(c));
    }
    for (i=0 ; i < NABILITY ; i++) {
        if (i == ABILITY_ALWAYS || env->roll(1,100) <= 25) {
            c->ability[i]--;
        }
        if (c->ability[i] <= ABILITY_LEAST) {
            return(lost(c));
        }
    }
    wither(c,POOL_HP,env);
    if (saspool(c,POOL_HP,1,env) <= 0) {
        return(lost(c));
    }
    wither(c,POOL_EN,env);
    wither(c,POOL_MP,env);
    c->gold/=2;

    sasrestore(c,POOL_HP,-1,env);
    sashurt(c,POOL_HP,(short)saspool(c,POOL_HP,0,env)/2,env);
    sasrestore(c,POOL_EN,-1,env);
    sashurt(c,POOL_EN,-1,env);      /* one point of energy              */
    sasrestore(c,POOL_MP,-1,env);
    sashurt(c,POOL_MP,0,env);       /* and no magic                     */
    c->state&=~ST_DROPPED;
    sasaffclear(c);
    *temple=env->roll(1,NTEMPLE);
    return(1);
}

#undef ALIGN_FALLEN

/***************************************************************************
 *                                                                         *
 *   SASFIGHT.C                                                             *
 *                                                                         *
 *   Swords & Sorcery by Logicom                                           *
 *                                                                         *
 *   Who is told when an affliction takes hold, and in what words          *
 *                                                                         *
 ***************************************************************************/

static const char *const word[16]={
    "","poisoned","diseased","cursed","paralyzed","sleeping","weak",
    "unconscious","stunned","blind","deaf","intoxicated","dead","petrified",
    "frozen","eradicated"
};

int                                 /* what the one afflicted is told:  */
sasaffown(                          /* a message number, 0 for nothing  */
int type)
{
    if (type == AFF_POISON || type == AFF_DISEASE) {
        return(MSG_FLSICK);
    }
    return(type == AFF_STONE ? MSG_FSTIFF : 0);
}

int                                 /* 1 = onlookers are told this line */
sasaffsays(
char *line,                         /* NEWSIZ                           */
const char *name,
int type)
{
    switch (type) {
    case AFF_PARALYSIS:
    case AFF_STUN:
        sasfmt(line,NEWSIZ,"%.40s is %s.\r",name,word[type]);
        break;
    case AFF_STONE:
        sasfmt(line,NEWSIZ,"%.40s has turned to stone.\r",name);
        break;
    case AFF_FROZEN:
    case AFF_GONE:
        sasfmt(line,NEWSIZ,"%.40s has been %s.\r",name,word[type]);
        break;
    default:
        return(0);
    }
    line[0]=(char)toupper((unsigned char)line[0]);
    return(1);
}

/*
 *  what a kill is worth, and what it costs the killer.
 */

#define ALIGN_GOOD     0
#define ALIGN_NEUTRAL  1
#define ALIGN_FALLEN   3            /* after repeated good kills        */

/* by the victim's level, 0 to 19 and above */
static const short xpbase[20]={5,10,20,35,60,90,150,225,375,600,900,1000,1300,
    1500,1800,2100,2400,3000,4000,5000};
static const short xpperhp[20]={1,2,3,4,5,6,7,8,10,12,14,15,16,17,18,20,22,25,
    30,35};
static const short xpbig[20]={2,4,8,15,25,40,75,125,175,300,450,575,700,800,
    950,1100,1250,1550,2100,2600};
static const short xpsmall[20]={25,35,45,55,65,75,125,175,275,400,600,725,850,
    1025,1200,1400,1600,2000,2500,3000};

static int
hasattack(                          /* profile row has attack i         */
const struct sascrtdef *d,
int i)
{
    const struct sasprofile *p;

    if (d->profile <= 0 || d->profile >= NSASPROFILE) {
        return(0);
    }
    p=&sasprofiles[d->profile];
    return(p->most[i] > 0 || p->msg[i] > 0 || p->special[i] > 0);
}

static int
strong(                             /* attacks that hit hard            */
const struct sascrtdef *d)
{
    const struct sasprofile *p=&sasprofiles[0];
    int i, sum=0;

    if (d->profile > 0 && d->profile < NSASPROFILE) {
        p=&sasprofiles[d->profile];
    }
    if (d->nattacks > 1) {
        for (i=0 ; i < d->nattacks && i < NATTACK ; i++) {
            sum=(short)(sum+p->most[i]);
        }
        return(sum > (d->nattacks == 2 ? 30 : d->nattacks == 3 ? 36 : 42));
    }
    for (i=0 ; i < NATTACK ; i++) {
        if (p->most[i] > 24) {
            return(1);
        }
    }
    return(0);
}

long                                /* experience for killing victim    */
saskillxp(
const struct saschar *killer,       /* may be NULL                      */
const struct saschar *victim,
const struct sasenv *env)
{
    const struct sascrtdef *d;
    saslong xp;
    int lvl, i;

    if (victim->kind >= 0) {
        return(0);                  /* nothing for killing a player     */
    }
    if (killer != NULL && killer->align == ALIGN_GOOD
      && victim->align == ALIGN_GOOD) {
        return(0);
    }
    d=env->creature(victim);
    lvl=victim->level > 19 ? 19 : victim->level < 0 ? 0 : victim->level;
    xp=xpbase[lvl]+(saslong)saspool(victim,0,1,env)*xpperhp[lvl];
    if (d->nattacks > 3) {
        xp+=xpbig[lvl];
    }
    if (d->natarmour > 60) {
        xp+=xpbig[lvl];
    }
    for (i=0 ; i < NATTACK ; i++) {
        if (hasattack(d,i)) {
            xp+=xpbig[lvl];         /* as shipped: once, then stop      */
            break;
        }
        if (d->profile >= 0 && d->profile < NSASPROFILE
          && sasprofiles[d->profile].special[i] > 0) {
            xp+=xpsmall[lvl];
        }
    }
    if (strong(d)) {
        xp+=xpsmall[lvl];
    }
    return(xp);
}

void
sasaward(                           /* players only                     */
struct saschar *c,
long xp,
const struct sasenv *env)
{
    static const int prime[]={0,0,2,3,1};   /* str, int, per, dex       */

    if (c->kind < 0) {
        return;
    }
    if (c->cls >= 1 && c->cls <= 4
      && sasability(c,prime[c->cls],env) > 20) {
        xp+=(saslong)(((saslong)xp*10+50)/100);
    }
    if ((saslong)xp > 0) {
        c->xp=(saslong)(c->xp+xp);
    }
}

int                                 /* 1 = the killer's alignment moved */
saskillcredit(
struct saschar *killer,
const struct saschar *victim)
{
    if (killer->kind < 0 || victim->align != ALIGN_GOOD) {
        return(0);
    }
    killer->goodkills++;
    if (killer->align == ALIGN_GOOD) {
        killer->align=ALIGN_NEUTRAL;
        return(1);
    }
    if (killer->goodkills >= 3 && killer->align == ALIGN_NEUTRAL) {
        killer->align=ALIGN_FALLEN;
        return(1);
    }
    return(0);
}
