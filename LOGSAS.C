/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    LOGSAS.C                                                               *
 *    The part that talks to the host.                                       *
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

#ifdef SASHOST                      /* the module only                  */
#include "gcomm.h"
#include "majorbbs.h"
#include "bbsutils.h"
#ifndef __BUILDV10MODULE
#include "layer.h"
#endif
#include <stddef.h>
#include <ctype.h>
#include <stdlib.h>
#include "SASCORE.H"
#include "LOGSAS.H"

#ifdef __BUILDV10MODULE             /* V10 has the DFA calls only       */
#include "dfaapi.h"
#define BTVFILE DFAFILE
#define opnbtv(name,len)    dfaOpen(name,(USHORT)(len),NULL)
#define setbtv(f)           dfaSetBlk(f)
#define updbtv(rec)         dfaUpdate(rec)
#define insbtv(rec)         dfaInsert(rec)
#define clsbtv(f)           dfaClose(f)

static GBOOL
acqbtv(                             /* keys must be in writable memory  */
VOID *rec,
const CHAR *key,
SHORT keyno)
{
    static CHAR buf[UIDLEN];

    stlcpy(buf,key,sizeof(buf));
    return(dfaAcqEQ(rec,buf,keyno));
}
#endif

#define VERSION     "1.24"
#define RECSIZ      0x3fa           /* the module's one record          */
#define REC_TEXT    4               /* bulletin, shown unless it is "0" */
#define REC_CLOCK   0x285           /* time of day, then day of month   */
#define REC_DAY     0x287
#define REC_NEXTID  0x289

#if defined(__WIN32__) || defined(_WIN32)
#define SASINIT init__logsas        /* the host looks for init__<DLL>   */
#else
#define SASINIT init__sas           /* as the DOS module exports it     */
#endif

VOID EXPORT SASINIT(VOID);

static GBOOL saslon(VOID);
static GBOOL sasinp(VOID);
static GBOOL sasinj(VOID);
static SHORT saslof(VOID);
static VOID sashup(VOID);
static VOID sasfin(VOID);
static int sysop(const char *args);
static VOID tow(const struct saschar *c);
static int chanof(const struct saschar *c);
static VOID arrive(struct sasnpc *e, int most);
static VOID emptyprf(void);
static int ingame(VOID);
static VOID play(VOID);

struct module sasmodule={
    "",
    saslon,
    sasinp,
    dfsthn,
    NULL,
    saslof,
    sashup,
    NULL,
    NULL,
    sasfin
};

#define NQUEUE      6               /* lines waiting for their turn     */
#define QSIZ       79

struct sasuser {                    /* volatile data of one channel     */
    struct sasplayer p;             /* as in LOGSASUS.DAT               */
    struct sasgen gen;
    struct sasviewcell last[NVIEW][NVIEW];
    struct sasdrawn drawn;          /* the status figures on screen     */
    struct saswindow win;           /* the message window               */
    short recent[NRECENT];          /* places lately described          */
    struct sasslot hand[2];         /* the hands as on the screen       */
    short page;                     /* of the book last read            */
    short combat;                   /* seconds since a blow was struck  */
    struct sasseen seen[NSEEN];     /* who is listed beside the map     */
    unsigned char memorised[4];     /* spells held ready, one bit each  */
    FILE *ins;                      /* instructions being shown         */
    long rankpos;                   /* where the rankings have got to   */
    short rankno;
    short typed;                    /* characters on the typing line    */
    char escaped, bracket;          /* part way through an arrow key    */
    char quiet;                     /* not echoed until redrawn         */
    char fresh;                     /* the character has just been made */
    char queued[NQUEUE][QSIZ];      /* typed, one done each round       */
    char nqueued;
    char lastcmd[QSIZ];             /* for REPEAT                       */
    char acted, swam;               /* this round                       */
    int shown;                      /* seconds left of the title        */
    char paying;                    /* the surcharge is on this caller  */
    char enterkey;                  /* what a bare Enter stands for    */
};

static int sasstt;                  /* module number                    */
static HMCVFILE sasmcv;
static BTVFILE *plrfile, *recfile;  /* Btrieve                          */
static char modrec[RECSIZ];
#define SASCLOCK (*(short *)(modrec+REC_CLOCK))
#define SASMONTHDAY (*(short *)(modrec+REC_DAY))
static struct sasmap map;
static struct sasfloor ground;      /* what lies about, not yet saved   */
static struct sasdoors doors;       /* those waiting to swing shut      */

#define MAXNEAR 100                 /* creatures looked at in one draw  */

static struct sasnpc *npcs;         /* who may be about, from LOGSAS.CFG */
static int nnpc;
static VOID *mobs;                  /* ... and those who are            */
static int nmobs,maxmobs;
static struct sasmind *minds;        /* what each creature is about      */
static saslong serial;              /* for their ids                    */
static int rndtim,ticks;
static struct sasturn *order;        /* who goes when, this round        */
static int part=-1;                  /* a turn of the day, to be told    */
static CHAR *trsfnm,*shpfnm;        /* files kept over a shutdown       */
static struct sasperiod period;     /* recovery and bonus experience    */
static short unfound[NDEPOSIT];     /* hidden treasure not yet found    */
static short *mobkind;               /* each one's creature number, 0    */
                                     /* = the place is free              */
static struct sasnpc **mobfrom;      /* the entry each one came from     */
static int surchg,schbeg,schend;     /* extra credits, and which hours   */
static char *schstg;                /* shown by Play while charging     */
static int surflag;                 /* the surcharge is in effect       */
static int suslom,hmdtim;            /* logon greeting, title screen     */
static short deadtm;                 /* rounds a player stays down       */
static struct sasshops shops;       /* what is on the shelves           */

static int drew;                    /* the map or list was written to   */
#define MOB(n) ((struct saschar *)ptrblok(mobs,(USHORT)(n)))
static VOID *users;                 /* one struct sasuser per channel   */
static char *playing;               /* in the game?                     */
static int atwill;                  /* the Sysop is casting             */
static char *keyplay;               /* sysop options                    */
static struct sashues hues;         /* frame, labels and figures        */
static short txtcol, plrcol, oppcol, opncol, trscol, msgtim;
static char trsicn;
static char pmtchr;                 /* the command prompt               */
static int pmtcol, inpcol;

#define PROMPTROW   21              /* where the typing goes            */

#define THEM(n) ((struct sasuser *)ptrblok(users,(USHORT)(n)))
#define ME      THEM(usrnum)

/*---------------------------------------------------------------- core ---*/

static struct saseffect fx[NSASFX];  /* spells in force                  */

static int
spelled(const struct saschar *c, int effect)
{
    return(sasfxon(fx,c,effect));
}

static const struct saschar *
bodyof(saslong id)                  /* whose remains, NULL if gone      */
{
    int i;

    for (i=0 ; i < nmobs ; i++) {
        if (mobkind[i] > 0 && MOB(i)->id == id) {
            return(MOB(i));
        }
    }
    for (i=0 ; i < nterms ; i++) {
        if (playing[i] && THEM(i)->p.chr.id == id) {
            return(&THEM(i)->p.chr);
        }
    }
    return(NULL);
}

static int                          /* 1 = not one of the peoples       */
beast(const struct saschar *c)
{
    return(c->kind < 0 && c->race < 1);
}

static int
bodyweight(saslong id)              /* in pounds, -1 = owner not known  */
{
    static const short byrace[6]={0,160,100,60,30,120};
    const struct saschar *c=bodyof(id);

    if (c == NULL) {
        return(-1);
    }
    if (beast(c)) {
        return(sascrtdefs[mobkind[-c->kind-1]-1].unk7a[1]);
    }
    return(c->race >= 0 && c->race < 6 ? byrace[c->race] : 0);
}

static int
bodysize(saslong id)
{
    const struct saschar *c=bodyof(id);

    if (c == NULL) {
        return(-1);
    }
    return(beast(c) ? sascrtdefs[mobkind[-c->kind-1]-1].unk7a[0]
      : sasbodysize(c,NULL));
}

static int
hostroll(int lo, int hi)
{
    return(lo >= hi ? lo : genrdn(lo,hi+1));
}

static int
noshelter(const struct saschar *c)
{
    (void)c;
    return(0);
}

static const struct sascrtdef *
creaturedef(const struct saschar *c) /* NULL for a player          */
{
    int n=-c->kind-1;

    return(c->kind < 0 && n < nmobs && mobkind[n] > 0
      ? &sascrtdefs[mobkind[n]-1] : NULL);
}

static const struct sasenv env={
    spelled,bodyweight,hostroll,noshelter,creaturedef,bodysize
};

static int
wcell(void *ctx, int x, int y, int z)
{
    return(sascell((struct sasmap *)ctx,x,y,z));
}

static int
wflags(void *ctx, int x, int y, int z)
{
    int n=sascell((struct sasmap *)ctx,x,y,z);

    return(n > 0 ? ((struct sasmap *)ctx)->terrain[n-1].flags : 0);
}

static int
whard(void *ctx, int x, int y, int z)
{
    (void)ctx;
    (void)x;
    (void)y;
    (void)z;
    return(0);
}

static struct sasarea areas[NSASAREA];    /* spells lying on the ground */

static int
wlaid(void *ctx, int x, int y, int z)    /* with what spells have laid  */
{
    return(wflags(ctx,x,y,z)|sasareaflags(areas,x,y,z));
}

static struct sasworld world;
static struct sasworld bare;             /* the ground alone            */

/*--------------------------------------------------------------- records -*/

static VOID
saverec(VOID)
{
    setbtv(recfile);
    if (acqbtv(NULL,"key",0)) {
        updbtv(modrec);
    }
}

static int                          /* 1 = the caller has a character   */
loadplr(VOID)
{
    setbtv(plrfile);
    return(acqbtv(&ME->p,usaptr->userid,0));
}

static VOID
saveplr(VOID)
{
    static struct sasplayer old;

    setbtv(plrfile);
    if (acqbtv(&old,ME->p.userid,0)) {
        updbtv(&ME->p);
    }
    else {
        insbtv(&ME->p);
    }
}

static int
taken(void *ctx, const char *name)
{
    static struct sasplayer other;
    static char key[UIDLEN];

    (void)ctx;
    setbtv(plrfile);
    stzcpy(key,name,sizeof(key));
    if (acqbtv(&other,key,1) && !sameas(other.userid,usaptr->userid)) {
        return(1);
    }
    return(!sameas(key,usaptr->userid) && uidxst(key));
}

static int privileged(VOID);
static VOID reask(VOID);
static VOID joinround(VOID);

static int                          /* 1 = may make or play a character */
mayplay(VOID)
{
    if (hasmkey(KEY1)) {
        return(1);
    }
    prfmsg(NOGACS);
    reask();
    return(0);
}

static int
privileged(VOID)
{
    return((usrptr->flags&MASTER)
        || (keyplay[0] != '\0' && haskey(keyplay) == 1));
}

/*--------------------------------------------------------------- screen --*/

static VOID
emptyprf(void)                      /* clrprf() alone leaves the text   */
{
    clrprf();
    *prfbuf='\0';
}

static VOID
ansimove(void *ctx, int row, int col)
{
    (void)ctx;
    drew=1;
    prf("\x1b[%d;%dH",row,col);
}

static VOID
ansiright(void *ctx, int n)
{
    (void)ctx;
    prf("\x1b[%dC",n);
}

static int                          /* COLOR ON                        */
graphic(VOID)
{
    return((ME->p.chr.prefs&PREF_COLOR) != 0);
}

static VOID
ansicolor(void *ctx, int attr)      /* already in ANSI's colour order   */
{
    (void)ctx;
    if (graphic()) {
        prf("\x1b[0%s%s;%d;%dm",(attr&8) ? ";1" : "",(attr&0x80) ? ";5" : "",
            ((attr>>4)&7)+40,(attr&7)+30);
    }
}

static VOID
ansiput(void *ctx, int attr, int ch)
{
    ansicolor(ctx,attr);
    prf("%c",ch);
}

static VOID
ansitext(void *ctx, const char *s)
{
    (void)ctx;
    prf("%s",s);
}

static VOID
ansireset(void *ctx)
{
    (void)ctx;
    prf("\x1b[0m");
}

static VOID
ansidown(void *ctx)                 /* one line down, same column       */
{
    (void)ctx;
    prf("\x1b[1B");
}

static VOID
ansierase(void *ctx)
{
    (void)ctx;
    prf("\x1b[K");
}

static struct saspanel panel={NULL,ansimove,ansicolor,ansitext,ansireset};

static VOID
msgwindow(const char *words)           /* words into the message window    */
{
    static struct saswinout out={
        NULL,ansimove,ansidown,ansierase,ansicolor,ansitext
    };
    static char text[2048];

    stzcpy(text,words,sizeof(text));
    sassay(&ME->win,text,sizeof(text),msgtim,txtcol,&out);
    ansireset(NULL);
    outprf(usrnum);
    emptyprf();
}

static VOID
saymsg(VOID)                        /* what prfmsg() just composed      */
{
    static char text[1024];

    stzcpy(text,prfbuf,sizeof(text));
    emptyprf();
    msgwindow(text);
}

static VOID
describe(VOID)                      /* the place just arrived at        */
{
    static char desc[NDESC][DESCWID], text[NDESC*DESCWID];
    struct saschar *c=&ME->p.chr;
    int area;

    area=sasareadue(&world,c,ME->recent,0);
    if (area < 0) {
        prfmsg(SBDKNS);
        stzcpy(text,prfbuf,sizeof(text));
        emptyprf();
        msgwindow(text);
    }
    else if (area > 0 && sasmapdesc(&map,area,desc)) {
        sasareatext((const char (*)[DESCWID])desc,text,sizeof(text)-1);
        sascat(text,sizeof(text),"\r");    /* only on arriving       */
        sasarearemember(ME->recent,area);
        msgwindow(text);
    }
}

static int                           /* 1 = something was written        */
showstats(int all)                  /* the lines under the map          */
{
    int i, before=strlen(prfbuf), wrote;

    sasfigures(&ME->drawn,&ME->p.chr,all,graphic(),&hues,&env,&panel);
    for (i=0 ; i < 2 ; i++) {
        if (all || memcmp(&ME->hand[i],&ME->p.chr.equip[i],
          sizeof(struct sasslot)) != 0) {
            ME->hand[i]=ME->p.chr.equip[i];
            sasstathand(&ME->p.chr,i,graphic(),&hues,&panel);
        }
    }
    wrote=(int)strlen(prfbuf) > before;
    if (wrote || before > 0) {      /* nothing to say: send nothing     */
        ansireset(NULL);
        outprf(usrnum);
        emptyprf();
    }
    return(wrote);
}

static VOID
totype(VOID)                        /* back to the end of the typing    */
{
    prf("\x1b[%d;%dH",PROMPTROW,ME->typed+2);
    ansicolor(NULL,inpcol);
}

static VOID
prompt(VOID)                        /* and whatever is typed so far     */
{
    char line[256];

    ME->win.flags&=~SASWIN_USED;
    prf("\x1b[%d;1H",PROMPTROW);
    ansicolor(NULL,pmtcol);
    prf("%c",pmtchr);
    ansicolor(NULL,inpcol);
    prf("\x1b[K");
    if (ME->typed > 0) {
        btuinp(usrnum,line);
        prf("%s",line);
    }
    ME->quiet=0;
}

/*---------------------------------------------------------------- typing ---*/

#define LINEMAX     78

static VOID
autotype(int chan, const char *word)    /* an arrow key: type and send  */
{
    struct sasuser *u=THEM(chan);
    const char *p;

    for (p=word ; *p != '\0' ; p++) {
        chiinp(chan,*p);
    }
    chiinp(chan,'\r');
    if (!u->quiet) {
        chious(chan,(char *)word);
        chiout(chan,'\r');
    }
    u->quiet=1;
    u->typed=0;
}

static CHAR
playkey(INT chan, INT c)            /* each byte typed during play      */
{
    static char *const way[4]={"n","s","e","w"};
    struct sasuser *u=THEM(chan);

    if (u->escaped) {
        u->escaped=0;
        if (c == '[') {
            u->bracket=1;
        }
        return(0);
    }
    if (u->bracket) {
        u->bracket=0;
        if (c >= 'A' && c <= 'D') {
            autotype(chan,way[c-'A']);
        }
        return(0);
    }
    c&=0x7f;
    if (c == 27) {
        if (u->typed == 0) {
            u->escaped=1;
        }
    }
    else if (c == '\r') {
        chiinp(chan,'\r');
        u->typed=0;
        if (!u->quiet) {
            chiout(chan,'\r');
        }
        u->quiet=1;
    }
    else if (c == '\b') {
        if (u->typed > 0) {
            chiinp(chan,'\b');
            u->typed--;
            if (!u->quiet) {
                chious(chan,"\b \b");
            }
        }
    }
    else if (c >= ' ' && u->typed < LINEMAX) {
        chiinp(chan,(char)c);
        u->typed++;
        if (!u->quiet) {
            chiout(chan,(char)c);
        }
    }
    return(0);
}

static VOID
drawmap(VOID)
{
    static struct sasviewer v;
    static struct sasviewcell now[NVIEW][NVIEW];
    static struct sasscreen scr={NULL,ansimove,ansiright,ansiput};
    static const struct saschar **others;
    const struct saschar *me=&ME->p.chr;
    int i, n=0;

    if (others == NULL) {
        others=(const struct saschar **)alczer(
            (nterms+MAXNEAR)*sizeof(*others));
    }
    for (i=0 ; i < nterms ; i++) {
        if (i != usrnum && playing[i]) {
            others[n++]=&THEM(i)->p.chr;
        }
    }
    for (i=0 ; i < nmobs && n < nterms+MAXNEAR ; i++) {
        struct saschar *c=MOB(i);

        if (mobkind[i] != 0 && abs(c->z-me->z) <= 1 && abs(c->x-me->x) <= NVIEW
          && abs(c->y-me->y) <= NVIEW) {
            others[n++]=c;
        }
    }
    setmem(&v,sizeof(v),0);
    v.world=&world;
    v.terrain=map.terrain;
    v.floor=&ground;
    v.env=&env;
    v.clock=SASCLOCK;
    v.other=others;
    v.nother=n;
    v.graphic=(short)graphic();
    v.icon=trsicn;
    v.iconcol=trscol;
    v.selfcol=plrcol;
    v.othercol=oppcol;
    v.namecol=opncol;
    saslook(&v,&ME->p.chr,ME->seen);
    sasview(&v,&ME->p.chr,ME->seen,now);
    sasviewsend(ME->last,now,&scr);
    sasviewpanel(&v,&ME->p.chr,ME->seen,&panel);
    ansireset(NULL);
}

/*----------------------------------------------------------------- menus -*/

static VOID
promptkey(int before)               /* a letter ending a prompt is not  */
{                                   /* shown: Enter alone types it      */
    int n=strlen(prfbuf);
    char c;

    ME->enterkey='\0';
    if (n <= before) {
        return;
    }
    c=prfbuf[n-1];
    if (!isspace((unsigned char)c) && c != ':' && c != '\b') {
        ME->enterkey=c;
        prfbuf[n-1]='\0';
        prfptr--;
    }
}

static VOID
enter(int substt)                   /* show a state's message and go there */
{
    int before=strlen(prfbuf);

    btumil(usrnum,substt == CHSNAM ? 20 : 127);
    switch (substt) {
    case SASMNUU:
    case SASMNUS:
        if (usrptr->substt != 0) {
            prfmsg(MNUHDR);
        }
        prfmsg(substt,surflag ? schstg : (char *)""); /* ends in a prompt */
        substt=privileged() ? SASPMTS : SASPMTU;
        break;
    default:
        prfmsg(substt);
        break;
    }
    promptkey(before);
    usrptr->substt=substt;
}

static VOID
reask(VOID)                         /* after a complaint: ask again and  */
{                                   /* drop the rest of the line         */
    enter(usrptr->substt);
    cncall();
}

static VOID
joinround(VOID)                     /* wait, not typing, for the round  */
{
    btulok(usrnum,1);
    enter(WAITEG);
    cncall();
}

static VOID
nopauses(VOID)                      /* no page breaks while we draw     */
{
    btuxnf(usrnum,0,19);            /* rstrxf() puts them back          */
}

static VOID
mainmenu(VOID)
{
    enter(privileged() ? SASMNUS : SASMNUU);
}

static VOID
bulletin(VOID)
{
    char *p=modrec+REC_TEXT, *end;
    char c;

    if (*p == '0' || *p == '\0') {
        return;
    }
    prf("\r");
    while (*p != '\0') {
        for (end=p ; *end != '\0' && *end != '\r' ; end++) {
        }
        c=*end;
        *end='\0';
        prf("\x1b[%dC%s\r",(int)((80-strlen(p))/2),p);
        *end=c;
        p=c == '\0' ? end : end+1;
    }
}

static VOID
hello(VOID)
{
    setmbk(sasmcv);
    ME->fresh=0;
    if (usaptr->ansifl&ANSON) {     /* a title screen to itself         */
        nopauses();
        prf("\x1b[0m\x1b[2J\x1b[1;1H");
        prfmsg(HELLO);
        bulletin();
        prfmsg(DSPVER,VERSION);
        ME->shown=hmdtim;           /* then the menu comes by itself    */
        enter(PAUSE);
    }
    else {
        prfmsg(HELLO);
        prfmsg(DSPVER,VERSION);
        bulletin();
        mainmenu();
    }
}

/*------------------------------------------------------------ character --*/

static VOID
sendraw(char *s)
{
    prf("%s",s);
    outprf(usrnum);
}

static CHAR keystroke(INT chan, INT c);

static VOID
startgen(VOID)
{
    static char out[SASGENOUT];

    if (loadplr()) {                /* as shipped: the end of the   */
        setmem(&ME->p.chr,offsetof(struct saschar,locker),0); /* old record, COLOR and        */
    }                               /* VERBOSE with it, is kept     */
    else {
        setmem(&ME->p,sizeof(ME->p),0);
    }
    stzcpy(ME->p.userid,usaptr->userid,UIDLEN);
    setbtv(recfile);
    acqbtv(modrec,"key",0);
    sasgennew(&ME->p.chr,(saslong *)(modrec+REC_NEXTID),usaptr->sex == 'M',
        &env);
    ME->p.chr.prefs|=PREF_COLOR;    /* a new one starts in colour   */
    saverec();
    setmem(&ME->gen,sizeof(ME->gen),0);
    ME->fresh=1;
    nopauses();
    btucmd(usrnum,"[");
    btuchi(usrnum,keystroke);
    enter(GENCHR);
    prfmsg(CGSHDR);
    outprf(usrnum);
    sasgenstart(&ME->gen,&ME->p.chr,out);
    sendraw(out);
}

static CHAR                         /* a byte while choosing            */
keystroke(INT chan, INT c)
{
    if (c >= 0 && sasgenkey(&THEM(chan)->gen,c,0x7f)) {
        btuinj(chan,0xf0);          /* act on it from the status routine */
    }
    return(0);
}

static VOID
genstep(VOID)
{
    static char out[SASGENOUT];

    if (sasgenstep(&ME->gen,&ME->p.chr,&env,out)) {
        sendraw(out);
        ME->gen.flags&=~GENF_BUSY;  /* ready for the next key           */
        return;
    }
    sendraw(out);
    sendraw("\x1b[19;1H\x1b[K\x1b[20;1H\x1b[K\x1b[21;1H\x1b[K"
        "\x1b[22;1H\x1b[K\x1b[23;1H\x1b[K\x1b[24;1H\x1b[K\x1b[0m\x1b[19;1H");
    btuchi(usrnum,NULL);
    rstrxf();
    enter(CHSNAM);
    outprf(usrnum);
}

static VOID
naming(VOID)
{
    static char name[21];
    static struct sasnames host={NULL,taken};
    int row;

    stzcpy(name,cncall(),sizeof(name));
    prf("\x1b[s");                    /* the last complaint goes       */
    for (row=21 ; row <= 24 ; row++) {
        prf("\x1b[%d;1H\x1b[K",row);
    }
    prf("\x1b[u");
    switch (sasgenname(name,privileged(),&host)) {
    case NAME_OK:
        stzcpy(ME->p.chr.name,name,sizeof(ME->p.chr.name));
        sasgengear(&ME->p.chr,&env);
        saveplr();
        joinround();                 /* straight into the game           */
        return;
    case NAME_BADCHAR:
        prfmsg(NAMERR);
        break;
    case NAME_BADWORD:
        prfmsg(WRDSHT);
        break;
    case NAME_SHORT:
        prfmsg(NAMSHT);
        break;
    default:
        prfmsg(NAMRES);
        break;
    }
    enter(CHSNAM);
}

/*------------------------------------------------------------------ game --*/

static int strike(const char *args);
static int loose(const char *args);
static int hurl(const char *args);
static int cast(const char *args);
static VOID quarrel(struct saschar *a, struct saschar *t);
static VOID recover(VOID);
static int gone(const struct saschar *c);
static VOID noise(const struct saschar *from, int x, int y, int z,
    const char *what);

static int quitting, redraw, arrived, fallen;   /* by this line        */

static VOID
paint(VOID)                         /* the whole screen, from clear     */
{
    nopauses();
    setmem(ME->last,sizeof(ME->last),0);
    setmem(ME->seen,sizeof(ME->seen),0);
    prf("\x1b[0m\x1b[2J");
    sasframe(graphic(),&hues,&panel);
    showstats(1);
    drawmap();
    outprf(usrnum);
}

/*-------------------------------------------------------------- commands -*/

static VOID
say(void *ctx, int msg, const char *state)
{
    (void)ctx;
    if (state != NULL) {
        prfmsg(msg,state);
    }
    else {
        prfmsg(msg);
    }
    saymsg();
}

static VOID
unhide(VOID)
{
    if (ME->p.chr.state&ST_UNSEEN) {
        ME->p.chr.state&=~ST_UNSEEN;
        say(NULL,NOLHID,NULL);
    }
}

static VOID
tow(const struct saschar *c)        /* the slain in one's hands go too  */
{
    struct saschar *body;
    int i;

    for (i=0 ; i < 2 ; i++) {
        if (c->equip[i].item > 0
          && sasitems[c->equip[i].item].category == IT_CORPSE
          && (body=(struct saschar *)bodyof(c->equip[i].owner)) != NULL) {
            body->x=c->x;
            body->y=c->y;
            body->z=c->z;
            body->unk37=c->unk37;
        }
    }
}

static VOID
walk(const short dirs[NTYPED], int swimming)
{
    static char desc[NDESC][DESCWID], text[NDESC*DESCWID];
    struct sasmove m;
    int i;

    if (swimming) {
        ME->swam=1;                  /* no sinking this round            */
    }
    saswalk(&ME->p.chr,&world,dirs,swimming,&env,&m);
    for (i=0 ; i < m.nmsg ; i++) {
        say(NULL,m.msg[i],NULL);
    }
    if (m.obstacle > 0 && sasmapdesc(&map,m.obstacle,desc)) {
        sasareatext((const char (*)[DESCWID])desc,text,sizeof(text));
        msgwindow(text);
    }
    fallen=m.fell >= 0;
    if (fallen) {
        struct saschar *c=&ME->p.chr;

        noise(c,c->x,c->y,c->z,
            (world.flags(world.ctx,c->x,c->y,c->z)&TF_WATER) ? "a splash"
              : "a thud");
    }
    arrived=m.steps > 0 || fallen;
    if (arrived) {
        tow(&ME->p.chr);
    }
}

static VOID
lyingat(int x, int y, int z)        /* what is on a spot                */
{
    static char text[1024];
    char phrase[PHRASELEN];
    int area=sascell(&map,x,y,z);

    if (area > 0 && sasmapphrase(&map,area,phrase)
      && sasspot(&ground,x,y,z,phrase,text,sizeof(text))) {
        msgwindow(text);
    }
}

static VOID
lying(VOID)                          /* what is underfoot                */
{
    struct saschar *c=&ME->p.chr;

    lyingat(c->x,c->y,c->z);
}

static VOID
refuse(int msg, int item, const char *typed)
{
    char name[SASGETNAME];

    stzcpy(name,typed,sizeof(name));
    if (name[0] == '\0' && item > 0 && item < NSASITEM) {
        sasplainname(sasitems[item].one,name,sizeof(name));
    }
    say(NULL,msg,name);             /* messages without a name ignore it */
}

static int
get(const char *args)
{
    static struct sasfetched o;
    static const short why[6]={0,HNSFUL,NTMHRE,HLDONE,TOOHVY,TOOMCH};
    struct saschar *c=&ME->p.chr;
    struct sasgot g;
    int i;

    if (!sasget(&world,c,&c->locker,args,&o)) {
        return(0);
    }
    if (o.msg != 0) {
        refuse(o.msg,0,o.name);
    }
    else if (o.from == FROM_FLOOR) {
        i=sasfloornamed(&ground,o.x,o.y,o.z,o.name);
        if (i < 0) {
            refuse(NONHRE,0,o.name);
            return(1);
        }
        sasgrab(&ground,i,c,o.name,o.qty,o.numbered,&env,&g);
        if (g.result != GET_OK && g.result <= GET_TOOMUCH) {
            refuse(why[g.result],0,o.name);
        }
        else if (g.treasure != 0) {
            sasfound(unfound,g.treasure,g.qty);
        }
    }
    if (o.msg == 0 && o.from != FROM_FLOOR && o.got.treasure != 0) {
        sasfound(unfound,o.got.treasure,o.got.qty);
    }
    return(1);
}

static VOID setting(const struct saschar *who, int put, int item,
    int x, int y, int z);

static int
putdown(const char *args, int put)  /* DROP, or PUT and PLACE           */
{
    static struct sasplaced o;
    struct saschar *c=&ME->p.chr;
    struct sasdrop d;
    int ok;

    ok=put ? sasput(&world,c,&c->locker,args,&env,&o)
           : sasdropcmd(c,args,&env,&o);
    if (!ok || o.what == 0 || o.what == PUT_WEAR) {
        return(0);
    }
    if (o.msg != 0) {
        refuse(o.msg,o.item,o.name);
    }
    if (o.what == PUT_DOWN) {
        sasdropper=c;
        sasdropit(&ground,&world,o.x,o.y,o.z,&o.slot,o.gentle,&env,&d);
        sasdropper=NULL;
        if (d.result != DROP_NOTHING) {
            setting(c,put,o.slot.item,o.x,o.y,o.z);
        }
    }
    return(1);
}

static int
dress(int (*what)(struct saschar *, const char *, struct sasdressed *),
      const char *args)
{
    static struct sasdressed o;
    int ok;

    setmem(&o,sizeof(o),0);
    ok=what(&ME->p.chr,args,&o);
    if (ok && o.msg != 0) {
        refuse(o.msg,o.item,o.name);
    }
    return(ok);
}

static int
feed(int drink, const char *args)
{
    static struct sasate o;
    int ok;

    setmem(&o,sizeof(o),0);
    ok=drink ? sasdrink(&ME->p.chr,args,&env,&o)
             : saseat(&ME->p.chr,args,&env,&o);
    if (!ok) {
        return(0);
    }
    if (o.msg == CNTEAT) {          /* named as the thing held       */
        static char thing[64];

        sasonething(o.item,thing,sizeof(thing));
        say(NULL,o.msg,thing);
    }
    else if (o.msg != 0) {
        refuse(o.msg,o.item,o.name);
    }
    if (o.then != 0) {
        say(NULL,o.then,NULL);
    }
    return(1);
}

static VOID
showtext(void *ctx, const char *s)
{
    (void)ctx;
    prf("%s",s);
}

static VOID
showmsg(void *ctx, int msg, const char *arg)
{
    (void)ctx;
    prfmsg(msg,arg == NULL ? "" : arg);
}

static VOID
showstat(void *ctx, int msg, const struct sasstats *s)
{
    (void)ctx;
    prfmsg(msg,ME->p.chr.name,s->race,s->cls,s->level,s->title,s->align,
        s->age,s->pool[1][0],s->pool[1][1],s->pool[0][0],s->pool[0][1],
        s->pool[2][0],s->pool[2][1],s->load,s->pounds,s->ability[0],
        s->ability[1],s->ability[2],s->ability[3],s->ability[4],
        s->ability[5],s->ability[6]);
}

static int
show(const char *args)
{
    static const struct sasshowto to={showtext,showmsg,showstat,NULL};

    if (!sasshow(&ME->p.chr,&ME->p.chr.locker,args,&env,&to)) {
        return(0);
    }
    saymsg();
    return(1);
}

static int
someone(int x, int y, int z, int reach)  /* a player within reach?      */
{
    int i, found=0;

    for (i=0 ; i < nterms && !found ; i++) {
        if (playing[i]) {
            struct saschar *c=&THEM(i)->p.chr;

            found=c->z == z && abs(c->x-x) <= reach && abs(c->y-y) <= reach;
        }
    }
    return(found);
}

static int
nearby(void *ctx, int x, int y, int z)
{
    (void)ctx;
    return(someone(x,y,z,4));
}

static int
occupied(void *ctx, int x, int y, int z)
{
    (void)ctx;
    return(someone(x,y,z,0));
}

static VOID
shut(void *ctx, int x, int y, int z, int terrain)
{
    (void)ctx;
    sasmapset(&map,x,y,z,terrain);
}

static VOID
told(const struct sasbook *o)       /* open, close, read and turn       */
{
    if (o->msg != 0) {
        refuse(o->msg,o->item,o->name);
    }
    if (o->terrain != 0) {
        sasmapset(&map,o->x,o->y,o->z,o->terrain);
        if (!sasdoorshut(o->terrain)) {
            sasdooropen(&doors,o->x,o->y,o->z,o->terrain);
        }
    }
}

static int
books(const char *word, const char *args)
{
    static struct sasbook o;
    int ok;

    setmem(&o,sizeof(o),0);
    if (sassame(word,"read")) {
        ok=sasread(&ME->p.chr,args,&ME->page,&o);
    }
    else if (sassame(word,"turn")) {
        ok=sasturn(&ME->p.chr,args,&ME->page,&o);
    }
    else {
        ok=sasopen(&world,&ground,&ME->p.chr,args,sassame(word,"open"),
            occupied,NULL,&ME->page,&o);
    }
    if (ok) {
        told(&o);
    }
    return(ok);
}

static VOID lookthere(int x, int y, int z);
static VOID spilt(void *ctx, const struct sasslot *s,
    const struct sasdrop *d);

static VOID pass(int chan, const char *text);

static int
within(const struct saschar *who, const struct sasdrop *d)
{
    return(who != NULL && who->x == d->x && who->y == d->y && who->z == d->z);
}

static VOID
dropnews(                           /* what is heard and seen of a drop */
const struct sasslot *s,
const struct sasdrop *d)
{
    static char line[HEARLEN];
    char name[NAMBUF], phrase[PHRASELEN];
    const struct saschar *told=NULL;
    int i, area;

    if (d->splash) {
        noise(NULL,d->x,d->y,d->z,"a splash");
    }
    if (d->result != DROP_BROKE && !d->doused) {
        return;
    }
    sasplainname(sasitems[s->item].one,name,sizeof(name));
    line[0]='\0';
    if (d->result == DROP_BROKE) {
        if (within(sasdropper,d)) {
            told=sasdropper;
            phrase[0]='\0';
            area=sascell(&map,d->x,d->y,d->z);
            if (area > 0 && !sasmapphrase(&map,area,phrase)) {
                phrase[0]='\0';
            }
            prfmsg(ITBROK,name,phrase);
        }
    }
    else if (within(&ME->p.chr,d)) {
        told=sasdropper;
        prfmsg(SPILLED,name);
    }
    if (told != NULL) {
        stzcpy(line,prfbuf,sizeof(line));
        emptyprf();
        i=chanof(told);
        if (i == usrnum) {
            msgwindow(line);
        }
        else if (i >= 0) {
            pass(i,line);
        }
    }
    if (d->result == DROP_BROKE) {
        noise(told,d->x,d->y,d->z,"the sound of glass shattering");
    }
}

static int
search(const char *args)
{
    static struct sassought o;
    struct saschar *t;

    setmem(&o,sizeof(o),0);
    if (!sassearch(&world,&ground,&doors,&ME->p.chr,args,&o)) {
        return(0);
    }
    if (o.msg != 0) {
        refuse(o.msg,0,o.name);
    }
    if (o.terrain != 0) {
        sasmapset(&map,o.x,o.y,o.z,o.terrain);
    }
    if (o.body != 0 && (t=(struct saschar *)bodyof(o.body)) != NULL) {
        sasspill(&world,&ground,t,&env,spilt,NULL);
        lookthere(ME->p.chr.x,ME->p.chr.y,ME->p.chr.z);
    }
    return(1);
}

static struct sasviewer *sight(VOID);
static VOID lookhere(char *text, int size, int x, int y, int z);
static struct saschar *whose(void *ctx, saslong owner);
static VOID toplayer(const struct saschar *who, const char *line);
static const char *kindname(const struct saschar *o);

static int
seenfrom(void *ctx, int terrain, char line[NLOOK][DESCWID])
{
    (void)ctx;
    return(sasmaplook(&map,terrain,line));
}

static VOID
sayhour(VOID)                        /* the time of day, from the sky    */
{
    prfmsg(ISSUNRIS+sasdaypart(SASCLOCK));
    if (sasdaypart(SASCLOCK) == 3) {
        stzcpy(prfbuf+strlen(prfbuf),"\r",8);
    }
    saymsg();
}

static VOID
around(VOID)                         /* the place and the land about    */
{
    static char desc[NDESC][DESCWID], text[2048];
    struct saschar *c=&ME->p.chr;
    int area;

    text[0]='\0';
    area=sascell(&map,c->x,c->y,c->z);
    if (area > 0 && sasmapdesc(&map,area,desc)) {
        sasareatext((const char (*)[DESCWID])desc,text,sizeof(text));
    }
    saslookaround(sight(),c,(int)strlen(text),seenfrom,NULL,text,
        sizeof(text)-700);
    lookhere(text,sizeof(text),c->x,c->y,c->z);
    msgwindow(text);
    if (sasopensky(&world,c->x,c->y,c->z)) {     /* a line of its own   */
        sayhour();
    }
}

static VOID
lookhere(                            /* what is on a spot, or nothing   */
char *text,                          /* added to what is there already  */
int size,
int x,
int y,
int z)
{
    static char found[1024];
    char phrase[PHRASELEN];
    int area, mush, len;

    mush=sasmushrooms(&ground,x,y,z);
    if (mush > 0) {
        prfmsg(mush > 1 ? NMUSHRM : AMUSHRM);
        len=(int)strlen(text);
        stzcpy(text+len,prfbuf,size-len);
        emptyprf();
        len=(int)strlen(text);
        stzcpy(text+len,"  ",size-len);
    }
    phrase[0]='\0';
    area=sascell(&map,x,y,z);
    if (area > 0 && !sasmapphrase(&map,area,phrase)) {
        phrase[0]='\0';
    }
    len=(int)strlen(text);
    if (sasspot(&ground,x,y,z,phrase,found,sizeof(found))) {
        stzcpy(text+len,found,size-len);
    }
    else {
        prfmsg(NTHONG,phrase);
        stzcpy(text+len,prfbuf,size-len);
        emptyprf();
    }
}

static VOID
lookthere(int x, int y, int z)
{
    static char text[2048];

    text[0]='\0';
    lookhere(text,sizeof(text),x,y,z);
    msgwindow(text);
}

static int
lookon(const char *args)             /* "look on [the] counter"          */
{
    struct saschar *c=&ME->p.chr;
    short x, y;
    int kind, none;

    sasstarts(&args,"the");
    if (sasstarts(&args,"counter")) {
        kind=TERR_COUNTER;
        none=NIFCTR;
    }
    else if (sasstarts(&args,"altar")) {
        kind=TERR_ALTAR;
        none=NIFALT;
    }
    else {
        return(0);
    }
    if (sasbeside(&world,c,kind,&x,&y)) {
        lookthere(x,y,c->z);
    }
    else {
        prfmsg(none);
        saymsg();
    }
    return(1);
}

static int
looktoward(int dir)                  /* "look north", "look up"         */
{
    static const short dx[11]={0,0,0,1,-1,1,-1,1,-1,0,0};
    static const short dy[11]={0,1,-1,0,0,1,1,-1,-1,0,0};
    struct saschar *c=&ME->p.chr;
    int x=c->x+dx[dir], y=c->y+dy[dir];

    if (world.flags(world.ctx,x,y,c->z)&TF_DARK) {
        prfmsg(CDRKNS);
        saymsg();
    }
    else if (dir == 9) {             /* up, to the sky                  */
        if (!sasopensky(&world,c->x,c->y,c->z)) {
            prfmsg(NOCSKY);
        }
        else {
            prfmsg(ISSUNRIS+sasdaypart(SASCLOCK));
            if (sasdaypart(SASCLOCK) == 3) {
                prfmsg(NEWMOON+sasmoon(SASMONTHDAY));
            }
        }
        saymsg();
    }
    else if (dir == 10) {
        lookthere(c->x,c->y,c->z);
    }
    else {                           /* turns that way; silent if bare  */
        c->facing=(short)sasfacing(c->facing,dir);
        if (sasfloorat(&ground,x,y,c->z,0) >= 0) {
            lookthere(x,y,c->z);
        }
    }
    return(1);
}

static const char *
message(void *ctx, int msg)          /* the words of one message        */
{
    static char words[4][1024];
    static int next;

    (void)ctx;
    next=(next+1)%4;
    prfmsg(msg);
    stzcpy(words[next],prfbuf,sizeof(words[0]));
    emptyprf();
    return(words[next]);
}

static int
lookinhand(int side)                 /* "look in right", 0; "left", 1   */
{
    static char text[2048];
    char name[80];
    const struct sasslot *s=&ME->p.chr.equip[side];

    if (s->item <= 0 || s->item >= NSASITEM) {
        prfmsg(HANDMT);
        saymsg();
    }
    else if (s->qty > 1) {
        sasplainname(sasitems[s->item].many,name,sizeof(name));
        prfmsg(QTYINH,s->qty,name);
        saymsg();
    }
    else {
        text[0]='\0';
        sasexamine(s,whose(NULL,s->owner),message,NULL,text,sizeof(text));
        msgwindow(text);
    }
    return(1);
}

static VOID
portray(struct saschar *t)          /* LOOK AT someone                 */
{
    static char text[2048], the[64], a[64];
    const struct sascrtdef *def=creaturedef(t);
    struct saschar *c=&ME->p.chr;
    struct sasviewer *v=sight();
    struct sasfigure f;
    const char *name;
    int plain, len;

    stzcpy(text,(char *)sasnameseen(v,c,c),sizeof(a));
    prfmsg(LOOKUOVR,text);
    stzcpy(text,prfbuf,sizeof(text));
    emptyprf();
    toplayer(t,text);

    name=sasnameseen(v,c,t);
    plain=strcmp(name,"unseen force") != 0
      && (def == NULL || (def->flags&1) != 0);
    if (plain) {
        stzcpy(the,(char *)name,sizeof(the));
        stzcpy(a,(char *)name,sizeof(a));
    }
    else {
        sasfmt(the,sizeof(the),"the %.50s",name);
        sasfmt(a,sizeof(a),"%s %.50s",strchr("aeiouAEIOU",name[0]) != NULL
          && name[0] != '\0' ? "an" : "a",name);
    }
    f.the=the;
    f.a=a;
    f.desc=(def != NULL && def->unk08[0] > 0) ? def->unk08[0] : 0;
    f.health=sascondition(t,&env);
    text[0]='\0';
    sasportray(t,&f,message,NULL,text,sizeof(text)-200);
    if (spelled(t,2) || spelled(t,15)) {
        the[0]=(char)toupper(the[0]);
        prfmsg(SHOAUR,the,spelled(t,2) ? "red" : "white");
        len=(int)strlen(text);
        stzcpy(text+len,prfbuf,sizeof(text)-len);
        emptyprf();
    }
    msgwindow(text);
}

static int
lookat_thing(const char *args)       /* "look at orc", "... on ground"  */
{
    static char text[2048], typed[SASGETNAME], word[SASGETNAME];
    struct saschar *c=&ME->p.chr;
    const struct saschar *t;
    const char *end, *rest;
    struct sasaimer m;
    int i, nth, side, ground_only=0;

    sasstarts(&args,"the");
    if (sascmdend(args)) {
        return(0);
    }
    end=sasupto(args,"on");          /* NULL = no "on" in the line      */
    rest=end;
    sascopyname(args,end != NULL ? end : args+strlen(args),typed);
    if (rest != NULL && sasstarts(&rest,"on")) {
        sasstarts(&rest,"the");
        if (!sasstarts(&rest,"ground")) {
            return(0);
        }
        ground_only=1;
    }
    sasclean(typed,word,&nth);
    if (!ground_only) {
        if ((i=sasnamedhand(c,word,&side)) >= 0) {
            return(lookinhand(i));
        }
        m.v=sight();
        m.self=c;
        m.seen=ME->seen;
        m.kindname=kindname;
        if ((t=sasinview(&m,typed)) != NULL) {
            portray((struct saschar *)t);
            return(1);
        }
    }
    i=sasfloornamed(&ground,c->x,c->y,c->z,typed);
    if (i < 0) {
        around();                    /* as shipped                      */
        return(1);
    }
    text[0]='\0';
    sasexamine(&ground.pile[i].slot,whose(NULL,ground.pile[i].slot.owner),
        message,NULL,text,sizeof(text));
    msgwindow(text);
    return(1);
}

static int
lookat(const char *args)             /* "look", "look in sack"          */
{
    static char text[1024];
    static struct sasslot s[NPACK];  /* off the stack                   */
    struct saschar *c=&ME->p.chr;
    int dir;

    if (world.flags(world.ctx,c->x,c->y,c->z)&TF_DARK) {
        prfmsg(CDRKNS);
        saymsg();
        return(1);
    }
    if (!sascmdend(args) && (dir=sasdirword(&args)) > 0) {
        return(sascmdend(args) ? looktoward(dir) : 0);
    }
    if (sasstarts(&args,"around")) {
        if (!sascmdend(args)) {
            return(0);
        }
        around();
        return(1);
    }
    if (sasstarts(&args,"at")) {
        return(lookat_thing(args));
    }
    if (sasstarts(&args,"on")) {
        return(lookon(args));
    }
    if (sasstarts(&args,"in") || sasstarts(&args,"into")
      || sasstarts(&args,"inside")) {
        if (sasstarts(&args,"right")) {
            return(lookinhand(0));
        }
        if (sasstarts(&args,"left")) {
            return(lookinhand(1));
        }
        if (!sasstarts(&args,"sack")) {
            return(0);
        }
        memcpy(s,c->pack,sizeof(s));
        text[0]='\0';
        if (saslist(s,NPACK,1,"In your sack you have",NULL,text,
          sizeof(text))) {
            msgwindow(text);
        }
        else {
            prfmsg(SACKMT);
            saymsg();
        }
        return(1);
    }
    if (!sascmdend(args)) {
        return(0);
    }
    lookthere(c->x,c->y,c->z);
    return(1);
}

static int
colouring(const char *args)          /* "color", "... on", "... off"    */
{
    int off=sasstarts(&args,"off");

    if (!off && !sascmdend(args) && !sasstarts(&args,"on")) {
        return(0);
    }
    if (!sascmdend(args)) {
        return(0);
    }
    if (off) {
        ME->p.chr.prefs&=~PREF_COLOR;
    }
    else {
        ME->p.chr.prefs|=PREF_COLOR;
    }
    redraw=1;
    return(1);
}

static int
verbosity(const char *args)          /* "verbose", "... on", "... off"  */
{
    int terse=sasstarts(&args,"off");

    if (!terse) {
        sasstarts(&args,"on");
    }
    if (!sascmdend(args)) {
        return(0);
    }
    if (terse) {
        ME->p.chr.prefs|=PREF_TERSE;
    }
    else {
        ME->p.chr.prefs&=~PREF_TERSE;
    }
    return(1);
}

/*----------------------------------------------- the Sysop's commands ----*/

static int                          /* 1 = the next word is that        */
nextis(const char **p, const char *word)
{
    return(sasstarts(p,word));
}

static int
number(const char **p, long *n)     /* 0 = the next is no number        */
{
    short qty=0, numbered=0;
    const char *s=*p;

    while (*s == ' ') {
        s++;
    }
    if (isdigit((unsigned char)*s)
      || (*s == '-' && isdigit((unsigned char)s[1]))) {
        *n=atol(s);
        for (s++ ; isdigit((unsigned char)*s) ; s++) {
        }
        *p=s;
        return(1);
    }
    if (sashowmany(p,&qty,&numbered) && numbered) {
        *n=qty;
        return(1);
    }
    return(0);
}

static const char *                 /* past a "," of this command, or   */
comma(const char *p, char *name)    /* NULL; name gets what was before  */
{
    const char *s;
    int n;

    for (s=p ; !sascmdend(s) ; s++) {
        if (*s == ',') {
            n=(int)(s-p);
            if (n > NAMBUF-1) {
                n=NAMBUF-1;
            }
            memcpy(name,p,n);
            name[n]='\0';
            return(s+1);
        }
    }
    return(NULL);
}

static void
phrase(const char *p, char *out)    /* the rest of this command         */
{
    const char *end=p;
    char word[SASWORD];

    while (!sascmdend(end)) {
        end=sasword(end,word);
    }
    sascopyname(p,end,out);
}

static int                          /* does o answer to the name?       */
called_by(const struct saschar *o, const char *name)
{
    return(o->kind != ME->p.chr.kind && sasmadeout(sight(),&ME->p.chr,o)
      && (sasabbrev(name,o->name)
      || (o->kind < 0 && sasabbrev(name,kindname(o)))));
}

static struct saschar *             /* "orc#2", anywhere in the game    */
anywhere(const char *typed, char *clean)
{
    int i, nth, n=0;

    sasclean(typed,clean,&nth);
    if (*clean == '\0') {
        return(NULL);
    }
    for (i=nmobs-1 ; i >= 0 ; i--) {
        if (mobkind[i] != 0 && called_by(MOB(i),clean) && ++n == nth) {
            return(MOB(i));
        }
    }
    for (i=0 ; i < nterms ; i++) {
        if (playing[i] && called_by(&THEM(i)->p.chr,clean) && ++n == nth) {
            return(&THEM(i)->p.chr);
        }
    }
    return(NULL);
}

static VOID
nobody(const char *name)
{
    emptyprf();
    prfmsg(NPNING,name);
    saymsg();
}

static VOID
transport(                          /* set down somewhere else          */
struct saschar *who,
int x,
int y,
int z)
{
    int me=usrnum, i=chanof(who);

    who->x=(short)x;
    who->y=(short)y;
    who->z=(short)z;
    tow(who);
    if (i < 0) {
        return;
    }
    if (i == me) {
        describe();
        return;
    }
    curusr(i);
    prf("\x1b[s");
    describe();
    showstats(0);
    drawmap();
    totype();
    outprf(usrnum);
    curusr(me);
}

static int
sys_who(const char *args)           /* a character, or an account       */
{
    char name[NAMBUF], clean[NAMBUF];
    struct saschar *t;
    int i;

    if (sascmdend(args)) {
        return(0);
    }
    phrase(args,name);
    t=anywhere(name,clean);
    emptyprf();
    if (t != NULL) {
        if (t->kind < 0) {
            prfmsg(NOFNPC,t->name[0] != '\0' ? t->name : kindname(t));
        }
        else {
            prfmsg(NISPLR,t->name,THEM(chanof(t))->p.userid);
        }
    }
    else {
        for (i=0 ; i < nterms ; i++) {
            if (playing[i] && sameto(clean,THEM(i)->p.userid)) {
                break;
            }
        }
        if (i < nterms) {
            prfmsg(NISUID,THEM(i)->p.userid,THEM(i)->p.chr.name);
        }
        else {
            prfmsg(NPUING,clean);
        }
    }
    saymsg();
    return(1);
}

static int
sys_freeze(const char *args)        /* the creatures stand still        */
{
    (void)args;
    sasfrozen=!sasfrozen;
    return(1);
}

static int
sys_goto(const char *args)          /* "x,y[,level]", or a name         */
{
    struct saschar *c=&ME->p.chr, *t;
    char name[NAMBUF], clean[NAMBUF];
    long x, y, z;

    if (number(&args,&x)) {
        if (!nextis(&args,",") || !number(&args,&y)) {
            return(0);
        }
        z=c->z;
        if (nextis(&args,",") && !number(&args,&z)) {
            return(0);
        }
        if (sascell(&map,(int)x,(int)y,(int)z) < 0) {
            return(0);
        }
        transport(c,(int)x,(int)y,(int)z);
        return(1);
    }
    phrase(args,name);
    t=anywhere(name,clean);
    if (t == NULL) {
        nobody(clean);
    }
    else {
        transport(c,t->x,t->y,t->z);
    }
    return(1);
}

static int
sys_summon(const char *args)        /* bring them; "orc" makes one too  */
{
    struct saschar *c=&ME->p.chr, *t;
    char name[NAMBUF], clean[NAMBUF];
    int i, kind;

    if (sascmdend(args)) {
        return(0);
    }
    phrase(args,name);
    kind=sascrtfind(name);
    if (kind > 0) {
        for (i=0 ; i < nnpc ; i++) {
            if (npcs[i].kind == kind) {
                arrive(&npcs[i],1);
            }
        }
    }
    t=anywhere(name,clean);
    if (t == NULL) {
        nobody(clean);
    }
    else if (t->kind < 0) {
        struct sasmind *m=&minds[-t->kind-1];

        transport(t,c->x,c->y,c->z);
        m->flags|=MIND_LOOSE;
        if (!gone(t) && (m->flags&MIND_BAND)) {
            m->flags|=MIND_OUT;     /* it leaves its band               */
        }
    }
    else {
        transport(t,c->x,c->y,c->z);
    }
    return(1);
}

static int
sys_inject(const char *args)        /* "name, what they are to type"    */
{
    char name[NAMBUF], clean[NAMBUF];
    const char *rest=comma(args,name);
    struct saschar *t;
    struct sasuser *u;

    if (rest == NULL) {
        return(0);
    }
    while (*rest == ' ') {
        rest++;
    }
    if (*rest == '\0') {
        return(0);
    }
    t=anywhere(name,clean);
    emptyprf();
    if (t == NULL) {
        prfmsg(NPNING,clean);
    }
    else if (t->kind < 0) {
        prfmsg(PISNPC);
    }
    else {
        u=THEM(chanof(t));
        if (u->nqueued < NQUEUE) {
            stzcpy(u->queued[(int)u->nqueued++],rest,QSIZ);
        }
        prfmsg(INJCPL,rest);
    }
    saymsg();
    return(1);
}

static int
sys_report(const char *args)        /* the game, or one in it           */
{
    static const char *const align[3]={"good","neutral","evil"};
    struct saschar *c=&ME->p.chr, *t;
    char name[NAMBUF], clean[NAMBUF], line[512];

    if (sascmdend(args)) {
        sasfmt(line,sizeof(line),getmsg(REPORT),c->x,c->y,c->z,nmobs,maxmobs,
            ground.n,ground.max,0L,0L);
    }
    else {
        phrase(args,name);
        t=anywhere(name,clean);
        if (t == NULL) {
            nobody(clean);
            return(1);
        }
        sasfmt(line,sizeof(line),getmsg(REPORTPP),gone(t) ? "disembodied soul" : t->name,
            t->x,t->y,t->z,align[t->align < 0 || t->align > 2 ? 0 : t->align],
            t->level,saskillxp(NULL,t,&env),       /* as shipped        */
            saspool(t,0,0,&env),saspool(t,0,1,&env));
    }
    emptyprf();
    prf("%s",line);
    saymsg();
    return(1);
}

static int
sys_rest(const char *args)          /* everything back, at once         */
{
    struct saschar *c=&ME->p.chr;
    int pool, now, most;

    for (pool=0 ; pool < 3 ; pool++) {
        now=saspool(c,pool,0,&env);
        most=saspool(c,pool,1,&env);
        if (now < most) {
            c->pool[pool][0]+=(short)(most-now);
        }
    }
    sasaffclear(c);
    return(sascmdend(args));
}

static int
sys_noharm(const char *args)
{
    (void)args;
    ME->p.chr.state|=ST_NOHARM;
    return(1);
}

static int
sys_make(const char *args)          /* "[name,] thing"                  */
{
    static const char *const scores[7]={"strength","dexterity",
        "intelligence","personality","constitution","luck","speed"};
    static const char *const pools[3]={"hit points","magic points",
        "endurance"};
    static const char *const ages[5]={"very young","young","middle-aged",
        "old","very old"};
    struct saschar *c=&ME->p.chr, *who=c, *t;
    char name[NAMBUF], clean[NAMBUF], many[NAMBUF];
    const char *rest;
    struct sasslot slot;
    long v;
    int i, item, qty, hand;

    if (sascmdend(args)) {
        return(0);
    }
    rest=comma(args,name);
    if (rest != NULL) {
        args=rest;
        t=anywhere(name,clean);
        if (t != NULL) {
            if (t->kind < 0) {
                emptyprf();
                prfmsg(PISNPC);
                saymsg();
                return(1);
            }
            who=t;
        }
        if (sascmdend(args)) {
            return(0);
        }
    }
    for (i=0 ; i < 7 ; i++) {
        if (nextis(&args,scores[i])) {
            if (!number(&args,&v) || v < 0 || v > 999) {
                return(0);
            }
            if (v != 0) {
                who->ability[i]+=(short)(v-sasability(who,i,&env));
            }
            return(1);
        }
    }
    for (i=0 ; i < 3 ; i++) {
        if (nextis(&args,pools[i])) {
            if (!number(&args,&v) || v < 0 || v > 999) {
                return(0);
            }
            if (v != 0 && (i != 1 || who->cls == CLS_MAGE
              || who->cls == CLS_CLERIC)) {
                who->pool[i][1]+=(short)(v-saspool(who,i,1,&env));
                who->pool[i][0]=who->pool[i][1];
            }
            return(1);
        }
    }
    if (nextis(&args,"experience level")) {
        if (!number(&args,&v) || v < 0 || v > 999) {
            return(0);
        }
        who->level=(short)v;
        return(1);
    }
    if (nextis(&args,"age")) {
        for (i=4 ; i >= 0 ; i--) {
            if (nextis(&args,ages[i])) {
                who->age=250000L*i-1;       /* the next round crosses   */
                sasageing(who,&ME->p.chr);
                return(1);
            }
        }
        return(0);
    }
    qty=number(&args,&v) && v > 0 ? (int)v : 1;
    if (nextis(&args,"gold")) {
        who->gold+=qty;
        return(1);
    }
    phrase(args,name);
    item=sasitemfind(name);
    if (item <= 0) {
        return(0);
    }
    setmem(&slot,sizeof(slot),0);
    sasmkitem(&slot,item,1,&env);
    item=slot.item;
    hand=who->equip[0].item == 0 ? 0 : who->equip[1].item == 0 ? 1 : -1;
    if (hand < 0) {
        if (who == c) {
            emptyprf();
            prfmsg(HNSFUL);
            saymsg();
        }
    }
    else if (sasitems[item].handful < qty) {
        if (who == c) {
            sasplainname(sasitems[item].many,many,sizeof(many));
            emptyprf();
            prfmsg(HLDONE,many);
            saymsg();
        }
    }
    else {
        slot.qty=(short)qty;
        who->equip[hand]=slot;
        if (who == c) {
            sasit=(short)item;
        }
    }
    return(1);
}

static int
sys_cast(const char *args)          /* any spell, unlearnt and free     */
{
    int ok;

    atwill=1;
    ok=cast(args);
    atwill=0;
    return(ok);
}

static int
sys_help(const char *args)
{
    static const struct {
        const char *word;
        short msg;
    } help[11]={
        {"cast",HLPCSP}, {"freeze",NOFHLP}, {"goto",HLPGTO},
        {"help",SOPHLP}, {"inject",HLPINJ}, {"make",HLPMAK},
        {"noharm",HLPNOH}, {"report",HLPRPT}, {"rest",HLPSRE},
        {"summon",HLPSUM}, {"who is",HLPWHO}
    };
    const char *p;
    int i, msg=SOPHLP;

    if (!sascmdend(args)) {
        msg=NOFHLP;
        while (*args == ' ') {
            args++;
        }
        for (i=0 ; i < 11 ; i++) {
            p=args;
            if (sameto((char *)p,(char *)help[i].word)) {
                msg=help[i].msg;
                break;
            }
        }
    }
    emptyprf();
    prfmsg(msg);
    saymsg();
    return(1);
}

static int                          /* the word after "."               */
sysop(const char *args)
{
    static const struct {
        const char *word;
        int (*run)(const char *args);
    } what[11]={
        {"cast",sys_cast}, {"freeze",sys_freeze}, {"goto",sys_goto},
        {"help",sys_help}, {"inject",sys_inject}, {"make",sys_make},
        {"noharm",sys_noharm}, {"report",sys_report}, {"rest",sys_rest},
        {"summon",sys_summon}, {"who is",sys_who}
    };
    const char *p;
    int i;

    for (i=0 ; i < 11 ; i++) {
        p=args;
        if (nextis(&p,what[i].word)) {
            return(what[i].run(p));
        }
    }
    return(0);
}

static int                          /* 0 = not understood               */
run(void *ctx, int cmd, const char **args)
{
    const char *word=sascmds[cmd].word;
    struct saschar *c=&ME->p.chr;
    struct sasorder o;
    short dirs[NTYPED];
    int ok;

    (void)ctx;
    if (sassame(word,".")) {
        return(sysop(*args));
    }
    if (sassame(word,"help") || sassame(word,"?")) {
        say(NULL,sashelp(*args),"");
        return(1);
    }
    if (sassame(word,"get") || sassame(word,"take")) {
        return(get(*args));
    }
    if (sassame(word,"drop")) {
        return(putdown(*args,0));
    }
    if (sassame(word,"put") || sassame(word,"place")) {
        return(putdown(*args,1));
    }
    if (sassame(word,"wear")) {
        return(dress(saswear,*args));
    }
    if (sassame(word,"remove")) {
        return(dress(sasremove,*args));
    }
    if (sassame(word,"draw") || sassame(word,"ready")) {
        return(dress(sasdraw,*args));
    }
    if (sassame(word,"sheathe") || sassame(word,"belt")) {
        return(dress(sassheathe,*args));
    }
    if (sassame(word,"swap")) {
        sasswap(c);
        return(1);
    }
    if (sassame(word,"eat") || sassame(word,"drink")) {
        return(feed(sassame(word,"drink"),*args));
    }
    if (sassame(word,"open") || sassame(word,"close")
      || sassame(word,"read") || sassame(word,"turn")) {
        return(books(word,*args));
    }
    if (sassame(word,"search")) {
        return(search(*args));
    }
    if (sassame(word,"show")) {
        return(show(*args));
    }
    if (sassame(word,"attack") || sassame(word,"fight")) {
        return(strike(*args));
    }
    if (sassame(word,"shoot")) {
        return(loose(*args));
    }
    if (sassame(word,"cast")) {
        return(cast(*args));
    }
    if (sassame(word,"throw")) {
        return(hurl(*args));
    }
    if (sassame(word,"rest")) {
        int gained;

        if (!sasrest(c,*args,ME->memorised,&env,&gained)) {
            return(0);
        }
        if (gained > 0) {
            emptyprf();
            prfmsg(LVGAIN,gained,gained > 1 ? 'S' : '\0');
            saymsg();
        }
        return(1);
    }
    if (sassame(word,"hide")) {
        if (!sascmdend(*args)) {
            return(0);
        }
        say(NULL,sashide(&world,c,&env),NULL);
        return(1);
    }
    if (sassame(word,"nock")) {
        return(dress(sasnock,*args));
    }
    if (sassame(word,"drag")) {
        static struct sasdragged d;

        setmem(&d,sizeof(d),0);
        if (!sasdraglift(&ground,c,*args,&env,&d)) {
            return(0);
        }
        if (d.msg != 0) {
            refuse(d.msg,0,d.name);
        }
        else if (d.walk) {
            setmem(dirs,sizeof(dirs),0);
            memcpy(dirs,d.dirs,sizeof(d.dirs));
            walk(dirs,0);
            sasdragdown(&ground,c,&d);
        }
        return(1);
    }
    if (sassame(word,"go") || sassame(word,"move")) {
        if (sasdirections(args,dirs) == 0) {
            return(0);
        }
        walk(dirs,0);
        return(1);
    }
    if (sassame(word,"swim") || sassame(word,"climb")
      || sassame(word,"dive")) {
        ok=sassame(word,"swim") ? sasswim(&world,c,*args,&env,&o)
         : sassame(word,"climb") ? sasclimb(&world,c,*args,&env,&o)
         : sasdive(&world,c,&env,&o);
        if (!ok) {
            return(0);
        }
        if (o.msg != 0) {
            say(NULL,o.msg,NULL);
        }
        else if (o.dir != 0) {
            setmem(dirs,sizeof(dirs),0);
            dirs[0]=o.dir;
            walk(dirs,o.swimming);
        }
        else if (!o.swimming) {      /* climbed                          */
            c->x=o.x;
            c->y=o.y;
            c->z=o.z;
            arrived=1;
        }
        return(1);
    }
    if (sassame(word,"redraw")) {
        redraw=1;
        return(1);
    }
    if (sassame(word,"color")) {
        return(colouring(*args));
    }
    if (sassame(word,"look")) {
        return(lookat(*args));
    }
    if (sassame(word,"verbose")) {   /* tell what lies where you go? */
        return(verbosity(*args));
    }
    if (sassame(word,"steal")) {
        return(1);                   /* never did anything           */
    }
    if (sassame(word,"x") || sassame(word,"exit") || sassame(word,"quit")
      || sassame(word,"end")) {
        if (!sascmdend(*args)) {
            return(0);
        }
        if (gone(c)) {                  /* the slain wait, then rise    */
            if (c->rounds > 0) {
                say(NULL,NOXYET,NULL);
            }
            else {
                recover();
            }
        }
        else if (ME->combat > 0) {
            say(NULL,NOXCMB,NULL);
        }
        else {
            quitting=1;
        }
        return(1);
    }
    return(0);
}

static VOID
recover(VOID)                       /* the slain, their time served     */
{
    static const short temples[3][2]={{55,33},{59,33},{62,32}};
    struct saschar *c=&ME->p.chr;
    int temple=0;

    if (!sasraise(c,&env,&temple)) {
        quitting=1;                 /* gone for good                    */
        return;
    }
    say(NULL,RUNBAS,NULL);
    sasfxdrop(fx,c);
    say(NULL,RESRCT,NULL);
    c->x=temples[temple-1][0];
    c->y=temples[temple-1][1];
    c->z=0;
    arrived=1;
}

static VOID
after(void *ctx, int what)          /* some commands give you away      */
{
    struct saschar *c=&ME->p.chr;

    (void)ctx;
    if (what == 1) {
        unhide();
    }
    else if (what == 2 && (c->state&ST_NOCKED)) {
        c->state&=~ST_NOCKED;
        ME->hand[c->equip[0].item == ITEM_ARROW ? 0 : 1].item=-1;
    }
}

static int
stopped(void *ctx)                  /* no second command                */
{
    (void)ctx;
    return(quitting || fallen);
}

static struct sasviewer *
sight(VOID)                          /* what seeing and hearing need     */
{
    static struct sasviewer v;

    setmem(&v,sizeof(v),0);
    v.world=&world;
    v.terrain=map.terrain;
    v.floor=&ground;
    v.env=&env;
    v.clock=SASCLOCK;
    return(&v);
}

static VOID
pass(int chan, const char *text)     /* into another player's window     */
{
    int me=usrnum;

    curusr(chan);
    emptyprf();
    prf("\x1b[s");
    msgwindow(text);
    totype();
    outprf(usrnum);
    curusr(me);
}

static GBOOL
sasinj(VOID)                         /* a page and the like, mid-game    */
{
    static char text[1024];

    if (playing[othusn] && othusp->substt == INGAME) {
        stzcpy(text,prfbuf,sizeof(text));
        pass(othusn,text);          /* into the message window          */
    }
    else {
        dftinj();
    }
    return(1);
}

static int                           /* 1 = past taking part             */
gone(const struct saschar *c)
{
    return(sasafflicted(c,AFF_DEAD) || sasafflicted(c,AFF_STONE)
      || sasafflicted(c,AFF_FROZEN) || sasafflicted(c,AFF_GONE));
}

static VOID
aloud(                               /* something said, to all in reach  */
const struct saschar *from,
int skip,                            /* the channel not told, -1 none    */
const char *line,                    /* for those who see                */
const char *words,                   /* quoted, for those who only hear  */
int shout)
{
    static char heard[HEARLEN], clear[HEARLEN];
    static struct sasnoise noise[2];
    struct sasviewer *v=sight();
    int i, k;

    sasspeech(from,words,shout,clear,noise);
    for (i=0 ; i < nterms ; i++) {
        struct saschar *o;

        if (i == skip || !playing[i]) {
            continue;
        }
        o=&THEM(i)->p.chr;
        if (o->unk37 == from->unk37 && sassees(v,o,from->x,from->y,from->z)) {
            if (i == usrnum) {
                msgwindow(line);
            }
            else {
                pass(i,line);
            }
        }
        for (k=0 ; k < 2 ; k++) {
            if (sashear(v,o,&noise[k],heard,sizeof(heard))) {
                if (i == usrnum) {
                    msgwindow(heard);
                }
                else {
                    pass(i,heard);
                }
            }
        }
    }
}

static VOID
speak(const char *said)              /* what followed a "/"              */
{
    static char line[512], words[512];
    struct saschar *c=&ME->p.chr;
    int how;

    unhide();
    if (pfnlvl >= 2) {
        say(NULL,NOPRFN,NULL);
        sasafflict(c,8,0,3,0,0);
        return;
    }
    how=sasutter(c->name,said,0,sassubmerged(&world,c->x,c->y,c->z),&env,
        line,words,sizeof(line));
    if (how == 0) {
        return;
    }
    aloud(c,usrnum,line,words,how == 2);
}

static int reach(void *ctx, int x, int y, int z);
static VOID errand(struct saschar *c, int come);

static int
nohide(void *ctx, saslong owner)
{
    (void)ctx;
    (void)owner;
    return(0);
}

static VOID
speaker(const struct saschar *c)    /* "The innkeeper says: " or a name */
{
    if (islower(c->name[0])) {
        prf("The %s says: \"",c->name);
    }
    else {
        prf("%s says: \"",c->name);
    }
}

static VOID
shopmsg(int msg, const struct sasdeal *d)
{
    static char item[2*SASGETNAME], sum[40];

    item[0]='\0';
    if (d->item > 0 && d->item < NSASITEM) {
        sasplainname(d->plural ? sasitems[d->item].many
            : sasitems[d->item].one,item,sizeof(item));
    }
    sasfmt(sum,sizeof(sum),"%ld gold piece%s",(long)d->price,d->price == 1 ? "" : "s");
    if (msg == 396 || msg == 398) {
        prfmsg(msg,item,sum);
    }
    else if (msg == 407) {
        prfmsg(msg,item,sum,ME->p.chr.name);
    }
    else if (msg == 408) {
        prfmsg(msg,sum,ME->p.chr.name);
    }
    else if (msg == 394 || msg == 395 || msg == 397) {
        prfmsg(msg,item);
    }
    else {
        prfmsg(msg,ME->p.chr.name);
    }
}

static VOID
remark(                              /* said aloud by the shopkeeper     */
const struct saschar *who,
int msg,
const struct sasdeal *d)
{
    static char line[512], words[400];

    emptyprf();
    shopmsg(msg,d);
    sasfmt(words,sizeof(words),"\"%.396s\"",prfbuf);
    emptyprf();
    speaker(who);
    sasfmt(line,sizeof(line),"%.80s%s\r",prfbuf,words+1);
    emptyprf();
    aloud(who,-1,line,words,0);
}

static VOID
dealt(const struct saschar *who, const struct sasdeal *d)
{
    static char list[1024];
    char name[SASGETNAME];
    int i, n;

    if (d->given > 0 && d->drop.result != DROP_NOTHING) {
        setting(who,1,d->given,d->drop.x,d->drop.y,d->drop.z);
    }
    if (d->msg != 0) {
        remark(who,d->msg,d);
    }
    if (d->reply != 0) {
        remark(who,d->reply,d);
    }
    if (d->listed) {
        sascpy(list,sizeof(list),"ITEM..................................  PRICE\r");
        for (i=0 ; i < d->nline ; i++) {
            sasplainname(sasitems[d->line[i].item].one,name,sizeof(name));
            n=strlen(list);
            if (n < sizeof(list)-64) {
                sasfmt(list+n,(int)sizeof(list)-n,"%-38.38s  %5ld gp\r",name,
                    (long)d->line[i].price);
            }
        }
        msgwindow(list);
    }
}

static int                          /* 1 = "name, words" to someone     */
addressed(const char *line)          /* listed beside the map            */
{
    static struct sasmerchant m;
    static struct sasdeal d;
    char name[NAMBUF];
    const char *comma=strchr(line,','), *words;
    int i, n;

    if (comma == NULL || comma == line || comma-line >= NAMBUF) {
        return(0);
    }
    stzcpy(name,line,(int)(comma-line)+1);
    for (words=comma+1 ; *words == ' ' ; words++) {
    }
    if (sascmdend(words)) {
        return(0);
    }
    for (i=0 ; i < NSEEN ; i++) {
        const struct saschar *c=ME->seen[i].who;

        if (!isalpha(ME->seen[i].letter) || c == NULL) {
            continue;
        }
        if (c->kind >= 0) {          /* another player                   */
            if (!sasnamehit(name,c->name)) {
                continue;
            }
            speak(line);
            return(1);
        }
        n=-c->kind-1;
        if (n >= nmobs || gone(c)
          || (!sasnamehit(name,sascreatures[mobkind[n]-1].one)
          && !sasnamehit(name,c->name))) {
            continue;
        }
        speak(line);                 /* said aloud before any answer     */
        setmem(&m,sizeof(m),0);
        m.world=&world;
        m.floor=&ground;
        m.self=c;
        m.def=&sascrtdefs[mobkind[n]-1];
        m.ctx=(void *)c;
        m.busy=(minds[n].foe != 0);
        m.reach=reach;
        m.hide=nohide;
        sasshopsay(&m,&shops,&ME->p.chr,words,&env,&d);
        dealt(c,&d);
        if (d.come != 0) {
            errand(MOB(n),d.come);
        }
        return(1);
    }
    return(0);
}

static VOID
directed(void *ctx, const char *who)
{
    (void)ctx;
    if (!addressed(who)) {
        speak(who);
    }
}

static int
other(void *ctx, const char *line)   /* a line that is no command        */
{
    (void)ctx;
    if (sasincant(&ME->p.chr,ME->memorised,line,&env)) {
        return(1);                   /* a spell's words, now ready       */
    }
    return(addressed(line));
}

static const char *
kindname(const struct saschar *o)   /* "orc", whatever it is called     */
{
    return(sascreatures[mobkind[-o->kind-1]-1].one);
}

static int                          /* -1 = not a player in the game    */
chanof(const struct saschar *c)
{
    int i;

    for (i=0 ; i < nterms ; i++) {
        if (playing[i] && &THEM(i)->p.chr == c) {
            return(i);
        }
    }
    return(-1);
}

static VOID
toplayer(const struct saschar *who, const char *line)
{
    int i=chanof(who);

    if (i >= 0 && i != usrnum) {
        pass(i,line);
    }
}

static VOID
onlookers(                           /* all else who see the striker     */
const struct saschar *a,
const struct saschar *t,             /* left out, NULL = no one          */
const char *line)
{
    struct sasviewer *v=sight();
    int i;

    for (i=0 ; i < nterms ; i++) {
        struct saschar *o;

        if (i == usrnum || !playing[i]) {
            continue;
        }
        o=&THEM(i)->p.chr;
        if (o != t && o->unk37 == a->unk37 && sassees(v,o,a->x,a->y,a->z)) {
            pass(i,line);
        }
    }
}

static const char *const severitywords[7]={
    "none", "light", "moderate", "heavy", "severe", "critical", "fatal"
};

struct blownames {                   /* what a message may name          */
    char att[NAMBUF], tgt[NAMBUF], weapon[NAMBUF+4], bare[NAMBUF];
    char *his, *how;
};

static const char *                  /* the message, ready to send       */
wording(int msg, const char *codes, const struct blownames *n)
{
    static char line[512];
    const char *a[5];
    int i, len=strlen(codes);

    for (i=0 ; i < 5 ; i++) {
        a[i]="";
        if (i < len) {
            a[i]=(codes[i] == 'a' ? n->att : codes[i] == 't' ? n->tgt
              : codes[i] == 'w' ? n->weapon : codes[i] == 'p' ? n->bare
              : codes[i] == 'h' ? n->his : n->how);
        }
    }
    emptyprf();
    prfmsg(msg,a[0],a[1],a[2],a[3],a[4]);
    stzcpy(line,prfbuf,sizeof(line));
    emptyprf();
    return(line);
}

static VOID
restat(int chan)                     /* their figures have changed       */
{
    int was=usrnum;

    if (chan < 0 || chan == was) {
        return;
    }
    curusr(chan);
    prf("\x1b[s");
    showstats(0);
    totype();
    outprf(usrnum);
    curusr(was);
}

static VOID
spilt(void *ctx, const struct sasslot *s, const struct sasdrop *d)
{
    (void)ctx;
    (void)s;
    (void)d;
}

static VOID
slay(struct saschar *t)              /* what becomes of them             */
{
    struct sasslain h;
    int i=chanof(t), n=-t->kind-1;

    setmem(&h,sizeof(h),0);
    h.dropped=spilt;
    if (t->kind < 0) {
        h.def=&sascrtdefs[mobkind[n]-1];
        h.rounds=mobfrom[n]->timer;
    }
    else {
        h.memorised=(i >= 0 ? THEM(i)->memorised : NULL);
        h.rounds=deadtm;
        if (i >= 0) {
            THEM(i)->combat=0;
        }
    }
    sasslain(&world,&ground,t,AFF_DEAD,&h,&env);
    sasfxdrop(fx,t);
}

static const char *
wordsof(                             /* what the %s's of msg stand for   */
int ranged,
int msg,
int to,
int item)
{
    return(ranged ? sasshotwords(msg) : sasblowwords(msg,to,item));
}

static VOID
report(                              /* tell everyone about one blow     */
struct saschar *t,
const struct sasswung *o,
int ranged)                          /* shot or thrown                   */
{
    static struct blownames n;
    struct saschar *c=&ME->p.chr;
    struct sasviewer *v=sight();
    int item;

    setmem(&n,sizeof(n),0);
    stzcpy(n.att,(char *)sasnameseen(v,c,c),NAMBUF);
    stzcpy(n.tgt,(char *)sasnameseen(v,c,t),NAMBUF);
    n.his=(char *)(c->race < 1 ? "its" : c->sex == 1 ? "his" : "her");
    n.how=(char *)severitywords[o->severity >= 0 && o->severity < 7
      ? o->severity : 0];
    item=(o->dropped ? o->dropped : o->item);
    if (item > 0 && item < NSASITEM) {
        sasonething(item,n.weapon,sizeof(n.weapon));
        sasbarename(sasitems[item].one,n.bare);
    }
    if (o->dropped) {
        onlookers(c,NULL,wording(o->others,
          wordsof(ranged,o->others,2,o->item),&n));
        msgwindow(wording(o->msg,wordsof(ranged,o->msg,0,o->item),&n));
        return;
    }
    if (o->parry > 0 && o->parry < NSASITEM) {
        sasbarename(sasitems[o->parry].one,n.bare);
    }
    if (o->others != 0) {
        onlookers(c,t,wording(o->others,
          wordsof(ranged,o->others,2,o->item),&n));
        toplayer(t,wording(o->them,wordsof(ranged,o->them,1,o->item),&n));
    }
    msgwindow(wording(o->msg,wordsof(ranged,o->msg,0,o->item),&n));
    restat(chanof(t));
}

static VOID
struck(                              /* and what came of it              */
struct saschar *t,
const struct sasswung *o)
{
    static struct blownames n;
    struct saschar *c=&ME->p.chr;

    setmem(&n,sizeof(n),0);
    stzcpy(n.tgt,(char *)sasnameseen(sight(),c,t),NAMBUF);
    n.his=n.how="";
    if (o->killed) {
        msgwindow(wording(298,"t",&n));
        onlookers(c,t,wording(c->race < 1 ? 300 : 298,"t",&n));
        toplayer(t,wording(c->race < 1 ? 301 : 299,"",&n));
        slay(t);
        restat(chanof(t));
        if (o->shifted) {
            say(NULL,220,NULL);
        }
    }
    else if (o->affliction > 0) {
        sasafflict(t,8,0,o->affliction,0,0);
        restat(chanof(t));
    }
    else if (o->looks >= 0) {
        n.how=(char *)sashealthwords[o->looks < 7 ? o->looks : 6];
        msgwindow(wording(297,"ts",&n));
    }
}

static struct saschar *              /* NULL = none, and they are told   */
target(const char *args,int shot)
{
    struct sasaimer m;
    const struct saschar *t;
    short msg;

    m.v=sight();
    m.self=&ME->p.chr;
    m.seen=ME->seen;
    m.kindname=kindname;
    t=sasaim(&m,args,shot,&msg);
    if (t == NULL) {
        say(NULL,msg,NULL);
    }
    return((struct saschar *)t);
}

static VOID
outcome(                             /* messages, then what followed     */
struct saschar *t,
const struct sasswung *o,
int ranged)
{
    report(t,o,ranged);
    if (!o->dropped) {
        struck(t,o);
    }
}

static int
strike(const char *args)             /* "attack orc"                     */
{
    static struct sasswung o;
    struct saschar *c=&ME->p.chr, *t;

    if (sascmdend(args)) {
        return(0);
    }
    c->state&=~2;
    if ((t=target(args,0)) == NULL) {
        return(1);
    }
    sasswing(&world,&ground,c,t,&env,&o);
    if (o.msg == 137 || o.msg == 140) {
        refuse(o.msg,o.item,"");
        return(1);
    }
    quarrel(c,t);
    outcome(t,&o,0);
    return(1);
}

static int
loose(const char *args)              /* "shoot orc"                      */
{
    static struct sasswung o;
    struct saschar *c=&ME->p.chr, *t;

    if (sascmdend(args)) {
        return(0);
    }
    c->state&=~2;
    if ((t=target(args,1)) == NULL) {
        return(1);
    }
    sasshoot(&world,&ground,c,t,&env,&o);
    if (o.msg == 187 || o.msg == 188) {     /* not nocked, no bow       */
        say(NULL,o.msg,NULL);
        return(1);
    }
    quarrel(c,t);
    outcome(t,&o,1);
    return(1);
}

static VOID
caught(void *ctx, int x, int y, int z, int fire)    /* a spell is laid  */
{
    int i;

    (void)ctx;
    if (!fire) {
        return;
    }
    for (i=0 ; i < nterms ; i++) {
        struct saschar *o=&THEM(i)->p.chr;

        if (playing[i] && !gone(o) && o->x == x && o->y == y && o->z == z) {
            sasburn(o,&env);
            restat(i);
        }
    }
    for (i=0 ; i < nmobs ; i++) {
        struct saschar *o=MOB(i);

        if (mobkind[i] != 0 && !gone(o)
          && o->x == x && o->y == y && o->z == z) {
            sasburn(o,&env);
        }
    }
}

static VOID
noise(                               /* heard by all in reach            */
const struct saschar *from,          /* who made it, NULL = no one       */
int x,
int y,
int z,
const char *what)                    /* "a fiery hiss"                   */
{
    static char heard[HEARLEN];
    struct sasviewer *v=sight();
    struct sasnoise s;
    int i;

    setmem(&s,sizeof(s),0);
    s.from=from;
    s.x=(short)x;
    s.y=(short)y;
    s.z=(short)z;
    s.what=what;
    s.seen=1;
    s.farthest=9;
    for (i=0 ; i < nterms ; i++) {
        if (playing[i] && sashear(v,&THEM(i)->p.chr,&s,heard,sizeof(heard))) {
            if (i == usrnum) {
                msgwindow(heard);
            }
            else {
                pass(i,heard);
            }
        }
    }
}

static const char *const spellnoise[4]={
    "", "a fiery hiss", "a sharp explosion", "the roar of a fire"
};

static int                           /* its body lies here, as wanted    */
lies_here(const struct saschar *o,int item)
{
    struct saschar *c=&ME->p.chr;
    int i;

    if (!gone(o) || o->x != c->x || o->y != c->y || o->z != c->z) {
        return(0);
    }
    i=sasfloorcorpse(&ground,o->x,o->y,o->z,o->id);
    return(i >= 0 && ground.pile[i].slot.item == item);
}

static VOID
raising(int spell,struct sascasting *o)  /* the creatures, then players  */
{
    static struct blownames n;
    int i, item=(spell == 23 ? 131 : 130);
    struct saschar *t=NULL;

    for (i=nmobs-1 ; i >= 0 && t == NULL ; i--) {
        if (mobkind[i] != 0 && lies_here(MOB(i),item)) {
            t=MOB(i);
        }
    }
    for (i=0 ; i < nterms && t == NULL ; i++) {
        if (playing[i] && lies_here(&THEM(i)->p.chr,item)) {
            t=&THEM(i)->p.chr;
        }
    }
    sascast(&ME->p.chr,spell,t,fx,&env,o);
    if (t != NULL) {
        sasrevive(t,&env);
        setmem(&n,sizeof(n),0);
        toplayer(t,wording(217,"",&n));
        restat(chanof(t));
    }
}

static int
cast(const char *args)               /* "cast firebolt at orc"           */
{
    static struct sascasting o;
    static struct blownames n;
    static char mine[512];
    struct saschar *c=&ME->p.chr, *t=NULL, *on;
    struct sasaimer m;
    struct sasviewer *v;
    short msg;
    int i;

    if (!sascastcmd(&world,c,atwill ? NULL : ME->memorised,args,&o)) {
        return(0);
    }
    if (o.spell < 0) {
        say(NULL,o.blow.msg,NULL);
        return(1);
    }
    if (sasspellkind(o.spell) == SPK_AREA) {
        static const struct sasareahost over={NULL,caught};

        sascastarea(&bare,areas,c,&over,&env,&o);
        if (o.blow.msg != 0) {
            say(NULL,o.blow.msg,NULL);
        }
        if (o.sound > 0 && o.sound < 4) {       /* a cone starts here   */
            noise(o.spell == 9 ? c : NULL,o.sx,o.sy,c->z,
                spellnoise[o.sound]);
        }
        return(1);
    }
    if (o.spell == 23 || o.spell == 24) {
        raising(o.spell,&o);
        return(1);
    }
    if (o.aim[0] != '\0') {          /* not found: it falls on yourself  */
        v=sight();
        m.v=v;
        m.self=c;
        m.seen=ME->seen;
        m.kindname=kindname;
        t=(struct saschar *)sasaim(&m,o.aim,1,&msg);
    }
    on=(t != NULL ? t : c);
    sascast(c,o.spell,t,fx,&env,&o);
    if (o.sound > 0 && o.sound < 4) {
        noise(c,c->x,c->y,c->z,spellnoise[o.sound]);
    }

    v=sight();
    setmem(&n,sizeof(n),0);
    stzcpy(n.att,(char *)sasnameseen(v,c,c),NAMBUF);
    stzcpy(n.tgt,(char *)sasnameseen(v,c,on),NAMBUF);
    n.his=(char *)"";
    if (o.burnt > 0 && o.burnt < NSASITEM) {
        sasbarename(sasitems[o.burnt].one,n.bare);
    }
    i=o.blow.severity;
    n.how=(char *)severitywords[i >= 0 && i < 7 ? i : 0];
    mine[0]='\0';
    if (o.blow.msg != 0) {
        stzcpy(mine,wording(o.blow.msg,sascastwords(o.blow.msg,0),&n),
            sizeof(mine));
    }
    if (o.blow.others != 0) {
        onlookers(c,t,wording(o.blow.others,
            sascastwords(o.blow.others,2),&n));
    }
    if (o.blow.them != 0) {
        n.how=(char *)(o.blow.them == 413 ? sasspells[o.spell].name : "you");
        if (on == c) {
            msgwindow(wording(o.blow.them,sascastwords(o.blow.them,1),&n));
        }
        else {
            toplayer(on,wording(o.blow.them,
                sascastwords(o.blow.them,1),&n));
        }
    }
    if (mine[0] != '\0') {
        msgwindow(mine);
    }
    if (t != NULL) {
        if (o.blow.msg != 0) {
            quarrel(c,t);
        }
        restat(chanof(t));
        struck(t,&o.blow);
    }
    return(1);
}

static int
hurl(const char *args)               /* "throw axe at orc", "... north"  */
{
    static struct sasthrowing way;
    static struct sasswung o;
    struct saschar *c=&ME->p.chr, *t;

    if (!sasthrowcmd(&world,&ground,c,args,&env,&way)) {
        return(0);
    }
    if (way.put.msg != 0) {
        refuse(way.put.msg,way.put.item,way.name);
    }
    else if (way.at != NULL && (t=target(way.at,1)) != NULL) {
        sasthrow(&world,&ground,c,t,way.hand,&env,&o);
        if (o.msg != 0) {           /* nothing to tell of a mere lob    */
            quarrel(c,t);
            outcome(t,&o,1);
        }
    }
    return(1);
}

static int                           /* where the next one goes, or -1   */
place(VOID)
{
    int i;

    for (i=0 ; i < nmobs ; i++) {
        if (mobkind[i] == 0) {
            return(i);
        }
    }
    return(nmobs < maxmobs ? nmobs++ : -1);
}

static VOID
arrive(                             /* more of one LOGSAS.CFG entry     */
struct sasnpc *e,
int most)                           /* 0 = as many as come              */
{
    struct saschar *c;
    int n, i, first, band;

    n=sasarrivals(e,&env);
    if (most > 0 && n > most) {
        n=most;
    }
    for (first=1,band=(n > 1) ; n > 0 && (i=place()) >= 0 ; n--,first=0) {
        c=MOB(i);
        setmem(&minds[i],sizeof(minds[i]),0);
        minds[i].flags=(short)(sasmkmonster(c,e->kind,&env)
          |(band ? MIND_BAND : 0)|(band && first ? MIND_HEAD : 0));
        c->kind=(short)-(i+1);
        c->id=-++serial;
        c->x=e->val[4];
        c->y=e->val[5];
        c->z=e->val[6];
        mobkind[i]=e->kind;
        mobfrom[i]=e;
        e->val[3]++;
    }
}

static VOID
clearaway(VOID)                     /* one of the dead whose time is up */
{
    struct saschar *c;
    int i, j, k;

    for (i=0 ; i < nmobs ; i++) {
        if (mobkind[i] == 0) {
            continue;
        }
        c=MOB(i);
        if (!sasafflicted(c,AFF_DEAD) || c->rounds != 0) {
            continue;
        }
        for (j=0 ; j < nterms ; j++) {      /* a body in hand is no one's */
            for (k=0 ; playing[j] && k < 2 ; k++) {
                if (THEM(j)->p.chr.equip[k].owner == c->id) {
                    THEM(j)->p.chr.equip[k].owner=0;
                }
            }
        }
        sasfxdrop(fx,c);
        mobfrom[i]->val[3]--;
        mobkind[i]=0;
        return;
    }
}

static VOID
wornoff(const struct saseffect *e)   /* told to whoever bore it          */
{
    static char line[256];
    int i=chanof(e->who), me=usrnum;

    if (i < 0 || e->spell < 0 || e->spell >= NSASSPELL) {
        return;
    }
    emptyprf();
    setmbk(sasmcv);
    prfmsg(414,sasspells[e->spell].name);
    rstmbk();
    stzcpy(line,prfbuf,sizeof(line));
    emptyprf();
    curusr(i);
    prf("\x1b[s");
    msgwindow(line);
    showstats(0);
    totype();
    outprf(usrnum);
    curusr(me);
}

static VOID
populate(VOID)                      /* at start up                      */
{
    saslong total=0;
    int i;

    nnpc=sasnpcload("LOGSAS.CFG",map.hdr.nterrain,&npcs);
    if (nnpc < 0) {
        catastro("SWORDS & SORCERY: unable to read LOGSAS.CFG");
    }
    for (i=0 ; i < nnpc ; i++) {
        npcs[i].val[3]=0;
        total+=npcs[i].val[0] > 0 ? npcs[i].val[0] : 0;
    }
    maxmobs=(int)(total > 2520L ? 2520L : total);
    if (maxmobs > 0) {
        mobs=alcblok((USHORT)maxmobs,sizeof(struct saschar));
        mobkind=(short *)alczer(maxmobs*sizeof(short));
        mobfrom=(struct sasnpc **)alczer(maxmobs*sizeof(*mobfrom));
        minds=(struct sasmind *)alczer(maxmobs*sizeof(*minds));
    }
    order=(struct sasturn *)alczer((maxmobs+nterms)*sizeof(*order));
    for (i=0 ; i < nnpc ; i++) {
        if (npcs[i].last&1) {
            arrive(&npcs[i],0);
        }
    }
}

static VOID
showfigures(int i)                  /* a player's, whoever is current   */
{
    int me=usrnum;

    curusr(i);
    prf("\x1b[s");
    showstats(0);
    totype();
    outprf(usrnum);
    curusr(me);
}

static VOID
bystanders(                          /* all who see it, save the one hit */
const struct saschar *a,
const struct saschar *t,
const char *line)
{
    struct sasviewer *v=sight();
    int i;

    for (i=0 ; i < nterms ; i++) {
        struct saschar *o;

        if (!playing[i]) {
            continue;
        }
        o=&THEM(i)->p.chr;
        if (o != t && o->unk37 == a->unk37 && sassees(v,o,a->x,a->y,a->z)) {
            pass(i,line);
        }
    }
}

static VOID
setting(                             /* "... just dropped a torch ..."   */
const struct saschar *who,
int put,
int item,
int x,
int y,
int z)
{
    static char line[256], thing[64];
    char phrase[PHRASELEN];
    int area;

    phrase[0]='\0';
    area=sascell(&map,x,y,z);
    if (area > 0 && !sasmapphrase(&map,area,phrase)) {
        phrase[0]='\0';
    }
    sasonething(item,thing,sizeof(thing));
    prfmsg(DROPIT,sasnameseen(sight(),who,who),put ? "put" : "dropped",thing,
        (world.flags(world.ctx,x,y,z)&TF_WATER) ? "in the water" : phrase);
    stzcpy(line,prfbuf,sizeof(line));
    emptyprf();
    line[0]=(char)toupper(line[0]);
    bystanders(who,who,line);
}

static VOID
brought_down(                        /* a creature has killed            */
struct saschar *a,
struct saschar *t,
struct blownames *n)
{
    int i=chanof(t);

    bystanders(a,t,wording(t->race < 1 ? 300 : 298,"t",n));
    if (i >= 0) {
        pass(i,wording(t->race < 1 ? 301 : 299,"",n));
    }
    slay(t);
    if (i >= 0) {
        showfigures(i);
    }
}

static VOID
names(                               /* who is at whom                   */
const struct saschar *a,
const struct saschar *t,
struct blownames *n)
{
    struct sasviewer *v=sight();

    setmem(n,sizeof(*n),0);
    stzcpy(n->att,(char *)sasnameseen(v,a,a),NAMBUF);
    stzcpy(n->tgt,(char *)sasnameseen(v,a,t),NAMBUF);
    n->his=(char *)(a->race < 1 ? "its" : a->sex == 1 ? "his" : "her");
    n->how=(char *)"";
}

static VOID
its_blow(                            /* a creature's weapon at work      */
struct saschar *a,
struct saschar *t,
const struct sasswung *o,
int ranged)
{
    static struct blownames n;
    int item=(o->dropped ? o->dropped : o->item), i=chanof(t);

    names(a,t,&n);
    n.how=(char *)severitywords[o->severity >= 0 && o->severity < 7
      ? o->severity : 0];
    if (item > 0 && item < NSASITEM) {
        sasonething(item,n.weapon,sizeof(n.weapon));
        sasbarename(sasitems[item].one,n.bare);
    }
    if (o->dropped) {
        bystanders(a,NULL,wording(o->others,
          wordsof(ranged,o->others,2,o->item),&n));
        return;
    }
    if (o->parry > 0 && o->parry < NSASITEM) {
        sasbarename(sasitems[o->parry].one,n.bare);
    }
    if (o->others != 0) {
        bystanders(a,t,wording(o->others,
          wordsof(ranged,o->others,2,o->item),&n));
        if (i >= 0) {
            pass(i,wording(o->them,wordsof(ranged,o->them,1,o->item),&n));
        }
    }
    if (o->killed) {
        brought_down(a,t,&n);
        return;
    }
    if (o->affliction > 0) {
        sasafflict(t,8,0,o->affliction,0,0);
    }
    if (i >= 0) {
        showfigures(i);
    }
}

static struct sasmind *
mindof(void *ctx, const struct saschar *c)
{
    (void)ctx;
    return(&minds[-c->kind-1]);
}

static struct saschar *
findone(void *ctx, int kind)
{
    (void)ctx;
    if (kind < 0) {
        return(-kind-1 < nmobs && mobkind[-kind-1] > 0 ? MOB(-kind-1) : NULL);
    }
    return(kind < nterms && playing[kind] ? &THEM(kind)->p.chr : NULL);
}

static int
lifeless(void *ctx, const struct saschar *c)
{
    (void)ctx;
    return(gone(c));
}

static int
eyes(void *ctx, const struct saschar *c, const struct saschar *t)
{
    (void)ctx;
    return(sascansee(sight(),c,t));
}

static int
toward(void *ctx, const struct saschar *c, const struct saschar *t)
{
    (void)ctx;
    return(sasway(c,t->x,t->y,t->z,&world));
}

static int
dazed(void *ctx, const struct saschar *c)
{
    (void)ctx;
    return(sasafflicted(c,AFF_STUN) || sasafflicted(c,AFF_PARALYSIS));
}

static int
ablaze(void *ctx, int x, int y, int z)
{
    (void)ctx;
    return(world.cell(world.ctx,x,y,z) > 0
      && (world.flags(world.ctx,x,y,z)&TF_FIRE));
}

static int                           /* 1 weapon, 2 bow, 0 no weapon     */
armsclass(int item)
{
    int cat;

    if (item <= 0 || item >= NSASITEM) {
        return(0);
    }
    cat=sasitems[item].category;
    return(cat == 1 || cat == 2 ? cat : 0);
}

static int
missileer(void *ctx, int item)       /* works at a distance              */
{
    int cat=armsclass(item), sub;

    (void)ctx;
    if (cat == 0) {
        return(0);
    }
    sub=sasitems[item].sub;
    return(cat == 2
      || (sub >= 0 && sub < NSASWEAPON && (sasweapons[sub].unk0a&1)));
}

static int
isbow(void *ctx, int item)
{
    (void)ctx;
    return(armsclass(item) == 2);
}

static int                           /* the one it would use             */
inhand(void *ctx, const struct saschar *c, int *hand)
{
    int a=c->equip[0].item, b=c->equip[1].item;

    *hand=0;
    if (armsclass(b) && (!armsclass(a)
      || (missileer(ctx,a) && !missileer(ctx,b)))) {
        *hand=1;
        return(b);
    }
    return(armsclass(a) ? a : 0);
}

static int                           /* take up what was thrown          */
fetch(void *ctx, struct saschar *c, int item)
{
    int hand, i;

    (void)ctx;
    hand=(c->equip[0].item == 0 ? 0 : c->equip[1].item == 0 ? 1 : -1);
    if (hand < 0 || (i=sasflooritem(&ground,c->x,c->y,c->z,item)) < 0) {
        return(0);
    }
    c->equip[hand]=ground.pile[i].slot;
    c->equip[hand].qty=1;
    sasfloortake(&ground,i,1);
    return(1);
}

static VOID
rearm(void *ctx, struct saschar *c, int hand)
{
    const struct sascrtdef *def=&sascrtdefs[mobkind[-c->kind-1]-1];
    int n;

    (void)ctx;
    for (n=0 ; n < 5 && def->hand[hand][n] != 0 ; n++) {
    }
    if (n > 0) {
        sasmkitem(&c->equip[hand],def->hand[hand][env.roll(1,n)-1],1,&env);
    }
}

static const struct sasnpc *
homeof(void *ctx, const struct saschar *c)
{
    (void)ctx;
    return(mobfrom[-c->kind-1]);
}

static VOID                          /* a creature has pushed a door     */
pushed(void *ctx, int x, int y, int z, int terrain)
{
    (void)ctx;
    sasmapset(&map,x,y,z,terrain);
    sasdooropen(&doors,x,y,z,terrain);
}

static struct saschar *              /* all about: asked for in turn     */
whosthere(void *ctx, int i)
{
    static int at;                   /* mobs from the top, then players  */

    (void)ctx;
    if (i == 0) {
        at=0;
    }
    while (at < nmobs+nterms) {
        int k=at++;

        if (k < nmobs) {
            if (mobkind[nmobs-1-k] > 0) {
                return(MOB(nmobs-1-k));
            }
        }
        else if (playing[k-nmobs]) {
            return(&THEM(k-nmobs)->p.chr);
        }
    }
    return(NULL);
}

static const struct sasmindenv *mindenv(VOID);
static const struct sasroamenv *roamenv(VOID);
static int forage(void *ctx, struct saschar *c);
static VOID atbody(void *ctx, struct saschar *c, struct saschar *t);
static VOID chatter(void *ctx, struct saschar *c);



static struct saschar *
looted(void *ctx, int i)             /* the players, in turn             */
{
    int j;

    (void)ctx;
    for (j=0 ; j < nterms ; j++) {
        if (playing[j] && i-- == 0) {
            return(&THEM(j)->p.chr);
        }
    }
    return(NULL);
}

static struct saschar *
whose(void *ctx, saslong owner)
{
    (void)ctx;
    return(owner == 0 ? NULL : (struct saschar *)bodyof(owner));
}

static int
wouldgo(void *ctx, const struct saschar *c, int x, int y, int z)
{
    (void)ctx;
    return(sashomely(c,x,y,z,roamenv()));
}

static VOID
scented(void *ctx, struct saschar *c, struct saschar *t)
{
    (void)ctx;
    sasmindscent(c,t,mindenv());
}

static int
stripped(void *ctx, struct saschar *t)
{
    (void)ctx;
    if (!sasspill(&world,&ground,t,&env,spilt,NULL)) {
        return(0);
    }
    return(1);
}

static const char *
spotof(const struct saschar *c)      /* "lying here", "floating", ...    */
{
    static char phrase[PHRASELEN];
    int area=sascell(&map,c->x,c->y,c->z);

    if (area <= 0 || !sasmapphrase(&map,area,phrase)) {
        phrase[0]='\0';
    }
    return(phrase);
}

static VOID
took(void *ctx, struct saschar *c, int item)
{
    static char line[256];
    char thing[NAMBUF];

    (void)ctx;
    sasbarename(sasitems[item].one,thing);
    prfmsg(TOOKIT,sasnameseen(sight(),c,c),thing,spotof(c));
    stzcpy(line,prfbuf,sizeof(line));
    emptyprf();
    line[0]=(char)toupper(line[0]);
    bystanders(c,c,line);
}

static VOID
devoured(void *ctx, struct saschar *c, struct saschar *t, int item)
{
    static char line[256];
    char thing[NAMBUF];

    (void)ctx;
    sasplainname(sasitems[item].one,thing,sizeof(thing));
    prfmsg(ATECPS,sasnameseen(sight(),c,c),thing,spotof(c));
    stzcpy(line,prfbuf,sizeof(line));
    emptyprf();
    line[0]=(char)toupper(line[0]);
    bystanders(c,t,line);
    if (chanof(t) >= 0) {
        prfmsg(ATEYOU,sasnameseen(sight(),c,c));
        stzcpy(line,prfbuf,sizeof(line));
        emptyprf();
        line[0]=(char)toupper(line[0]);
        pass(chanof(t),line);        /* whoever's turn it is            */
    }
}

static const struct saslootenv looting={
    &env,&ground,NULL,looted,whose,wouldgo,scented,stripped,took,devoured
};

static int
forage(void *ctx, struct saschar *c)
{
    (void)ctx;
    return(sasscent(c,&looting) || sasscavenge(c,&looting));
}

static VOID
atbody(void *ctx, struct saschar *c, struct saschar *t)
{
    (void)ctx;
    sasdevour(c,t,&looting);
}

static const char *
rawtext(int msg)                     /* a message as it stands           */
{
    static char text[HEARLEN];

    prfmsg(msg);
    stzcpy(text,prfbuf,sizeof(text));
    emptyprf();
    return(text);
}

static VOID
creaturesays(void *ctx, struct saschar *c, int msg, int how)
{
    static char line[512], words[512];
    char name[NAMBUF];
    int i;

    (void)ctx;
    stzcpy(name,(char *)sasnameseen(sight(),c,c),NAMBUF);
    if (how == TALK_TOLD) {
        sasfmt(line,sizeof(line),"%.40s: \"%s\"\r",name,rawtext(msg));
        bystanders(c,c,line);
        return;
    }
    sasfmt(words,sizeof(words),"\"%s\"",rawtext(msg));
    if (how == TALK_SHOUTS) {
        for (i=0 ; words[i] != '\0' ; i++) {
            words[i]=(char)toupper((unsigned char)words[i]);
        }
    }
    sasfmt(line,sizeof(line),"%.40s %s: %s\r",name,how == TALK_SHOUTS ? "shouts" : "says",
        words);
    aloud(c,-1,line,words,how == TALK_SHOUTS);
}

static VOID
creaturesounds(void *ctx, struct saschar *c, int msg, int lead,
    int nearest, int farthest)
{
    static char heard[HEARLEN];
    struct sasviewer *v=sight();
    struct sasnoise s;
    int i;

    (void)ctx;
    setmem(&s,sizeof(s),0);
    s.from=c;
    s.x=c->x;
    s.y=c->y;
    s.z=c->z;
    s.what=rawtext(msg);
    s.lead=(short)lead;
    s.nearest=(short)nearest;
    s.farthest=(short)farthest;
    for (i=0 ; i < nterms ; i++) {
        if (playing[i] && sashear(v,&THEM(i)->p.chr,&s,heard,sizeof(heard))) {
            if (i == usrnum) {
                msgwindow(heard);
            }
            else {
                pass(i,heard);
            }
        }
    }
}

static const struct sastalkenv talking={
    &env,NULL,mindof,creaturesays,creaturesounds
};

static VOID
chatter(void *ctx, struct saschar *c)
{
    (void)ctx;
    sastalk(c,&talking);
}

static VOID
itflee(void *ctx, struct saschar *c, int x, int y, int z)
{
    (void)ctx;
    sasflee(c,x,y,z,roamenv());
}

static int
reach(void *ctx, int x, int y, int z)   /* can a peddler come there?    */
{
    return(sashomely((const struct saschar *)ctx,x,y,z,roamenv()) > 0);
}

static VOID
errand(struct saschar *c, int come)  /* off to the customer             */
{
    static const int what[4]={0,MIND_SELL,MIND_TAN|MIND_QUOTE,MIND_TAN};

    sasmindsummon(c,&ME->p.chr,what[come],mindenv());
}

static VOID
trade(                              /* arrived beside the customer      */
struct saschar *c,
struct saschar *t,
int errands)
{
    static struct sasmerchant m;
    static struct sasdeal d;
    int me=usrnum, i=chanof(t);

    if (i < 0) {
        return;
    }
    curusr(i);
    setmem(&m,sizeof(m),0);
    m.world=&world;
    m.floor=&ground;
    m.self=c;
    m.def=&sascrtdefs[mobkind[-c->kind-1]-1];
    m.hide=nohide;
    sasshoparrive(&m,t,errands,&env,&d);
    emptyprf();
    prf("\x1b[s");
    outprf(usrnum);
    dealt(c,&d);
    showstats(0);
    totype();
    outprf(usrnum);
    curusr(me);
}

static VOID
itpursue(void *ctx, struct saschar *c, struct saschar *t)
{
    struct sasmind *r=mindof(ctx,c);

    if ((r->flags&(MIND_SELL|MIND_TAN))
      && c->x == t->x && c->y == t->y && c->z == t->z) {
        trade(c,t,r->flags);
        sasmindcalm(r);
        return;
    }
    saschase(c,t,roamenv());
}

static VOID
itstray(void *ctx, struct saschar *c)
{
    (void)ctx;
    sasdrift(c,roamenv());
}

static VOID
itswing(void *ctx, struct saschar *c, struct saschar *t, int hand)
{
    static struct sasswung o;

    (void)ctx;
    (void)hand;
    sasswing(&world,&ground,c,t,&env,&o);
    if (o.msg != 137 && o.msg != 140) {
        quarrel(c,t);
        its_blow(c,t,&o,0);
    }
}

static VOID
ithurl(void *ctx, struct saschar *c, struct saschar *t, int hand)
{
    static struct sasswung o;

    (void)ctx;
    sasthrow(&world,&ground,c,t,hand,&env,&o);
    if (o.msg != 0) {
        quarrel(c,t);
        its_blow(c,t,&o,1);
    }
}

static VOID
itnock(void *ctx, struct saschar *c, int hand)
{
    (void)ctx;
    sasmkitem(&c->equip[!hand],ITEM_ARROW,1,&env);
}

static VOID
itshoot(void *ctx, struct saschar *c, struct saschar *t, int hand)
{
    static struct sasswung o;

    (void)ctx;
    (void)hand;
    sasshoot(&world,&ground,c,t,&env,&o);
    if (o.msg != 187 && o.msg != 188) {
        quarrel(c,t);
        its_blow(c,t,&o,1);
    }
}

static VOID
itpunch(void *ctx, struct saschar *c, struct saschar *t)
{
    itswing(ctx,c,t,0);
}

static VOID
itsway(void *ctx, struct saschar *c, struct saschar *t, int attack)
{
    static struct blownames n;
    static struct sasblow blow;
    const struct sascrtdef *def=&sascrtdefs[mobkind[-c->kind-1]-1];
    int i=chanof(t), msg;

    (void)ctx;
    if (def->profile < 0 || def->profile >= NSASPROFILE) {
        return;
    }
    quarrel(c,t);
    sascreatureblow(c,t,attack,&env,&blow);
    msg=(blow.result == HIT_HIT || blow.result == HIT_CRIT)
      ? sasprofiles[def->profile].msg[attack]
      : sasprofiles[def->profile].msg2[attack];
    names(c,t,&n);
    if (msg > 0) {
        bystanders(c,t,wording(msg,"at",&n));
        if (i >= 0) {
            stzcpy(n.tgt,"you",NAMBUF);
            pass(i,wording(msg,"at",&n));
            names(c,t,&n);
        }
    }
    if (blow.took&(1u<<AFF_DEAD)) {
        brought_down(c,t,&n);
    }
    else if (i >= 0) {
        showfigures(i);
    }
}

static const struct sasmindenv minded={
    &env,NULL,mindof,findone,lifeless,eyes,toward,dazed,ablaze,inhand,
    missileer,isbow,fetch,rearm,itflee,itpursue,itstray,itswing,
    ithurl,itnock,itshoot,itpunch,itsway
};

static const struct sasmindenv *
mindenv(VOID)
{
    return(&minded);
}

static const struct sasroamenv *
roamenv(VOID)                        /* filled in once the rest is known */
{
    static struct sasroamenv roaming;

    roaming.w=&world;
    roaming.m=&minded;
    roaming.ctx=NULL;
    roaming.home=homeof;
    roaming.opened=pushed;
    roaming.each=whosthere;
    roaming.forage=forage;
    roaming.atbody=atbody;
    roaming.talk=chatter;
    return(&roaming);
}

static VOID
quarrel(                             /* blows have passed between them   */
struct saschar *a,
struct saschar *t)
{
    if (t->kind >= 0 && chanof(t) >= 0) {
        THEM(chanof(t))->combat=deadtm;
    }
    if (a->kind >= 0 && chanof(a) >= 0) {
        THEM(chanof(a))->combat=deadtm;
    }
    if (t->kind < 0 && !gone(t)) {
        sasmindstruck(t,a,&minded);
    }
    if (a->kind < 0 && !gone(a)) {
        sasmindstruck(a,t,&minded);
    }
}

static VOID
mobturn(int i)                      /* one creature's turn              */
{
    struct saschar *c;
    int j;

    if (mobkind[i] == 0 || gone(c=MOB(i))) {
        return;
    }
    for (j=0 ; j < nterms ; j++) {
        if (playing[j] && sascansee(sight(),&THEM(j)->p.chr,c)) {
            minds[i].count=0;           /* watched, it stays alert          */
            minds[i].flags|=0x200;
            break;
        }
    }
    sasmindturn(c,&minded);
}

#define NNEWS 8

static struct {                     /* afflictions taken hold, told     */
    struct saschar *who;            /* once the dust has settled        */
    short type;
    char name[NAMBUF];
} news[NNEWS];
static int nnews;

static VOID
takehold(struct saschar *c, int type)
{
    if (nnews < NNEWS) {
        news[nnews].who=c;
        news[nnews].type=(short)type;
        stzcpy(news[nnews].name,(char *)sasnameseen(sight(),c,c),NAMBUF);
        nnews++;
    }
}

static VOID
announce(VOID)
{
    static struct saschar at;       /* where it happened                */
    char line[NEWSIZ];
    int i, chan, own, type, me=usrnum;

    for (i=0 ; i < nnews ; i++) {
        struct saschar *c=news[i].who;

        type=news[i].type;
        if (sasaffsays(line,news[i].name,type)) {
            setmem(&at,sizeof(at),0);
            at.x=c->x;
            at.y=c->y;
            at.z=c->z;
            at.unk37=c->unk37;
            bystanders(&at,c,line);
        }
        chan=chanof(c);
        if (chan < 0) {
            continue;
        }
        if (type == AFF_PARALYSIS || type == AFF_STUN) {
            btucli(chan);           /* what was typed ahead is lost     */
            THEM(chan)->typed=0;
        }
        curusr(chan);
        emptyprf();
        prf("\x1b[s");
        outprf(usrnum);
        emptyprf();
        own=sasaffown(type);
        if (own != 0) {
            prfmsg(own);
            saymsg();
        }
        showstats(0);
        totype();
        outprf(usrnum);
        curusr(me);
    }
    nnews=0;
}

static const struct saschar *
anyone(void *ctx, int i)            /* all about, NULL ends             */
{
    int n;

    (void)ctx;
    for (n=0 ; n < nmobs ; n++) {
        if (mobkind[n] != 0 && i-- == 0) {
            return(MOB(n));
        }
    }
    for (n=0 ; n < nterms ; n++) {
        if (playing[n] && i-- == 0) {
            return(&THEM(n)->p.chr);
        }
    }
    return(NULL);
}

static VOID
surhours(void)                      /* the surcharge starts and stops   */
{
    int hour;

    if (surchg == 0 || schbeg == schend) {
        return;
    }
    hour=(now()>>11)&0x1f;
    if (!surflag) {
        if (hour == schbeg) {
            surflag=1;
        }
    }
    else if (hour == schend) {
        surflag=0;
    }
}

static VOID
charge(void)                        /* put it on, or take it off        */
{
    if (ME->paying ? surflag : !surflag) {
        return;
    }
    ME->paying=(char)surflag;
    if (surflag) {
        usrptr->crdrat+=(short)surchg;
        prfmsg(SCNOTE,surchg);
    }
    else {
        usrptr->crdrat-=(short)surchg;
        prfmsg(SCOVER);
    }
    saymsg();
}

static VOID
takeorder(void)                     /* who goes when, and their clocks  */
{
    struct sasranking r;
    int i;

    setmem(order,(maxmobs+nterms)*sizeof(*order),0);
    setmem(&r,sizeof(r),0);
    for (i=nmobs-1 ; i >= 0 ; i--) {
        if (mobkind[i] != 0) {
            sasplace(&r,order,maxmobs+nterms,-i-1,MOB(i),&env);
        }
    }
    for (i=0 ; i < nterms ; i++) {
        if (!playing[i]) {
            continue;
        }
        sasplace(&r,order,maxmobs+nterms,i+1,&THEM(i)->p.chr,&env);
        THEM(i)->acted=THEM(i)->swam=0;
        sastexttick(&THEM(i)->win);
        if (THEM(i)->combat > 0) {
            THEM(i)->combat--;
        }
        curusr(i);
        charge();
    }
}

static VOID
hazards(void)                       /* reminded after every command     */
{
    struct saschar *c=&ME->p.chr;
    int flags, msg=0;

    if (gone(c) || world.cell(world.ctx,c->x,c->y,c->z) <= 0) {
        return;
    }
    flags=world.flags(world.ctx,c->x,c->y,c->z);
    if (flags&TF_WATER) {
        msg=URINWTR;
    }
    else if (flags&TF_FIRE) {
        msg=INFIRE;
    }
    else if (flags&TF_WEB) {
        msg=ONICE;
    }
    else if (c->state&ST_UNSEEN) {
        msg=HIDISH;
    }
    if (msg != 0) {
        prfmsg(msg);
        saymsg();
    }
}

static VOID
command(void)                       /* the player's turn: one line      */
{
    if (ME->nqueued <= 0) {
        return;
    }
    emptyprf();
    prf("\x1b[%d;1H\x1b[K",PROMPTROW);
    outprf(usrnum);
    stzcpy(input,ME->queued[0],INPSIZ);
    memmove(ME->queued[0],ME->queued[1],(NQUEUE-1)*QSIZ);
    ME->nqueued--;
    inplen=(int)strlen(input);
    parsin();
    if (margc == 1 && sameto(margv[0],(char *)"repeat")) {
        stzcpy(input,ME->lastcmd,INPSIZ);
        inplen=(int)strlen(input);
        parsin();
    }
    bgncnc();
    ME->acted=1;
    ME->win.flags|=SASWIN_NEW;
    if (morcnc()) {
        rstrin();
        if (ingame()) {
            rstrin();
            stzcpy(ME->lastcmd,input,QSIZ);
        }
    }
    else {
        prfmsg(TYPQFH);
        saymsg();
    }
    if (playing[usrnum]) {
        hazards();
    }
    outprf(usrnum);
}

static VOID
endured(int i, struct saschar *c)   /* what the round does to one       */
{
    static struct sasplayer was;
    static struct sasround hit;
    static struct sasmove m;
    int dies=0, n, told;

    if (i >= 0) {
        curusr(i);
        was=ME->p;
    }
    setmem(&hit,sizeof(hit),0);
    setmem(&m,sizeof(m),0);
    if (gone(c)) {
        if (c->rounds > 0) {
            c->rounds--;
        }
    }
    else if (sasround(&world,c,&env,&hit)) {
        dies=1;
    }
    else {
        if (i >= 0) {
            sasageing(c,c);
        }
        sassink(c,&world,c->cls == -2 || (i >= 0 && ME->swam),&env,&m);
        sasperiod(c,i >= 0 ? sasheld(c,ME->memorised) : 0,&period,&env);
    }
    if (i < 0) {
        if (dies) {
            slay(c);
        }
        return;
    }
    emptyprf();
    prf("\x1b[s");
    if (hit.pain != 0) {
        say(NULL,hit.pain,NULL);
    }
    if (hit.warn != 0) {
        say(NULL,hit.warn,NULL);
    }
    if (hit.death != 0) {
        say(NULL,hit.death,NULL);
    }
    for (n=0 ; n < m.nmsg ; n++) {
        say(NULL,m.msg[n],NULL);
    }
    if (dies) {
        slay(c);
    }
    else if (was.chr.z != c->z) {   /* sunk or fallen: a new place      */
        tow(c);
        describe();
        if (!(c->prefs&PREF_TERSE)) {
            lying();
        }
    }
    if (part >= 0) {
        say(NULL,BSUNRIS+part,NULL);
    }
    told=hit.pain != 0 || hit.warn != 0 || hit.death != 0 || m.nmsg > 0
      || part >= 0 || was.chr.z != c->z;
    emptyprf();
    if (showstats(0) || told) {     /* else the line is left alone      */
        totype();
        outprf(usrnum);
        emptyprf();
    }
}

static VOID
endview(void)                       /* the map and the typing line      */
{
    emptyprf();
    prf("\x1b[s");
    drew=0;
    drawmap();
    if (ME->acted) {
        if (ME->nqueued > 0) {      /* what will be done next           */
            prf("\x1b[%d;2H",PROMPTROW);
            ansicolor(NULL,inpcol);
            prf("%s\x1b[%d;2H",ME->queued[0],PROMPTROW);
        }
        else {
            prompt();
        }
    }
    else if (drew) {
        totype();
    }
    else {
        emptyprf();
    }
    if (*prfbuf != '\0') {
        outprf(usrnum);
    }
    emptyprf();
    ME->quiet=0;
    ME->win.flags&=~SASWIN_USED;    /* what was said has gone out       */
}

static VOID
playround(void)                     /* everyone takes a turn            */
{
    static const struct sasdoorhost hinges={NULL,nearby,occupied,shut};
    int i, n;

    period.round++;
    sasareatick(areas);
    sasfxtick(fx,wornoff);
    takeorder();
    for (n=0 ; n < maxmobs+nterms && order[n].who != 0 ; n++) {
        i=order[n].who;
        if (i < 0) {
            mobturn(-i-1);
        }
        else if (playing[i-1]) {
            curusr(i-1);
            command();
        }
    }
    part=sasdaytick(&SASCLOCK,&SASMONTHDAY);       /* -1 = light as before */
    sasdoortick(&doors,&ground,&hinges);
    for (n=0 ; n < maxmobs+nterms && order[n].who != 0 ; n++) {
        i=order[n].who;
        if (i < 0) {
            if (mobkind[-i-1] != 0) {
                endured(-1,MOB(-i-1));
            }
        }
        else if (playing[i-1]) {
            endured(i-1,&THEM(i-1)->p.chr);
        }
    }
    clearaway();
    for (i=0 ; i < nterms ; i++) {  /* those waiting come in            */
        if (!playing[i] && usroff(i)->state == sasstt
          && usroff(i)->substt == WAITEG) {
            curusr(i);
            play();
            outprf(usrnum);
        }
    }
    for (i=0 ; i < nterms ; i++) {
        if (playing[i]) {
            curusr(i);
            endview();
        }
    }
    announce();
    if (nnpc > 0) {
        arrive(&npcs[env.roll(1,nnpc)-1],1);
    }
    if (period.round%30 == 0) {     /* now and then, something new      */
        sasstrew(&ground,&world,unfound,anyone,NULL,&env);
    }
}

static VOID
titles(void)                        /* the title screen moves on        */
{
    int i;

    for (i=0 ; i < nterms ; i++) {
        if (usroff(i)->state != sasstt || usroff(i)->substt != PAUSE) {
            continue;
        }
        curusr(i);
        if (--ME->shown <= 0) {
            setmbk(sasmcv);
            emptyprf();
            mainmenu();
            outprf(usrnum);
            rstrxf();
            rstmbk();
        }
    }
}

static VOID
sastick(VOID)                       /* once a second                    */
{
    rtkick(1,sastick);
    surhours();
    titles();
    if (++ticks < rndtim) {
        return;
    }
    ticks=0;
    setmbk(sasmcv);                 /* our messages, whoever ran last   */
    playround();
    rstmbk();
}

static VOID
rumble(VOID)
{
    char line[128];
    int i;

    prfmsg(RUMBLE);
    stzcpy(line,prfbuf,sizeof(line));
    emptyprf();
    for (i=0 ; i < nterms ; i++) {
        if (i != usrnum && playing[i]) {
            pass(i,line);
        }
    }
}

static VOID
play(VOID)
{
    btulok(usrnum,0);
    ME->p.chr.kind=(short)usrnum;     /* tells the players apart  */
    playing[usrnum]=1;
    nopauses();
    enter(INGAME);
    emptyprf();
    ME->typed=ME->escaped=ME->bracket=ME->quiet=0;
    ME->nqueued=ME->acted=ME->swam=0;
    ME->lastcmd[0]='\0';
    ME->p.chr.state&=~(ST_UNSEEN|ST_NOCKED);
    if (privileged()) {
        ME->p.chr.state|=ST_NOHARM;  /* until they start a fight        */
    }
    ME->enterkey='\0';              /* a bare Enter is just that        */
    btuchi(usrnum,playkey);
    setmem(&ME->win,sizeof(ME->win),0);
    setmem(ME->recent,sizeof(ME->recent),0);
    setmem(ME->memorised,sizeof(ME->memorised),0);
    rumble();                        /* the others hear someone come     */
    paint();
    prfmsg(GHELLO);
    saymsg();
    prfmsg(ME->fresh ? WELCOM : WLCBAC,ME->p.chr.name);
    ME->fresh=0;
    saymsg();
    describe();
    if (sasopensky(&world,ME->p.chr.x,ME->p.chr.y,ME->p.chr.z)) {
        sayhour();
    }
    prfmsg(TYPQFH);
    saymsg();
    ME->paying=0;
    if (surflag) {
        charge();
    }
    prompt();
}

static VOID
leave(VOID)
{
    playing[usrnum]=0;
    btuchi(usrnum,NULL);
    sasfxdrop(fx,&ME->p.chr);
    saveplr();
    if (ME->paying) {
        ME->paying=0;
        usrptr->crdrat-=(short)surchg;
    }
    rstrxf();
}

static int                          /* 1 = the command was taken        */
ingame(VOID)
{
    static struct sascmdhost h={
        NULL,NULL,0,1,say,run,after,stopped,directed,other
    };

    int done;

    h.c=&ME->p.chr;
    h.sysop=(short)privileged();
    h.mayact=h.sysop || hasmkey(KEY2);
    quitting=redraw=arrived=fallen=0;
    done=sascommand(&h,input);
    if (quitting) {
        leave();
        prf("\x1b[0m\x1b[2J\x1b[1;1H");
        mainmenu();
        return(1);
    }
    if (redraw) {
        paint();
    }
    if (arrived) {
        describe();
        if (!(ME->p.chr.prefs&PREF_TERSE)) {
            lying();
        }
    }
    return(done);
}

/*----------------------------------------------------------------- input --*/

/*----------------------------------------------- instructions, rankings ----*/

#define KEY_RANK    2               /* by class, then experience        */
#define RANKMAX     9999
#define INSPIECE    128

static struct sasplayer ranked;     /* a record being listed            */

static int                          /* 1 = "ranked" is its best player  */
best(int cls)
{
    char key[6];
    short above=(short)(cls+1);
    long none=0;

    movmem(&above,key,2);
    movmem(&none,key+2,4);
    dfaSetBlk(plrfile);             /* the one before the next class    */
    return(dfaAcqLT(&ranked,key,KEY_RANK) && ranked.chr.cls == cls);
}

static VOID
rankmenu(VOID)
{
    static char name[4][sizeof(ranked.chr.name)];
    int i, before;

    for (i=0 ; i < 4 ; i++) {
        stzcpy(name[i],best(i+1) ? ranked.chr.name : "",sizeof(name[i]));
    }
    before=strlen(prfbuf);
    prfmsg(RNKMNU,name[0],name[1],name[2],name[3]);
    promptkey(before);
    usrptr->substt=RNKPMT;          /* the menu carries its own prompt  */
}

static VOID
ranklist(int cls)
{
    static const char *const heading[4]={"Fighter","Mage","Cleric","Thief"};

    if (!best(cls) || ranked.chr.name[0] == '\0') {
        prfmsg(NORAVL);
        enter(RNKPMT);
        return;
    }
    ME->rankpos=dfaAbs();
    ME->rankno=0;
    prfmsg(RNKHDR,heading[cls-1]);  /* as shipped: "Thiefs"             */
    usrptr->substt=RNKOUT;
    btuinj(usrnum,240);
}

static VOID
rankout(VOID)                       /* as much as there is room for     */
{
    static const char *const race[5]={
        "Human","Dwarf","Elf","Gnome","Halfling"
    };
    int room, before;
    char line[160];

    if (btuoba(usrnum) <= outbsz/2) {
        btuinj(usrnum,240);
        return;
    }
    emptyprf();
    room=btuoba(usrnum);
    dfaSetBlk(plrfile);
    while (dfaAcqAbs(&ranked,ME->rankpos,KEY_RANK)) {
        before=strlen(prfbuf);
        /* formatted here: the host's prf() takes no long numbers       */
        sasfmt(line,sizeof(line),getmsg(RNKLIN),++ME->rankno,ranked.chr.name,
            ranked.chr.level,race[ranked.chr.race >= 1 && ranked.chr.race <= 5
              ? ranked.chr.race-1 : 0],(long)sasexp(&ranked.chr));
        prf("%s",line);
        room-=strlen(prfbuf)-before;
        /* as shipped: the list runs on into the classes below          */
        if (ME->rankno >= RANKMAX || !dfaAcqPR(&ranked)) {
            break;
        }
        ME->rankpos=dfaAbs();
        if (room <= outbsz/2) {
            outprf(usrnum);
            btuinj(usrnum,240);
            return;
        }
    }
    enter(RNKPMT);
    outprf(usrnum);
}

static VOID
insclose(VOID)
{
    if (ME->ins != NULL) {
        fclose(ME->ins);
        ME->ins=NULL;
    }
}

static int                          /* characters read, CR LF as CR     */
inspiece(FILE *fp, char *to)
{
    int n=0, c;

    while (n < INSPIECE-1 && (c=fgetc(fp)) != EOF) {
        if (c == '\r') {
            if ((c=fgetc(fp)) != '\n' && c != EOF) {
                ungetc(c,fp);
            }
            to[n++]='\r';
            break;
        }
        to[n++]=(char)c;
    }
    to[n]='\0';
    return(n);
}

static VOID
insout(VOID)                        /* a piece, once the last has gone  */
{
    char piece[INSPIECE];
    int room=btuoba(usrnum), n;

    if (ME->ins != NULL && room != outbsz-1) {
        btuinj(usrnum,240);
        return;
    }
    if (room > 1024) {
        room=1024;
    }
    emptyprf();
    while (ME->ins != NULL && room > INSPIECE) {
        if ((n=inspiece(ME->ins,piece)) == 0) {
            break;
        }
        prf("%s",piece);
        room-=n;
    }
    if (prfbuf[0] == '\0') {
        insclose();
        enter(privileged() ? SASPMTS : SASPMTU);
    }
    else {
        btuinj(usrnum,240);
    }
    outprf(usrnum);
}

/*--------------------------------------------------------- hello message ---*/

#define HELLOSIZ    0x281           /* the text's room in the record    */

static char edtext[HELLOSIZ];       /* what the editor is working on    */

static SHORT
hellodone(SHORT flags)              /* the editor has closed            */
{
    char *p=edtext;
    int n=HELLOSIZ;

    setmbk(sasmcv);
    usrptr->state=sasstt;
    if (!(flags&0x100)) {
        while (*p == '\r') {
            p++;
            n--;
        }
        setmem(modrec+REC_TEXT,HELLOSIZ,0);
        movmem(p,modrec+REC_TEXT,n);
        saverec();
        prfmsg(HLOSAV);
    }
    enter(privileged() ? SASPMTS : SASPMTU);
    outprf(usrnum);
    return(1);
}

static VOID
edithello(VOID)                     /* the Sysop's M                    */
{
    prfmsg(EDITOR);
    usrptr->substt=EDITOR;
    outprf(usrnum);
    movmem(modrec+REC_TEXT,edtext,HELLOSIZ);
    bgnedt(HELLOSIZ,edtext,0,NULL,hellodone,0);
}

static VOID
menupick(int c)                     /* a main menu choice               */
{
    switch (toupper(c)) {
    case 'C':
        if (!mayplay()) {
            return;
        }
        if (loadplr()) {
            enter(DSTXCH);
        }
        else {
            startgen();
        }
        return;
    case 'I':
        insclose();
        if ((ME->ins=sasfile("LOGSAS.INS","rb")) == NULL) {
            prfmsg(INSFNF);
            reask();
        }
        else {
            prfmsg(RDFILE);
            usrptr->substt=RDFILE;
            btuinj(usrnum,240);
            cncall();
        }
        return;
    case 'R':
        rankmenu();
        return;
    case 'M':
        if (!privileged()) {
            break;                  /* anyone else: no such choice      */
        }
        edithello();
        cncall();
        return;
    case 'P':
        if (!mayplay()) {
            return;
        }
        if (!loadplr() || gone(&ME->p.chr) || (ME->p.chr.state&ST_LOST)) {
            enter(CCHFST);          /* any line then makes a new one    */
        }
        else {
            joinround();
        }
        return;
    }
    prfmsg(*nxtcmd == '\0' ? BADSEL : BADCMD,c);
    reask();
}

static VOID
queue(VOID)                         /* put a typed line by              */
{
    rstrin();
    if (ME->nqueued < NQUEUE) {
        stzcpy(ME->queued[(int)ME->nqueued++],input,QSIZ);
    }
    prf("\x1b[%d;1H ",PROMPTROW);
}

static GBOOL
sasinp(VOID)
{
    setmbk(sasmcv);
    if (usrptr->flags&INJOIP) {
        enter(usrptr->substt);
        outprf(usrnum);
        return(1);
    }
    if (usrptr->substt == RDFILE || usrptr->substt == RNKOUT) {
        btuclo(usrnum);             /* typing stops the listing         */
        emptyprf();
        if (usrptr->substt == RDFILE) {
            insclose();
            enter(privileged() ? SASPMTS : SASPMTU);
        }
        else {
            enter(RNKPMT);
        }
        outprf(usrnum);
        return(1);
    }
    if (usrptr->substt == CCHFST) {
        startgen();
        return(1);
    }
    do {
        bgncnc();                   /* each command starts the output   */
        if (usrptr->substt == INGAME) {
            queue();
            break;
        }
        if (usrptr->substt == WAITEG || usrptr->substt == CCHFST) {
            break;                  /* not in yet                       */
        }
        if (usrptr->substt == PAUSE) {  /* any line goes on          */
            rstrxf();
            mainmenu();
            break;
        }
        if (margc == 0 && usrptr->substt != 0 && ME->enterkey != '\0') {
            input[0]=ME->enterkey;
            input[1]='\0';
            inplen=1;
            parsin();
            nxtcmd=input;            /* read the letter just supplied    */
        }
        if (margc == 0) {
            if (usrptr->substt == 0) {
                hello();
            }
            else {
                enter(usrptr->substt);
            }
            break;
        }
        if (sameto("?",nxtcmd)) {
            if (usrptr->substt == SASPMTU || usrptr->substt == SASPMTS) {
                mainmenu();
            }
            else if (usrptr->substt == RNKPMT) {
                rankmenu();
            }
            else {                  /* asks the same thing again        */
                enter(usrptr->substt);
            }
            cncall();
            continue;
        }
        if (sameas(nxtcmd,"x")) {
            if (usrptr->substt == SASPMTU || usrptr->substt == SASPMTS) {
                prfmsg(EXISAS);
                outprf(usrnum);
                return(0);
            }
            enter(privileged() ? SASPMTS : SASPMTU);
            cncall();
            continue;
        }
        switch (usrptr->substt) {
        case 0:
            cncchr();
            hello();
            break;
        case SASPMTU:
        case SASPMTS:
            menupick(cncchr());
            break;
        case RNKPMT: {
            int c=toupper(cncchr());
            const char *at=c ? strchr("FMCT",c) : NULL;

            if (at != NULL) {
                ranklist((int)(at-"FMCT")+1);
            }
            else {
                prfmsg(*nxtcmd == '\0' ? BADSEL : BADCMD,c);
                enter(RNKPMT);
                endcnc();
            }
            outprf(usrnum);
            return(1);
        }
        case DSTXCH:
            switch (cncyesno()) {
            case 'Y':
                startgen();
                break;
            case 'N':
                enter(privileged() ? SASPMTS : SASPMTU);
                break;
            default:
                prfmsg(YONANS);
                reask();
                break;
            }
            break;
        case CHSNAM:
            naming();
            break;
        default:
            cncchr();
            mainmenu();
            break;
        }
    } while (!endcnc());
    outprf(usrnum);
    announce();
    return(1);
}

static VOID
dfsgen(VOID)                        /* the status routine               */
{
    if (status == 240 && usrptr->substt == GENCHR) {
        setmbk(sasmcv);
        genstep();
    }
    else if (status == 240 && usrptr->substt == RDFILE) {
        setmbk(sasmcv);
        insout();
    }
    else if (status == 240 && usrptr->substt == RNKOUT) {
        setmbk(sasmcv);
        rankout();
    }
    else {
        dfsthn();
    }
}

static GBOOL
saslon(VOID)                        /* invite those who never played    */
{
    if (!suslom) {
        return(0);
    }
    setmbk(sasmcv);
    setbtv(plrfile);
    if (!acqbtv(NULL,usaptr->userid,0) && hasmkey(KEY1)) {
        prfmsg(LONMSG);
        outprf(usrnum);
    }
    rstmbk();
    return(0);
}

static SHORT
saslof(VOID)
{
    return(0);
}

static VOID
sashup(VOID)
{
    if (playing[usrnum]) {
        leave();
    }
    insclose();
}

static VOID
sasfin(VOID)
{
    saverec();                       /* the clock carries on next time   */
    sasfloorsave(&ground,trsfnm,VERSION);
    if (shpfnm[0] != '\0') {
        sasshopsave(&shops,shpfnm);
    }
    clsmsg(sasmcv);
    clsbtv(plrfile);
    clsbtv(recfile);
    sasmapclose(&map);
}

/*----------------------------------------------------------------- start --*/

VOID EXPORT
SASINIT(VOID)
{
    stzcpy(sasmodule.descrp,gmdnam("LOGSAS.MDF"),MNMSIZ);
    sasmodule.stsrou=dfsgen;
    sasmodule.injrou=sasinj;
    sasstt=register_module(&sasmodule);
    sasmcv=opnmsg("LOGSAS.MCV");
    keyplay=stgopt(GOPKEY);
    hues.label=(short)numopt(SFLCOL,0,15);
    hues.value=(short)numopt(SFICOL,0,15);
    hues.border=(short)numopt(MBOCOL,0,15);
    txtcol=(short)numopt(GTXCOL,0,15);
    plrcol=(short)numopt(PLRCOL,0,15);
    oppcol=(short)numopt(OPPCOL,0,15);
    opncol=(short)numopt(OPNCOL,0,15);
    trscol=(short)numopt(TRSCOL,0,15);
    msgtim=(short)numopt(MSGTIM,0,32767);
    suslom=ynopt(SUSLOM);
    hmdtim=numopt(HMDTIM,1,32767);
    sasdropnews=dropnews;
    surchg=numopt(SURCHG,-32767,32767);
    schbeg=numopt(SCHBEG,0,23);
    schend=numopt(SCHEND,0,23);
    schstg=stgopt(SCHSTG);
    if (surchg != 0 && schbeg == schend) {
        surflag=1;                  /* the same hour: all day           */
    }
    else {
        surhours();
    }
    pmtchr=(char)chropt(PMTCHR);
    pmtcol=numopt(PMTCOL,0,15);
    inpcol=numopt(INPCOL,0,15);
    trsicn=(char)chropt(TRSICN);
    plrfile=opnbtv("LOGSASUS.DAT",PLRSIZ);
    recfile=opnbtv("LOGSASMC.DAT",RECSIZ);
    setbtv(recfile);
    if (!acqbtv(modrec,"key",0)) {
        setmem(modrec,RECSIZ,0);
        sascpy(modrec,RECSIZ,"key");
        insbtv(modrec);
    }
    if (sasmapopen(&map,"SAS.MAP") != 0) {
        catastro("SWORDS & SORCERY: unable to open SAS.MAP");
    }
    world.width=map.hdr.width;
    world.height=map.hdr.height;
    world.levels=map.hdr.levels;
    world.ground=map.hdr.ground;
    world.ctx=&map;
    world.cell=wcell;
    world.flags=wlaid;
    world.hardness=whard;
    bare=world;
    bare.flags=wflags;
    users=alcblok((USHORT)nterms,sizeof(struct sasuser));
    ground.pile=(struct saspile *)alczer(
        (USHORT)(MAXPILE*sizeof(struct saspile)));
    ground.max=MAXPILE;
    playing=alczer(nterms);
    rndtim=numopt(RNDTIM,5,32767);
    deadtm=(short)numopt(ATXTIM,0,32767);
    period.xpaward=(short)numopt(XPAWRD,0,32767);
    period.xpevery=(short)numopt(XPAWDP,1,32767);
    period.hpevery=(short)numopt(HPRCVP,0,32767);
    period.mpevery=(short)numopt(MPRCVP,1,32767);
    populate();
    trsfnm=stgopt(TRSFNM);
    shpfnm=stgopt(SHPFNM);
    /* as shipped: the shelves are restored only with the treasure        */
    sasshopopen(&shops,sasfloorload(&ground,trsfnm,VERSION) ? shpfnm : "",&env);
    sastold=takehold;
    rtkick(1,sastick);
    shocst("Swords & Sorcery v" VERSION,"Copyright (c)1992-1993 Logicom, Inc.");
}
#endif
