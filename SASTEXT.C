/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASTEXT.C                                                              *
 *    Text, the message window, naming things, hearing.                      *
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

#include <stdarg.h>
#include <stddef.h>
#include <string.h>
#include "SASCORE.H"
#ifdef __BUILDV10MODULE
#include <share.h>
#endif
#include <ctype.h>
#include <stdio.h>

int                                 /* length written                   */
sasfmt(                             /* sprintf into a buffer of this size */
char *dst,
int size,
const char *fmt,
...)
{
    va_list ap;
    int n;

    va_start(ap,fmt);
#if defined(__BUILDV10MODULE) || defined(__GNUC__)
    n=vsnprintf(dst,(size_t)size,fmt,ap);       /* cut to fit               */
    if (n >= size) {
        n=size-1;
    }
#else
    (void)size;
    n=vsprintf(dst,fmt,ap);                     /* as it always was         */
#endif
    va_end(ap);
    return(n);
}

void
sascpy(                             /* copy, cut to fit                 */
char *dst,
int size,
const char *src)
{
    int i;

    for (i=0 ; i < size-1 && src[i] != '\0' ; i++) {
        dst[i]=src[i];
    }
    dst[i]='\0';
}

void
sasnat(                             /* append at most this many         */
char *dst,
int size,
const char *src,
int most)
{
    int n=(int)strlen(dst), i;

    for (i=0 ; i < most && n+i < size-1 && src[i] != '\0' ; i++) {
        dst[n+i]=src[i];
    }
    dst[n+i]='\0';
}

void
sascat(                             /* append, cut to fit               */
char *dst,
int size,
const char *src)
{
    sasnat(dst,size,src,size);
}

FILE *
sasfile(                            /* open without locking others out  */
const char *path,
const char *mode)
{
#ifdef __BUILDV10MODULE
    return(_fsopen(path,mode,_SH_DENYNO));
#else
    return(fopen(path,mode));
#endif
}

/*
 *  the message window beside the map, which nearly everything
 *  is said through, and what a place looks like on arrival.
 */

#define WINCOL    31                /* first column of the window       */
#define WINWID    50
#define WINLINES  19                /* lines 1 to 19                    */

static void
wipe(                               /* clear window lines from..to      */
int from,
int to,
const struct saswinout *o)
{
    int i;

    if (to < from) {
        return;
    }
    o->move(o->ctx,from+1,WINCOL);
    for (i=from ; i <= to ; i++) {
        if (i > from) {
            o->down(o->ctx);
        }
        o->erase(o->ctx);
    }
}

void
sassay(                             /* wrap text into the window        */
struct saswindow *w,
char *text,                         /* changed while it is being sent   */
int size,                           /* room in text[]                   */
int hold,                           /* ticks before a fresh start       */
int color,
const struct saswinout *o)
{
    char *p=text, *start, ch;
    int fresh=0, last=w->line-1, joined=0, done, spaced, col;

    if (!(w->flags&SASWIN_USED) && (w->flags&SASWIN_NEW)) {
        fresh=1;                    /* start again at the top           */
        w->stamp=0;
        w->line=0;
    }
    else if ((w->flags&SASWIN_FULL) && *text != '\0') {
        fresh=1;
    }
    w->flags&=~SASWIN_NEW;
    if (*p != '\0') {
        o->color(o->ctx,color);
        *p=(char)toupper((unsigned char)*p);
        while (*p != '\0') {
            if (joined) {
                while (*p == ' ') {
                    p++;
                }
                if (*p == '\0') {
                    break;
                }
            }
            start=p;
            ch='\0';                /* last character taken             */
            done=spaced=0;
            for (col=0 ; col < WINWID ; col++) {
                if (*p == '\033') { /* colour codes: counted as one     */
                    while (*p != '\0' && !isalpha((unsigned char)*p)) {
                        p++;
                    }
                }
                if (*p == '\0' || *p == '\r' || (*p == '\n' && !joined)) {
                    spaced=0;
                    done=1;
                    break;
                }
                if (*p == '\n') {   /* a soft break after a full line   */
                    joined=0;
                    *p=' ';
                    if ((ch == '!' || ch == '.' || ch == '?')
                      && (int)strlen(text) < size-1) {
                        memmove(p+1,p,strlen(p)+1);
                        *p=' ';
                        col++;      /* two spaces after a sentence      */
                    }
                }
                ch=*p;
                if (ch == ' ') {
                    spaced=1;
                }
                p++;
            }
            joined=!done;
            if (*p != '\0' && spaced) {
                do {
                    p--;
                } while (*p != ' ');
            }
            ch=*p;
            *p='\0';
            o->move(o->ctx,w->line+1,WINCOL);
            o->erase(o->ctx);
            o->text(o->ctx,start);
            *p=ch;
            if (++w->line == WINLINES) {
                w->line=0;
                w->flags|=SASWIN_FULL;
                fresh=0;
            }
            if (*p == '\0') {
                break;
            }
            p++;                    /* as shipped: a long word loses one*/
        }
        w->stamp=(short)hold;
        w->flags|=SASWIN_USED;
    }
    if (fresh) {
        if (w->flags&SASWIN_FULL) {
            w->flags&=~SASWIN_FULL;
            last=WINLINES-1;
        }
        if (w->line <= last) {
            wipe(w->line,last,o);
        }
    }
}

void
sastexttick(                        /* once a tick for each player      */
struct saswindow *w)
{
    if (w->stamp > 0 && --w->stamp == 0) {
        w->flags|=SASWIN_NEW;
    }
}

int                                 /* lines of description, 0 = none   */
sasareatext(
const char desc[NDESC][DESCWID],
char *out,                          /* at least NDESC*DESCWID+2 bytes   */
int size)
{
    int i, n=0, len, before=0;

    out[0]='\0';
    for (i=0 ; i < NDESC ; i++) {
        for (len=0 ; len < DESCWID-1 && desc[i][len] != '\0' ; len++) {
        }
        if (len > 0 && (int)strlen(out)+len+3 <= size) {
            if (i > 0) {
                sascat(out,size,before > 0 ? "\n" : "\r");
            }
            sasnat(out,size,desc[i],len);
            n++;
        }
        before=len;
    }
    return(n);
}

int                                 /* terrain to tell of, 0 none,      */
sasareadue(                         /* -1 too dark to see               */
const struct sasworld *w,
const struct saschar *c,
const short recent[NRECENT],
int brief)                          /* the player wants no descriptions */
{
    int x=c->x, y=c->y, z=c->z, area, i;

    if (x < 1 || y < 1 || x > w->width || y > w->height
      || z < -w->ground || z >= w->levels-w->ground) {
        return(0);
    }
    area=w->cell(w->ctx,x,y,z);
    if (area <= 0) {
        return(0);
    }
    if (w->flags(w->ctx,x,y,z)&TF_DARK) {
        return(-1);
    }
    for (i=0 ; i < NRECENT ; i++) {
        if (recent[i] == area) {
            return(0);
        }
    }
    if ((w->flags(w->ctx,x,y,z)&TF_WATER) || brief) {
        return(0);
    }
    return(area);
}

void
sasarearemember(
short recent[NRECENT],
int area)
{
    memmove(&recent[1],&recent[0],(NRECENT-1)*sizeof(recent[0]));
    recent[0]=(short)area;
}

/*
 *  naming things in words: counts, "a" and "an", lists, and
 *  what is seen lying on a spot.
 */

#define LONGNAME    79              /* a name without its typing hints  */
#define NLIST       20              /* things to one spot               */
#define IT_PLAIN  0x200             /* use bit: takes no "a"            */

static const char *const ones[20]={
    "", "one", "two", "three", "four", "five", "six", "seven", "eight",
    "nine", "ten", "eleven", "twelve", "thirteen", "fourteen", "fifteen",
    "sixteen", "seventeen", "eighteen", "nineteen"
};
static const char *const tens[10]={
    "", "", "twenty", "thirty", "fourty", "fifty", "sixty", "seventy",
    "eighty", "ninety"              /* as shipped                       */
};

/* what grows where mushrooms are sown; as shipped the first is in twice */
static const short mushroom[6]={65,65,66,67,68,69};

void
sasplainname(                       /* "long [sword]" to "long sword"   */
const char *name,
char *out,                          /* at least LONGNAME bytes          */
int size)
{
    int n=0;

    for ( ; *name != '\0' && n < size-1 && n < LONGNAME-1 ; name++) {
        if (strchr("<>[]",*name) == NULL) {
            out[n++]=*name;
        }
    }
    out[n]='\0';
}

static void
add(
char *out,
int size,
const char *s)
{
    sascat(out,size,s);
}

#define NUMSIZ  81                  /* room for a number in words       */

static void
under(                              /* append 0 to 999 in words         */
int n,
char *out)
{
    if (n > 99) {
        sascat(out,NUMSIZ,ones[n/100]);
        sascat(out,NUMSIZ," hundred");
        n%=100;
        if (n != 0) {
            sascat(out,NUMSIZ," and");
        }
    }
    if (n > 9) {
        if (n < 20) {
            sascat(out,NUMSIZ,ones[n]);
            return;
        }
        sascat(out,NUMSIZ,tens[n/10]);
        n%=10;
        if (n != 0) {
            sascat(out,NUMSIZ,"-");
        }
    }
    if (n > 0) {
        sascat(out,NUMSIZ,ones[n]);
    }
}

void
sasnumber(                          /* 1 to 32767 in words              */
int n,
char *out)                          /* at least 81 bytes                */
{
    out[0]='\0';
    if (n > 999) {
        under(n/1000,out);
        sascat(out,NUMSIZ," thousand");
        n%=1000;
        if (n > 0) {
            sascat(out,NUMSIZ,", ");
        }
    }
    under(n,out);
}

void
sasonething(                        /* "a torch", "an apple", "water"   */
int item,
char *out,
int size)
{
    char name[LONGNAME];
    int c;

    sasplainname(sasitems[item].one,name,sizeof(name));
    out[0]='\0';
    if (!(sasitems[item].use&IT_PLAIN)) {
        c=tolower((unsigned char)name[0]);
        add(out,size,c != '\0' && strchr("aeiou",c) != NULL ? "an " : "a ");
    }
    add(out,size,name);
}

static int
sameword(                           /* alike but for case               */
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

static int                          /* how many different names         */
together(                           /* as shipped: changes the slots    */
struct sasslot *s,
int n)
{
    char a[LONGNAME], b[LONGNAME];
    int i, j, kinds=0;

    for (i=0 ; i < n ; i++) {
        if (s[i].item <= 0) {
            continue;
        }
        kinds++;
        for (j=i+1 ; j < n ; j++) {
            if (s[j].item <= 0) {
                continue;
            }
            sasplainname(sasitems[s[j].item].one,a,sizeof(a));
            sasplainname(sasitems[s[i].item].one,b,sizeof(b));
            if (sameword(a,b)) {
                s[i].qty=(short)(s[i].qty+s[j].qty);
                s[j].item=0;
            }
        }
    }
    return(kinds);
}

int                                 /* 0 = nothing to list              */
saslist(                            /* "a torch and several arrows."    */
struct sasslot *s,
int n,
int exact,                          /* counts in words, not roughly     */
const char *before,                 /* or NULL                          */
const char *after,                  /* or NULL                          */
char *out,                          /* appended to                      */
int size)
{
    char part[2*LONGNAME+8], name[LONGNAME], count[81];
    int i, done=0, kinds=together(s,n);

    if (kinds <= 0) {
        return(0);
    }
    if (before != NULL) {
        add(out,size,before);
        add(out,size," ");
    }
    for (i=0 ; i < n ; i++) {
        if (s[i].item <= 0) {
            continue;
        }
        if (s[i].qty > 1) {
            sasplainname(sasitems[s[i].item].many,name,sizeof(name));
            if (exact) {
                sasnumber(s[i].qty,count);
            }
            else {
                sascpy(count,sizeof(count),s[i].qty == 2 ? "a couple of"
                    : s[i].qty == 3 ? "several" : "many");
            }
            sasfmt(part,sizeof(part),"%s %s",count,name);
        }
        else {
            sasonething(s[i].item,part,sizeof(part));
        }
        add(out,size,part);
        done++;
        if (kinds > 1) {
            if (done < kinds && kinds > 2) {
                add(out,size,", ");
            }
            if (done+1 == kinds) {
                if (kinds == 2) {
                    add(out,size," ");
                }
                add(out,size,"and ");
            }
        }
    }
    if (after != NULL) {
        add(out,size," ");
        add(out,size,after);
    }
    add(out,size,".\r");
    return(1);
}

int                                 /* mushrooms growing on a spot      */
sasmushrooms(
const struct sasfloor *f,
int x,
int y,
int z)
{
    int i, k, n=0;

    i=sasfloorat(f,x,y,z,1);
    if (i < 0) {
        return(0);
    }
    for ( ; i < f->n && f->pile[i].x == x && f->pile[i].y == y
      && f->pile[i].z == z ; i++) {
        for (k=0 ; k < 6 ; k++) {
            if (f->pile[i].slot.item == mushroom[k]
              && (f->pile[i].slot.use&USE_HIDDEN)) {
                n=(short)(n+f->pile[i].slot.qty);
            }
        }
    }
    return(n);
}

int                                 /* first item seen, 0 = nothing     */
sasspot(                            /* what lies on a spot              */
const struct sasfloor *f,
int x,
int y,
int z,
const char *phrase,                 /* the terrain's "on the ground"    */
char *out,
int size)
{
    struct sasslot seen[NLIST];
    int i, n=0;

    out[0]='\0';
    memset(seen,0,sizeof(seen));
    i=sasfloorat(f,x,y,z,0);
    if (i >= 0) {
        for ( ; i < f->n && n < NLIST && f->pile[i].x == x
          && f->pile[i].y == y && f->pile[i].z == z ; i++) {
            if (!(f->pile[i].slot.use&USE_HIDDEN)) {
                seen[n++]=f->pile[i].slot;
            }
        }
    }
    if (n == 0) {
        return(0);                  /* "There is nothing %s here."      */
    }
    add(out,size,phrase);
    add(out,size," you see ");
    out[0]=(char)toupper((unsigned char)out[0]);
    return(saslist(seen,n,0,NULL,NULL,out,size) ? seen[0].item : 0);
}

/*
 *  hearing: who is near enough to a noise, what stands in the
 *  way, which way it came from, and speech.
 */

static const char *const heading[9]={   /* as listed for the players    */
    "", "north", "south", "east", "west", "northeast", "northwest",
    "southeast", "southwest"
};

static int
steep(                              /* b more than three times a        */
int a,
int b)
{
    return(a < b && b/a > 3);
}

int                                 /* 1..8, 0 = here                   */
sasheading(                         /* which way x2,y2 lies from x1,y1  */
int x1,
int y1,
int x2,
int y2)
{
    int across=x2 > x1 ? x2-x1 : x1-x2, along=y2 > y1 ? y2-y1 : y1-y2;

    if (x1 == x2) {
        return(y1 == y2 ? 0 : y1 < y2 ? 1 : 2);
    }
    if (y1 == y2) {
        return(x1 < x2 ? 3 : 4);
    }
    if (steep(across,along)) {
        return(y1 < y2 ? 1 : 2);
    }
    if (steep(along,across)) {
        return(x1 < x2 ? 3 : 4);
    }
    return(x1 < x2 ? (y1 < y2 ? 5 : 7) : (y1 < y2 ? 6 : 8));
}

static int
stopped(                            /* off the map or something there   */
const struct sasworld *w,
int x,
int y,
int z,
int mask)
{
    return(w->cell(w->ctx,x,y,z) <= 0 || (w->flags(w->ctx,x,y,z)&mask) != 0);
}

int                                 /* every square after the first     */
sasclearpath(                       /* on the way there is clear        */
const struct sasworld *w,
int x1,
int y1,
int x2,
int y2,
int z,
int mask)                           /* TF_... that stops it             */
{
    int x=x1, y=y1, stepx=1, stepy=1, wide, high, part=0;

    if (x1 == x2 && y1 == y2) {
        return(1);
    }
    wide=x2-x1;
    if (wide < 0) {
        wide=-wide;
        stepx=-1;
    }
    high=y2-y1;
    if (high < 0) {
        high=-high;
        stepy=-1;
    }
    wide++;
    high++;
    if (wide > high) {
        while (x != x2) {
            x+=stepx;
            part+=high;
            if (part >= wide) {
                y+=stepy;
                part-=wide;
            }
            if (stopped(w,x,y,z,mask)) {
                return(0);
            }
        }
    }
    else {
        while (y != y2) {
            y+=stepy;
            part+=wide;
            if (part >= high) {
                x+=stepx;
                part-=high;
            }
            if (stopped(w,x,y,z,mask)) {
                return(0);
            }
        }
    }
    return(1);
}

int                                 /* 1 = c hears it                   */
sashear(
const struct sasviewer *v,
const struct saschar *c,            /* the listener                     */
const struct sasnoise *s,
char *out,                          /* at least HEARLEN                 */
int size)
{
    char line[HEARLEN];
    int apart, way;

    if (c == s->from || c->z != s->z) {
        return(0);
    }
    apart=sasdistance(s->x,s->y,c->x,c->y);
    if (apart < s->nearest || (s->farthest != 0 && apart > s->farthest)) {
        return(0);
    }
    if (sassees(v,c,s->x,s->y,s->z)) {
        if (!s->seen) {
            return(0);              /* told what is seen instead        */
        }
        if (c->x == s->x && c->y == s->y) {
            sasfmt(line,sizeof(line),s->lead ? "Beside you, you hear %.*s.\r"
                : "You hear %.*s beside you.\r",HEARLEN-40,s->what);
        }
        else {
            sasfmt(line,sizeof(line),s->lead ? "Nearby, you hear %.*s.\r"
                : "You hear %.*s nearby.\r",HEARLEN-40,s->what);
        }
    }
    else {
        if (!sasclearpath(v->world,s->x,s->y,c->x,c->y,s->z,TF_OPAQUE)) {
            return(0);
        }
        way=sasheading(c->x,c->y,s->x,s->y);
        if (s->lead) {
            sasfmt(line,sizeof(line),"To the %s, you hear %.*s.\r",heading[way],
                HEARLEN-40,s->what);
        }
        else {
            sasfmt(line,sizeof(line),"You hear %.*s to the %s.\r",HEARLEN-40,s->what,
                heading[way]);
        }
    }
    sascpy(out,size,line);
    return(1);
}

void
sasspeech(                          /* what carries of something said   */
const struct saschar *c,
const char *words,                  /* as heard, quotes and all         */
int shout,
char clear[HEARLEN],
struct sasnoise noise[2])           /* [0] the words, [1] only a voice  */
{
    int i;

    sasfmt(clear,HEARLEN,shout ? "someone shouting %.*s" : "someone saying %.*s",
        HEARLEN-60,words);
    for (i=0 ; i < 2 ; i++) {
        noise[i].from=c;
        noise[i].x=c->x;
        noise[i].y=c->y;
        noise[i].z=c->z;
        noise[i].seen=0;
    }
    noise[0].what=clear;
    noise[0].lead=1;
    noise[0].nearest=0;
    noise[0].farthest=shout ? 9 : 4;
    noise[1].what=shout ? "someone shouting" : "a voice";
    noise[1].lead=0;
    noise[1].nearest=shout ? 10 : 5;
    noise[1].farthest=shout ? 13 : 9;
}

int                                 /* water over the head here         */
sassubmerged(
const struct sasworld *w,
int x,
int y,
int z)
{
    return(w->cell(w->ctx,x,y,z) > 0 && (w->flags(w->ctx,x,y,z)&TF_WATER)
        && w->cell(w->ctx,x,y,z+1) > 0);
}

static void
tack(                               /* as much of it as there is room   */
char *out,                          /* for                              */
int size,
const char *from,
int n)
{
    int len=(int)strlen(out);

    if (n > size-1-len) {
        n=size-1-len;
    }
    if (n > 0) {
        memcpy(out+len,from,n);
        out[len+n]='\0';
    }
}

int                                 /* 0 nothing, 1 said, 2 shouted     */
sasutter(                           /* what follows a "/"               */
const char *name,
const char *text,                   /* a second "/" shouts              */
int chant,
int wet,                            /* under water                      */
const struct sasenv *env,
char *line,                         /* as told to those who see         */
char *words,                        /* just the quoted part             */
int size)                           /* of each                          */
{
    static const char *const bubble[2]={"gurgle","glug"};
    const char *p;
    int shout, n, i;

    line[0]=words[0]='\0';
    shout=(*text == '/');
    text+=shout;
    while (*text == ' ') {
        text++;
    }
    if (*text == '\0') {
        return(0);
    }
    tack(words,size-2,"\"",1);
    while (wet && *text != '\0') {
        if (!isalpha((unsigned char)*text)) {
            tack(words,size-2,text++,1);
            continue;
        }
        for (p=text, n=0 ; n < SASWORD-2 ; ) {
            if (isalpha((unsigned char)*p)) {
                p++;
                n++;
            }
            else if (*p == '\'' && isalpha((unsigned char)p[1])) {
                p++;
                n++;
            }
            else {
                break;
            }
        }
        /* half the words come out as bubbles, and the spaces are lost */
        if (env->roll(1,100) <= 50) {
            i=env->roll(1,100) > 50;
            tack(words,size-2,bubble[i],(int)strlen(bubble[i]));
        }
        else {
            tack(words,size-2,text,n);
        }
        for (text=p ; *text == ' ' ; text++) {
        }
    }
    tack(words,size-2,text,(int)strlen(text));
    tack(words,size,"\"",1);
    if (shout) {
        for (i=0 ; words[i] != '\0' ; i++) {
            words[i]=(char)toupper((unsigned char)words[i]);
        }
    }
    sasfmt(line,size,"%.40s %s: ",name,
        chant ? "chants" : shout ? "shouts" : "says");
    tack(line,size-1,words,(int)strlen(words));
    tack(line,size,"\r",1);
    return(shout ? 2 : 1);
}
