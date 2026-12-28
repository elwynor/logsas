/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASVIEW.C                                                              *
 *    The map window, looking, and SHOW.                                     *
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
#include <stdio.h>
#include <string.h>
#include "SASCORE.H"

#define MIDDLE     5                /* window columns and rows are 1-9  */
#define DAWN       0
#define DAY      720
#define DUSK    3600
#define NIGHT   4320
#define NMOON      8
#define PANROW    13                /* first line of the list           */
#define PANHP     23                /* column of the health marks       */
#define PANWID    27
#define NAMEWID   24
#define NPIPS      5
#define PLURAL    0x4F
#include <stdlib.h>
#include "SASMEM.H"

static const char arrow[]="^^v><^^vv^v";            /* by facing        */

int
sasdaypart(                         /* 0 dawn, 1 day, 2 dusk, 3 night   */
int clock)
{
    return(clock >= NIGHT ? 3 : clock >= DUSK ? 2 : clock >= DAY ? 1 : 0);
}

int                                 /* part of day just begun, else -1  */
sasdaytick(
short *clock,
short *day)
{
    if (++*clock >= DAYTICKS) {
        *clock=DAWN;
        if (++*day > 31) {
            *day=0;
        }
    }
    if (*clock == DAWN || *clock == DAY || *clock == DUSK || *clock == NIGHT) {
        return(sasdaypart(*clock));
    }
    return(-1);
}

int
sasmoon(                            /* which moon message, 0 to 5       */
int day)
{
    static const short from[NMOON]={0,4,8,12,16,20,24,28};
    static const short moon[NMOON]={0,1,2,3,4,3,2,5};
    int i;

    for (i=NMOON-1 ; i > 0 && day < from[i] ; i--) {
    }
    return(moon[i]);
}

int
sasdistance(                        /* squares apart, diagonals count 1 */
int x1,
int y1,
int x2,
int y2)
{
    int dx=x2-x1, dy=y2-y1;

    dx=dx < 0 ? -dx : dx;
    dy=dy < 0 ? -dy : dy;
    return(dx > dy ? dx : dy);
}

static int
flagged(                            /* something there with such a flag */
const struct sasworld *w,
int x,
int y,
int z,
int mask)
{
    return(w->cell(w->ctx,x,y,z) > 0 && (w->flags(w->ctx,x,y,z)&mask) != 0);
}

struct ray {                        /* from a square back to the viewer */
    const struct sasworld *w;
    int x, y, z;
    int swap, flipx, flipy;
};

static int
blocked(                            /* dx,dy from the square looked at  */
const struct ray *r,
int dx,
int dy)
{
    int t;

    if (r->swap) {
        t=dx;
        dx=dy;
        dy=t;
    }
    if (r->flipx) {
        dx=-dx;
    }
    if (r->flipy) {
        dy=-dy;
    }
    return(flagged(r->w,r->x+dx,r->y+dy,r->z,TF_OPAQUE|TF_DARK));
}

static int
hidden(                             /* something in the way             */
const struct ray *r,
int away,                           /* 1 = four squares off, 3 = two    */
int side)                           /* 5 = in line with the viewer      */
{
    switch (away*10+side) {
    case 11:
        return(blocked(r,1,1) || blocked(r,2,2) || blocked(r,3,3));
    case 12:
        return(blocked(r,1,1) || blocked(r,1,2) || blocked(r,2,2)
          || blocked(r,2,3));
    case 13:
        return(blocked(r,1,1) || blocked(r,1,2) || blocked(r,1,3));
    case 14:
        return((blocked(r,0,1) && blocked(r,1,1))
          || (blocked(r,0,2) && blocked(r,1,2))
          || (blocked(r,0,3) && blocked(r,1,3)));
    case 15:
        return(blocked(r,0,1) || blocked(r,0,2) || blocked(r,0,3));
    case 22:
        return(blocked(r,1,1) || blocked(r,2,2));
    case 23:
        return(blocked(r,1,1) || blocked(r,1,2));
    case 24:
        return((blocked(r,0,1) && blocked(r,1,1))
          || (blocked(r,0,2) && blocked(r,1,2)));
    case 25:
        return(blocked(r,0,1) || blocked(r,0,2));
    case 33:
        return(blocked(r,1,1));
    case 34:
        return(blocked(r,0,1) && blocked(r,1,1));
    case 35:
        return(blocked(r,0,1));
    }
    return(0);                      /* next to the viewer               */
}

int                                 /* can c see the square x,y,z?      */
sassees(
const struct sasviewer *v,
const struct saschar *c,
int x,
int y,
int z)
{
    struct ray r;
    int col, row, lo, t;

    if (z != c->z) {
        return(0);
    }
    col=x-c->x+MIDDLE;
    row=y-c->y+MIDDLE;
    lo=v->clock >= NIGHT ? 3 : v->clock >= DUSK ? 2 : 1;
    if (col < lo || col > 10-lo || row < lo || row > 10-lo) {
        return(0);
    }
    if (v->env->effect(c,EFF_WIZEYE)) {
        return(1);
    }
    if (flagged(v->world,c->x,c->y,c->z,TF_DARK)) {
        return(0);
    }
    r.w=v->world;
    r.x=x;
    r.y=y;
    r.z=c->z;
    r.flipx=col > MIDDLE;
    r.flipy=row > MIDDLE;
    if (r.flipx) {
        col=10-col;
    }
    if (r.flipy) {
        row=10-row;
    }
    r.swap=col < row;
    if (r.swap) {
        t=col;
        col=row;
        row=t;
    }
    return(!hidden(&r,row,col) && !flagged(v->world,x,y,z,TF_DARK));
}

static int
departed(                           /* no longer part of the world      */
const struct saschar *o)
{
    return(sasafflicted(o,AFF_DEAD) || sasafflicted(o,AFF_STONE)
      || sasafflicted(o,AFF_FROZEN) || sasafflicted(o,AFF_GONE));
}

static int
veiled(                             /* there, but not to be made out    */
const struct sasviewer *v,
const struct saschar *c,
const struct saschar *o)
{
    return((o->state&ST_UNSEEN) || (v->env->effect(o,EFF_INVIS)
      && !v->env->effect(c,EFF_SEEINVIS)));
}

int                                 /* there and to be made out         */
sasmadeout(
const struct sasviewer *v,
const struct saschar *c,
const struct saschar *o)
{
    return(!departed(o) && !veiled(v,c,o));
}

int                                 /* can c see the character o?       */
sascansee(
const struct sasviewer *v,
const struct saschar *c,
const struct saschar *o)
{
    if (!sasmadeout(v,c,o)) {
        return(0);
    }
    return(o->unk37 == c->unk37 && sassees(v,c,o->x,o->y,o->z));
}

int                                 /* 5 unhurt .. 0 down               */
sashealth(
const struct saschar *c,
const struct sasenv *env)
{
    static const short share[4]={80,60,40,20};
    int now, full, i;

    now=saspool(c,0,0,env);
    full=saspool(c,0,1,env);
    if (now >= full) {
        return(5);
    }
    for (i=0 ; i < 4 ; i++) {
        if ((int)(((long)full*share[i]+50)/100) < now) {
            return(5-i);
        }
    }
    return(now > 0 ? 1 : 0);
}

static int
together(                           /* does e already stand for o?      */
const struct sasviewer *v,
const struct sasseen *e,
const struct saschar *o)
{
    if (e->who == o) {
        return(1);
    }
    return(!(e->flags&SEEN_HERE) && o->kind < 0 && e->who->kind < 0
      && v->env->creature(o) == v->env->creature(e->who)
      && o->x == e->who->x && o->y == e->who->y && o->z == e->who->z);
}

static int
range(
const struct saschar *c,
const struct saschar *o)
{
    return(sasdistance(c->x,c->y,o->x,o->y));
}

static void
gather(                             /* add o to the list, nearest first */
const struct sasviewer *v,
const struct saschar *c,
struct sasseen list[NSEEN],
const struct saschar *o)
{
    struct sasseen *e;
    int i;

    for (i=0 ; i < NSEEN ; i++) {
        if (list[i].letter != '\0' && together(v,&list[i],o)) {
            list[i].count++;
            return;
        }
    }
    for (i=0 ; i < NSEEN ; i++) {
        e=&list[i];
        if (e->letter == '\0' || range(c,o) < range(c,e->who)) {
            if (i < NSEEN-1) {
                memmove(e+1,e,(NSEEN-1-i)*sizeof(*e));
            }
            e->letter='@';          /* not lettered yet                 */
            e->who=o;
            e->count=1;
            e->health=0;
            e->flags=0;
            if (o->x == c->x && o->y == c->y && o->z == c->z) {
                e->flags=SEEN_HERE;
                e->health=(short)sashealth(o,v->env);
            }
            return;
        }
    }
}

static int
carryover(                          /* old entry still in sight?        */
const struct sasviewer *v,
struct sasseen list[NSEEN],
struct sasseen *old)
{
    struct sasseen *e;
    int i;

    for (i=0 ; i < NSEEN ; i++) {
        e=&list[i];
        if (e->letter == '\0' || !together(v,old,e->who)) {
            continue;
        }
        if (old->flags&SEEN_HERE) {
            if (!(e->flags&SEEN_HERE)) {
                e->flags|=SEEN_LETTER|SEEN_NAME|SEEN_COUNT;
            }
            else if (old->health != e->health) {
                e->flags|=SEEN_HEALTH;
            }
        }
        else if (e->flags&SEEN_HERE) {
            e->flags|=SEEN_LETTER|SEEN_COUNT|SEEN_HEALTH;
        }
        else if (old->count != e->count) {
            e->flags|=SEEN_COUNT;
        }
        if (departed(old->who)) {
            old->who=e->who;
        }
        old->count=e->count;
        old->health=e->health;
        old->flags=e->flags;
        e->letter='\0';
        return(1);
    }
    return(0);
}

static int
listed(                             /* line or letter already taken     */
const struct sasseen seen[NSEEN],
int letter,
int line)
{
    int i;

    for (i=0 ; i < NSEEN ; i++) {
        if (letter != 0 ? seen[i].letter == letter
          : isalpha((unsigned char)seen[i].letter) && seen[i].line == line) {
            return(1);
        }
    }
    return(0);
}

void
saslook(                            /* bring c's list up to date        */
const struct sasviewer *v,
const struct saschar *c,
struct sasseen seen[NSEEN])
{
    struct sasseen list[NSEEN], *e;
    const struct saschar *o;
    int i, slot, line, letter;

    memset(list,0,sizeof(list));
    for (i=0 ; i < v->nother ; i++) {
        o=v->other[i];
        if (o == c || departed(o) || !sascansee(v,c,o)) {
            continue;
        }
        if (o->kind < 0 && v->noticed != NULL) {
            v->noticed(v->ctx,o);
        }
        gather(v,c,list,o);
    }
    for (i=0 ; i < NSEEN ; i++) {
        e=&seen[i];
        if (isalpha((unsigned char)e->letter) && !carryover(v,list,e)) {
            e->letter='@';          /* gone from sight                  */
            e->flags|=SEEN_LETTER;
        }
    }
    for (i=0 ; i < NSEEN ; i++) {
        if (list[i].letter == '\0') {
            continue;
        }
        for (slot=0 ; slot < NSEEN
          && isalpha((unsigned char)seen[slot].letter) ; slot++) {
        }
        if (slot == NSEEN) {
            slot=0;                 /* cannot happen: each kept letter  */
                                    /* used up one of the list        */
        }
        for (line=0 ; line < NSEEN && listed(seen,0,line) ; line++) {
        }
        e=&seen[slot];
        e->line=(short)line;
        e->who=list[i].who;
        e->count=list[i].count;
        e->health=list[i].health;
        e->flags=list[i].flags|SEEN_LETTER|SEEN_NAME|SEEN_COUNT|SEEN_HEALTH;
        for (letter='A' ; letter <= 'Z' && listed(seen,letter,0) ; letter++) {
        }
        e->letter=(char)letter;
        e->mark=(char)letter;
    }
}

static void
ground(                             /* the terrain of one square        */
const struct sasterrain *t,
int flags,
int graphic,
struct sasviewcell *q)
{
    if (graphic) {
        if (flags&TF_FIRE) {
            q->ch[0]=q->ch[1]=0x0F;
            q->attr[0]=q->attr[1]=0x9B;
            return;
        }
        q->ch[0]=t->alt[0];
        q->ch[1]=t->alt[1];
        q->attr[0]=(flags&TF_WEB) ? 0x7F : t->attr[0];
        q->attr[1]=(flags&TF_WEB) ? 0x7F : t->attr[1];
    }
    else if (flags&TF_WEB) {
        q->ch[0]='%';               /* as shipped: second byte is NUL   */
        q->ch[1]='\0';
    }
    else {
        q->ch[0]=t->glyph[0];       /* as shipped: fire does not show   */
        q->ch[1]=t->glyph[1];
    }
}

void
sasview(                            /* cell[0] is the north row         */
const struct sasviewer *v,
const struct saschar *c,
const struct sasseen seen[NSEEN],
struct sasviewcell cell[NVIEW][NVIEW])
{
    const struct sasworld *w=v->world;
    struct sasviewcell *q;
    int col, row, x, y, i, ter;

    for (row=NVIEW ; row > 0 ; row--) {
        y=c->y+row-MIDDLE;
        for (col=1 ; col <= NVIEW ; col++) {
            x=c->x+col-MIDDLE;
            q=&cell[NVIEW-row][col-1];
            q->attr[0]=q->attr[1]=7;
            q->ch[0]=q->ch[1]=' ';
            if (sassees(v,c,x,y,c->z)
              && (ter=w->cell(w->ctx,x,y,c->z)) > 0) {
                ground(&v->terrain[ter-1],w->flags(w->ctx,x,y,c->z),
                    v->graphic,q);
                for (i=0 ; i < NSEEN ; i++) {
                    if (isalpha((unsigned char)seen[i].letter)
                      && seen[i].who->x == x && seen[i].who->y == y) {
                        q->ch[0]=seen[i].letter;
                        q->attr[0]=(unsigned char)((q->attr[0]&0xF0)
                            +v->othercol);
                        break;
                    }
                }
                if (sasfloorat(v->floor,x,y,c->z,0) >= 0) {
                    q->ch[1]=v->icon;
                    q->attr[1]=(unsigned char)((q->attr[1]&0xF0)+v->iconcol);
                }
            }
            if (row == MIDDLE && col == MIDDLE) {
                q->ch[0]=arrow[c->facing];
                q->attr[0]=(unsigned char)((q->attr[0]&0xF0)+v->selfcol);
            }
        }
    }
}

void
sasviewsend(                        /* send only the squares that moved */
struct sasviewcell last[NVIEW][NVIEW],
struct sasviewcell now[NVIEW][NVIEW],
const struct sasscreen *s)
{
    int row, col, skip, i;

    for (row=0 ; row < NVIEW ; row++) {
        skip=-1;
        for (col=0 ; col < NVIEW ; col++) {
            if (memcmp(&last[row][col],&now[row][col],
              sizeof(now[row][col])) == 0) {
                if (skip >= 0) {
                    skip+=2;
                }
                continue;
            }
            last[row][col]=now[row][col];
            if (skip < 0) {
                s->move(s->ctx,row+2,col*2+9);
            }
            else if (skip > 0) {
                s->right(s->ctx,skip);
            }
            skip=0;
            for (i=0 ; i < 2 ; i++) {
                s->put(s->ctx,now[row][col].attr[i],now[row][col].ch[i]);
            }
        }
    }
}

const char *
sasnameseen(                        /* what c calls o                   */
const struct sasviewer *v,
const struct saschar *c,
const struct saschar *o)
{
    if (departed(o)) {
        return("disembodied soul");
    }
    return(veiled(v,c,o) ? "unseen force" : o->name);
}

const char *                        /* what c calls several like o      */
sasmanyseen(
const struct sasviewer *v,
const struct saschar *c,
const struct saschar *o)
{
    static char buf[PLURAL];
    const char *s=NULL;
    int n=0;

    if (departed(o)) {
        return("disembodied souls");
    }
    if (veiled(v,c,o)) {
        return("unseen forces");
    }
    if (o->kind < 0 && v->many != NULL) {
        s=v->many(v->ctx,o);
    }
    if (s == NULL) {
        return(o->name);
    }
    for ( ; *s != '\0' && n < PLURAL-1 ; s++) {
        if (strchr("<>[]",*s) == NULL) {    /* typing hints             */
            buf[n++]=*s;
        }
    }
    buf[n]='\0';
    return(buf);
}

static int
markfor(                            /* one letter to a square           */
const struct sasseen seen[NSEEN],
int i)
{
    const struct saschar *o=seen[i].who;
    int j;

    for (j=0 ; j < i ; j++) {
        if (seen[j].letter != '\0' && seen[j].who->x == o->x
          && seen[j].who->y == o->y && seen[j].who->z == o->z) {
            return(seen[j].letter);
        }
    }
    return(seen[i].letter);
}

static void
health(
const struct sasviewer *v,
const struct saschar *o,
int row,
const struct saspanel *p)
{
    int i, n=sashealth(o,v->env);

    p->move(p->ctx,row,PANHP);
    p->color(p->ctx,9);
    for (i=0 ; i < NPIPS ; i++) {
        if (i < n) {
            p->text(p->ctx,v->graphic ? "\3" : "*");
        }
        else {
            p->color(p->ctx,4);
            p->text(p->ctx,v->graphic ? "\3" : "-");
        }
    }
}

void
sasviewpanel(                       /* send what saslook found changed  */
const struct sasviewer *v,
const struct saschar *c,
struct sasseen seen[NSEEN],
const struct saspanel *p)
{
    char line[PLURAL+32], mark;
    const char *name;
    struct sasseen *e;
    int i, row;

    for (i=0 ; i < NSEEN ; i++) {
        e=&seen[i];
        if (e->letter == '\0') {
            continue;
        }
        row=e->line+PANROW;
        if (e->flags&SEEN_LETTER) {
            p->reset(p->ctx);
            p->move(p->ctx,row,1);
            sasfmt(line,sizeof(line),"%*s",PANWID," ");
            p->text(p->ctx,line);
        }
        if (e->letter == '@') {     /* gone: its line stays blank       */
            e->letter='\0';
            continue;
        }
        if (e->flags&SEEN_HERE) {
            if (e->flags&SEEN_COUNT) {
                name=sasnameseen(v,c,e->who);
                p->color(p->ctx,v->othercol);
                p->move(p->ctx,row,1);
                p->text(p->ctx,name);
            }
            if (e->flags&SEEN_HEALTH) {
                health(v,e->who,row,p);
            }
            continue;
        }
        mark=(char)markfor(seen,i);
        if (mark != e->mark) {
            e->mark=mark;
            e->flags|=SEEN_NAME;
        }
        if (e->flags&SEEN_NAME) {
            p->color(p->ctx,v->othercol);
            sasfmt(line,sizeof(line),"%c",mark);
            p->move(p->ctx,row,1);
            p->text(p->ctx,line);
        }
        if (e->flags&SEEN_COUNT) {
            if (e->count > 1) {
                sasfmt(line,sizeof(line),"%d %s",e->count,sasmanyseen(v,c,e->who));
                name=line;
            }
            else {
                name=sasnameseen(v,c,e->who);
            }
            p->color(p->ctx,v->namecol);
            p->move(p->ctx,row,4);
            {
                char pad[sizeof(line)+NAMEWID];

                sasfmt(pad,sizeof(pad),"%-*s",NAMEWID,name);
                p->text(p->ctx,pad);
            }
        }
    }
}

/*
 *  SASVIEW.C
 *
 *  Swords & Sorcery -- the frame round the map, the status lines under it
 *  and the three gauges.
 *
 *  Copyright (C) 2026 Elwynor Technologies.
 */

#undef BLINK                        /* conio.h has its own, the same    */
#define BLINK     0x80
#define RED       4
#define HANDROW   23
#define VALWID    32
#define LONGNAME  79

static const short barhue[NPOOL]={9,10,11};     /* HP, MP, EN            */
static const short valrow[NPOOL]={23,24,23};
static const short valcol[NPOOL]={73,73,61};

static void
hue(int graphic,const struct saspanel *p,int attr)
{
    if (graphic) {                  /* plain terminals get no colours    */
        p->color(p->ctx,attr);
    }
}

static void
at(const struct saspanel *p,int row,int col,const char *s)
{
    p->move(p->ctx,row,col);
    p->text(p->ctx,s);
}

static void
rule(const struct saspanel *p,int row,const char *left,const char *right)
{
    int i;

    at(p,row,8,left);
    for (i=0 ; i < NVIEW ; i++) {
        p->text(p->ctx,"\xC4\xC4");
    }
    p->text(p->ctx,right);
}

void
sasframe(                           /* on a cleared screen               */
int graphic,
const struct sashues *h,
const struct saspanel *p)
{
    static const struct {
        short row, col;
        const char *text;
    } label[9]={
        {23,1,"RH"},     {23,36,"XP"},    {23,50,"LV"},
        {23,58,"EN    /"}, {23,70,"HP    /"}, {24,1,"LH"},
        {24,36,"GP"},    {24,50,"CO"},    {24,70,"MP    /"}
    };
    int i;

    if (graphic) {
        hue(graphic,p,h->label);
        at(p,11,1,"H");
        at(p,11,3,"M");
        at(p,11,5,"E");
        p->move(p->ctx,1,8);
        hue(graphic,p,h->border);
        p->text(p->ctx,"\xDA");
        for (i=0 ; i < NVIEW ; i++) {
            p->text(p->ctx,"\xC4\xC4");
        }
        p->text(p->ctx,"\xBF");
        for (i=0 ; i < NVIEW ; i++) {
            at(p,i+2,8,"\xB3");
            p->text(p->ctx,"\x1b[18C");
            p->text(p->ctx,"\xB3");
        }
        rule(p,11,"\xC0","\xD9");
    }
    hue(graphic,p,h->label);
    for (i=0 ; i < 9 ; i++) {
        at(p,label[i].row,label[i].col,label[i].text);
    }
}

static void
bar(                                /* one gauge and its two figures     */
struct sasdrawn *s,
struct saschar *c,
int pool,
int graphic,
const struct sashues *h,
const struct sasenv *env,
const struct saspanel *p)
{
    int now, max, old, lit, full, row, col, attr;
    char num[VALWID], cell[2];
    short over;

    now=saspool(c,pool,0,env);
    max=saspool(c,pool,1,env);
    old=s->pool[pool][0];
    if (now > max) {                /* as shipped: comes off the stored  */
        over=(short)(max-now);      /* maximum as well as the value      */
        if (over != 0 && (pool != 1 || c->cls == 2 || c->cls == 3)) {
            c->pool[pool][0]=(short)(c->pool[pool][0]+over);
            c->pool[pool][1]=(short)(c->pool[pool][1]+over);
        }
        now=max;
        old=0;
    }
    if (s->pool[pool][1] != max) {
        old=0;
    }
    now=now < 0 ? 0 : now;
    max=max < 0 ? 0 : max;

    attr=h->value;
    if (now > 0 && (short)(((long)max*25+50)/100) >= now) {
        attr+=BLINK;                /* a quarter or less left            */
    }
    hue(graphic,p,attr);
    sasfmt(num,sizeof(num),"%03d",now);
    at(p,valrow[pool],valcol[pool],num);
    hue(graphic,p,h->value);
    sasfmt(num,sizeof(num),"%03d",max);
    at(p,valrow[pool],valcol[pool]+4,num);

    if (graphic) {                  /* eighteenths, two rows of blocks   */
        col=pool*2+1;
        row=10;
        lit=(short)(now*18);
        full=max > 0 ? max : 10;
        old=(short)(old*18);
        if (lit < old) {
            old=lit;
        }
        if (lit > 0) {
            attr=barhue[pool];
            lit=(short)(lit-full);
            old=(short)(old-full);
        }
        else {
            attr=RED;
        }
        cell[1]='\0';
        {
            int left=(short)(full*18-full);

            if (old <= 0) {
                hue(graphic,p,attr);
                at(p,row,col,"\xDF");
            }
            row--;
            while (left > 0) {
                if (lit > full) {
                    attr=barhue[pool];
                    cell[0]='\xDB';
                    lit=(short)(lit-2*full);
                    old=(short)(old-2*full);
                }
                else {
                    if (lit > 0) {
                        attr=barhue[pool];
                        if ((short)(left-lit) > full) {
                            attr+=RED<<4;
                        }
                        cell[0]='\xDC';
                        lit=(short)(lit-full);
                        old=(short)(old-full);
                    }
                    else {
                        attr=RED;
                        cell[0]=(short)(left-full) > 0 ? '\xDB' : '\xDC';
                    }
                }
                if (old <= 0) {
                    hue(graphic,p,attr);
                    at(p,row,col,cell);
                }
                row--;
                left=(short)(left-2*full);
            }
        }
    }
    s->pool[pool][0]=(short)now;
    s->pool[pool][1]=(short)max;
}

static void
pooldue(
struct sasdrawn *s,
struct saschar *c,
int pool,
int all,
int graphic,
const struct sashues *h,
const struct sasenv *env,
const struct saspanel *p)
{
    if (!all && saspool(c,pool,0,env) == s->pool[pool][0]
      && saspool(c,pool,1,env) == s->pool[pool][1]) {
        return;
    }
    if (all) {
        s->pool[pool][0]=s->pool[pool][1]=0;
    }
    bar(s,c,pool,graphic,h,env,p);
}

void
sasfigures(                         /* write whatever figures changed    */
struct sasdrawn *s,
struct saschar *c,                  /* a value above its most is trimmed */
int all,                            /* everything, onto a clear screen   */
int graphic,
const struct sashues *h,
const struct sasenv *env,
const struct saspanel *p)
{
    char out[VALWID];
    long xp=sasexp(c);

    if (all || (saslong)xp != s->xp) {
        s->xp=(saslong)xp;
        hue(graphic,p,h->value);
        sasfmt(out,sizeof(out),"%-9ld",(long)s->xp);
        at(p,23,39,out);
    }
    if (all || c->level != s->level) {
        s->level=c->level;
        hue(graphic,p,h->value);
        sasfmt(out,sizeof(out),"%-3d",c->level);
        at(p,23,53,out);
    }
    pooldue(s,c,2,all,graphic,h,env,p);
    pooldue(s,c,0,all,graphic,h,env,p);
    if (all || c->gold != s->gold) {
        s->gold=c->gold;
        hue(graphic,p,h->value);
        sasfmt(out,sizeof(out),"%-9ld",(long)c->gold);
        at(p,24,39,out);
    }
    if (all || c->affl[0].type != s->ill) {
        s->ill=c->affl[0].type;
        hue(graphic,p,s->ill > 0 ? h->value+BLINK : h->value);
        sasfmt(out,sizeof(out),"%-15.15s",
            s->ill >= 0 && s->ill < NILLS ? sasills[s->ill] : "");
        at(p,24,53,out);
    }
    pooldue(s,c,1,all,graphic,h,env,p);
}

void
sasstathand(                        /* what is in one hand               */
const struct saschar *c,
int hand,                           /* 0 right, 1 left                   */
int graphic,
const struct sashues *h,
const struct saspanel *p)
{
    const struct sasslot *s=&c->equip[hand];
    char name[LONGNAME], out[LONGNAME+2];
    const char *word;

    name[0]='\0';
    if (s->item >= 0 && s->item < NSASITEM) {
        word=s->qty > 1 ? sasitems[s->item].many : sasitems[s->item].one;
        if (word != NULL) {
            sasplainname(word,name,sizeof(name));
        }
    }
    if (s->item == 0x80 && (c->state&0x04)) {
        sasfmt(out,sizeof(out),"(%s)",name);
    }
    else {
        sascpy(out,sizeof(out),name);
    }
    hue(graphic,p,h->value);
    sasfmt(name,sizeof(name),"%-30.30s",out);
    at(p,HANDROW+hand,4,name);
}

#undef LONGNAME

/*
 *  the world map, SAS.MAP.
 */

static const unsigned char ansiclr[16]={
    0,4,2,6,1,5,3,7,8,12,10,14,9,13,11,15
};

static unsigned char
remap(
unsigned char pc)
{
    return((unsigned char)((ansiclr[pc>>4]<<4)+ansiclr[pc&15]));
}

static short
word(
const unsigned char *p)
{
    return((short)(p[0]|(p[1]<<8)));
}

int
sasmapopen(                         /* 0 = ok, else why not             */
struct sasmap *map,
const char *path)
{
    unsigned char hdr[MAPHDR], rec[TERSIZ];
    struct sasterrain *t;
    int i;

    memset(map,0,sizeof(*map));
    if ((map->fp=sasfile(path,"r+b")) == NULL) {
        return(1);                  /* "Unable to open map file"        */
    }
    if (fread(hdr,MAPHDR,1,map->fp) != 1) {
        sasmapclose(map);
        return(2);                  /* "Error reading map header"       */
    }
    memcpy(map->hdr.name,hdr,sizeof(map->hdr.name)-1);
    memcpy(map->hdr.magic,hdr+0x1F,sizeof(map->hdr.magic)-1);
    map->hdr.nterrain=word(hdr+0x28);
    map->hdr.levels=word(hdr+0x2A);
    map->hdr.width=word(hdr+0x2C);
    map->hdr.height=word(hdr+0x2E);
    map->hdr.ground=word(hdr+0x30);
    map->cellpos=MAPHDR+(long)map->hdr.nterrain*TERSIZ;
    map->terrain=calloc(map->hdr.nterrain,sizeof(struct sasterrain));
    if (map->terrain == NULL) {
        sasmapclose(map);
        return(4);
    }
    for (i=0 ; i < map->hdr.nterrain ; i++) {
        if (fread(rec,TERSIZ,1,map->fp) != 1) {
            sasmapclose(map);
            return(3);              /* "Error reading legend record"    */
        }
        t=&map->terrain[i];
        memcpy(t->glyph,rec+0x10,2);
        memcpy(t->alt,rec+0x12,2);
        t->attr[0]=remap(rec[0x14]);
        t->attr[1]=remap(rec[0x15]);
        t->flags=word(rec+0x3FE);
    }
    return(0);
}

int
sascell(                            /* terrain number, -1 off the map   */
struct sasmap *map,
int x,                              /* x and y count from 1             */
int y,
int level)                          /* 0 is the ground level            */
{
    int z=level+map->hdr.ground;

    if (x < 1 || y < 1 || z < 0 || x > map->hdr.width
     || y > map->hdr.height || z >= map->hdr.levels) {
        return(-1);
    }
    fseek(map->fp,map->cellpos
        +((long)z*map->hdr.height+y-1)*map->hdr.width+x-1,SEEK_SET);
    return(fgetc(map->fp));
}

void                                /* a door opens or shuts            */
sasmapset(
struct sasmap *map,
int x,
int y,
int level,
int terrain)
{
    if (sascell(map,x,y,level) < 0) {
        return;
    }
    fseek(map->fp,map->cellpos
        +((long)(level+map->hdr.ground)*map->hdr.height+y-1)*map->hdr.width
        +x-1,SEEK_SET);
    fputc(terrain,map->fp);
    fflush(map->fp);
}

int                                 /* 1 = read                         */
sasmapdesc(
struct sasmap *map,
int terrain,                        /* 1-based                          */
char desc[NDESC][DESCWID])
{
    int i;

    memset(desc,0,NDESC*DESCWID);
    if (terrain < 1 || terrain > map->hdr.nterrain
     || fseek(map->fp,MAPHDR+(long)(terrain-1)*TERSIZ+0x16,SEEK_SET) != 0
     || fread(desc,DESCWID,NDESC,map->fp) != NDESC) {
        return(0);
    }
    for (i=0 ; i < NDESC ; i++) {
        desc[i][DESCWID-1]='\0';
    }
    return(1);
}

int                                 /* 1 = read                         */
sasmaplook(                         /* the terrain from a way off       */
struct sasmap *map,
int terrain,                        /* 1-based                          */
char line[NLOOK][DESCWID])
{
    int i;

    memset(line,0,NLOOK*DESCWID);
    if (terrain < 1 || terrain > map->hdr.nterrain
     || fseek(map->fp,MAPHDR+(long)(terrain-1)*TERSIZ+0x1FC,SEEK_SET) != 0
     || fread(line,DESCWID,NLOOK,map->fp) != NLOOK) {
        return(0);
    }
    for (i=0 ; i < NLOOK ; i++) {
        line[i][DESCWID-1]='\0';
    }
    return(1);
}

int                                 /* 1 = read                         */
sasmapphrase(
struct sasmap *map,
int terrain,                        /* 1-based                          */
char phrase[PHRASELEN])
{
    memset(phrase,0,PHRASELEN);
    if (terrain < 1 || terrain > map->hdr.nterrain
     || fseek(map->fp,MAPHDR+(long)(terrain-1)*TERSIZ+0x2EF,SEEK_SET) != 0
     || fread(phrase,PHRASELEN-1,1,map->fp) != 1) {
        return(0);
    }
    return(1);
}

void
sasmapclose(
struct sasmap *map)
{
    if (map->fp != NULL) {
        fclose(map->fp);
        map->fp=NULL;
    }
    free(map->terrain);
    map->terrain=NULL;
}

/*
 *  Swords & Sorcery - what LOOK AROUND says of the land about.
 */

#define REACH       4               /* squares looked at each way       */

static void
add(
char *out,
int size,
const char *s)
{
    sascat(out,size,s);
}

int                                 /* 1 = roofed by nothing            */
sasopensky(
const struct sasworld *w,
int x,
int y,
int z)
{
    int top=w->levels-1-w->ground;

    while (z < top && w->cell(w->ctx,x,y,z+1) == 0) {
        z++;
    }
    return(z == top);
}

int                                 /* 1 = something was added          */
saslookaround(                      /* appended to the place's own text */
const struct sasviewer *v,
const struct saschar *c,
int said,                           /* there is text ahead of this      */
int (*lines)(void *ctx, int terrain, char line[NLOOK][DESCWID]),
void *ctx,
char *out,
int size)
{
    static const char *const way[9]={"","north","south","east","west",
        "northeast","northwest","southeast","southwest"};
    static char line[NLOOK][DESCWID];       /* off the stack            */
    char head[40];
    int i, x, y, dx, dy, t, dir, len, last=0, any=0;

    for (dy=-REACH ; dy <= REACH ; dy++) {
        for (dx=-REACH ; dx <= REACH ; dx++) {
            x=c->x+dx;
            y=c->y+dy;
            t=v->world->cell(v->world->ctx,x,y,c->z);
            if (t <= 0 || !(v->terrain[t-1].flags&TF_LANDMARK)
              || !sassees(v,c,x,y,c->z)) {
                continue;
            }
            dir=sasheading(c->x,c->y,x,y);
            if (dir <= 0 || !lines(ctx,t,line)) {
                continue;
            }
            if (said > 0 || any) {
                add(out,size,"  ");
            }
            sasfmt(head,sizeof(head),"To the %s you see ",way[dir]);
            add(out,size,head);
            for (i=0 ; i < NLOOK ; i++) {
                len=(int)strlen(line[i]);
                if (len > 0) {
                    if (i > 0) {
                        add(out,size,last > 0 ? "\n" : "\r");
                    }
                    add(out,size,line[i]);
                    any=1;
                }
                last=len;
            }
        }
    }
    if (said > 0 || any) {
        add(out,size,"  ");
    }
    return(any);
}

/*
 *  Swords & Sorcery - one thing looked at closely.
 */

#define LONGNAME    79              /* a name without its typing hints  */
#define BIT_HOLDS    0x20           /* something can be inside          */
#define BIT_OPEN     0x40
#define BIT_SHUTS    0x80           /* and it says whether it is open   */
#define BIT_VESSEL   0x100          /* a holder with no lid             */
#define MSG_SEEPFX   189

static void
examadd(
char *out,
int size,
const char *s)
{
    sascat(out,size,s);
}

static void
thing(                              /* its own description, else named  */
int item,
const char *(*words)(void *ctx, int msg),
void *ctx,
char *out,
int size)
{
    char one[LONGNAME];

    if (sasitems[item].desc > 0) {
        examadd(out,size,words(ctx,sasitems[item].desc));
    }
    else {
        sasonething(item,one,sizeof(one));
        examadd(out,size,one);
    }
}

void
sasexamine(                         /* appended to out                  */
const struct sasslot *s,
const struct saschar *body,         /* whose body it is, NULL = unknown */
const char *(*words)(void *ctx, int msg),
void *ctx,
char *out,
int size)
{
    static const char *const folk[5]={"human","dwarf","elf","gnome",
        "halfling"};
    char name[LONGNAME];
    const char *who;
    int c;

    examadd(out,size,words(ctx,MSG_SEEPFX));
    sasplainname(sasitems[s->item].one,name,sizeof(name));
    if (sasitems[s->item].category == IT_CORPSE && body != NULL) {
        who=body->race < 1 || body->race > 5 ? body->name : folk[body->race-1];
        c=tolower((unsigned char)who[0]);
        examadd(out,size,"the ");
        examadd(out,size,name);
        examadd(out,size," of ");
        examadd(out,size,c != '\0' && strchr("aeiou",c) != NULL ? "an " : "a ");
        examadd(out,size,who);
    }
    else {
        thing(s->item,words,ctx,out,size);
    }
    examadd(out,size,".");
    if (s->use&BIT_HOLDS) {
        if (s->use&BIT_SHUTS) {
            examadd(out,size,"  ");
            if (s->use&BIT_OPEN) {
                examadd(out,size,"The ");
                examadd(out,size,name);
                examadd(out,size," is open.  ");
            }
        }
        else if (s->use&BIT_VESSEL) {
            examadd(out,size,"  ");
        }
        if (s->use&(BIT_SHUTS|BIT_VESSEL)) {
            if (s->origin > 0) {
                examadd(out,size,"Inside you see ");
                thing(s->origin,words,ctx,out,size);
                examadd(out,size,".\r");
            }
            else {
                examadd(out,size,"The ");
                examadd(out,size,name);
                examadd(out,size," is empty.\r");
            }
            return;
        }
    }
    examadd(out,size,"\r");
}

static void
capital(char *s)
{
    s[0]=(char)toupper((unsigned char)s[0]);
}

static void
held(                               /* what is in one hand              */
const struct sasslot *s,
char *out,
int size)
{
    char name[LONGNAME];

    if (s->qty > 1) {
        sasplainname(sasitems[s->item].many,name,sizeof(name));
    }
    else {
        sasonething(s->item,name,sizeof(name));
    }
    examadd(out,size,name);
}

void
sasportray(                         /* someone looked at, added to out  */
const struct saschar *t,
const struct sasfigure *f,
const char *(*words)(void *ctx, int msg),
void *ctx,
char *out,
int size)
{
    static const char *const folk[5]={"human","dwarven","elven","gnomish",
        "halfling"};
    static const char *const age[5]={"a very young","a young",
        "a middle-aged","an old","a very old"};
    static const char *const sex[3]={"it","male","female"};
    char line[256], name[LONGNAME];
    const struct sasslot *armour=&t->equip[4], *cloak=&t->equip[5];
    int left=t->equip[0].item, right=t->equip[1].item;
    int years=t->age < 250000L ? 0 : t->age < 500000L ? 1
      : t->age < 750000L ? 2 : t->age < 1000000L ? 3 : 4;
    const char *it=t->race < 1 ? "it" : t->sex == 1 ? "he" : "she";
    char pronoun[4];

    if (f->desc > 0) {
        examadd(out,size,words(ctx,MSG_SEEPFX));
        examadd(out,size,words(ctx,f->desc));
    }
    else if (t->race < 1) {
        examadd(out,size,words(ctx,MSG_SEEPFX));
        examadd(out,size,f->a);
        examadd(out,size,".");
    }
    else {
        sasfmt(line,sizeof(line),"%.60s is %s %s %s, of %s descent.",f->the,age[years],
            sex[t->sex < 0 || t->sex > 2 ? 0 : t->sex],sastitle(t),
            folk[t->race > 5 ? 0 : t->race-1]);
        examadd(out,size,line);
    }
    sascpy(pronoun,sizeof(pronoun),it);
    capital(pronoun);

    if (cloak->item > 0 || armour->item > 0 || t->race >= 1) {
        sasfmt(line,sizeof(line),"  %s is wearing ",pronoun);
        examadd(out,size,line);
        if (armour->item > 0) {
            thing(armour->item,words,ctx,out,size);
            if (cloak->item > 0) {
                examadd(out,size," over ");
                thing(cloak->item,words,ctx,out,size);
            }
        }
        else if (cloak->item > 0) {
            thing(cloak->item,words,ctx,out,size);
        }
        else {
            examadd(out,size,"a loin cloth");
        }
        examadd(out,size,left == 0 && right == 0 ? "." : ", and ");
    }
    if (left != 0 || right != 0) {
        if (cloak->item == 0) {     /* as shipped, even after ", and "  */
            sasfmt(line,sizeof(line),"  %s ",pronoun);
            examadd(out,size,line);
        }
        examadd(out,size,"is carrying ");
        if (left > 0) {
            held(&t->equip[0],out,size);
        }
        if (right > 0) {
            if (left > 0) {
                examadd(out,size," and ");
            }
            held(&t->equip[1],out,size);
        }
        examadd(out,size,".");
    }
    examadd(out,size,"\r");

    sasfmt(name,sizeof(name),"%.60s",f->the);
    capital(name);
    sasfmt(line,sizeof(line),"%s is %s.\r",name,sashealthwords[f->health]);
    examadd(out,size,line);
}

/*
 *  SHOW stats, belt, locker, health and armor.
 */

#define MSG_STATS     102
#define MSG_WELL      103           /* no affliction: the state of hp   */
#define MSG_ILL       104           /* heading, then one line each      */
#define MSG_ILLLINE   105
#define MSG_LOCKGOLD  162
#define MSG_NOLOCKER  167
#define MSG_NOBELT    168

#define SLOT_BODY       4           /* worn places in equip[]           */
#define SLOT_OVER       5
#define SLOT_HEAD       6
#define SLOT_FEET       8
#define SLOT_HANDS      9

#define LISTLEN      2048

static const char *const loads[5]={
    "none", "light", "moderate", "heavy", "severe"
};
static const char *const ages[5]={
    "very young", "young", "middle-aged", "old", "very old"
};
static const char *const aligns[2]={"good", "neutral"};
const char *const sashealthwords[7]={
    "unhurt", "slightly wounded", "wounded", "badly wounded",
    "severely wounded", "near death", "fataly wounded"   /* as shipped  */
};
static const char *const races[5]={
    "human", "dwarf", "elf", "gnome", "halfling"
};
static const char *const classes[4]={"fighter", "mage", "cleric", "thief"};
static const char *const titles[4][NLEVELS]={
    {"veteran", "squire", "ranger", "mercenary", "swordsman", "warrior",
     "knight", "champion", "gladiator", "blade master", "weapons master",
     "Dragon Slayer"},
    {"apprentice mage", "conjurer", "magician", "enchanter", "warlock",
     "wizard", "archmage", "magus", "spellbinder", "sorcerer",
     "necromancer", "Gate Master"},
    {"acolyte", "curate", "priest", "deacon", "shaman", "High Priest",
     "druid", "healer", "exorcist", "Bishop", "Archbishop",
     "Mediator of the Gods"},
    {"beggar", "skulker", "pickpocket", "mugger", "robber", "bandit",
     "cutthroat", "thief", "master thief", "Shadow Stalker", "Shadow Lord",
     "Master of Stealth"}
};

static int
within(
int n,
int top)
{
    return(n < 0 ? 0 : n >= top ? top-1 : n);
}

static void
showcapital(
const char *word,
char *out,
int size)
{
    sascpy(out,size,word);
    if (out[0] >= 'a' && out[0] <= 'z') {
        out[0]-='a'-'A';
    }
}

static int                          /* 0 unhurt .. 6                    */
condition(
const struct saschar *c,
const struct sasenv *env)
{
    static const int pct[]={80,60,40,20};
    int have=saspool(c,0,0,env), max=saspool(c,0,1,env), i;

    if (have >= max) {
        return(0);
    }
    for (i=0 ; i < 4 ; i++) {
        if ((short)(((long)max*pct[i]+50)/100) < have) {
            return(i+1);
        }
    }
    return(have > 0 ? 5 : 6);
}

const char *
sastitle(                           /* what their rank is called        */
const struct saschar *c)
{
    return(titles[within(c->cls-1,4)][within(sastitleno(c)-1,NLEVELS)]);
}

static void
stats(
const struct saschar *c,
const struct sasenv *env,
const struct sasshowto *to)
{
    struct sasstats s;
    int cls=within(c->cls-1,4), i;

    showcapital(races[within(c->race-1,5)],s.race,sizeof(s.race));
    showcapital(classes[cls],s.cls,sizeof(s.cls));
    s.level=c->level;
    s.title=sastitle(c);
    s.align=aligns[within(c->align,2)];
    s.age=ages[within(c->age < 0 ? 0 : (int)(c->age/250000L),5)];
    for (i=0 ; i < NPOOL ; i++) {
        s.pool[i][0]=(short)saspool(c,i,0,env);
        s.pool[i][1]=(short)saspool(c,i,1,env);
    }
    s.load=loads[sasload(c,env)];
    s.pounds=(short)sasweight(c,env);
    for (i=0 ; i < NABILITY ; i++) {
        s.ability[i]=(short)sasability(c,i,env);
    }
    to->stats(to->ctx,MSG_STATS,&s);
}

static int                          /* 0 = nothing there                */
showlisted(
const struct sasslot *from,
int n,
const char *before,
const struct sasshowto *to)
{
    static struct sasslot s[NPACK];     /* off the stack            */
    static char out[LISTLEN];

    memcpy(s,from,n*sizeof(s[0]));
    out[0]='\0';
    if (!saslist(s,n,1,before,NULL,out,sizeof(out))) {
        return(0);
    }
    to->text(to->ctx,out);
    return(1);
}

static void
showhealth(
const struct saschar *c,
const struct sasenv *env,
const struct sasshowto *to)
{
    int i, ill=0;

    for (i=0 ; i < NAFFL ; i++) {
        if (c->affl[i].type > 0) {
            ill=1;
        }
    }
    if (!ill) {
        to->msg(to->ctx,MSG_WELL,sashealthwords[condition(c,env)]);
        return;
    }
    to->msg(to->ctx,MSG_ILL,NULL);
    if ((i=condition(c,env)) > 0) {
        to->msg(to->ctx,MSG_ILLLINE,sashealthwords[i]);
    }
    for (i=0 ; i < NAFFL ; i++) {
        if (c->affl[i].type > 0) {
            to->msg(to->ctx,MSG_ILLLINE,sasills[within(c->affl[i].type,16)]);
        }
    }
}

static void
garment(                            /* its description, or its name     */
int item,
const struct sasshowto *to)
{
    char name[SASWORD];

    if (sasitems[item].desc > 0) {
        to->msg(to->ctx,sasitems[item].desc,NULL);
    }
    else {
        sasonething(item,name,sizeof(name));
        to->text(to->ctx,name);
    }
}

static void
armour(
const struct saschar *c,
const struct sasshowto *to)
{
    static const struct {
        int slot;
        const char *where;
    } more[3]={
        {SLOT_HEAD,"  On your head you are wearing "},
        {SLOT_FEET,"  On your feet you are wearing "},
        {SLOT_HANDS,"  On your hands you are wearing "}
    };
    int body=c->equip[SLOT_BODY].item, over=c->equip[SLOT_OVER].item, i;

    to->text(to->ctx,"You are wearing ");
    if (body > 0) {
        garment(body,to);
        if (over > 0) {
            to->text(to->ctx," over ");
            garment(over,to);
        }
    }
    else if (over > 0) {
        garment(over,to);
    }
    else {
        to->text(to->ctx,"a loin cloth");
    }
    to->text(to->ctx,".");
    for (i=0 ; i < 3 ; i++) {
        if (c->equip[more[i].slot].item > 0) {
            to->text(to->ctx,more[i].where);
            garment(c->equip[more[i].slot].item,to);
            to->text(to->ctx,".");
        }
    }
}

int                                 /* 0 = not understood               */
sasshow(
const struct saschar *c,
const struct saslocker *locker,
const char *args,
const struct sasenv *env,
const struct sasshowto *to)
{
    if (sascmdend(args)) {
        return(0);
    }
    if (sasstarts(&args,"stats")) {
        stats(c,env,to);
    }
    else if (sasstarts(&args,"belt")) {
        if (!showlisted(c->ammo,NAMMO,"On your belt you have",to)) {
            to->msg(to->ctx,MSG_NOBELT,NULL);
        }
    }
    else if (sasstarts(&args,"locker")) {
        if (!showlisted(locker->slot,NPACK,"In your locker you have",to)
          && locker->gold == 0) {
            to->msg(to->ctx,MSG_NOLOCKER,NULL);
        }
        if (locker->gold > 0) {
            char sum[SASWORD];

            sasfmt(sum,sizeof(sum),"%ld gold piece%s",(long)locker->gold,
                locker->gold == 1 ? "" : "s");
            to->msg(to->ctx,MSG_LOCKGOLD,sum);
        }
    }
    else if (sasstarts(&args,"health")) {
        showhealth(c,env,to);
    }
    else if (sasstarts(&args,"armor")) {
        armour(c,to);
    }
    else {
        return(0);
    }
    return(1);
}
