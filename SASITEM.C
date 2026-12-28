/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASITEM.C                                                              *
 *    GET, DROP, WEAR, EAT, READ: what is held and carried.                  *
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

#include <ctype.h>
#include <stddef.h>
#include <string.h>
#include "SASCORE.H"

#define MSG_HANDSFULL 137
#define MSG_TOOMANY   145
#define MSG_NOTSOMANY 149
#define MSG_NOTINSACK 158
#define MSG_NOLOCKER  161
#define MSG_NOGOLD    163           /* not that much in the locker      */
#define MSG_NOTINLOCK 165
#define MSG_NOCOUNTER 174
#define MSG_NOALTAR   175

static const signed char nextx[4]={0,0,1,-1};
static const signed char nexty[4]={1,-1,0,0};

int
sasalike(                              /* but for case                     */
const char *a,
const char *b)
{
    for ( ; *a != '\0' || *b != '\0' ; a++, b++) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return(0);
        }
    }
    return(1);
}

int
sashowmany(                         /* "3", "a", "an" before the name   */
const char **p,
short *qty,
short *numbered)
{
    const char *s;
    long n=0;
    int sign=1;

    *numbered=0;
    *qty=1;
    if (sascmdend(*p)) {
        return(0);
    }
    s=sasblank(*p);
    if (isdigit((unsigned char)*s)
      || (*s == '-' && isdigit((unsigned char)s[1]))) {
        if (*s == '-') {
            sign=-1;
            s++;
        }
        while (isdigit((unsigned char)*s)) {
            n=n*10+*s++-'0';
        }
        *qty=(short)(n*sign);       /* as shipped, large numbers wrap   */
        if (*qty <= 0) {
            *qty=1;
            return(0);
        }
        *numbered=1;
        *p=sasblank(s);
    }
    else {
        sasstarts(p,"a");
        sasstarts(p,"an");
        sasstarts(p,"the");
    }
    return(!sascmdend(*p));
}

const char *                        /* where word stands, or NULL       */
sasupto(
const char *p,
const char *want)
{
    char word[SASWORD];

    while (!sascmdend(p)) {
        sasword(p,word);
        if (sasalike(word,want)) {
            return(sasblank(p));
        }
        p=sasword(p,word);
    }
    return(NULL);
}

void
sascopyname(                        /* p up to end, spaces squeezed     */
const char *p,
const char *end,
char *out)
{
    int n=0;

    for (p=sasblank(p) ; p < end && *p != '\0' && n < SASGETNAME-1 ; p++) {
        if (*p == ' ' && (p[1] == ' ' || p[1] == '\0' || p+1 == end)) {
            continue;
        }
        out[n++]=*p;
    }
    out[n]='\0';
}

static int
terrain(
const struct sasworld *w,
int x,
int y,
int z)
{
    return(w->cell(w->ctx,x,y,z));
}

int                                 /* found a square of kind beside c  */
sasbeside(
const struct sasworld *w,
const struct saschar *c,
int kind,
short *x,
short *y)
{
    int d, k;

    for (k=kind ; k <= kind+1 ; k++) {
        for (d=0 ; d < 4 ; d++) {
            if (terrain(w,c->x+nextx[d],c->y+nexty[d],c->z) == k) {
                *x=(short)(c->x+nextx[d]);
                *y=(short)(c->y+nexty[d]);
                return(1);
            }
        }
    }
    return(0);
}

static void
outof(                              /* from the sack or the locker      */
struct sasslot *store,
struct saschar *c,
int none,
struct sasfetched *o)
{
    int i=sasslotnamed(store,NPACK,o->name);

    if (i < 0) {
        o->msg=(short)none;
        return;
    }
    sasfetch(&store[i],c,o->name,o->qty,o->numbered,&o->got);
    switch (o->got.result) {
    case GET_HANDSFULL:
        o->msg=MSG_HANDSFULL;
        break;
    case GET_NOTTHERE:
        o->msg=MSG_NOTSOMANY;
        break;
    case GET_TOOMANY:
        o->msg=MSG_TOOMANY;
        break;
    default:
        o->from=FROM_HELD;
    }
}

static void
drawgold(
struct saschar *c,
struct saslocker *l,
struct sasfetched *o)
{
    saslong amount=(o->numbered ? (saslong)o->qty : l->gold);

    if (l->gold < amount) {
        o->msg=MSG_NOGOLD;
        return;
    }
    l->gold-=amount;
    c->gold+=amount;
    o->from=FROM_GOLD;
}

static void
onfurniture(                        /* a counter or an altar beside     */
const struct sasworld *w,
const struct saschar *c,
int kind,
int none,
struct sasfetched *o)
{
    if (sasbeside(w,c,kind,&o->x,&o->y)) {
        o->z=c->z;
        o->from=FROM_FLOOR;
    }
    else {
        o->msg=(short)none;
    }
}

int                                 /* 0 = not understood               */
sasget(
const struct sasworld *w,
struct saschar *c,
struct saslocker *l,
const char *args,                   /* the words after GET or TAKE      */
struct sasfetched *o)
{
    const char *p=args, *from;
    char word[SASWORD];

    memset(o,0,sizeof(*o));
    if (sasstarts(&p,"off")) {
        o->from=FROM_OFF;
        return(1);
    }
    if (!sashowmany(&p,&o->qty,&o->numbered)) {
        return(0);
    }
    from=sasupto(p,"from");
    if (from == NULL) {
        for (from=p ; !sascmdend(from) ; ) {
            from=sasword(from,word);
        }
        sascopyname(p,from,o->name);
        o->x=c->x;
        o->y=c->y;
        o->z=c->z;
        o->from=FROM_FLOOR;
        return(1);
    }
    sascopyname(p,from,o->name);
    p=sasword(from,word);
    sasstarts(&p,"the");
    if (sasstarts(&p,"sack")) {
        outof(c->pack,c,MSG_NOTINSACK,o);
    }
    else if (sasstarts(&p,"locker")) {
        if (terrain(w,c->x,c->y,c->z) != TERR_LOCKER) {
            o->msg=MSG_NOLOCKER;
        }
        else if (sasalike(o->name,"gold")) {
            drawgold(c,l,o);
        }
        else {
            outof(l->slot,c,MSG_NOTINLOCK,o);
        }
    }
    else if (sasstarts(&p,"counter")) {
        onfurniture(w,c,TERR_COUNTER,MSG_NOCOUNTER,o);
    }
    else if (sasstarts(&p,"altar")) {
        onfurniture(w,c,TERR_ALTAR,MSG_NOALTAR,o);
    }
    else {
        return(0);
    }
    return(1);
}

void
saswhat(                            /* "get what from altar?"           */
const char *line,                   /* the whole command                */
char *out,
int size)
{
    char word[SASWORD];
    const char *piece;
    int n=0;

    while (!sascmdend(line)) {
        if (saspronoun(line)) {
            piece="what";
            line=sasword(line,word);
        }
        else {
            line=sasword(line,word);
            piece=word;
        }
        while (*piece != '\0' && n < size-3) {
            out[n++]=*piece++;
        }
        if (!sascmdend(line) && n < size-3) {
            out[n++]=' ';
        }
    }
    out[n++]='?';
    out[n++]='\r';
    out[n]='\0';
}

#undef MSG_HANDSFULL
#undef MSG_NOTSOMANY
#undef MSG_NOLOCKER
#undef MSG_NOCOUNTER

/*
 *  DROP, PUT and PLACE: what leaves a hand, and where to.  What
 *  falls to the floor is let go of by SASFLOOR.C.
 */

#define MSG_NOSUCH    141           /* you aren't holding that          */
#define MSG_EMPTYHAND 142
#define MSG_NOTSOMANY 144
#define MSG_SACKFULL  157
#define MSG_TOOBIG    160           /* for the sack                     */
#define MSG_NOLOCKER  161
#define MSG_NOTTHATMUCH 164         /* gold                             */
#define MSG_LOCKFULL  166
#define MSG_NOCOUNTER 174

static const short racesize[NRACE_SIZES]={5,3,2,3,2,2};

int
sasbodysize(                        /* how big c is                     */
const struct saschar *c,
const struct sasenv *env)
{
    if (c->kind < 0 && c->race < 1) {
        return(env->creature(c)->unk7a[0]);
    }
    return(c->race >= 0 && c->race < NRACE_SIZES ? racesize[c->race] : 0);
}

int
sasslotsize(                        /* over 2 will not go in a sack     */
const struct sasslot *s,
const struct sasenv *env)
{
    int size;

    if (sasitems[s->item].category != IT_CORPSE) {
        return(sasitems[s->item].size);
    }
    size=env->corpsesize(s->owner);
    return(size < 0 ? 7 : size);
}

int                                 /* -1 = nothing by that name        */
sasnamedhand(                       /* "right", "left" or a thing held  */
const struct saschar *c,
const char *word,                   /* cleaned                          */
int *side)                          /* 0 or 1 if a hand was named       */
{
    const char *p=word;
    int hand;

    *side=(sasstarts(&p,"right") ? 0 : (sasstarts(&p,"left") ? 1 : -1));
    if (*side < 0) {
        return(sashandof(c,word));
    }
    hand=(c->equip[*side].item > 0 ? *side : -1);
    if (hand >= 0) {
        sasit=c->equip[hand].item;
    }
    return(hand);
}

static int                          /* 1, or 0 = none, -1 = not so many */
holding(
struct saschar *c,
struct sasplaced *o)
{
    char word[NAMBUF];
    int side, hand;
    short qty;

    sasclean(o->name,word,NULL);
    hand=sasnamedhand(c,word,&side);
    if (hand < 0) {
        o->msg=(short)(side >= 0 ? MSG_EMPTYHAND : MSG_NOSUCH);
        return(0);
    }
    o->hand=(short)hand;
    o->item=c->equip[hand].item;
    qty=c->equip[hand].qty;
    /* the hand named, or the plural, means all of them */
    if (!o->numbered && (side >= 0
      || sasnamehit(sasmeant(word,1),sasitems[o->item].many))) {
        o->qty=qty;
    }
    if (o->qty > qty) {
        o->msg=MSG_NOTSOMANY;
        return(-1);
    }
    return(1);
}

static void
letgo(                              /* out of the hand                  */
struct saschar *c,
const struct sasplaced *o)
{
    struct sasslot *s=&c->equip[o->hand];

    if (o->qty == 0 || s->qty == o->qty) {
        memset(s,0,sizeof(*s));
    }
    else {
        s->qty=(short)(s->qty-o->qty);
    }
}

static void
setdown(                            /* ready for sasdropit()            */
struct saschar *c,
int x,
int y,
int z,
int gentle,
struct sasplaced *o)
{
    o->slot=c->equip[o->hand];
    if (o->qty > 0) {
        o->slot.qty=o->qty;
    }
    letgo(c,o);
    o->x=(short)x;
    o->y=(short)y;
    o->z=(short)z;
    o->gentle=(short)gentle;
    o->what=PUT_DOWN;
}

int
sasalikebutqty(                     /* may they be counted together?    */
const struct sasslot *a,
const struct sasslot *b)
{
    return(a->item == b->item && a->value == b->value
        && a->charges == b->charges && a->owner == b->owner
        && a->origin == b->origin && a->use == b->use && a->flags == b->flags
        && (long)a->qty+b->qty > 0);  /* as shipped, may wrap after */
}

static struct sasslot *             /* where it went, NULL = no room    */
stow(
struct sasslot *store,
const struct sasslot *s,
int qty)
{
    int i;

    for (i=0 ; i < NPACK ; i++) {
        if (store[i].item == 0) {
            store[i]=*s;
            store[i].qty=(short)qty;
            return(&store[i]);
        }
        if (sasalikebutqty(s,&store[i])) {
            store[i].qty=(short)(store[i].qty+qty);
            return(&store[i]);
        }
    }
    return(NULL);
}

static void
intostore(
struct saschar *c,
struct sasslot *store,
int full,
int sack,
struct sasplaced *o)
{
    struct sasslot *to=stow(store,&c->equip[o->hand],o->qty);

    if (to == NULL) {
        o->msg=(short)full;
        return;
    }
    letgo(c,o);
    if (sack && (to->use&(USE_LIGHT|USE_LIT)) == (USE_LIGHT|USE_LIT)
      && to->origin > 0 && to->origin < NSASITEM
      && (sasitems[to->origin].use&USE_DOUSABLE)) {
        to->origin=0;
        o->doused=1;
    }
    if (sasitems[to->item].category == IT_CORPSE) {
        to->owner=0;                /* as shipped: whose it was is lost */
    }
    o->what=PUT_STOWED;
}

static void
drawer(                             /* gold into the locker             */
struct saschar *c,
struct saslocker *l,
struct sasplaced *o)
{
    saslong amount=(o->numbered ? (saslong)o->qty : c->gold);

    if (c->gold < amount) {
        o->msg=MSG_NOTTHATMUCH;
        return;
    }
    l->gold+=amount;
    c->gold-=amount;
    o->what=PUT_GOLD;
}

int                                 /* 0 = not understood               */
sasdropcmd(
struct saschar *c,
const char *args,                   /* the words after DROP             */
const struct sasenv *env,
struct sasplaced *o)
{
    const char *p=args, *end;
    char word[SASWORD];

    (void)env;
    memset(o,0,sizeof(*o));
    if (!sashowmany(&p,&o->qty,&o->numbered)) {
        return(0);
    }
    for (end=p ; !sascmdend(end) ; ) {
        end=sasword(end,word);
    }
    sascopyname(p,end,o->name);
    o->what=PUT_DONE;
    switch (holding(c,o)) {
    case 1:
        setdown(c,c->x,c->y,c->z,0,o);
        break;
    case -1:
        o->what=0;
        return(0);                  /* as shipped, unlike PUT           */
    }
    return(1);
}

int                                 /* 0 = not understood               */
sasput(
const struct sasworld *w,
struct saschar *c,
struct saslocker *l,
const char *args,                   /* the words after PUT or PLACE     */
const struct sasenv *env,
struct sasplaced *o)
{
    const char *p=args, *at;
    char word[SASWORD];
    short x, y;

    memset(o,0,sizeof(*o));
    if (sasstarts(&p,"on")) {
        o->what=PUT_WEAR;
        return(1);
    }
    if (!sashowmany(&p,&o->qty,&o->numbered)) {
        return(0);
    }
    if ((at=sasupto(p,"in")) != NULL || (at=sasupto(p,"into")) != NULL
      || (at=sasupto(p,"inside")) != NULL) {
        sascopyname(p,at,o->name);
        o->what=PUT_DONE;
        if (sasalike(o->name,"gold")) {
            p=sasword(at,word);
            sasstarts(&p,"the");
            if (!sasstarts(&p,"locker") || !sascmdend(p)) {
                o->what=0;
                return(0);
            }
            if (w->cell(w->ctx,c->x,c->y,c->z) != TERR_LOCKER) {
                o->msg=MSG_NOLOCKER;
            }
            else {
                drawer(c,l,o);
            }
            return(1);
        }
        if (holding(c,o) <= 0) {
            return(1);
        }
        p=sasword(at,word);
        sasstarts(&p,"the");
        if (sasstarts(&p,"sack")) {
            if (sasslotsize(&c->equip[o->hand],env) > 2) {
                o->msg=MSG_TOOBIG;
            }
            else {
                intostore(c,c->pack,MSG_SACKFULL,1,o);
            }
            return(1);
        }
        if (sasstarts(&p,"locker")) {
            if (w->cell(w->ctx,c->x,c->y,c->z) != TERR_LOCKER) {
                o->msg=MSG_NOLOCKER;
            }
            else {
                intostore(c,l->slot,MSG_LOCKFULL,0,o);
            }
            return(1);
        }
    }
    else if ((at=sasupto(p,"down")) != NULL) {
        sascopyname(p,at,o->name);
        o->what=PUT_DONE;
        if (holding(c,o) <= 0) {
            return(1);
        }
        if (sascmdend(sasword(at,word))) {
            setdown(c,c->x,c->y,c->z,1,o);
            return(1);
        }
    }
    else if ((at=sasupto(p,"on")) != NULL || (at=sasupto(p,"onto")) != NULL) {
        sascopyname(p,at,o->name);
        o->what=PUT_DONE;
        if (holding(c,o) <= 0) {
            return(1);
        }
        p=sasword(at,word);
        sasstarts(&p,"the");
        if (sasstarts(&p,"counter")) {
            if (sascmdend(p)) {
                if (sasbeside(w,c,TERR_COUNTER,&x,&y)) {
                    setdown(c,x,y,c->z,1,o);
                }
                else {
                    o->msg=MSG_NOCOUNTER;
                }
                return(1);
            }
        }
        else if (sasstarts(&p,"altar")) {
            if (sascmdend(p)) {
                return(1);          /* as shipped, nothing happens      */
            }
        }
        else if (sasstarts(&p,"ground")) {
            if (sascmdend(p)) {
                setdown(c,c->x,c->y,c->z,1,o);
                return(1);
            }
        }
        else {
            return(1);
        }
    }
    o->what=0;
    return(0);
}

#undef MSG_NOSUCH

/*
 *  WEAR, REMOVE, DRAW (ready) and SHEATHE (belt).
 */

#define IUSE_BELT   0x400           /* may hang on the belt             */
#define IUSE_RING   0x800
#define IUSE_NOWEAR 0x1000
#define IUSE_SLOT7  0x2000
#define IUSE_SLOT6  0x4000
#define IUSE_SLOT8  0x8000u
#define ITF_WORN    1               /* body armour and the like         */
#define ITF_RING_SUB 5              /* category worn in slot 4          */
#define IT_ARROWS   128             /* bolts that stack on the belt     */

#define WORN_FIRST  2               /* slots 0 and 1 are the hands      */

#define MSG_WORNALREADY 133
#define MSG_CANTWEAR  134
#define MSG_NOTWORN   135
#define MSG_RINGSFULL 136
#define MSG_HANDSFULL 137
#define MSG_NOSUCH    141
#define MSG_BELTFULL  169
#define MSG_CANTBELT  170
#define MSG_NOTONBELT 171
#define MSG_HANDSBUSY 138
#define MSG_NOBOW     184
#define MSG_ONEARROW  185
#define MSG_NOARROWS  186
#define CAT_BOW       2

static int                          /* 0 = nothing was named            */
thing(                              /* the words after the articles     */
const char *args,
int articles,                       /* 0 none, 1 "the", 3 "a" "an" too  */
struct sasdressed *o)
{
    const char *p=args, *end;
    char word[SASWORD];

    memset(o,0,sizeof(*o));
    if (articles > 1) {
        sasstarts(&p,"a");
        sasstarts(&p,"an");
    }
    if (articles > 0) {
        sasstarts(&p,"the");
    }
    if (sascmdend(p)) {
        return(0);
    }
    for (end=p ; !sascmdend(end) ; ) {
        end=sasword(end,word);
    }
    sascopyname(p,end,o->name);
    return(1);
}

static int                          /* -1 = not held, msg set           */
held(
const struct saschar *c,
struct sasdressed *o)
{
    char word[NAMBUF];
    int side, hand;

    sasclean(o->name,word,NULL);
    hand=sasnamedhand(c,word,&side);
    if (hand < 0) {
        o->msg=MSG_NOSUCH;
    }
    return(hand);
}

static void
emptyhand(
struct saschar *c,
int hand,
int qty)                            /* 0 = all of it                    */
{
    struct sasslot *s=&c->equip[hand];

    if (qty == 0 || s->qty == qty) {
        memset(s,0,sizeof(*s));
    }
    else {
        s->qty=(short)(s->qty-qty);
    }
}

static int                          /* 0 = can't be worn                */
place(                              /* the slot an item is worn in      */
const struct saschar *c,
int item)
{
    const struct sasitemdef *def=&sasitems[item];
    int i;

    if (def->flags&ITF_WORN) {
        return(def->category == ITF_RING_SUB ? 4 : 5);
    }
    if (def->use&IUSE_SLOT6) {
        return(6);
    }
    if (def->use&IUSE_SLOT7) {
        return(7);
    }
    if (def->use&IUSE_SLOT8) {
        return(8);
    }
    if (def->use&IUSE_RING) {
        for (i=0 ; i < NRINGS ; i++) {
            if (c->ring[i].item == 0) {
                return(NEQUIP+i);
            }
        }
        return(-1);
    }
    return(0);
}

int                                 /* 0 = not understood               */
saswear(                            /* also "put on"                    */
struct saschar *c,
const char *args,
struct sasdressed *o)
{
    struct sasslot *to;
    int hand, item, at;

    if (!thing(args,1,o)) {
        return(0);
    }
    if ((hand=held(c,o)) < 0) {
        return(1);
    }
    item=c->equip[hand].item;
    if (sasitems[item].use&IUSE_NOWEAR) {
        return(1);                  /* as shipped, without a word       */
    }
    at=place(c,item);
    if (at < 0) {
        o->msg=MSG_RINGSFULL;
        return(1);
    }
    if (at == 0) {
        o->msg=MSG_CANTWEAR;
        o->item=(short)item;
        return(1);
    }
    to=(at < NEQUIP ? &c->equip[at] : &c->ring[at-NEQUIP]);
    if (to->item > 0) {
        o->msg=MSG_WORNALREADY;
        o->item=to->item;
        return(1);
    }
    *to=c->equip[hand];
    to->qty=1;
    emptyhand(c,hand,1);
    return(1);
}

static int                          /* 1 = that was the one             */
takeoff(
struct saschar *c,
struct sasslot *s,
struct sasdressed *o)
{
    struct sasgot got;

    if (c->equip[0].item != 0 && c->equip[1].item != 0) {
        o->msg=MSG_HANDSFULL;
        return(1);
    }
    memset(&got,0,sizeof(got));
    sastohand(c,s,1,&got);
    o->treasure=got.treasure;
    memset(s,0,sizeof(*s));
    return(1);
}

int                                 /* 0 = not understood               */
sasremove(
struct saschar *c,
const char *args,
struct sasdressed *o)
{
    char word[NAMBUF];
    int nth, i, n=0;

    if (!thing(args,1,o)) {
        return(0);
    }
    sasclean(o->name,word,&nth);
    for (i=WORN_FIRST ; i < NEQUIP ; i++) {
        if (sasslotis(&c->equip[i],word)) {
            takeoff(c,&c->equip[i],o);
            return(1);
        }
    }
    for (i=0 ; i < NRINGS ; i++) {
        if (sasslotis(&c->ring[i],word) && ++n >= nth) {
            takeoff(c,&c->ring[i],o);
            return(1);
        }
    }
    o->msg=MSG_NOTWORN;
    return(1);
}

int                                 /* 0 = not understood               */
sasdraw(                            /* also READY: one off the belt     */
struct saschar *c,
const char *args,
struct sasdressed *o)
{
    struct sasgot got;
    char word[NAMBUF];
    int i;

    if (!thing(args,3,o)) {
        return(0);
    }
    sasclean(o->name,word,NULL);
    for (i=0 ; i < NAMMO ; i++) {
        if (sasslotis(&c->ammo[i],word)) {
            if (c->equip[0].item != 0 && c->equip[1].item != 0) {
                o->msg=MSG_HANDSFULL;
                return(1);
            }
            memset(&got,0,sizeof(got));
            sastohand(c,&c->ammo[i],1,&got);
            o->treasure=got.treasure;
            if (--c->ammo[i].qty <= 0) {
                memset(&c->ammo[i],0,sizeof(c->ammo[i]));
            }
            return(1);
        }
    }
    o->msg=MSG_NOTONBELT;
    return(1);
}

int                                 /* 0 = not understood               */
sassheathe(                         /* also BELT                        */
struct saschar *c,
const char *args,
struct sasdressed *o)
{
    const struct sasslot *s;
    int hand, item, i;

    if (!thing(args,3,o)) {
        return(0);
    }
    if ((hand=held(c,o)) < 0) {
        return(1);
    }
    s=&c->equip[hand];
    item=s->item;
    if (sasitems[item].category != 1 && sasitems[item].category != 2
      && !(sasitems[item].use&IUSE_BELT)) {
        o->msg=MSG_CANTBELT;
        o->item=(short)item;
        return(1);
    }
    if (item == IT_ARROWS) {
        for (i=0 ; i < NAMMO ; i++) {
            if (sasalikebutqty(s,&c->ammo[i])) {
                c->ammo[i].qty=(short)(c->ammo[i].qty+s->qty);
                emptyhand(c,hand,0);
                return(1);
            }
        }
    }
    for (i=0 ; i < NAMMO ; i++) {
        if (c->ammo[i].item == 0) {
            c->ammo[i]=*s;
            emptyhand(c,hand,0);
            return(1);
        }
    }
    o->msg=MSG_BELTFULL;
    return(1);
}

int                                 /* 0 = not understood               */
sasnock(                            /* "nock bow": arrow to the string  */
struct saschar *c,
const char *args,
struct sasdressed *o)
{
    char word[NAMBUF];
    const char *rest=args;
    int side, hand, item, i;

    if (thing(args,0,o)) {          /* naming the bow is optional       */
        sasclean(o->name,word,NULL);
        hand=sasnamedhand(c,word,&side);
        item=(hand >= 0 ? c->equip[hand].item : sasitemfind(o->name));
        if (item <= 0 || sasitems[item].category != CAT_BOW
          || !sasstarts(&rest,o->name) || !sascmdend(rest)) {
            return(0);
        }
    }
    for (hand=0 ; hand < 2 ; hand++) {
        if (c->equip[hand].item > 0
          && sasitems[c->equip[hand].item].category == CAT_BOW) {
            break;
        }
    }
    if (hand == 2) {
        o->msg=MSG_NOBOW;
        return(1);
    }
    hand=1-hand;                    /* the one that draws               */
    if (c->equip[hand].item == IT_ARROWS) {
        if (c->equip[hand].qty > 1) {
            o->msg=MSG_ONEARROW;
        }
        else {
            c->state|=ST_NOCKED;
        }
        return(1);
    }
    for (i=0 ; i < NAMMO ; i++) {
        if (c->ammo[i].item == IT_ARROWS) {
            if (c->equip[0].item != 0 && c->equip[1].item != 0) {
                o->msg=MSG_HANDSBUSY;
                return(1);
            }
            c->state|=ST_NOCKED;
            c->equip[hand]=c->ammo[i];
            c->equip[hand].qty=1;
            if (--c->ammo[i].qty <= 0) {
                memset(&c->ammo[i],0,sizeof(c->ammo[i]));
            }
            return(1);
        }
    }
    o->msg=MSG_NOARROWS;
    return(1);
}

#undef MSG_HANDSFULL
#undef MSG_NOSUCH

/*
 *  EAT and DRINK.
 */

#define ITF_FOOD    2               /* slot flags bit: can be eaten     */
#define IUSE_HOLDS  0x20            /* slot use bits: a container       */
#define IUSE_MAGIC  0x80            /* ... drunk, it is used up         */
#define IUSE_LIQUID 0x200           /* item use bit: can be poured      */

#define IT_SHROOM   65              /* first of the five mushrooms      */
#define IT_POTION   61              /* first of the four potions        */

#define MSG_CANTDRINK 132
#define MSG_NOTHING   123
#define MSG_EMPTY     124
#define MSG_DRINK     125
#define MSG_POTION    126
#define MSG_FEEL      127           /* healed, or cured                 */
#define MSG_STRONGER  128
#define MSG_NOEFFECT  129
#define MSG_EAT       119
#define MSG_HEALED    120
#define MSG_SICK      121
#define MSG_CANTEAT   122
#define MSG_NOSUCH    141

static int                          /* -1 = not held, msg set           */
eatheld(
const struct saschar *c,
const char *p,
struct sasate *o)
{
    const char *end=p;
    char word[SASWORD], clean[NAMBUF];
    int side, hand;

    while (!sascmdend(end)) {
        end=sasword(end,word);
    }
    sascopyname(p,end,o->name);
    sasclean(o->name,clean,NULL);
    hand=sasnamedhand(c,clean,&side);
    if (hand < 0) {
        o->msg=MSG_NOSUCH;
    }
    return(hand);
}

int                                 /* 0 = not understood               */
saseat(
struct saschar *c,
const char *args,
const struct sasenv *env,
struct sasate *o)
{
    struct sasslot *s;
    int hand, item;

    memset(o,0,sizeof(*o));
    if (sascmdend(args)) {
        return(0);
    }
    if ((hand=eatheld(c,args,o)) < 0) {
        return(1);
    }
    s=&c->equip[hand];
    item=s->item;
    if (!(s->flags&ITF_FOOD)) {
        o->msg=MSG_CANTEAT;
        o->item=(short)item;
        return(1);
    }
    memset(s,0,sizeof(*s));         /* as shipped: the whole handful    */
    o->msg=MSG_EAT;
    o->then=MSG_HEALED;
    switch (item-IT_SHROOM) {
    case 0:
        sasrestore(c,0,2,env);
        break;
    case 1:
        sasrestore(c,0,5,env);
        break;
    case 2:
        sasrestore(c,0,25,env);
        break;
    case 3:
        sasrestore(c,0,100,env);
        break;
    case 4:
        o->then=MSG_SICK;
        sasafflict(c,AFF_POISON,3,-1,5,5);
        break;
    }
    return(1);
}

static void
swallow(
struct saschar *c,
struct sasslot *s,
const struct sasenv *env,
struct sasate *o)
{
    int what, i;

    what=(sasitems[s->origin].use&IUSE_LIQUID ? s->origin : 0);
    if (what <= 0) {
        o->msg=MSG_EMPTY;
        o->item=s->item;
        return;
    }
    if (!(s->use&IUSE_MAGIC)) {
        o->msg=MSG_DRINK;           /* as shipped: still full after     */
        o->item=s->item;
        return;
    }
    s->origin=0;
    o->msg=MSG_POTION;
    switch (what-IT_POTION) {
    case 0:
        o->then=MSG_FEEL;
        sasrestore(c,0,-1,env);
        sasrestore(c,2,-1,env);
        break;
    case 1:
        o->then=MSG_STRONGER;
        c->ability[0]++;            /* as shipped: without limit        */
        break;
    case 2:
    case 3:
        o->then=MSG_FEEL;
        for (i=0 ; i < NAFFL ; i++) {
            if (c->affl[i].type == (what == IT_POTION+2 ? AFF_POISON
              : AFF_DISEASE)) {
                sasaffdrop(c,i);
            }
        }
        break;
    default:
        o->then=MSG_NOEFFECT;
        break;
    }
}

int                                 /* 0 = not understood               */
sasdrink(                           /* "drink", "drink from flask"      */
struct saschar *c,
const char *args,
const struct sasenv *env,
struct sasate *o)
{
    int hand;

    memset(o,0,sizeof(*o));
    if (sascmdend(args)) {
        for (hand=0 ; hand < 2 ; hand++) {
            if (c->equip[hand].item > 0 && (c->equip[hand].use&IUSE_HOLDS)) {
                swallow(c,&c->equip[hand],env,o);
                return(1);
            }
        }
        o->msg=MSG_NOTHING;
        return(1);
    }
    sasstarts(&args,"from");
    if (sascmdend(args)) {
        return(0);
    }
    if ((hand=eatheld(c,args,o)) < 0) {
        return(1);
    }
    if (!(c->equip[hand].use&IUSE_HOLDS)) {
        o->msg=MSG_CANTDRINK;
        return(1);
    }
    swallow(c,&c->equip[hand],env,o);
    return(1);
}

#undef MSG_NOSUCH
#undef IUSE_HOLDS

/*
 *  OPEN, CLOSE, READ and TURN (books, scrolls, containers and
 *  doors), and SWAP.
 */

#define CAT_BOOK      6
#define CAT_SCROLL    7
#define IT_SPELLBOOK 53
#define IT_SCROLL    55

#define IUSE_HOLDS  0x20            /* slot use bits: holds liquid      */
#define IUSE_SHUTS  0x40            /* ... can be opened and closed     */
#define IUSE_OPEN   0x80

#define T_SALTSEA    79             /* water that fills with salt water */
#define IT_WATER     56
#define IT_SALTWATER 57

#define MSG_NOTYOURS   79
#define MSG_NOTOPEN   125
#define MSG_NOTMAGIC  130
#define MSG_CANTYET   131
#define MSG_CANTREAD  132
#define MSG_HANDSFULL 138
#define MSG_NOSUCH    141
#define MSG_NODOOR    176
#define MSG_BLOCKED   177
#define MSG_ISOPEN    178
#define MSG_ISSHUT    179
#define MSG_NOOPEN    180
#define MSG_NOCLOSE   181
#define MSG_NOPAGE    182
#define MSG_LASTPAGE  183
#define MSG_SPELLPAGE 374
#define MSG_SCROLL    378

/* first and last page message of each kind of book; the spellbook makes
 * its later pages from the spells known */
static const short books[2][2]={{373,0},{375,377}};

static int
casts(                              /* mages and clerics keep spells    */
const struct saschar *c)
{
    return(c->cls == 2 || c->cls == 3);
}

static int
pages(
const struct saschar *c,
int item)
{
    int sub=sasitems[item].sub, i, n=0;

    if (item == IT_SPELLBOOK) {
        for (i=0 ; casts(c) && i < NSASSPELL ; i++) {
            n+=(sasbit(c->spells,i) != 0);
        }
        return(n+1);
    }
    if (sub < 0 || sub > 1 || books[sub][1] <= 0) {
        return(0);
    }
    return(books[sub][1]-books[sub][0]+1);
}

static void
turnto(                             /* show a page and remember it      */
const struct saschar *c,
int item,
int page,
short *where,
struct sasbook *o)
{
    int sub=sasitems[item].sub != 0, i, n=0;

    if (page == 1 || books[sub][1] > 0) {
        o->msg=(short)(books[sub][0]+page-1);
    }
    else {
        for (i=0 ; casts(c) && i < NSASSPELL ; i++) {
            if (sasbit(c->spells,i) && n++ == page-2) {
                o->msg=MSG_SPELLPAGE;
                o->spell=(short)i;
                break;
            }
        }
    }
    *where=(short)page;
}

static void
begin(
struct sasbook *o)
{
    memset(o,0,sizeof(*o));
    o->spell=-1;
}

static int                          /* -1 = not held; 0 words: no name  */
named(
const struct saschar *c,
const char *p,
struct sasbook *o)
{
    const char *end=p;
    char word[SASWORD], clean[NAMBUF];
    int side;

    while (!sascmdend(end)) {
        end=sasword(end,word);
    }
    sascopyname(p,end,o->name);
    sasclean(o->name,clean,NULL);
    return(sasnamedhand(c,clean,&side));
}

int                                 /* 0 = not understood               */
sasread(
struct saschar *c,
const char *args,
short *page,                        /* where the book was left open     */
struct sasbook *o)
{
    struct sasslot *s;
    int hand, item, n;

    begin(o);
    if (sascmdend(args)) {
        return(0);
    }
    if ((hand=named(c,args,o)) < 0) {
        o->msg=MSG_NOSUCH;
        return(1);
    }
    s=&c->equip[hand];
    item=s->item;
    o->item=(short)item;
    if (sasitems[item].category == CAT_BOOK) {
        if (c->equip[0].item > 0 && c->equip[1].item > 0) {
            o->msg=MSG_HANDSFULL;
        }
        else if (s->owner != 0 && s->owner != c->id) {
            o->msg=MSG_NOTYOURS;
        }
        else {
            if (!(s->use&IUSE_OPEN)) {
                *page=0;
            }
            s->use|=IUSE_OPEN;
            n=pages(c,item);
            turnto(c,item,*page > 0 && *page <= n ? *page : 1,page,o);
        }
    }
    else if (sasitems[item].category == CAT_SCROLL) {
        if (item == IT_SCROLL) {
            n=s->charges-1;
            if (n < 0) {
                o->msg=MSG_NOTMAGIC;
            }
            else if (n < NSASSPELL && sasspellready(c,n)) {
                o->msg=MSG_SCROLL;
                o->spell=(short)n;
            }
            else {
                o->msg=MSG_CANTYET;
            }
        }
    }
    else {
        o->msg=MSG_CANTREAD;
    }
    return(1);
}

int                                 /* 0 = not understood               */
sasturn(                            /* "turn page", "turn to page 3"    */
struct saschar *c,
const char *args,                   /* of the book last spoken of       */
short *page,
struct sasbook *o)
{
    const struct sasslot *s;
    const char *p=args;
    int hand, item, n;
    short want;
    long value;

    begin(o);
    if (sascmdend(args)) {
        return(0);
    }
    for (hand=0 ; hand < 2 ; hand++) {
        if (sasit > 0 && c->equip[hand].item == sasit) {
            break;
        }
    }
    if (hand == 2 || sasitems[sasit].category != CAT_BOOK) {
        return(0);
    }
    s=&c->equip[hand];
    item=sasit;
    o->item=(short)item;
    if (!(s->use&IUSE_OPEN)) {
        o->msg=MSG_NOTOPEN;
        return(1);
    }
    n=pages(c,item);
    if (c->equip[0].item > 0 && c->equip[1].item > 0) {
        o->msg=MSG_HANDSFULL;
        return(1);
    }
    if (sasstarts(&p,"to page") && !sascmdend(p)) {
        p=sasblank(p);
        value=0;
        if (*p == '-') {
            return(0);              /* nothing below page 1             */
        }
        while (*p >= '0' && *p <= '9') {
            value=value*10+*p++-'0';
        }
        want=(short)value;          /* as shipped, large numbers wrap   */
        if (want <= 0 || !sascmdend(p)) {
            return(0);
        }
    }
    else {
        if (!sasstarts(&p,"page") || !sascmdend(p)) {
            return(0);
        }
        want=(short)(*page+1);
        if (want > n) {
            o->msg=MSG_LASTPAGE;
            return(1);
        }
    }
    if (want > n) {
        o->msg=MSG_NOPAGE;
        o->inside=want;             /* the number asked for             */
        return(1);
    }
    turnto(c,item,want,page,o);
    return(1);
}

static void
container(                          /* open or close a thing in hand    */
const struct sasworld *w,
struct saschar *c,
struct sasslot *s,
int open,
short *page,
struct sasbook *o)
{
    int item=s->item;

    o->item=(short)item;
    if (!(s->use&IUSE_SHUTS)) {
        o->msg=(short)(open ? MSG_NOOPEN : MSG_NOCLOSE);
        return;
    }
    if (c->equip[0].item > 0 && c->equip[1].item > 0) {
        o->msg=MSG_HANDSFULL;
        return;
    }
    if (open && (s->use&IUSE_OPEN)) {
        o->msg=MSG_ISOPEN;
        return;
    }
    if (!open && !(s->use&IUSE_OPEN)) {
        o->msg=MSG_ISSHUT;
        return;
    }
    s->use&=~IUSE_OPEN;
    if (!open) {
        if (sasitems[item].category == CAT_BOOK) {
            *page=0;
        }
        return;
    }
    if (sasitems[item].category == CAT_BOOK) {
        if (s->owner != 0 && s->owner != c->id) {
            o->msg=MSG_NOTYOURS;
            return;
        }
        s->use|=IUSE_OPEN;
        turnto(c,item,1,page,o);
        return;
    }
    s->use|=IUSE_OPEN;
    if ((s->use&IUSE_HOLDS) && w->cell(w->ctx,c->x,c->y,c->z) != 0
      && (w->flags(w->ctx,c->x,c->y,c->z)&TF_WATER)
      && w->cell(w->ctx,c->x,c->y,c->z+1) != 0) {
        s->origin=(short)(w->cell(w->ctx,c->x,c->y,c->z) == T_SALTSEA
            ? IT_SALTWATER : IT_WATER);
    }
    o->looked=1;                    /* "Inside you see ..."             */
    o->inside=s->origin;
}

static int
opened(                             /* what a shut door opens to        */
int terrain)
{
    return(terrain >= 10 && terrain <= 15 ? terrain-6 : 0);
}

static void
door(
const struct sasworld *w,
const struct sasfloor *f,
struct saschar *c,
int open,
int dir,
int (*occupied)(void *ctx, int x, int y, int z),
void *ctx,
struct sasbook *o)
{
    static const short dx[5]={0,0,0,1,-1}, dy[5]={0,1,-1,0,0};
    int x, y, t, now;

    c->facing=(short)sasfacing(c->facing,dir);
    x=c->x+dx[dir];
    y=c->y+dy[dir];
    t=w->cell(w->ctx,x,y,c->z);
    if (open) {
        if (sasdoorshut(t)) {
            o->msg=MSG_ISOPEN;
            return;
        }
        now=opened(t);
    }
    else {
        if (opened(t)) {
            o->msg=MSG_ISSHUT;
            return;
        }
        now=sasdoorshut(t);
        if (now && (occupied(ctx,x,y,c->z)
          || sasfloorat(f,x,y,c->z,0) >= 0)) {
            o->msg=MSG_BLOCKED;
            return;
        }
    }
    if (now == 0) {
        o->msg=MSG_NODOOR;
        return;
    }
    o->x=(short)x;
    o->y=(short)y;
    o->z=c->z;
    o->terrain=(short)now;          /* the host changes the map         */
}

int                                 /* 0 = not understood               */
sasopen(                            /* "open bag", "close north door"   */
const struct sasworld *w,
const struct sasfloor *f,
struct saschar *c,
const char *args,
int open,                           /* 0 = close                        */
int (*occupied)(void *ctx, int x, int y, int z),
void *ctx,
short *page,
struct sasbook *o)
{
    static const short dx[5]={0,0,0,1,-1}, dy[5]={0,1,-1,0,0};
    int hand, dir, d, t;

    begin(o);
    if (sascmdend(args)) {
        return(0);
    }
    sasstarts(&args,"the");
    if ((hand=named(c,args,o)) >= 0) {
        container(w,c,&c->equip[hand],open,page,o);
        return(1);
    }
    dir=sasdirword(&args);
    if (dir > 4) {
        return(0);
    }
    if (!sasstarts(&args,"door")) {
        if (dir > 0) {
            return(0);
        }
        o->msg=MSG_NOSUCH;
        return(1);
    }
    if (c->equip[0].item > 0 && c->equip[1].item > 0) {
        o->msg=MSG_HANDSFULL;
        return(1);
    }
    if (dir == 0) {
        dir=c->facing;
        if (!sascmdend(args)) {
            sasstarts(&args,"to");
            sasstarts(&args,"the");
            dir=sasdirword(&args);
            if (dir == 0 || dir > 4) {
                return(0);
            }
        }
        else {                      /* the door faced, else any beside  */
            for (d=0 ; d <= 4 ; d++) {
                t=(d == 0 ? c->facing : d);
                if (t < 1 || t > 4) {
                    continue;
                }
                t=w->cell(w->ctx,c->x+dx[t],c->y+dy[t],c->z);
                if (sasdoorshut(t) || opened(t)) {
                    break;
                }
            }
            if (d >= 1 && d <= 4) {
                dir=d;
            }
        }
    }
    if (dir >= 1 && dir <= 4) {
        door(w,f,c,open,dir,occupied,ctx,o);
    }
    return(1);
}

void
sasswap(                            /* "swap": change hands             */
struct saschar *c)
{
    struct sasslot bookheld;

    if (c->equip[0].item == 0 && c->equip[1].item == 0) {
        return;
    }
    bookheld=c->equip[0];
    c->equip[0]=c->equip[1];
    c->equip[1]=bookheld;
}

#undef MSG_NOSUCH

/*
 *  HIDE and SEARCH, and a body's belongings coming off it.
 */

#define CLS_THIEF       4
#define T_SECRETSHUT   55
#define T_SECRETOPEN   56
#define IT_BODY       130

#define MSG_TOODARK   101
#define MSG_NOTHIDDEN 110
#define MSG_NOWHERE   111
#define MSG_HIDDEN    112
#define MSG_NOSUCH    150

/* terrain to hide in or beside */
#define NHIDING        10
static const short hiding[NHIDING]={1,22,23,26,24,2,3,30,31,32};

static const short dx[5]={0,0,0,1,-1}, dy[5]={0,1,-1,0,0};

static int
cover(
const struct sasworld *w,
const struct saschar *c)
{
    int i, d, here=w->cell(w->ctx,c->x,c->y,c->z);

    for (i=0 ; i < NHIDING ; i++) {
        if (here == hiding[i]) {
            return(1);
        }
        for (d=1 ; d <= 4 ; d++) {
            if (w->cell(w->ctx,c->x+dx[d],c->y+dy[d],c->z) == hiding[i]) {
                return(1);
            }
        }
    }
    return(0);
}

int                                 /* the message to show              */
sashide(
const struct sasworld *w,
struct saschar *c,
const struct sasenv *env)
{
    int n, done;

    if (!cover(w,c)) {
        return(MSG_NOWHERE);
    }
    if (c->cls == CLS_THIEF) {
        n=env->roll(1,100);
        done=(n <= (short)(c->level*4+20 < 0 ? 0 : c->level*4+20)
            && sasdice(2,6,env) > 2);
    }
    else {
        done=(sasdice(2,6,env) == 12);
    }
    if (!done) {
        return(MSG_NOTHIDDEN);
    }
    c->state|=ST_UNSEEN;
    return(MSG_HIDDEN);
}

int                                 /* 0 = not understood               */
sassearch(                          /* "search north", "search body"    */
const struct sasworld *w,
const struct sasfloor *f,
struct sasdoors *doors,
struct saschar *c,
const char *args,
struct sassought *o)
{
    const char *end;
    char word[SASWORD];
    int dir, i;

    memset(o,0,sizeof(*o));
    if (sascmdend(args)) {
        return(0);
    }
    dir=sasdirword(&args);
    if (dir >= 1 && dir <= 4) {
        c->facing=(short)sasfacing(c->facing,dir);
        o->x=(short)(c->x+dx[dir]);
        o->y=(short)(c->y+dy[dir]);
        o->z=c->z;
        if (w->cell(w->ctx,o->x,o->y,o->z) == T_SECRETSHUT) {
            o->terrain=T_SECRETOPEN;    /* the host changes the map     */
            sasdooropen(doors,o->x,o->y,o->z,T_SECRETOPEN);
        }
        return(1);
    }
    if (w->cell(w->ctx,c->x,c->y,c->z) > 0
      && (w->flags(w->ctx,c->x,c->y,c->z)&TF_DARK)) {
        o->msg=MSG_TOODARK;
        return(1);
    }
    for (end=args ; !sascmdend(end) ; ) {
        end=sasword(end,word);
    }
    sascopyname(args,end,o->name);
    i=sasfloornamed(f,c->x,c->y,c->z,o->name);
    if (i < 0) {
        o->msg=MSG_NOSUCH;
    }
    else if (f->pile[i].slot.item == IT_BODY) {
        o->body=f->pile[i].slot.owner;  /* the host fetches them        */
    }
    return(1);
}

int                                 /* 0 = searched before              */
sasspill(                           /* everything off a body            */
const struct sasworld *w,
struct sasfloor *f,
struct saschar *body,
const struct sasenv *env,
void (*dropped)(void *ctx, const struct sasslot *s,
    const struct sasdrop *d),
void *ctx)
{
    static const unsigned char first[4]={0,2,1,3};
    struct sasslot *s;
    struct sasdrop d;
    int i;

    if (body->state&ST_DROPPED) {
        return(0);
    }
    body->state|=ST_DROPPED;
    for (i=0 ; i < NEQUIP+NRINGS+NAMMO+NPACK ; i++) {
        s=(i < 4 ? &body->equip[first[i]]
            : i < NEQUIP ? &body->equip[i]
            : i < NEQUIP+NRINGS ? &body->ring[i-NEQUIP]
            : i < NEQUIP+NRINGS+NAMMO ? &body->ammo[i-NEQUIP-NRINGS]
            : &body->pack[i-NEQUIP-NRINGS-NAMMO]);
        if (s->item <= 0 || s->qty <= 0) {
            continue;
        }
        sasdropper=body;
        sasdropit(f,w,body->x,body->y,body->z,s,1,env,&d);
        sasdropper=NULL;
        if (dropped != NULL) {
            dropped(ctx,s,&d);
        }
        if (d.result != DROP_NOTHING) {
            memset(s,0,sizeof(*s));
        }
    }
    return(1);
}
