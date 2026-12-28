/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASCHAR.C                                                              *
 *    The character: derived values, a new one, resting.                     *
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
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int
itembonus(                          /* what one item adds to attr       */
int item,
int attr,
int inhand)
{
    const struct sasbonusdef *b;
    int i;

    if (item <= 0 || item >= NSASITEM) {
        return(0);
    }
    if (inhand && !(sasitems[item].flags&ITF_HELD)) {
        return(0);
    }
    b=&sasbonuses[sasitems[item].bonus];
    for (i=0 ; i < 5 ; i++) {
        if (b->attr[i] == attr) {
            return(b->amount[i]);
        }
    }
    return(0);
}

int
sasbonus(                           /* total bonus to attribute attr    */
const struct saschar *c,
int attr,                           /* 1-7 abilities, 9-11 pools, 13    */
const struct sasenv *env)
{
    int i, total=0;

    if (c->kind < 0) {
        return(0);
    }
    for (i=0 ; i < NEQUIP ; i++) {
        total+=itembonus(c->equip[i].item,attr,i < NHANDS);
    }
    for (i=0 ; i < NRINGS ; i++) {
        total+=itembonus(c->ring[i].item,attr,0);
    }
    if (attr == 13 && env->effect(c,EFF_DEFEND)) {
        total+=3;
    }
    return((short)total);
}

int
sasability(                         /* ability n (0-6) with bonuses     */
const struct saschar *c,
int n,
const struct sasenv *env)
{
    return((short)(c->ability[n]+sasbonus(c,n+1,env)));
}

int
saspool(                            /* pool value, held to 0..999       */
const struct saschar *c,
int pool,
int which,                          /* 0 current, 1 maximum             */
const struct sasenv *env)
{
    int v;

    v=(short)(c->pool[pool][which]+sasbonus(c,pool+ATTR_HP,env));
    return(v < 0 ? 0 : v > 999 ? 999 : v);
}

static long
slotweight(
const struct sasslot *s,
const struct sasenv *env)
{
    int unit, body;

    if (s->item < 0 || s->item >= NSASITEM) {
        return(0);                  /* damaged record                   */
    }
    if (sasitems[s->item].category != IT_CORPSE) {
        unit=sasitems[s->item].weight;
    }
    else if ((body=env->corpsewt(s->owner)) < 0) {
        unit=32000;                 /* owner unknown: cannot be lifted  */
    }
    else {
        if (s->item == 131) {       /* stone figure                     */
            body*=10;
        }
        else if (s->item == 133) {  /* pile of bones                    */
            body/=10;
        }
        unit=(short)(body*10);
    }
    return((long)unit*s->qty);
}

int
sasunitweight(                      /* one of them, tenths of a pound   */
const struct sasslot *s,
const struct sasenv *env)
{
    struct sasslot one=*s;

    one.qty=1;
    return((short)slotweight(&one,env));
}

int
sasweight(                          /* pounds carried                   */
const struct saschar *c,
const struct sasenv *env)
{
    long equip=0, pack=0, ammo=0;
    int i;

    for (i=0 ; i < NEQUIP ; i++) {
        equip+=slotweight(&c->equip[i],env);
    }
    for (i=0 ; i < NPACK ; i++) {
        if (c->pack[i].item > 0) {
            pack+=slotweight(&c->pack[i],env);
        }
    }
    /* as shipped: only empty arrow slots are "weighed", so they add 0 */
    for (i=0 ; i < NAMMO ; i++) {
        if (c->ammo[i].item == 0) {
            ammo+=slotweight(&c->ammo[i],env);
        }
    }
    return((short)(equip/10+(short)(pack/10)+(short)(ammo/10)));
}

int
sasload(                            /* 0 none .. 4 severe               */
const struct saschar *c,
const struct sasenv *env)
{
    static const int pct[]={80,60,40,20};
    int i, lbs, capacity;

    if (c->race < 1) {
        return(0);
    }
    lbs=sasweight(c,env);
    capacity=(short)(sasability(c,0,env)*12);
    for (i=0 ; i < 4 ; i++) {
        if ((short)((capacity*(long)pct[i]+50)/100) < lbs) {
            return(4-i);
        }
    }
    return(0);
}

int
sasagegroup(                        /* 0 very young .. 4 very old       */
const struct saschar *c)
{
    int i;

    for (i=0 ; i < 4 ; i++) {
        if (c->age < 250000L*(i+1)) {
            break;
        }
    }
    return(i);
}

void                                /* a round older                    */
sasageing(
struct saschar *c,                   /* who grows older                  */
struct saschar *hand)                /* whose scores move, as shipped    */
{
    static const short year[5]={10,7,1,8,9};        /* by race          */
    static const short change[3][5]={               /* str dex int con  */
        {-1, 0, 1,-1,0},            /* middle age                       */
        {-2,-2, 0,-1,0},            /* old: no wiser, as shipped        */
        {-1,-1, 1,-1,0}             /* very old                         */
    };
    static const short of[4]={0,1,2,4};
    int was, now, i;

    if (c->kind < 0) {
        return;
    }
    was=sasagegroup(c);
    if (c->race >= 1 && c->race <= 5) {
        c->age+=year[c->race-1];
    }
    now=sasagegroup(c);
    if (now != was && now >= 2) {
        for (i=0 ; i < 4 ; i++) {
            hand->ability[of[i]]+=change[now-2][i];
        }
    }
}

long
sasexp(                             /* total experience                 */
const struct saschar *c)
{
    long sum=0, step;
    int lvl;

    if (c->race < 1 || c->cls < 0 || c->cls > 4) {
        return(0);
    }
    step=sasclassxp[c->cls];
    for (lvl=1 ; lvl < c->level ; ) {
        sum+=step;
        lvl++;
        if (lvl == 10 || lvl == 25 || lvl == 50 || lvl == 100
          || lvl == 250 || lvl == 500) {
            step*=2;
        }
    }
    return(sum+c->xp);
}

int
sastitleno(                         /* 1-12, index into the titles      */
const struct saschar *c)
{
    int i, n=0;

    for (i=0 ; i < NLEVELS ; i++) {
        if (c->level >= saslevels[i]) {
            n++;
        }
    }
    return(n);
}

/*
 *  making a new character: the choosing screen, its keys, the
 *  pools a character starts with, the name and the starting gear.
 */

#define GEN_ACCEPT  22
#define GEN_ROLL    23
#define GEN_SELECT  24
#define GEN_SCORES  25              /* 25-31 show what was rolled       */
#define NFIELDS     31

#define SCREEN_COLOUR 13            /* plain; lit fields are 11 on 5    */

static const char *const races[]={"human","dwarf","elf","gnome","halfling"};
static const char *const sexes[]={"male","female"};
static const char *const aligns[]={"good","neutral","chaotic"};
static const char *const scores[]={"strength","dexterity","intelligence",
    "personality","constitution","luck","speed"};
static const char *const classes[]={"fighter","mage","cleric","thief"};
static const char *const buttons[]={"ACCEPT","ROLL","SELECT"};

void
sasgenroll(                         /* three eight-sided dice each      */
struct saschar *c,
const struct sasenv *env)
{
    int i;

    for (i=0 ; i < NABILITY ; i++) {
        c->ability[i]=(short)sasdice(3,8,env);
    }
}

void
sasgennew(                          /* a blank character, scores rolled */
struct saschar *c,
saslong *lastid,                    /* kept with the module's record    */
int male,                           /* as the account says              */
const struct sasenv *env)
{
    if (++*lastid < 0) {
        *lastid=1;
    }
    c->id=*lastid;
    c->sex=(short)(male ? 1 : 2);
    c->race=1;
    c->cls=1;
    c->align=0;
    c->x=90;
    c->y=44;
    c->z=0;
    c->facing=1;
    c->gold=1;
    c->level=1;
    sasgenroll(c,env);
}

static char *
text(                               /* one field, placed and coloured   */
char *out,
int row,
int col,
int fg,
int bg,
const char *s)
{
    out+=sasfmt(out,32,"\x1b[%d;%dH\x1b[0;%s%d;%dm",row,col-1,
        fg > 7 ? "1;" : "",30+fg%8,40+bg);
    out+=sasfmt(out,32,"%s",s);
    return(out);
}

/*
 *  Put one field on the screen.  A lit field is where the cursor is and is
 *  remembered as such.
 */
void
sasgendraw(
struct sasgen *g,
const struct saschar *c,
int field,
int lit,
char *out)                          /* room for SASGENOUT               */
{
    int fg=SCREEN_COLOUR, bg=0, row=0, col=0, chosen=0, spaced=1, n;
    const char *s="";
    char num[8], shown[32];

    if (lit) {
        fg=11;
        bg=5;
        g->cursor=(short)field;
    }
    if (field >= 1 && field <= 5) {
        s=races[field-1];
        row=4+field;
        col=20;
        chosen=(c->race == field);
    }
    else if (field >= 6 && field <= 7) {
        n=field-5;
        s=sexes[n-1];
        row=10+n;
        col=20;
        chosen=(c->sex == n);
    }
    else if (field >= 8 && field <= 10) {
        n=field-8;
        s=aligns[n];
        row=14+n;
        col=20;
        chosen=(c->align == n);
    }
    else if (field >= 11 && field <= 17) {
        n=field-11;
        s=scores[n];
        row=5+n;
        col=54;
        chosen=(g->first == field);
    }
    else if (field >= 18 && field <= 21) {
        n=field-17;
        s=classes[n-1];
        row=12+n;
        col=54;
        chosen=(c->cls == n);
    }
    else if (field >= GEN_ACCEPT && field <= GEN_SELECT) {
        n=field-GEN_ACCEPT;
        s=buttons[n];
        row=19;
        col=26+n*10;
    }
    else if (field >= GEN_SCORES && field <= NFIELDS) {
        n=field-GEN_SCORES;
        sasfmt(num,sizeof(num),"%2d",c->ability[n]);
        s=num;
        fg=15;
        bg=0;
        row=5+n;
        col=70;
        spaced=0;
    }
    if (chosen) {
        fg=15;
        sasfmt(shown,sizeof(shown),"[%s]",s);
    }
    else if (lit) {
        sasfmt(shown,sizeof(shown),">%s<",s);
    }
    else if (spaced) {
        sasfmt(shown,sizeof(shown)," %s ",s);
    }
    else {
        sascpy(shown,sizeof(shown),s);
    }
    out=text(out,row,col,fg,bg,shown);
    if (lit) {
        sasfmt(out,16,"\x1b[%d;%dH",row,col);
    }
}

static void
redraw(
struct sasgen *g,
const struct saschar *c,
int field,
int lit,
char **out)
{
    sasgendraw(g,c,field,lit,*out);
    *out+=strlen(*out);
}

void
sasgenstart(                        /* every field, cursor on ROLL      */
struct sasgen *g,
const struct saschar *c,
char *out)
{
    int i;

    g->first=-1;
    g->flags&=~(GENF_CHOOSE|GENF_NEXT);
    *out=0;
    for (i=1 ; i <= NFIELDS ; i++) {
        redraw(g,c,i,0,&out);
    }
    redraw(g,c,GEN_ROLL,1,&out);
}

/*
 *  One byte from the keyboard.  Returns 1 when it is a key the screen acts
 *  on: Enter, Tab or an arrow (or 2, 4, 6, 8).
 */
int
sasgenkey(
struct sasgen *g,
int byte,
int mask)                           /* the host's mask for typed bytes  */
{
    if (g->flags&GENF_ESC) {
        g->flags&=~GENF_ESC;
        if (byte == '[') {
            g->flags|=GENF_CSI;
            return(0);
        }
    }
    else if (g->flags&GENF_CSI) {
        g->flags&=~GENF_CSI;
        if (byte >= 'A' && byte <= 'D') {
            byte="8264"[byte-'A'];
        }
    }
    else if (byte == 27) {
        g->flags|=GENF_ESC;
        return(0);
    }
    if (g->flags&GENF_BUSY) {
        return(0);
    }
    switch (byte&mask) {
    case 9:
        g->flags|=GENF_NEXT;
        break;
    case 13:
        g->flags|=GENF_CHOOSE|GENF_NEXT;
        break;
    case '2':
    case '6':
        break;
    case '4':
    case '8':
        g->cursor=(short)-g->cursor;
        break;
    default:
        return(0);
    }
    g->flags|=GENF_BUSY;
    return(1);
}

static void
pool(                               /* set a pool to v                  */
struct saschar *c,
int n,
int v,
const struct sasenv *env)
{
    if (v == 0 || (n == 1 && c->cls != CLS_MAGE && c->cls != CLS_CLERIC)) {
        return;
    }
    v=(short)(v-saspool(c,n,1,env));
    c->pool[n][1]=(short)(c->pool[n][1]+v);
    c->pool[n][0]=c->pool[n][1];
}

void
sasgenpools(                        /* what ACCEPT works out            */
struct saschar *c,
const struct sasenv *env)
{
    int v;

    pool(c,0,sashpgain(c,0,env),env);
    pool(c,2,(int)((c->ability[0]*150L+50)/100),env);
    if (c->cls == CLS_MAGE) {
        v=(short)(c->ability[2]-6);
        pool(c,1,v < 1 ? 1 : v,env);
    }
    else if (c->cls == CLS_CLERIC) {
        v=(short)(c->ability[3]-6);
        pool(c,1,v < 1 ? 1 : v,env);
    }
}

/*
 *  Act on the key just taken.  Returns 0 once the character is accepted;
 *  the pools are then set.
 */
int
sasgenstep(
struct sasgen *g,
struct saschar *c,
const struct sasenv *env,
char *out)
{
    int at=g->cursor, was=at < 0 ? -at : at, a, b, old, v;
    int choose=(g->flags&GENF_CHOOSE), next=(g->flags&GENF_NEXT);

    *out=0;
    redraw(g,c,was,0,&out);
    if (!choose && !next) {
        at=(at < 0) ? was-1 : at+1;
    }
    else {
        at=was;
    }
    if (was >= 1 && was <= 5) {
        if (choose) {
            old=c->race;
            c->race=(short)at;
            redraw(g,c,old,0,&out);
            redraw(g,c,at,0,&out);
        }
        if (next) {
            at=c->sex+5;
        }
        else if (at < 1) {
            at=5;
        }
        else if (at > 5) {
            at=1;
        }
    }
    else if (was >= 6 && was <= 7) {
        if (choose) {
            old=c->sex+5;
            c->sex=(short)(at-5);
            redraw(g,c,old,0,&out);
            redraw(g,c,at,0,&out);
        }
        if (next) {
            at=c->align+8;
        }
        else if (at < 6) {
            at=7;
        }
        else if (at > 7) {
            at=6;
        }
    }
    else if (was >= 8 && was <= 10) {
        if (choose) {
            old=c->align+8;
            c->align=(short)(at-8);
            redraw(g,c,old,0,&out);
            redraw(g,c,at,0,&out);
        }
        if (next) {
            at=11;
        }
        else if (at < 8) {
            at=10;
        }
        else if (at > 10) {
            at=8;
        }
    }
    else if (was >= 11 && was <= 17) {
        if (choose && g->first >= 0) {  /* swap the two scores          */
            a=was-11;
            b=g->first-11;
            g->first=-1;
            v=c->ability[a];
            c->ability[a]=c->ability[b];
            c->ability[b]=(short)v;
            redraw(g,c,was,0,&out);
            redraw(g,c,a+GEN_SCORES,0,&out);
            if (a != b) {
                redraw(g,c,b+11,0,&out);
                redraw(g,c,b+GEN_SCORES,0,&out);
            }
        }
        else if (choose) {
            g->first=(short)was;
            redraw(g,c,was,1,&out);
        }
        else if (next && g->first < 0) {
            at=c->cls+17;
        }
        else if (at < 11) {
            at=17;
        }
        else if (at > 17) {
            at=11;
        }
    }
    else if (was >= 18 && was <= 21) {
        if (choose) {
            old=c->cls+17;
            c->cls=(short)(at-17);
            redraw(g,c,old,0,&out);
            redraw(g,c,at,0,&out);
        }
        if (next) {
            at=GEN_ACCEPT;
        }
        else if (at < 18) {
            at=21;
        }
        else if (at > 21) {
            at=18;
        }
    }
    else if (was == GEN_ACCEPT) {
        at=was;
        if (choose) {
            sasgenpools(c,env);
            return(0);
        }
        if (next) {
            at=GEN_ROLL;
        }
    }
    else if (was == GEN_ROLL) {
        at=was;
        if (choose) {
            sasgenroll(c,env);
            for (v=GEN_SCORES ; v <= NFIELDS ; v++) {
                redraw(g,c,v,0,&out);
            }
        }
        else if (next) {
            at=GEN_SELECT;
        }
    }
    else if (was == GEN_SELECT) {
        at=was;
        if (choose) {
            at=c->race;
        }
        else if (next) {
            at=GEN_ACCEPT;
        }
    }
    g->flags&=~(GENF_CHOOSE|GENF_NEXT);
    redraw(g,c,at,1,&out);
    return(1);
}

/*
 *  Tidy a typed name and check it.  Words are of letters, two or more long
 *  (the last is not held to that), and are capitalised unless the player is
 *  privileged.
 */
int                                 /* NAME_...                         */
sasgenname(
char name[21],
int privileged,
const struct sasnames *host)
{
    char *p;
    int n=0;

    for (p=name ; *p ; p++) {
        if (isalpha((unsigned char)*p)) {
            n++;
            if (!privileged) {
                *p=(char)(n == 1 ? toupper((unsigned char)*p)
                    : tolower((unsigned char)*p));
            }
        }
        else if (*p != ' ') {
            return(NAME_BADCHAR);
        }
        else {
            if (n < 2) {
                return(NAME_BADWORD);
            }
            n=0;
        }
    }
    if (strlen(name) < 3) {
        return(NAME_SHORT);
    }
    if (host->taken(host->ctx,name)) {
        return(NAME_TAKEN);
    }
    return(NAME_OK);
}

static void
give(
struct sasslot *s,
int item,
const struct sasenv *env)
{
    sasmkitem(s,item,1,env);
    s->use|=USE_WORTHLESS;          /* starting gear cannot be sold     */
}

#define SPELL_LEARN(c,n)    ((c)->spells[(n)/8]|=(unsigned char)(1<<((n)%8)))

void
sasgengear(                         /* what one sets out with           */
struct saschar *c,
const struct sasenv *env)
{
    if (c->cls == CLS_MAGE || c->cls == CLS_CLERIC) {
        give(&c->equip[4],71,env);
        give(&c->equip[0],121,env);
        give(&c->equip[1],53,env);
        c->equip[1].owner=c->id;    /* their own spell book             */
        SPELL_LEARN(c,0);
        SPELL_LEARN(c,c->cls == CLS_MAGE ? 1 : 15);
    }
    else if (c->cls == CLS_THIEF) {
        give(&c->equip[5],73,env);
        give(&c->equip[0],99,env);
    }
    else {
        give(&c->equip[5],73,env);
        give(&c->equip[0],118,env);
    }
}

/*
 *  REST: a little healing, spells forgotten, and new levels.
 */

#define CLS_FIGHTER   1
#define CLS_MAGE      2
#define CLS_CLERIC    3

#define POOL_HP       0
#define POOL_MP       1
#define POOL_EN       2

#define MAXLEVEL    999
#define NBONUS       26             /* bonus by constitution, 0 to 25   */

static const short hitdie[5]={160,20,8,16,12};  /* by class             */

static const signed char hpbonus[2][NBONUS]={
    {0,-3,-2,-2,-1,-1,-1,0,0,0,0,0,0,0,0,1,2,2,2,2,2,2,2,2,2,2},
    {0,-3,-2,-2,-1,-1,-1,0,0,0,0,0,0,0,0,1,2,3,4,5,5,6,6,6,7,7}};
                                    /* others, fighters                 */

static int
within(
int v,
int hi)
{
    return(v < 0 ? 0 : v > hi ? hi : v);
}

static void
grow(                               /* raise a pool and its maximum     */
struct saschar *c,
int pool,
int n)
{
    c->pool[pool][1]=(short)(c->pool[pool][1]+n);
    c->pool[pool][0]=(short)(c->pool[pool][0]+n);
}

static long
needed(                             /* experience to stand at level     */
int cls,
int level)
{
    long sum=0, step=sasclassxp[cls];
    int lvl;

    for (lvl=1 ; lvl < level ; ) {
        sum+=step;
        lvl++;
        if (lvl == 10 || lvl == 25 || lvl == 50 || lvl == 100
          || lvl == 250 || lvl == 500) {
            step*=2;
        }
    }
    return(sum);
}

int
sashpgain(                          /* hit points for one level         */
const struct saschar *c,
int rolled,                         /* 0 = the most the die can give    */
const struct sasenv *env)
{
    int hp=hitdie[c->cls];

    if (rolled) {
        hp=env->roll(1,hp);
    }
    hp+=hpbonus[c->cls == CLS_FIGHTER][within(sasability(c,4,env),NBONUS-1)];
    return(hp < 1 ? 1 : hp);
}

static void
onelevel(
struct saschar *c,
int old,                            /* the level being left             */
const struct sasenv *env)
{
    int n;

    grow(c,POOL_HP,sashpgain(c,old > 1,env));
    if (sasagegroup(c) < 2) {       /* the young gain energy too        */
        n=sasdice(1,6,env);
        grow(c,POOL_EN,n+within(sasability(c,0,env)-24,3));
    }
    if (c->cls == CLS_MAGE || c->cls == CLS_CLERIC) {
        n=sasdice(2,6,env);
        grow(c,POOL_MP,n+within(sasability(c,
            c->cls == CLS_MAGE ? 2 : 3,env)-24,6));
    }
}

/*
 *  As shipped: experience earned beyond the new level is thrown away.
 */
static int                          /* levels gained                    */
advance(
struct saschar *c,
const struct sasenv *env)
{
    long total;
    int level, gained, i;

    if (c->xp <= 0 || c->cls < 0 || c->cls > 4
      || saspool(c,POOL_HP,0,env) != saspool(c,POOL_HP,1,env)) {
        return(0);
    }
    total=sasexp(c);
    for (level=1 ; level < MAXLEVEL && needed(c->cls,level+1) <= total ; ) {
        level++;
    }
    gained=level-c->level;
    if (gained <= 0) {
        return(0);
    }
    c->xp=0;
    level=c->level;
    c->level=(short)(level+gained);
    for (i=0 ; i < gained ; i++) {
        onelevel(c,level+i,env);
    }
    return(gained);
}

int                                 /* 0 = not understood               */
sasrest(
struct saschar *c,
const char *args,
unsigned char *memorised,           /* 4 bytes, one bit a spell         */
const struct sasenv *env,
int *gained)                        /* new levels, to announce          */
{
    int i;

    *gained=0;
    if (!sascmdend(args)) {
        return(0);
    }
    if (!sasrestore(c,POOL_HP,1,env)) {
        sasrestore(c,POOL_EN,1,env);
    }
    if (c->cls == CLS_MAGE || c->cls == CLS_CLERIC) {
        for (i=0 ; i < NSASSPELL ; i++) {
            sasbitclear(memorised,i);
        }
    }
    *gained=advance(c,env);
    return(1);
}
