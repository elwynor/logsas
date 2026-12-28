/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASCORE.H                                                              *
 *    Data layouts and loaders.                                              *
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

#ifndef SASCORE_H
#define SASCORE_H

#include <stdio.h>

#ifdef __LP64__                     /* host tests: keep records 32-bit  */
typedef int saslong;
#else
typedef long saslong;
#endif

#define MAPHDR      256             /* SAS.MAP header bytes             */
#define TERSIZ     1024             /* one terrain record               */
#define NCREATURE    52             /* creature kinds (13 are people)   */
#define NBUILTIN     13             /* NPCs built into the module       */
#define NPCITEMS     10
#define NAMBUF       80

struct sasmaphdr {                  /* first words of the map header    */
    char name[31];                  /* 0x00 "Chasm of Chaos"            */
    char magic[9];                  /* 0x1F "SASMAP"                    */
    short nterrain;                 /* 0x28 terrain records             */
    short levels;                   /* 0x2A                             */
    short width;                    /* 0x2C                             */
    short height;                   /* 0x2E                             */
    short ground;                   /* 0x30 index of level zero         */
};

struct sasterrain {                 /* what the game keeps in memory    */
    unsigned char glyph[2];         /* record 0x10                      */
    unsigned char alt[2];           /* record 0x12                      */
    unsigned char attr[2];          /* 0x14,0x15 with colours remapped  */
    short flags;                    /* record 0x3FE                     */
};

struct sasmap {
    struct sasmaphdr hdr;
    struct sasterrain *terrain;
    long cellpos;                   /* file offset of the first cell    */
    FILE *fp;
};

struct sasnpc {                     /* 52 bytes                         */
    short kind;                     /* 1-based creature number          */
    short val[13];                  /* the values after the name        */
    short item[NPCITEMS];           /* terrain/item numbers, 0 = none   */
    short timer;                    /* 0x30                             */
    short last;                     /* 0x32                             */
};

#define UIDLEN      30              /* account User-ID bytes            */
#define PLRSIZ    2034              /* one LOGSASUS.DAT record          */
#define NHANDS       2              /* equip slots 0 and 1 are hands    */
#define NEQUIP      10              /* hands and worn                   */
#define NRINGS       8
#define NAMMO        6              /* slots for arrows                 */
#define NPACK       20
#define NABILITY     7
#define NPOOL        3              /* hit points, magic, endurance     */
#define NSASITEM   136              /* item kinds, 0 is nothing         */
#define NLEVELS     12              /* title steps                      */

#define IT_CORPSE   10              /* item category                    */
#define ITF_HELD     4              /* bonus applies while in the hand  */
#define ATTR_HP      9              /* pool attribute numbers           */
#define EFF_FLOAT    3              /* no harm from falling             */
#define EFF_AURA     2              /* aura shield turns attacks        */
#define EFF_DEFEND  17              /* bless raises attribute 13        */
#define EFF_WIZEYE  11              /* sees the whole window            */
#define EFF_SEEINVIS 12
#define EFF_INVIS   14

#pragma pack(1)
struct sasslot {                    /* 20 bytes                         */
    short item;                     /* 0 = empty                        */
    saslong value;                  /* price                            */
    short qty;
    short charges;                  /* scroll: spell number             */
    saslong owner;                  /* corpse: the dead character's id  */
    short origin;                   /* drink: what the container holds  */
    short use;                      /* copy of the item's use flags     */
    short flags;                    /* copy of the item's flags         */
};

#define ST_UNSEEN    1              /* nobody sees this character       */
#define ST_NOHARM    2              /* not set upon until they fight    */
#define ST_NOCKED    4              /* an arrow is on the string        */
#define ST_DROPPED   8              /* belongings left behind           */
#define ST_LOST     16              /* can never be raised              */

#define NAFFL       16
#define AFF_POISON   1
#define AFF_DISEASE  2
#define AFF_PARALYSIS 4             /* these two stop any defence       */
#define AFF_STUN     8
#define AFF_DEAD    12
#define AFF_STONE   13
#define AFF_FROZEN  14
#define AFF_GONE    15              /* eradicated                       */
#define NAFFKIND    15

struct sasaffl {                    /* 12 bytes                         */
    short type;                     /* 0 = none                         */
    short wait;                     /* in force once this has run out   */
    short time;                     /* steps left, below 0 = for good   */
    short amount;                   /* damage of a step                 */
    short every;                    /* ticks between steps              */
    short count;
};

#define PREF_COLOR  1               /* COLOR ON: framed screen, colours */
#define PREF_TERSE  2               /* VERBOSE OFF                      */

struct saslocker {                  /* what a person keeps in the bank  */
    struct sasslot slot[NPACK];
    saslong gold;
};

struct saschar {                    /* record 30 onward                 */
    char name[21];
    short cls;                      /* 1 fighter .. 4 thief             */
    short level;
    saslong xp;                        /* earned beyond the level's base   */
    short kind;                     /* negative = not a player          */
    saslong id;                        /* unique, used by corpses          */
    short sex;                      /* 1 = male                         */
    short race;                     /* 1 human .. 5 halfling            */
    short align;                    /* 0 good, 1 neutral                */
    saslong age;
    saslong gold;
    short x;
    short y;
    short z;
    short unk37;
    short facing;                   /* 1 south 2 north 3 east 4 west    */
    struct sasaffl affl[NAFFL];     /* 0x3b: poison, paralysis, death.. */
    short ability[NABILITY];        /* str dex int per con luck speed   */
    short pool[NPOOL][2];           /* [hp,mp,en][current,maximum]      */
    struct sasslot equip[NEQUIP];
    struct sasslot ring[NRINGS];
    struct sasslot ammo[NAMMO];
    struct sasslot pack[NPACK];
    unsigned char spells[4];        /* 0x485 bit n: spell n is known    */
    char unk489[0x48d-0x489];
    short breath;                   /* 0x48d rounds under water         */
    short rounds;                   /* 0x48f to wait: leaving, reaping  */
    short goodkills;                /* 0x491 good characters killed     */
    short state;                    /* 0x493 ST_... bits                */
    struct saslocker locker;        /* 0x495, outlives the character    */
    char unk629[0x7d2-0x629];
    short prefs;                    /* 0x7d2 PREF_... bits, kept        */
};

struct sasplayer {
    char userid[UIDLEN];            /* Btrieve key 0                    */
    struct saschar chr;
};
#pragma pack()

struct sasitemdef {
    const char *one;
    const char *many;
    short desc;                     /* description number, 0 = none     */
    short size;                     /* 1..4 (assumed)                   */
    short weight;                   /* tenths of a pound                */
    short value;                    /* base price                       */
    short category;                 /* 1 weapon 3 armour 4 shield ...   */
    short sub;                      /* row in the category's table      */
    short bonus;                    /* row in sasbonuses, 0 = none      */
    short use;                      /* how it is used                   */
    short flags;
    short handful;                  /* most taken up at once            */
};

#define NSASWEAPON  35              /* rows, 0 unused                   */
#define NSASARMOUR  21              /* rows, 0 unused; 18-20 shields    */

struct sasweapon {                  /* item category 1 or 2, row = sub  */
    short dice;
    short sides;
    short add;
    short type;                     /* 1-4, meaning not yet confirmed   */
    short unk08;
    short unk0a;
};

struct sasarmour {                  /* item category 3 or 4, row = sub  */
    short protect;                  /* assumed: how much it protects    */
    short unk[3];
};

#define NSASSPELL   25
#define SPL_MAGE     1              /* spell flags                      */
#define SPL_CLERIC   2
#define SPL_GROWS    4              /* cost rises with caster's level   */
#define CLS_MAGE     2
#define CLS_CLERIC   3

struct sasspell {
    const char *name;
    const char *words;              /* the incantation                  */
    short desc;                     /* description number               */
    short level;
    short cost;                     /* magic points                     */
    short price;
    short flags;
};

#define NSASFX     100              /* spells in force at once          */

struct saseffect {
    short spell;                    /* 0 = free                         */
    short ticks;
    short level;                    /* the caster's                     */
    const struct saschar *who;      /* NULL = not timed                 */
};

#define NSASPROFILE 35
#define NATTACK      6

#define NSASVOICE    7
#define NVOICE       6

struct sasvoice {                   /* what one kind of creature says   */
    short chance;                   /* in 100 per turn, to speak        */
    short say[NVOICE];              /* message, below 0 = hold off      */
    short noise[NVOICE];            /* a sound, below 0 = hold off      */
    short nearest[NVOICE];          /* squares off, of the sound        */
    short farthest[NVOICE];
    short how[NVOICE];              /* 1 = told, 2 = shouts, 4 = lead   */
    short random;                   /* any of them, not in turn         */
};

struct sasprofile {                 /* how a creature attacks, 128      */
    short msg[NATTACK];             /* description numbers              */
    short msg2[NATTACK];
    short least[NATTACK];           /* damage of a hit, 0 = none        */
    short most[NATTACK];
    short unk30[12];
    saslong special[NATTACK];       /* SPA_... bits                     */
    short variant[16];              /* row of sasaffvars, by affliction */
};

#define SPA_SURE      0x1L          /* special[] bits: cannot miss      */
#define SPA_POISON    0x8L
#define SPA_DISEASE   0x10L
#define SPA_PARALYSE  0x40L
#define SPA_STONE     0x100L
#define SPA_STUN      0x800L
#define SPA_KILL      0x8000L
#define SPA_GRIP      0x10000L      /* paralyses even the immune        */
#define SPA_SPELL     0x100000L

#define AFV_NOSAVE    1

struct sasaffvar {                  /* 16 bytes                         */
    short chance;                   /* percent                          */
    short wait;
    short lo;                       /* what the game reads              */
    short hi;
    short lo2;                      /* never read                       */
    short hi2;
    short unk0c;
    short flags;                    /* AFV_...                          */
};

struct sasblow {                    /* what one creature attack did     */
    short result;                   /* HIT_...                          */
    short damage;
    unsigned short took;            /* 1<<AFF_..., newly suffered       */
    short spell;                    /* 1 = the attack also casts        */
};

struct sasbonusdef {
    short attr[5];
    short amount[5];
};

struct sascreature {
    const char *one;                /* "black [bear]"                   */
    const char *many;               /* NULL for named people            */
};

#define ITEM_ARROW  128
#define IT_BOW        2             /* item category                    */
#define IT_TREASURE   8
#define CF_LOOT       2             /* creature carries random things   */
#define SASM_HAND0 0x100            /* sasmkmonster() results           */
#define SASM_HAND1  0x80

struct sascrtdef {                  /* what a creature starts with      */
    short unk08[2];
    short align;
    short agegroup;                 /* 0-4, below 0 = random            */
    short sex;
    short race;                     /* 0 = not a person                 */
    short cls;
    short ability[NABILITY];        /* 0 = rolled                       */
    short level;
    short unk26;
    short nattacks;
    short unk2a[3];
    short profile;                  /* row in sasprofiles, 0 = none     */
    short unk32[9];
    short needplus;                 /* weapon plus needed to hurt it    */
    short handpct[2];               /* chance of an item in each hand   */
    short hand[2][5];
    short armourpct;
    short armour[3];
    short shieldpct;
    short shield[3];
    short unk6e;
    short natarmour;                /* protection when nothing worn     */
    short dice8[2];                 /* not a person: low-high d8        */
    short dicemore[2];              /* and then this many of these      */
    short unk7a[5];
    short flags;
};

extern const struct sascreature sascreatures[NCREATURE];
extern const struct sascrtdef sascrtdefs[NCREATURE];
extern const struct sasnpc sasbuiltin[NBUILTIN];
extern const struct sasitemdef sasitems[NSASITEM];
extern const struct sasbonusdef sasbonuses[];
extern const struct sasaffvar *const sasaffvars[NAFFKIND+1];
extern const short sasnaffvar[NAFFKIND+1];
extern const struct sasprofile sasprofiles[NSASPROFILE];
extern const struct sasvoice sasvoices[NSASVOICE];
extern const struct sasspell sasspells[NSASSPELL];
extern const struct sasweapon sasweapons[NSASWEAPON];
extern const struct sasarmour sasarmours[NSASARMOUR];
extern const short sasracewt[6];          /* body weight by race          */
extern const short sasclassxp[5];         /* first level step by class    */
extern const short saslevels[NLEVELS];    /* level for each title         */

/* host services the rules depend on */
struct sasenv {
    int (*effect)(const struct saschar *c, int effect);   /* active?    */
    int (*corpsewt)(saslong owner);/* body weight, -1 if owner not found */
    int (*roll)(int lo, int hi);    /* random number lo..hi, lo if lo>hi */
    int (*shelter)(const struct saschar *c);    /* throws cannot reach  */
    const struct sascrtdef *(*creature)(const struct saschar *c);
    int (*corpsesize)(saslong owner);/* body size, -1 if owner not found */
};

#define MIND_BAND      0x1          /* one of several that keep together*/
#define MIND_HEAD      0x2          /* the first of them                */
#define MIND_OUT       0x4
#define MIND_ROUSED   0x10          /* will attack; SASM_HAND0/1 too    */
#define MIND_FLEEING  0x20          /* in this word                     */
#define MIND_ONCORPSE 0x40
#define MIND_AFTER   0x400          /* follows its foe                  */
#define MIND_SELL    0x800          /* ... to sell what was asked for   */
#define MIND_TAN    0x1000          /* ... to tan a hide                */
#define MIND_QUOTE  0x2000          /* ... or only to price it          */
#define SPA_FAR        0x2L         /* special[]: works at a distance   */
#define SPA_FARONLY    0x4L         /* and not at all close to          */

struct sasmind {                    /* what a creature has in mind      */
    short foe;                      /* 0, channel+1, or a creature's    */
    short draw;                     /* what it threw                    */
    short count;                    /* its turn counter                 */
    short cool;                     /* before the sixth attack again    */
    short flags;                    /* MIND_..., SASM_HAND...           */
    short wait;                     /* below 0, turns before it speaks  */
    short step;                     /* which of its words is next       */
};

struct sasmindenv {                 /* what the game does for a mind    */
    const struct sasenv *env;
    void *ctx;
    struct sasmind *(*mind)(void *ctx, const struct saschar *c);
    struct saschar *(*find)(void *ctx, int kind);   /* NULL if not there*/
    int (*gone)(void *ctx, const struct saschar *c);
    int (*sees)(void *ctx, const struct saschar *c, const struct saschar *t);
    int (*heading)(void *ctx, const struct saschar *c,
        const struct saschar *t);
    int (*stunned)(void *ctx, const struct saschar *c);
    int (*burning)(void *ctx, int x, int y, int z);
    int (*weapon)(void *ctx, const struct saschar *c, int *hand);
    int (*launcher)(void *ctx, int item);
    int (*bow)(void *ctx, int item);
    int (*retrieve)(void *ctx, struct saschar *c, int item);
    void (*arm)(void *ctx, struct saschar *c, int hand);
    void (*flee)(void *ctx, struct saschar *c, int x, int y, int z);
    void (*pursue)(void *ctx, struct saschar *c, struct saschar *t);
    void (*wander)(void *ctx, struct saschar *c);
    void (*swing)(void *ctx, struct saschar *c, struct saschar *t, int hand);
    void (*hurl)(void *ctx, struct saschar *c, struct saschar *t, int hand);
    void (*nock)(void *ctx, struct saschar *c, int hand);
    void (*shoot)(void *ctx, struct saschar *c, struct saschar *t, int hand);
    void (*punch)(void *ctx, struct saschar *c, struct saschar *t);
    void (*special)(void *ctx, struct saschar *c, struct saschar *t, int n);
};

int sashurtlevel(const struct saschar *c, const struct sasenv *env);
void sasmindcalm(struct sasmind *r);
void sasmindstruck(struct saschar *c, const struct saschar *foe,
    const struct sasmindenv *m);
void sasmindturn(struct saschar *c, const struct sasmindenv *m);

void sasmindsummon(struct saschar *c, const struct saschar *who, int errand,
    const struct sasmindenv *m);

struct saschar *sasfollower(const struct saschar *c,
    const struct sasmindenv *m);

#define MIND_LOOSE    0x8           /* not bound to its own ground      */
#define NPC_SHUNS     0x2           /* sasnpc.last: its terrain is what
                                       it keeps off, not what it keeps  */
#define CRT_OPENS     0x4           /* sascrtdef flags: opens doors     */
#define CRT_WATERONLY 0x8
#define CRT_TRACKS    0x40          /* finds a foe it cannot see        */
#define MIND_WATCHED  0x200         /* a player saw it this round       */

struct sasroamenv {                  /* what getting about needs         */
    const struct sasworld *w;
    const struct sasmindenv *m;
    void *ctx;
    const struct sasnpc *(*home)(void *ctx, const struct saschar *c);
    void (*opened)(void *ctx, int x, int y, int z, int terrain);
    struct saschar *(*each)(void *ctx, int i);  /* all about, NULL ends:
                                       creatures last first, then players */
    int (*forage)(void *ctx, struct saschar *c);    /* 1 = that will do */
    void (*atbody)(void *ctx, struct saschar *c, struct saschar *t);
    void (*talk)(void *ctx, struct saschar *c);     /* last of its turn */
};

#define TALK_SAYS     0              /* how a creature puts it           */
#define TALK_SHOUTS   1
#define TALK_TOLD     2

struct sastalkenv {
    const struct sasenv *env;
    void *ctx;
    struct sasmind *(*mind)(void *ctx, const struct saschar *c);
    void (*say)(void *ctx, struct saschar *c, int msg, int how);
    void (*noise)(void *ctx, struct saschar *c, int msg, int lead,
        int nearest, int farthest);
};

int sasvoiced(struct saschar *c, const struct sastalkenv *e);
void sastalk(struct saschar *c, const struct sastalkenv *e);

int sasstepto(struct saschar *c, int dir, int really,
    const struct sasroamenv *r);
void sasfollow(const struct saschar *c, const struct sasroamenv *r);
void sasflee(struct saschar *c, int fx, int fy, int fz,
    const struct sasroamenv *r);
void sasdrift(struct saschar *c, const struct sasroamenv *r);
int sasway(const struct saschar *c, int x, int y, int z,
    const struct sasworld *w);
int saspounce(struct saschar *c, const struct sasroamenv *r);
int sasclosein(struct saschar *c, int x, int y, int z,
    const struct sasroamenv *r);
void saschase(struct saschar *c, struct saschar *t,
    const struct sasroamenv *r);
int sashomely(const struct saschar *c, int x, int y, int z,
    const struct sasroamenv *r);
void sasmindscent(struct saschar *c, const struct saschar *t,
    const struct sasmindenv *m);

#define CRT_GATHERS   0x2           /* sascrtdef flags: picks things up */
#define CRT_CARRION   0x100         /* goes after the fallen            */

struct saslootenv {                  /* what looting needs               */
    const struct sasenv *env;
    struct sasfloor *f;
    void *ctx;
    struct saschar *(*player)(void *ctx, int i);    /* NULL ends        */
    struct saschar *(*body)(void *ctx, saslong owner);
    int (*would)(void *ctx, const struct saschar *c, int x, int y, int z);
    void (*scent)(void *ctx, struct saschar *c, struct saschar *t);
    int (*strip)(void *ctx, struct saschar *t);     /* 0 = done before  */
    void (*took)(void *ctx, struct saschar *c, int item);
    void (*devoured)(void *ctx, struct saschar *c, struct saschar *t,
        int item);
};
int sasscent(struct saschar *c, const struct saslootenv *e);
int sasscavenge(struct saschar *c, const struct saslootenv *e);
void sasdevour(struct saschar *c, struct saschar *t,
    const struct saslootenv *e);

void sasclean(const char *src, char *dst, int *number);
int sasnamehit(const char *input, const char *name);
extern short sasfrozen;             /* the Sysop's FREEZE: none steps  */
extern short sasit;                 /* what "it" and "them" stand for   */
int saspronoun(const char *text);
const char *sasmeant(const char *word, int plural);
int sasabbrev(const char *typed, const char *name);
int sascrtfind(const char *input);
int sasmapopen(struct sasmap *map, const char *path);
int sascell(struct sasmap *map, int x, int y, int level);
void sasmapclose(struct sasmap *map);

int sasbonus(const struct saschar *c, int attr, const struct sasenv *env);
int sasability(const struct saschar *c, int n, const struct sasenv *env);
int saspool(const struct saschar *c, int pool, int which,
    const struct sasenv *env);
int sasunitweight(const struct sasslot *s, const struct sasenv *env);
int sasweight(const struct saschar *c, const struct sasenv *env);
int sasload(const struct saschar *c, const struct sasenv *env);
int sasagegroup(const struct saschar *c);
void sasageing(struct saschar *c, struct saschar *hand);
long sasexp(const struct saschar *c);
int sastitleno(const struct saschar *c);
const char *sastitle(const struct saschar *c);

int sasspellclass(const struct saschar *c, int spell);
int sasspellready(const struct saschar *c, int spell);
int sasspellcost(const struct saschar *caster, int spell);
int sasspelltime(const struct saschar *caster);
int sasbit(const unsigned char *bits, int n);
int sasheld(const struct saschar *c, const unsigned char *bits);
void sasbitclear(unsigned char *bits, int n);
int sasfxon(const struct saseffect *fx, const struct saschar *who, int spell);
int sasfxadd(struct saseffect *fx, const struct saschar *who,
    const struct saschar *caster, int spell, int ticks);
int sasfxtick(struct saseffect *fx, void (*over)(const struct saseffect *e));
void sasfxdrop(struct saseffect *fx, const struct saschar *who);
#define HIT_FUMBLE   0              /* sasattack() results              */
#define HIT_NOHARM   1              /* needs a better weapon            */
#define HIT_DODGED   2
#define HIT_AURA     3
#define HIT_BLOCKED  4
#define HIT_PARRIED  5
#define HIT_ARMOUR   6
#define HIT_HIT      7
#define HIT_CRIT     8

int sasafflicted(const struct saschar *c, int type);
int sasparryitem(const struct saschar *c);
int sasprotect(const struct saschar *c, const struct sasenv *env);
int sasattack(const struct saschar *attacker, const struct saschar *target,
    int weapon, const struct sasenv *env);
int sasweaponhit(int item);
int sasdamage(const struct saschar *attacker, const struct saschar *target,
    int base, int result, const struct sasenv *env);
int sasseverity(const struct saschar *c, int damage,
    const struct sasenv *env);
int sashurt(struct saschar *c, int pool, int amount,
    const struct sasenv *env);
int sasdice(int n, int sides, const struct sasenv *env);
long saskillxp(const struct saschar *killer, const struct saschar *victim,
    const struct sasenv *env);
void sasaward(struct saschar *c, long xp, const struct sasenv *env);
int saskillcredit(struct saschar *killer, const struct saschar *victim);
int sasafflict(struct saschar *c, int type, int wait, int time, int amount,
    int every);
void sasaffdrop(struct saschar *c, int i);
void sasaffclear(struct saschar *c);
unsigned sasafftick(struct saschar *c, const struct sasenv *env);
extern void (*sastold)(struct saschar *c, int type);  /* it takes hold */

#define MSG_FLSICK   106
#define MSG_FSTIFF   107
#define NEWSIZ       80
int sasaffown(int type);
int sasaffsays(char *line, const char *name, int type);
void sasdie(struct saschar *c, int how, const struct sasenv *env);
void sascreatureblow(struct saschar *attacker, struct saschar *target,
    int attack, const struct sasenv *env, struct sasblow *blow);
int sasrestore(struct saschar *c, int pool, int n, const struct sasenv *env);
int sasraise(struct saschar *c, const struct sasenv *env, int *temple);
void sasrevive(struct saschar *c, const struct sasenv *env);
#define DIR_UP       9              /* 1 S 2 N 3 E 4 W 5 SE 6 SW 7 NE 8 NW */
#define DIR_DOWN    10
#define NSTEP        3              /* most steps in one command        */
#define TF_SOLID     0x01           /* terrain flags                    */
#define TF_OPAQUE    0x02           /* cannot be seen through           */
#define TF_FIRE      0x10
#define TF_CLIMB     0x08
#define TF_LANDMARK  0x04           /* has lines for LOOK AROUND        */
#define TF_DARK      0x20
#define TF_WATER     0x40
#define TF_WEB       0x80
#define T_STAIRSUP   16             /* terrain numbers                  */
#define T_STAIRSDOWN 17
#define T_OPENDOOR       56

struct sasworld {
    short width;                    /* x and y count from 1             */
    short height;
    short levels;
    short ground;                   /* levels below level zero          */
    void *ctx;
    int (*cell)(void *ctx, int x, int y, int z);    /* 0 = open air     */
    int (*flags)(void *ctx, int x, int y, int z);   /* TF_... there     */
    int (*hardness)(void *ctx, int x, int y, int z);    /* 0 to 5       */
};

struct sasmove {                    /* what one movement command did    */
    short steps;
    short fell;                     /* levels, -1 = no fall             */
    short doors;                    /* open secret doors passed through */
    short obstacle;                 /* terrain walked into, else 0      */
    short nmsg;
    short msg[8];                   /* LOGSAS.MSG numbers, in order     */
};

int sascondition(const struct saschar *c, const struct sasenv *env);
int sascanmove(const struct sasworld *w, int dir, int x, int y, int z);
int sasfacing(int facing, int dir);
void sasfall(struct saschar *c, const struct sasworld *w, int x, int y, int z,
    const struct sasenv *env, struct sasmove *m);
void saswalk(struct saschar *c, const struct sasworld *w,
    const short dirs[NSTEP], int swimming, const struct sasenv *env,
    struct sasmove *m);
#define NPERCELL     20             /* separate things on one spot      */
#define MAXPILE    2520
#define USE_LIGHT  0x20             /* slot use bits: a burning thing   */
#define USE_FRAGILE 0x08
#define USE_LIT    0x80
#define USE_VANISH 0x200
#define USE_DOUSABLE 0x200          /* item use bit: can be put out     */

struct saspile {                    /* 26 bytes                         */
    short x, y, z;
    struct sasslot slot;
};

struct sasfloor {                   /* everything lying about, by x,y,z */
    struct saspile *pile;
    int n;
    int max;
};

#define DROP_NOTHING   0            /* nothing to drop, or no room      */
#define DROP_GONE      1            /* vanished                         */
#define DROP_BROKE     2
#define DROP_LANDED    3

struct sasdrop {
    short result;                   /* DROP_...                         */
    short x, y, z;                  /* where it ended up                */
    short splash;                   /* hit the water from above         */
    short sank;                     /* it is in water                   */
    short doused;                   /* a light went out                 */
    short corpse;                   /* its owner now lies at x,y,z      */
};

int sasfloorfind(const struct sasfloor *f, int x, int y, int z);
int sasfloorput(struct sasfloor *f, int x, int y, int z,
    const struct sasslot *s);
#define USE_HIDDEN 0x04             /* not seen or named until found    */
#define USE_FIXED  0x10             /* never used up: stays put         */

#define NDEPOSIT     6              /* kinds of hidden treasure         */
void sasfound(short lying[NDEPOSIT], int item, int qty);
int sasfloorsave(const struct sasfloor *f, const char *path,
    const char *tag);
int sasfloorload(struct sasfloor *f, const char *path, const char *tag);
void sasstrew(struct sasfloor *f, const struct sasworld *w,
    short lying[NDEPOSIT],
    const struct saschar *(*each)(void *ctx, int i), void *ctx,
    const struct sasenv *env);
int sasfloorat(const struct sasfloor *f, int x, int y, int z, int hidden);
int sasflooritem(const struct sasfloor *f, int x, int y, int z, int item);
int sasfloorcorpse(const struct sasfloor *f, int x, int y, int z,
    saslong owner);
int sasfloornamed(const struct sasfloor *f, int x, int y, int z,
    const char *text);
void sasfloortake(struct sasfloor *f, int i, int qty);
#define GET_OK         0            /* now in a hand                    */
#define GET_HANDSFULL  1
#define GET_NOTTHERE   2            /* not that many lying here         */
#define GET_TOOMANY    3            /* more than a handful              */
#define GET_TOOHEAVY   4            /* over half the lift in one go     */
#define GET_TOOMUCH    5            /* would be overloaded              */

struct sasgot {
    short result;                   /* GET_...                          */
    short hand;                     /* 0 or 1                           */
    short qty;
    short treasure;                 /* item number of a found treasure  */
};

void sasgrab(struct sasfloor *f, int i, struct saschar *c, const char *word,
    int asked, int numbered, const struct sasenv *env, struct sasgot *g);
void sasfetch(struct sasslot *from, struct saschar *c, const char *word,
    int asked, int numbered, struct sasgot *g);
int sasslotnamed(const struct sasslot *s, int n, const char *text);
void sasdropit(struct sasfloor *f, const struct sasworld *w, int x, int y,
    int z, struct sasslot *s, int gentle, const struct sasenv *env,
    struct sasdrop *d);
void sassink(struct saschar *c, const struct sasworld *w, int swimming,
    const struct sasenv *env, struct sasmove *m);

#define NDOORS        20
#define DOORTIME      30            /* ticks a door stays open          */

struct sasdoors {                   /* doors waiting to swing shut      */
    struct {
        short terrain;              /* the open door, 0 = free          */
        short x, y, z;
        short timer;
    } door[NDOORS];
};

struct sasdoorhost {
    void *ctx;
    int (*nearby)(void *ctx, int x, int y, int z);    /* player within 4 */
    int (*occupied)(void *ctx, int x, int y, int z);  /* player there    */
    void (*shut)(void *ctx, int x, int y, int z, int terrain);
};

int sasdooropen(struct sasdoors *d, int x, int y, int z, int terrain);
int sasdoorshut(int terrain);
void sasdoortick(struct sasdoors *d, const struct sasfloor *f,
    const struct sasdoorhost *h);
#define NVIEW         9             /* the map window, viewer in middle */
#define NSEEN         7             /* others listed beside it          */
#define DAYTICKS   7200

#define SEEN_LETTER   0x01          /* what changed since the last look */
#define SEEN_HERE     0x02          /* on the viewer's own spot         */
#define SEEN_NAME     0x04
#define SEEN_COUNT    0x08
#define SEEN_HEALTH   0x10

struct sasviewcell {
    unsigned char ch[2];
    unsigned char attr[2];
};

struct sasseen {                    /* a letter on the map              */
    char letter;                    /* 'A'.. ; anything else = free     */
    char mark;
    short line;                     /* its line in the list, 0 to 6     */
    const struct saschar *who;
    short count;                    /* creatures of a kind on one spot  */
    short health;                   /* 0 to 5, only on the same spot    */
    short flags;                    /* SEEN_...                         */
};

struct sasviewer {                  /* what a look depends on           */
    const struct sasworld *world;
    const struct sasterrain *terrain;               /* [number-1]       */
    const struct sasfloor *floor;
    const struct sasenv *env;
    const struct saschar *const *other;             /* all in play,     */
    int nother;                                     /* creatures first  */
    short clock;                    /* 0 to DAYTICKS-1                  */
    short graphic;                  /* PC character set and colours     */
    unsigned char icon;             /* marks things lying               */
    short iconcol, selfcol, othercol;
    short namecol;                  /* names in the list                */
    void *ctx;
    void (*noticed)(void *ctx, const struct saschar *o);
    /* what several of a creature are called, NULL if they have no such name */
    const char *(*many)(void *ctx, const struct saschar *o);
};

struct saspanel {                   /* where the list beside goes       */
    void *ctx;
    void (*move)(void *ctx, int row, int col);      /* from 1           */
    void (*color)(void *ctx, int attr);
    void (*text)(void *ctx, const char *s);
    void (*reset)(void *ctx);                       /* plain colours    */
};

struct sasscreen {                  /* where a changed map is sent      */
    void *ctx;
    void (*move)(void *ctx, int row, int col);      /* from 1           */
    void (*right)(void *ctx, int n);
    void (*put)(void *ctx, int attr, int ch);
};

int sasdaypart(int clock);
int sasdaytick(short *clock, short *day);
int sasmoon(int day);
int sassees(const struct sasviewer *v, const struct saschar *c, int x, int y,
    int z);
int sascansee(const struct sasviewer *v, const struct saschar *c,
    const struct saschar *o);
int sashealth(const struct saschar *c, const struct sasenv *env);
int sasdistance(int x1, int y1, int x2, int y2);
void saslook(const struct sasviewer *v, const struct saschar *c,
    struct sasseen seen[NSEEN]);
void sasview(const struct sasviewer *v, const struct saschar *c,
    const struct sasseen seen[NSEEN], struct sasviewcell cell[NVIEW][NVIEW]);
void sasviewsend(struct sasviewcell last[NVIEW][NVIEW],
    struct sasviewcell now[NVIEW][NVIEW], const struct sasscreen *s);
const char *sasnameseen(const struct sasviewer *v, const struct saschar *c,
    const struct saschar *o);
const char *sasmanyseen(const struct sasviewer *v, const struct saschar *c,
    const struct saschar *o);
void sasviewpanel(const struct sasviewer *v, const struct saschar *c,
    struct sasseen seen[NSEEN], const struct saspanel *p);
struct sashues {                    /* the sysop's screen colours       */
    short label, value, border;
};
struct sasdrawn {                   /* the figures now on a screen      */
    saslong xp, gold;
    short level, ill;
    short pool[NPOOL][2];
};
#define NILLS        16
extern const char *const sasills[NILLS];
void sasframe(int graphic, const struct sashues *h, const struct saspanel *p);
void sasfigures(struct sasdrawn *s, struct saschar *c, int all, int graphic,
    const struct sashues *h, const struct sasenv *env,
    const struct saspanel *p);
void sasstathand(const struct saschar *c, int hand, int graphic,
    const struct sashues *h, const struct saspanel *p);
#define NDESC        6              /* lines of terrain description     */
#define DESCWID     81
#define NRECENT      3              /* places not described twice       */
#define SASWIN_NEW   0x0800         /* next words start at the top      */
#define SASWIN_USED  0x1000         /* something said this tick         */
#define SASWIN_FULL  0x2000         /* gone round the bottom            */

struct saswindow {                  /* one player's message window      */
    short line;                     /* next line, 0 to 18               */
    short stamp;                    /* ticks to a fresh start           */
    short flags;                    /* SASWIN_...                       */
};

struct saswinout {                  /* where the window goes            */
    void *ctx;
    void (*move)(void *ctx, int row, int col);      /* from 1           */
    void (*down)(void *ctx);                        /* one line down    */
    void (*erase)(void *ctx);                       /* to end of line   */
    void (*color)(void *ctx, int attr);
    void (*text)(void *ctx, const char *s);
};

void sassay(struct saswindow *w, char *text, int size, int hold, int color,
    const struct saswinout *o);
void sastexttick(struct saswindow *w);
int sasareatext(const char desc[NDESC][DESCWID], char *out, int size);
int sasfmt(char *dst, int size, const char *fmt, ...);   /* length written */
void sascpy(char *dst, int size, const char *src);
void sascat(char *dst, int size, const char *src);
void sasnat(char *dst, int size, const char *src, int most);
FILE *sasfile(const char *path, const char *mode);
int sasareadue(const struct sasworld *w, const struct saschar *c,
    const short recent[NRECENT], int brief);
void sasarearemember(short recent[NRECENT], int area);
void sasmapset(struct sasmap *map, int x, int y, int level, int terrain);
int sasmapdesc(struct sasmap *map, int terrain, char desc[NDESC][DESCWID]);
#define NLOOK       3               /* lines seen from a way off        */
int sasmaplook(struct sasmap *map, int terrain, char line[NLOOK][DESCWID]);
int sasopensky(const struct sasworld *w, int x, int y, int z);
int saslookaround(const struct sasviewer *v, const struct saschar *c,
    int said, int (*lines)(void *ctx, int terrain,
    char line[NLOOK][DESCWID]), void *ctx, char *out, int size);
void sasexamine(const struct sasslot *s, const struct saschar *body,
    const char *(*words)(void *ctx, int msg), void *ctx, char *out,
    int size);
struct sasfigure {                  /* how the one looked at appears    */
    const char *the;                /* "Aldo", "the orc"                */
    const char *a;                  /* "an orc"                         */
    int desc;                       /* their own description, 0 = none  */
    int health;                     /* sashealthwords, 0 = unhurt       */
};
void sasportray(const struct saschar *t, const struct sasfigure *f,
    const char *(*words)(void *ctx, int msg), void *ctx, char *out,
    int size);
#define PHRASELEN   41              /* a terrain's "on the ground"      */
void sasplainname(const char *name, char *out, int size);
void sasnumber(int n, char *out);
void sasonething(int item, char *out, int size);
int saslist(struct sasslot *s, int n, int exact, const char *before,
    const char *after, char *out, int size);
extern const struct saschar *sasdropper;    /* whose hands let go    */
extern void (*sasdropnews)(const struct sasslot *s,
    const struct sasdrop *d);       /* NULL = nothing is told           */
int sasmushrooms(const struct sasfloor *f, int x, int y, int z);
int sasspot(const struct sasfloor *f, int x, int y, int z,
    const char *phrase, char *out, int size);
int sasmapphrase(struct sasmap *map, int terrain, char phrase[PHRASELEN]);
#define HEARLEN    240              /* one "You hear ..." line          */
struct sasnoise {
    const struct saschar *from;     /* who made it: hears nothing       */
    short x, y, z;
    const char *what;               /* "a voice"                        */
    short lead;                     /* "Nearby, you hear ..."           */
    short seen;                     /* also told to those who see there */
    short nearest, farthest;        /* squares off; farthest 0 = any    */
};
int sasheading(int x1, int y1, int x2, int y2);
int sasclearpath(const struct sasworld *w, int x1, int y1, int x2, int y2,
    int z, int mask);
int sashear(const struct sasviewer *v, const struct saschar *c,
    const struct sasnoise *s, char *out, int size);
void sasspeech(const struct saschar *c, const char *words, int shout,
    char clear[HEARLEN], struct sasnoise noise[2]);
int sassubmerged(const struct sasworld *w, int x, int y, int z);
int sasutter(const char *name, const char *text, int chant, int wet,
    const struct sasenv *env, char *line, char *words, int size);
#define NSASCMD     46
#define SASWORD     80              /* one typed word                   */
#define NTYPED      12              /* directions kept from one line    */
struct sascmd {
    const char *word;
    short level;                    /* 0 always, 1 moving, 2 acting,    */
                                    /*   3 sysop                        */
    short cost;                     /* two on a line may make 3         */
    short help;                     /* message, 0 = none                */
    short after;                    /* 1 ends hiding, 2 puts away what  */
};                                  /*   is nocked                      */
extern const struct sascmd sascmds[NSASCMD];
struct sascmdhost {                 /* what reading a line needs        */
    void *ctx;
    const struct saschar *c;
    short sysop;
    short mayact;                   /* the account may play             */
    void (*say)(void *ctx, int msg, const char *state);
    int (*run)(void *ctx, int cmd, const char **args);  /* 0 = not so   */
    void (*after)(void *ctx, int after);
    int (*stopped)(void *ctx);      /* no second command                */
    void (*directed)(void *ctx, const char *who);       /* after a "/"  */
    int (*other)(void *ctx, const char *line);  /* 1 = taken, not a cmd */
};
const char *sasblank(const char *p);
const char *sasword(const char *p, char word[SASWORD]);
int sasstarts(const char **p, const char *word);
int sascmdend(const char *p);

struct sasturn {                    /* a place in the round's order     */
    short who;                      /* 0 = nobody                       */
    short speed;
};
struct sasranking {                 /* while the order is being made    */
    short lucky;                    /* places taken out of turn         */
    short speed;                    /* of the last one ranked           */
};
int sasfortune(int luck, const struct sasenv *env);
void sasplace(struct sasranking *o, struct sasturn *list, int max, int who,
    const struct saschar *c, const struct sasenv *env);
int sasnextcmd(const char **p);
int sasdirword(const char **p);
int sassame(const char *a, const char *b);
extern const signed char sasdirx[11], sasdiry[11];
int sasdirpeek(const char *p);
int sasdirections(const char **p, short dirs[NTYPED]);
int sascmdfind(const char *p);
int sascommand(const struct sascmdhost *h, const char *line);
struct sasorder {                   /* what a moving command asks for   */
    short msg;                      /* refused: the message             */
    short dir;                      /* a step to take, 0 = none         */
    short swimming;                 /* keeps the head above water       */
    short x, y, z;                  /* where a climb ends               */
};
int sasclimb(const struct sasworld *w, const struct saschar *c,
    const char *args, const struct sasenv *env, struct sasorder *o);
int sasswim(const struct sasworld *w, const struct saschar *c,
    const char *args, const struct sasenv *env, struct sasorder *o);
int sasdive(const struct sasworld *w, const struct saschar *c,
    const struct sasenv *env, struct sasorder *o);
#define SASGETNAME   256
#define FROM_FLOOR    1             /* here, or on a counter or altar   */
#define FROM_HELD     2             /* out of the sack or locker: done  */
#define FROM_GOLD     3             /* gold drawn from the locker: done */
#define FROM_OFF      4             /* "get off": another command       */
struct sasfetched {
    short from;                     /* FROM_..., 0 = see msg            */
    short msg;                      /* refused                          */
    short x, y, z;                  /* FROM_FLOOR: which square         */
    short qty;                      /* how many were asked for          */
    short numbered;                 /* the player gave the number       */
    struct sasgot got;              /* FROM_HELD                        */
    char name[SASGETNAME];          /* as typed                         */
};
int sasget(const struct sasworld *w, struct saschar *c, struct saslocker *l,
    const char *args, struct sasfetched *o);
void saswhat(const char *line, char *out, int size);
#define NRACE_SIZES    6
#define TERR_ALTAR     28           /* 28 and 29                        */
#define TERR_COUNTER   34           /* 34 and 35                        */
#define TERR_LOCKER    38
int sasalike(const char *a, const char *b);
int sashowmany(const char **p, short *qty, short *numbered);
const char *sasupto(const char *p, const char *want);
void sascopyname(const char *p, const char *end, char *out);
int sasbeside(const struct sasworld *w, const struct saschar *c, int kind,
    short *x, short *y);
int sashandof(const struct saschar *c, const char *word);
int sasitemfind(const char *text);
int sashelp(const char *args);       /* HELP: the message to show  */
int sasnamedhand(const struct saschar *c, const char *word, int *side);
int sasalikebutqty(const struct sasslot *a, const struct sasslot *b);
int sasslotis(const struct sasslot *s, const char *word);
void sastohand(struct saschar *c, const struct sasslot *s, int qty,
    struct sasgot *g);
int sasbodysize(const struct saschar *c, const struct sasenv *env);
int sasslotsize(const struct sasslot *s, const struct sasenv *env);

#define PUT_DONE      1             /* nothing left to do, see msg      */
#define PUT_DOWN      2             /* out of the hand: now sasdropit() */
#define PUT_STOWED    3             /* into the sack or locker          */
#define PUT_GOLD      4             /* gold into the locker             */
#define PUT_WEAR      5             /* "put on": another command        */
struct sasplaced {
    short what;                     /* PUT_..., 0 = not understood      */
    short msg;                      /* refused                          */
    short hand;
    short qty;
    short numbered;
    short item;
    short doused;                   /* a light went out in the sack     */
    short gentle;                   /* set down, not dropped            */
    short x, y, z;                  /* PUT_DOWN: where                  */
    struct sasslot slot;            /* PUT_DOWN: what                   */
    char name[SASGETNAME];          /* as typed                         */
};
int sasdropcmd(struct saschar *c, const char *args, const struct sasenv *env,
    struct sasplaced *o);
struct sasdressed {                 /* wear, remove, draw, sheathe      */
    short msg;                      /* refused                          */
    short item;                     /* the thing msg is about           */
    short treasure;                 /* a mushroom came to hand          */
    char name[SASGETNAME];          /* as typed                         */
};
int saswear(struct saschar *c, const char *args, struct sasdressed *o);
int sasremove(struct saschar *c, const char *args, struct sasdressed *o);
int sasdraw(struct saschar *c, const char *args, struct sasdressed *o);
int sassheathe(struct saschar *c, const char *args, struct sasdressed *o);
int sasnock(struct saschar *c, const char *args, struct sasdressed *o);
struct sasate {                     /* eat and drink                    */
    short msg;
    short then;                     /* what came of it                  */
    short item;                     /* the thing msg is about           */
    char name[SASGETNAME];          /* as typed                         */
};
int saseat(struct saschar *c, const char *args, const struct sasenv *env,
    struct sasate *o);
int sasdrink(struct saschar *c, const char *args, const struct sasenv *env,
    struct sasate *o);
struct sasstats {                   /* show stats, in message order     */
    char race[12];
    char cls[12];
    short level;
    const char *title;
    const char *align;
    const char *age;
    short pool[NPOOL][2];           /* [hp,mp,en][now,most]             */
    const char *load;
    short pounds;
    short ability[NABILITY];
};
struct sasshowto {                  /* where what is shown goes         */
    void (*text)(void *ctx, const char *s);
    void (*msg)(void *ctx, int msg, const char *arg);   /* arg or NULL  */
    void (*stats)(void *ctx, int msg, const struct sasstats *s);
    void *ctx;
};
int sasshow(const struct saschar *c, const struct saslocker *locker,
    const char *args, const struct sasenv *env, const struct sasshowto *to);
struct sasdragged {                 /* drag                             */
    short msg;                      /* refused                          */
    short walk;                     /* 1 = take the step in dirs        */
    short dirs[NSTEP];
    short pile;                     /* what was taken hold of           */
    short x, y, z;                  /* where it is to be put down       */
    struct sasslot slot;            /* what                             */
    char name[SASGETNAME];          /* as typed                         */
};
int sasdraglift(const struct sasfloor *f, struct saschar *c, const char *args,
    const struct sasenv *env, struct sasdragged *o);
void sasdragdown(struct sasfloor *f, struct saschar *c,
    struct sasdragged *o);
struct sasbook {                    /* open, close, read and turn       */
    short msg;                      /* to show, 0 = none                */
    short item;                     /* the thing msg is about           */
    short spell;                    /* -1, or the spell msg describes   */
    short looked;                   /* 1 = say what is inside           */
    short inside;                   /* ... that; or the page asked for  */
    short x, y, z;                  /* a door to change                 */
    short terrain;                  /* ... to this; 0 = none            */
    char name[SASGETNAME];          /* as typed                         */
};
int sasread(struct saschar *c, const char *args, short *page,
    struct sasbook *o);
int sasturn(struct saschar *c, const char *args, short *page,
    struct sasbook *o);
void sasswap(struct saschar *c);
struct sassought {                  /* what SEARCH did                  */
    short msg;
    short x, y, z;                  /* a secret door to change          */
    short terrain;                  /* ... to this; 0 = none            */
    saslong body;                   /* owner of a body to spill, or 0   */
    char name[SASGETNAME];          /* as typed                         */
};
int sashide(const struct sasworld *w, struct saschar *c,
    const struct sasenv *env);
struct sasswung {                   /* what one blow did                */
    short msg;                      /* the message to you               */
    short them;                     /* ... to them, 0 none              */
    short others;                   /* ... to onlookers, 0 none         */
    short item;                     /* the weapon, 0 = bare             */
    short parry;                    /* what they parried with           */
    short result;                   /* HIT_...                          */
    short damage;
    short severity;                 /* 0-6, names the wound             */
    short looks;                    /* 0-6 how they now look, -1 none   */
    short killed;                   /* sasdie() them, telling them 299  */
    short shifted;                  /* your alignment moved             */
    short affliction;               /* a critical's kind to lay, 0 none */
    short dropped;                  /* item fumbled away                */
    short landed;                   /* item thrown that fell somewhere  */
    struct sasdrop drop;            /* ... where either of those went   */
};
const char *sasblowwords(int msg, int to, int item);
const char *sasshotwords(int msg);
void sasswing(const struct sasworld *w, struct sasfloor *f,
    struct saschar *c, struct saschar *target, const struct sasenv *env,
    struct sasswung *o);
void sasshoot(const struct sasworld *w, struct sasfloor *f,
    struct saschar *c, struct saschar *target, const struct sasenv *env,
    struct sasswung *o);
void sasthrow(const struct sasworld *w, struct sasfloor *f,
    struct saschar *c, struct saschar *target, int hand,
    const struct sasenv *env, struct sasswung *o);

struct sasthrowing {                /* what a THROW line asks for       */
    char name[NAMBUF];              /* the thing named                  */
    const char *at;                 /* the words after AT, else NULL    */
    short hand;                     /* holding it, -1 = nothing does    */
    struct sasswung put;            /* msg, or where it landed          */
};
int sasthrowcmd(const struct sasworld *w, struct sasfloor *f,
    struct saschar *c, const char *args, const struct sasenv *env,
    struct sasthrowing *o);
void saswound(struct saschar *c, struct saschar *target, int result,
    const struct sasenv *env, struct sasswung *o);

#define SPK_TOUCH     0             /* sasspellkind(): on you or AT one */
#define SPK_MISSILE   1             /* AT one, or it goes off here      */
#define SPK_AREA      2
#define SPK_ALONE     3             /* takes no words                   */
#define SND_HISS      1             /* "a fiery hiss"                   */
#define SND_BANG      2             /* "a sharp explosion"              */
#define SND_ROAR      3             /* "the roar of a fire"             */

struct sascasting {                 /* what a CAST line did             */
    short spell;                    /* -1 = none got cast               */
    short done;                     /* 1 worked, -1 failed              */
    short hurt;                     /* taken from the caster            */
    short sound;                    /* SND_..., 0 none                  */
    short fear;                     /* those nearby take fright         */
    short raise;                    /* the body item of one to raise    */
    short cured;
    short learned;                  /* spell+1 copied into the book     */
    short burnt;                    /* item destroyed                   */
    short area;                     /* sascastarea() has to follow      */
    short sx, sy;                   /* where its noise comes from       */
    const char *rest;               /* the words after the spell's name */
    char aim[NAMBUF];               /* who it is AT, "" = nobody named  */
    struct sasswung blow;           /* messages, and any damage         */
};
int sasincant(struct saschar *c, unsigned char *memorised, const char *line,
    const struct sasenv *env);
int sasspellkind(int spell);
const char *sascastwords(int msg, int to);
int sascastcmd(const struct sasworld *w, struct saschar *c,
    unsigned char *memorised, const char *args, struct sascasting *o);
void sascast(struct saschar *c, int spell, struct saschar *target,
    struct saseffect *fx, const struct sasenv *env, struct sascasting *o);

#define NSASAREA    100

struct sasarea {                    /* a spell lying on the ground      */
    short x, y, z;                  /* its centre                       */
    short ticks;                    /* 0 = free                         */
    short level;                    /* of the one who cast it           */
    unsigned short flags;           /* TF_...                           */
    unsigned char rows[7];          /* which squares around the centre  */
};

struct sasareahost {                /* who is caught by it              */
    void *ctx;
    void (*at)(void *ctx, int x, int y, int z, int fire);
};

int sasareaflags(const struct sasarea *all, int x, int y, int z);
void sascastarea(const struct sasworld *w, struct sasarea *all,
    struct saschar *c, const struct sasareahost *h, const struct sasenv *env,
    struct sascasting *o);
int sasburn(struct saschar *c, const struct sasenv *env);

#define CRT_AIRLESS  0x18           /* sascrtdef flags: never drowns    */
#define CRT_FIREPROOF 0x20          /* flames do it no harm             */

struct sasround {                   /* what to tell after sasround()    */
    short pain;                     /* messages, 0 none                 */
    short warn;
    short death;                    /* why it dies                      */
};

int sasround(const struct sasworld *w, struct saschar *c,
    const struct sasenv *env, struct sasround *o);

struct sasperiod {                  /* the sysop's recovery settings    */
    short round;                    /* rounds since the game began      */
    short xpaward;                  /* bonus experience, 0 none         */
    short xpevery;                  /* ... every this many rounds       */
    short hpevery;                  /* health/endurance point, 0 never  */
    short mpevery;                  /* magic point                      */
};

void sasperiod(struct saschar *c, int memorised,
    const struct sasperiod *p, const struct sasenv *env);
void sasareatick(struct sasarea *all);
int sasrest(struct saschar *c, const char *args, unsigned char *memorised,
    const struct sasenv *env, int *gained);
int sassearch(const struct sasworld *w, const struct sasfloor *f,
    struct sasdoors *doors, struct saschar *c, const char *args,
    struct sassought *o);
int sasspill(const struct sasworld *w, struct sasfloor *f,
    struct saschar *body, const struct sasenv *env,
    void (*dropped)(void *ctx, const struct sasslot *s,
        const struct sasdrop *d), void *ctx);
int sasopen(const struct sasworld *w, const struct sasfloor *f,
    struct saschar *c, const char *args, int open,
    int (*occupied)(void *ctx, int x, int y, int z), void *ctx, short *page,
    struct sasbook *o);
int sasput(const struct sasworld *w, struct saschar *c, struct saslocker *l,
    const char *args, const struct sasenv *env, struct sasplaced *o);
int sasarrivals(const struct sasnpc *e, const struct sasenv *env);
int sasmkmonster(struct saschar *c, int crtno, const struct sasenv *env);
void sasmkitem(struct sasslot *s, int item, int qty,
    const struct sasenv *env);
int sasnpcload(const char *path, int nterrain, struct sasnpc **list);

#define NSHOP          8            /* shops 1 to 7                     */
#define NSTOCK        16            /* things on a shop's shelves       */
#define USE_WORTHLESS  0x01         /* slot use bit: nobody pays for it */
#define USE_FULLPRICE  0x02         /* junk dealer: all of it, unshelved */
#define COME_SELL      1            /* why a peddler walks over         */
#define COME_QUOTE     2
#define COME_TAN       3

struct sasshops {
    struct sasslot stock[NSHOP][NSTOCK];
};

struct sasmerchant {                /* the townsperson spoken to        */
    const struct sasworld *world;
    struct sasfloor *floor;
    const struct saschar *self;
    const struct sascrtdef *def;    /* unk7a: [2] shop, [3] single item */
    int busy;                       /* already on the way to someone    */
    void *ctx;
    int (*reach)(void *ctx, int x, int y, int z);   /* can they get there? */
    int (*hide)(void *ctx, saslong owner);  /* hide off that beast, 0 none */
};

struct sasline {
    short item;
    saslong price;
};

struct sasdeal {                    /* what came of it                  */
    short reply;                    /* said by them, 0 nothing          */
    short msg;                      /* told to the customer, 0 nothing  */
    short item;                     /* the thing the message is about   */
    short plural;                   /* name it as several               */
    saslong price;
    short given;                    /* item put down for the customer   */
    short taken;                    /* item taken off the counter       */
    short tanned;
    short come;                     /* COME_..., 0 none                 */
    short listed;                   /* show the price list              */
    short nline;
    struct sasline line[NSTOCK];
    struct sasdrop drop;
};

void sasshopstock(struct sasshops *s, const struct sasenv *env);
int sasshopload(struct sasshops *s, const char *path);
int sasshopsave(const struct sasshops *s, const char *path);
void sasshopopen(struct sasshops *s, const char *path,
    const struct sasenv *env);
void sasshopsay(const struct sasmerchant *m, struct sasshops *s,
    struct saschar *c, const char *words, const struct sasenv *env,
    struct sasdeal *o);
void sasshoparrive(const struct sasmerchant *m, struct saschar *c,
    int errand, const struct sasenv *env, struct sasdeal *o);
void sastan(const struct sasmerchant *m, struct saschar *c, int asking,
    const struct sasenv *env, struct sasdeal *o);

#ifndef CLS_THIEF
#define CLS_THIEF      4
#endif
#define GENF_BUSY      0x20         /* a key is waiting to be acted on  */
#define GENF_ESC       0x80
#define GENF_CSI       0x100
#define GENF_CHOOSE    0x200
#define GENF_NEXT      0x400
#define SASGENOUT      2048         /* most one step can send           */

struct sasgen {
    short cursor;                   /* field 1-31, negative: going back */
    short first;                    /* score picked for a swap, or -1   */
    unsigned short flags;           /* GENF_...                         */
};

#define NAME_OK        0
#define NAME_BADCHAR   1
#define NAME_BADWORD   2
#define NAME_SHORT     3
#define NAME_TAKEN     4

struct sasnames {
    void *ctx;
    int (*taken)(void *ctx, const char *name);  /* player, account, beast */
};

int sashpgain(const struct saschar *c, int rolled, const struct sasenv *env);
void sasgenroll(struct saschar *c, const struct sasenv *env);
void sasgennew(struct saschar *c, saslong *lastid, int male,
    const struct sasenv *env);
void sasgendraw(struct sasgen *g, const struct saschar *c, int field, int lit,
    char *out);
void sasgenstart(struct sasgen *g, const struct saschar *c, char *out);
int sasgenkey(struct sasgen *g, int byte, int mask);
int sasgenstep(struct sasgen *g, struct saschar *c, const struct sasenv *env,
    char *out);
void sasgenpools(struct saschar *c, const struct sasenv *env);
int sasgenname(char name[21], int privileged, const struct sasnames *host);
void sasgengear(struct saschar *c, const struct sasenv *env);

void sascommandwords(const char *p, char *out);
void sasbarename(const char *name, char *out);
extern const char *const sashealthwords[7];

struct sasaimer {                   /* who is aiming                    */
    const struct sasviewer *v;
    const struct saschar *self;
    const struct sasseen *seen;     /* NSEEN lines                      */
    const char *(*kindname)(const struct saschar *o);  /* of a creature */
};
int sasmadeout(const struct sasviewer *v, const struct saschar *c,
    const struct saschar *o);
const struct saschar *sasaim(const struct sasaimer *m, const char *args,
    int shot, short *msg);
const struct saschar *sasinview(const struct sasaimer *m,
    const char *args);

struct sasslain {                   /* who has to be told of a death    */
    const struct sascrtdef *def;    /* of a creature, NULL a player     */
    unsigned char *memorised;       /* a player's ready spells, or NULL */
    int rounds;                     /* their wait from now              */
    void (*dropped)(void *ctx, const struct sasslot *s,
        const struct sasdrop *d);
    void *ctx;
};
int sasslain(const struct sasworld *w, struct sasfloor *f, struct saschar *c,
    int how, const struct sasslain *h, const struct sasenv *env);

#endif
