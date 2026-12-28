/*****************************************************************************
 *                                                                           *
 *    Swords & Sorcery                                                 v1.24 *
 *    SASCMD.C                                                               *
 *    Reading what a player types, names, aiming, HELP.                      *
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

#define MSG_NOACCESS    7           /* NOCACS                           */
#define MSG_HUH        73           /* INVCMD                           */
#define MSG_CANNOT     74           /* URDEAD: you are %s               */
#define MAXCOST         3           /* what two commands may add up to  */
#define NDIRWORD       20
#include <stdlib.h>

const struct sascmd sascmds[NSASCMD]={
    {".",3,0,0,0},
    {"?",0,4,0,0},
    {"attack",2,3,571,3},
    {"belt",2,1,572,3},
    {"cast",2,3,574,0},
    {"climb",2,0,575,3},
    {"close",2,1,601,3},
    {"color",0,4,577,0},
    {"dive",2,2,578,3},
    {"drag",2,1,579,3},
    {"draw",2,1,580,3},
    {"drink",2,1,581,3},
    {"drop",2,1,582,3},
    {"eat",2,1,583,3},
    {"end",0,4,585,0},
    {"exit",0,4,585,0},
    {"fight",2,3,571,3},
    {"get",2,1,587,3},
    {"go",1,2,598,1},
    {"help",0,4,0,0},
    {"hide",2,2,591,0},
    {"look",1,0,594,0},
    {"move",1,2,598,1},
    {"nock",2,1,599,0},
    {"open",2,1,601,3},
    {"place",2,1,604,3},
    {"put",2,1,604,3},
    {"quit",0,4,585,0},
    {"read",2,1,605,1},
    {"ready",2,1,580,3},
    {"redraw",0,4,606,0},
    {"remove",2,1,607,3},
    {"rest",2,3,609,2},
    {"search",2,1,611,3},
    {"sheathe",2,1,572,3},
    {"shoot",2,3,614,3},
    {"show",2,0,615,0},
    {"steal",2,2,616,3},
    {"swap",2,1,617,3},
    {"swim",1,2,618,3},
    {"take",2,1,587,3},
    {"throw",2,2,620,3},
    {"turn",2,1,621,1},
    {"verbose",2,4,622,0},
    {"wear",2,1,623,1},
    {"x",0,4,585,0},
};

static const char *const dirword[NDIRWORD]={
    "n", "north", "s", "south", "e", "east", "w", "west", "ne", "northeast",
    "nw", "northwest", "se", "southeast", "sw", "southwest", "u", "up", "d",
    "down"
};

static int
letter(
char c)
{
    return(isalpha((unsigned char)c) != 0);
}

static int
digit(
char c)
{
    return(isdigit((unsigned char)c) != 0);
}

int
sassame(                            /* alike but for case               */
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

const char *
sasblank(                           /* past any spaces                  */
const char *p)
{
    while (*p == ' ') {
        p++;
    }
    return(p);
}

const char *                        /* what follows it                  */
sasword(                            /* one word, number or mark         */
const char *p,
char word[SASWORD])
{
    int n=0;

    p=sasblank(p);
    if (letter(*p)) {
        while (n < SASWORD-2) {
            word[n++]=*p++;
            if (!letter(*p) && !(*p == '\'' && letter(p[1]))) {
                break;
            }
        }
    }
    else if (digit(*p)) {
        while (n < SASWORD-2 && digit(*p)) {
            word[n++]=*p++;
        }
    }
    else if (*p != '\0') {
        word[n++]=*p++;
    }
    word[n]='\0';
    return(sasblank(p));
}

static void
peek(                               /* the next word, not taken         */
const char *p,
char word[SASWORD])
{
    sasword(p,word);
}

int
sasstarts(                          /* take "word" off the line         */
const char **p,                     /* a whole word, or joined to what  */
const char *word)                   /* is not of its own kind           */
{
    const char *s=sasblank(*p), *w=word;

    if (*s == '\0' || *w == '\0') {
        return(0);
    }
    for ( ; *w != '\0' ; w++, s++) {
        if (tolower((unsigned char)*w) != tolower((unsigned char)*s)) {
            return(0);
        }
    }
    if ((letter(w[-1]) && letter(*s)) || (digit(w[-1]) && digit(*s))) {
        return(0);
    }
    *p=sasblank(s);
    return(1);
}

int
sascmdend(                          /* nothing more for this command    */
const char *p)
{
    char word[SASWORD];

    p=sasblank(p);
    if (*p == '\0' || *p == '/' || *p == ';') {
        return(1);
    }
    peek(p,word);
    return(sassame(word,"and"));
}

int                                 /* 1 = another command follows      */
sasnextcmd(
const char **p)
{
    char word[SASWORD];

    while (!sascmdend(*p)) {
        *p=sasword(*p,word);
    }
    *p=sasblank(*p);
    peek(*p,word);
    if (**p == ';' || sassame(word,"and")) {
        *p=sasword(*p,word);
        return(**p != '\0');
    }
    return(0);
}

int                                 /* DIR_..., 0 = no direction        */
sasdirword(
const char **p)
{
    int i;

    for (i=0 ; i < NDIRWORD ; i++) {
        if (sasstarts(p,dirword[i])) {
            return(i/2+1);
        }
    }
    return(0);
}

int
sasdirpeek(                         /* the same, leaving it there       */
const char *p)
{
    return(sasdirword(&p));
}

int                                 /* how many were kept               */
sasdirections(                      /* "n n ne up"                      */
const char **p,
short dirs[NTYPED])
{
    int d, n=0;

    memset(dirs,0,NTYPED*sizeof(dirs[0]));
    while ((d=sasdirword(p)) > 0) {
        if (n < NTYPED) {
            dirs[n++]=(short)d;
        }
    }
    return(n);
}

int                                 /* index in sascmds, -1 = none      */
sascmdfind(                         /* a direction alone means "go"     */
const char *p)
{
    char word[SASWORD];
    int i;

    if (sascmdend(p)) {
        return(-1);
    }
    if (sasdirpeek(p)) {
        sascpy(word,SASWORD,"go");
    }
    else {
        peek(p,word);
    }
    for (i=0 ; i < NSASCMD ; i++) {
        if (sassame(word,sascmds[i].word)) {
            return(i);
        }
    }
    return(-1);
}

static const char *
cannot(                             /* why c can do nothing, or NULL    */
const struct saschar *c)
{
    static const struct {
        short aff;
        const char *as;
    } why[4]={
        {AFF_DEAD,"dead"}, {AFF_GONE,"eradicated"}, {AFF_FROZEN,"frozen"},
        {AFF_STONE,"petrified"}
    };
    int i;

    for (i=0 ; i < 4 ; i++) {
        if (sasafflicted(c,why[i].aff)) {
            return(why[i].as);
        }
    }
    return(NULL);
}

static int
obey(                               /* one command, if allowed          */
const struct sascmdhost *h,
int cmd,
const char **p)
{
    const struct sascmd *m=&sascmds[cmd];
    char word[SASWORD];
    const char *state;

    if (!h->sysop && m->level > 2) {
        h->say(h->ctx,MSG_HUH,NULL);
        return(0);
    }
    if (!h->mayact && m->level > 1) {
        h->say(h->ctx,MSG_NOACCESS,NULL);
        return(0);
    }
    state=cannot(h->c);
    if (state != NULL && m->level > 0) {
        h->say(h->ctx,MSG_CANNOT,state);
        return(0);
    }
    if (!sasdirpeek(*p)) {
        *p=sasword(*p,word);        /* the command word itself          */
    }
    if (!h->run(h->ctx,cmd,p)) {
        h->say(h->ctx,MSG_HUH,NULL);
        return(0);
    }
    if (m->after != 0) {
        h->after(h->ctx,m->after);
    }
    return(1);
}

static const char *
slash(                              /* after a "/" word, or NULL        */
const char *p)
{
    char word[SASWORD];

    for (p=sasblank(p) ; *p != '\0' ; p=sasword(p,word)) {
        sasword(p,word);
        if (sassame(word,"/")) {
            return(p+1);
        }
    }
    return(NULL);
}

int                                 /* 1 = the line was a command       */
sascommand(
const struct sascmdhost *h,
const char *line)
{
    const char *p=line, *q;
    int cmd, second, cost=0, n=1;

    cmd=sascmdfind(p);
    if (cmd >= 0) {
        cost=sascmds[cmd].cost;
        if (sasnextcmd(&p) && (second=sascmdfind(p)) >= 0) {
            cost+=sascmds[second].cost;
            n=2;
        }
    }
    if (n > 1 && cost > MAXCOST) {
        h->say(h->ctx,MSG_HUH,NULL);
        return(0);
    }
    q=slash(line);
    if (q != NULL) {
        h->directed(h->ctx,q);
    }
    p=sasblank(line);
    if (*p == '\0' || *p == '/') {
        return(1);
    }
    cmd=sascmdfind(p);
    if (cmd < 0) {
        if (!h->other(h->ctx,p)) {
            h->say(h->ctx,MSG_HUH,NULL);
        }
        return(0);
    }
    if (!obey(h,cmd,&p)) {
        return(0);
    }
    if (h->stopped(h->ctx) || !sasnextcmd(&p)) {
        return(1);
    }
    cmd=sascmdfind(p);
    if (cmd < 0) {
        h->say(h->ctx,MSG_HUH,NULL);
        return(0);
    }
    return(obey(h,cmd,&p));
}

/*
 *  how a typed name is matched against a table name.
 *
 *  Table names mark their short forms: "black [bear]", "broad<sword>".
 *  A name is matched in full, then by its [..] part, then by its <..> part.
 */

void
sasclean(                           /* letters and single spaces, "#n"  */
const char *src,
char *dst,                          /* at least NAMBUF bytes            */
int *number)                        /* n of a trailing "#n", or NULL    */
{
    int len=0;

    while (*src == ' ') {
        src++;
    }
    while (len < NAMBUF-1 && (isalpha((unsigned char)*src) || *src == ' ')) {
        if (*src == ' ' && !isalpha((unsigned char)src[1])) {
            src++;
            continue;
        }
        dst[len++]=*src++;
    }
    dst[len]='\0';
    if (number != NULL) {
        *number=1;
        if (*src == '#' && isdigit((unsigned char)src[1])) {
            *number=atoi(src+1);
        }
    }
}

static void
shortform(                          /* text between the marks, or all   */
const char *name,
const char *marks,                  /* "[]" or "<>"                     */
const char *other,                  /* the pair to leave out            */
char *out)
{
    const char *p;
    int len=0;

    p=strchr(name,marks[0]);
    p=(p == NULL) ? name : p+1;
    for (; *p != '\0' && *p != marks[1] && len < NAMBUF-2 ; p++) {
        if (*p != other[0] && *p != other[1]) {
            out[len++]=*p;
        }
    }
    out[len]='\0';
}

static int
startswith(                         /* input begins with the word(s)    */
const char *input,
const char *word)
{
    unsigned char last, next;

    if (*word == '\0') {
        return(0);
    }
    for (; *word != '\0' ; word++, input++) {
        if (tolower((unsigned char)*word) != tolower((unsigned char)*input)) {
            return(0);
        }
    }
    last=(unsigned char)word[-1];
    next=(unsigned char)*input;
    return(!(isalpha(last) && isalpha(next))
        && !(isdigit(last) && isdigit(next)));
}

short sasit;                        /* the last thing named, 0 = none   */

int
saspronoun(                         /* does it start "it" or "them"?    */
const char *text)
{
    static const char *const word[2]={"it","them"};
    const char *s;
    int i, n;

    while (*text == ' ') {
        text++;
    }
    for (i=0 ; i < 2 ; i++) {
        for (s=text, n=0 ; word[i][n] != '\0' ; n++, s++) {
            if (tolower((unsigned char)*s) != word[i][n]) {
                break;
            }
        }
        if (word[i][n] == '\0' && !isalpha((unsigned char)*s)) {
            return(1);
        }
    }
    return(0);
}

const char *
sasmeant(                           /* the name behind "it" or "them"   */
const char *word,
int plural)
{
    static char plain[NAMBUF];
    const char *p;
    int n=0;

    if (sasit > 0 && sasit < NSASITEM && saspronoun(word)) {
        p=(plural ? sasitems[sasit].many : sasitems[sasit].one);
        for ( ; *p != '\0' && n < NAMBUF-2 ; p++) {
            if (strchr("<>[]",*p) == NULL) {
                plain[n++]=*p;
            }
        }
        plain[n]='\0';
        return(plain);
    }
    return(word);
}

int
sasnamehit(
const char *input,
const char *name)
{
    char form[NAMBUF];
    const char *p;
    int len=0;

    for (p=name ; *p != '\0' && len < NAMBUF-2 ; p++) {
        if (strchr("<>[]",*p) == NULL) {
            form[len++]=*p;
        }
    }
    form[len]='\0';
    if (startswith(input,form)) {
        return(1);
    }
    shortform(name,"[]","<>",form);
    if (startswith(input,form)) {
        return(1);
    }
    shortform(name,"<>","[]",form);
    return(startswith(input,form));
}

static int
prefix(                             /* form begins with what was typed  */
const char *typed,
const char *form)
{
    for (; *typed != '\0' ; typed++, form++) {
        if (tolower((unsigned char)*typed) != tolower((unsigned char)*form)) {
            return(0);
        }
    }
    return(1);
}

void
sasbarename(                        /* "long [sword]" to "sword"        */
const char *name,
char *out)                          /* at least NAMBUF bytes            */
{
    char plain[NAMBUF];
    const char *p, *q;
    int len=0;

    for (p=name ; *p != '\0' && len < NAMBUF-2 ; p++) {
        if (strchr("<>[]",*p) == NULL) {
            plain[len++]=*p;
        }
    }
    plain[len]='\0';
    shortform(name,"[]","<>",out);
    for (p=out, q=plain ; *p != '\0'
      && tolower((unsigned char)*p) == tolower((unsigned char)*q) ; p++, q++) {
    }
    if (*p == '\0' && *q == '\0') {  /* nothing marked: the other marks  */
        shortform(name,"<>","[]",out);
    }
}

int
sasabbrev(                          /* a command may cut a name short   */
const char *typed,
const char *name)
{
    char form[NAMBUF];
    const char *p;
    int len=0;

    for (p=name ; *p != '\0' && len < NAMBUF-2 ; p++) {
        if (strchr("<>[]",*p) == NULL) {
            form[len++]=*p;
        }
    }
    form[len]='\0';
    if (prefix(typed,form)) {
        return(1);
    }
    shortform(name,"[]","<>",form);
    if (prefix(typed,form)) {
        return(1);
    }
    shortform(name,"<>","[]",form);
    return(prefix(typed,form));
}

int
sascrtfind(                         /* creature number, 0 if unknown    */
const char *input)
{
    char word[NAMBUF];
    int i;

    sasclean(input,word,NULL);
    for (i=0 ; i < NCREATURE ; i++) {
        if (sasnamehit(word,sascreatures[i].one)
         || (sascreatures[i].many != NULL
          && sasnamehit(word,sascreatures[i].many))) {
            return(i+1);
        }
    }
    return(0);
}

/*
 *  who a blow or a shot is meant for, among those listed
 *  beside the map: by name or kind, "orc #2" for the second of them.
 */

#define MSG_NOSUCHONE 150
#define MSG_TOOFAR    207
#define MSG_NOSHOT    208

struct aim {                        /* what one line asks for           */
    char name[NAMBUF];
    short wanted;                   /* how many of them to count off    */
    short numbered;
};

static void
parse(                              /* "cave orc #2"                    */
const char *p,
struct aim *a)
{
    int n=0;

    while (*p == ' ') {
        p++;
    }
    while (isalpha((unsigned char)*p) || *p == ' ') {
        if (*p == ' ' && !isalpha((unsigned char)p[1])) {
            p++;
            continue;
        }
        if (n < NAMBUF-1) {
            a->name[n++]=*p;
        }
        p++;
    }
    a->name[n]='\0';
    a->wanted=1;
    a->numbered=0;
    if (*p == '#' && isdigit((unsigned char)p[1])) {
        a->wanted=(short)atol(p+1);
        a->numbered=1;
    }
}

static int
meant(                              /* does this line answer to it?     */
const struct sasaimer *m,
const struct sasseen *e,
const struct aim *a)
{
    const struct saschar *o=e->who;

    if (!isalpha((unsigned char)e->letter) || o->kind == m->self->kind
      || !sasmadeout(m->v,m->self,o)) {
        return(0);
    }
    return(sasabbrev(a->name,o->name)
      || (o->kind < 0 && sasabbrev(a->name,m->kindname(o))));
}

static const struct saschar *
counted(                            /* count through all that answer    */
const struct sasaimer *m,
const struct aim *a)
{
    short total=0;
    int i;

    for (i=0 ; i < NSEEN ; i++) {
        if (meant(m,&m->seen[i],a)) {
            total=(short)(total+m->seen[i].count);
            if (a->wanted <= total) {
                return(m->seen[i].who);
            }
        }
    }
    return(NULL);
}

static int
here(const struct saschar *c,const struct saschar *o)
{
    return(c->x == o->x && c->y == o->y && c->z == o->z);
}

static int
blocked(
const struct sasworld *w,
int x,
int y,
int z)
{
    return(w->cell(w->ctx,x,y,z) <= 0
      || (w->flags(w->ctx,x,y,z)&TF_OPAQUE));
}

/*
 *  As shipped: the other axis is counted one long, so a straight shot
 *  looks one square aside at its last step.
 */
static int                          /* 1 = nothing in the way           */
clearline(
const struct sasworld *w,
int x0,
int y0,
int x1,
int y1,
int z)
{
    int x=x0, y=y0, sx=(x1 < x0 ? -1 : 1), sy=(y1 < y0 ? -1 : 1);
    int nx=abs(x1-x0)+1, ny=abs(y1-y0)+1, err=0;

    if (x0 == x1 && y0 == y1) {
        return(1);
    }
    if (nx > ny) {
        while (x != x1) {
            x+=sx;
            err+=ny;
            if (err >= nx) {
                y+=sy;
                err-=nx;
            }
            if (blocked(w,x,y,z)) {
                return(0);
            }
        }
    }
    else {
        while (y != y1) {
            y+=sy;
            err+=nx;
            if (err >= ny) {
                x+=sx;
                err-=ny;
            }
            if (blocked(w,x,y,z)) {
                return(0);
            }
        }
    }
    return(1);
}

const struct saschar *              /* NULL = no one like that          */
sasinview(                          /* whoever answers, however far     */
const struct sasaimer *m,
const char *args)
{
    char words[NAMBUF];
    struct aim w;

    sascommandwords(args,words);
    parse(words,&w);
    return(counted(m,&w));
}

const struct saschar *              /* NULL: msg says why               */
sasaim(
const struct sasaimer *m,
const char *args,                   /* the rest of this command         */
int shot,                           /* 1 = from a distance              */
short *msg)
{
    const struct saschar *c=m->self, *o;
    char words[NAMBUF];
    struct aim a;
    int i;

    sascommandwords(args,words);
    parse(words,&a);
    *msg=0;
    if (shot) {
        if ((o=counted(m,&a)) == NULL) {
            *msg=MSG_NOSUCHONE;
        }
        else if (!clearline(m->v->world,c->x,c->y,o->x,o->y,c->z)) {
            *msg=MSG_NOSHOT;
            o=NULL;
        }
        return(o);
    }
    if (a.numbered) {
        if ((o=counted(m,&a)) != NULL && here(c,o)) {
            return(o);
        }
    }
    else {
        for (i=0 ; i < NSEEN ; i++) {
            if (meant(m,&m->seen[i],&a) && here(c,m->seen[i].who)) {
                return(m->seen[i].who);
            }
        }
    }
    *msg=(short)(counted(m,&a) != NULL ? MSG_TOOFAR : MSG_NOSUCHONE);
    return(NULL);
}

/*
 *  HELP: a topic, a command, a thing or a creature, in that
 *  order.  The answer is the message to show.
 */

#define MSG_NOHELP   558
#define MSG_HELP     569            /* HELP on its own                  */
#define NHELPITEM    135
#define NTOPIC        22

static const struct {
    const char *word;
    short msg;
} topics[NTOPIC]={
    {"appraise",570},{"buy",573},{"commands",576},{"death",588},
    {"experience",586},{"gold",589},{"health",590},{"hit points",592},
    {"lockers",593},{"magic",595},{"magic points",596},{"money",589},
    {"monsters",597},{"npcs",600},{"peddlers",602},{"prices",603},
    {"repeat",608},{"rounds",610},{"sell",612},{"shops",613},
    {"endurance",584},{"talking",619}
};

static int
typed(                              /* what was typed begins the word   */
const char *text,
const char *word)
{
    for ( ; *text != '\0' ; text++, word++) {
        if (tolower((unsigned char)*text) != tolower((unsigned char)*word)) {
            return(0);
        }
    }
    return(1);
}

static void
plain(                              /* a table name without its marks   */
const char *from,
char stop,
char *out)
{
    int len;

    for (len=0 ; *from != '\0' && *from != stop && len < NAMBUF-1 ; from++) {
        if (strchr("<>[]",*from) == NULL) {
            out[len++]=*from;
        }
    }
    out[len]='\0';
}

static int
named(                              /* "black bear", "bear", cut short  */
const char *text,
const char *name)                   /* NULL: has no plural              */
{
    static const char marks[2][3]={"<>","[]"};
    char form[NAMBUF];
    const char *from;
    int m;

    if (name == NULL) {
        return(0);
    }
    plain(name,'\0',form);
    if (typed(text,form)) {
        return(1);
    }
    for (m=0 ; m < 2 ; m++) {
        if ((from=strchr(name,marks[m][0])) != NULL) {
            plain(from+1,marks[m][1],form);
            if (typed(text,form)) {
                return(1);
            }
        }
    }
    return(0);
}

void
sascommandwords(                    /* the words of this command only,  */
const char *p,                      /* single spaced                    */
char *out)                          /* at least NAMBUF bytes            */
{
    char word[SASWORD];
    const char *end=p;
    int len=0;

    while (!sascmdend(end)) {
        end=sasword(end,word);
    }
    while (p < end && *p == ' ') {
        p++;
    }
    for ( ; p < end && *p != '\0' && len < NAMBUF-1 ; p++) {
        if (*p == ' ' && (p[1] == ' ' || p[1] == '\0' || p+1 == end)) {
            continue;
        }
        out[len++]=*p;
    }
    out[len]='\0';
}

static int
item(                               /* the first thing so called, or 0  */
const char *text)
{
    char one[NAMBUF], many[NAMBUF];
    const char *a=text, *b=text;
    int i;

    if (sasit > 0 && sasit < NSASITEM && saspronoun(text)) {
        plain(sasitems[sasit].one,'\0',one);
        plain(sasitems[sasit].many,'\0',many);
        a=one;
        b=many;
    }
    for (i=1 ; i < NHELPITEM ; i++) {
        if (named(a,sasitems[i].one) || named(b,sasitems[i].many)) {
            return(i);
        }
    }
    return(0);
}

int
sashelp(
const char *args)
{
    char word[NAMBUF];
    int i;

    if (sascmdend(args)) {
        return(MSG_HELP);
    }
    while (*args == ' ') {
        args++;
    }
    for (i=0 ; i < NTOPIC ; i++) {
        if (typed(args,topics[i].word)) {
            return(topics[i].msg);
        }
    }
    for (i=0 ; i < NSASCMD ; i++) {
        if (typed(args,sascmds[i].word)) {
            return(sascmds[i].help > 0 ? sascmds[i].help : MSG_NOHELP);
        }
    }
    /*
     *  Nothing gives a thing or a creature a help message of its own, so
     *  naming one only settles what "it" means.
     */
    sascommandwords(args,word);
    if ((i=item(word)) > 0) {
        sasit=(short)i;
    }
    return(MSG_NOHELP);
}
