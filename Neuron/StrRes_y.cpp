#include "pch.h"

/* yacc -v -D StrRes_y.h -p strres_ -o StrRes_y.c StrRes.y */
#ifdef YYTRACE
#define YYDEBUG 1
#else
#ifndef YYDEBUG
#define YYDEBUG 0
#endif
#endif
/*
 * Portable way of defining ANSI C prototypes
 */
#ifndef YY_ARGS
#ifdef __STDC__
#define YY_ARGS(x)	x
#else
#define YY_ARGS(x)	()
#endif
#endif

#ifdef YACC_WINDOWS

#include <windows.h>

/*
 * the following is the handle to the current
 * instance of a windows program. The user
 * program calling strres_parse must supply this!
 */

#ifdef STRICT
extern HINSTANCE hInst;	
#else
extern HANDLE hInst;	
#endif

#endif	/* YACC_WINDOWS */

#if YYDEBUG
typedef struct yyNamedType_tag {	/* Tokens */
	char	* name;		/* printable name */
	short	token;		/* token # */
	short	type;		/* token type */
} yyNamedType;
typedef struct yyTypedRules_tag {	/* Typed rule table */
	char	* name;		/* compressed rule string */
	short	type;		/* rule result type */
} yyTypedRules;

#endif

#include "LegacyDebug.h"
#include "StrResLY.h"

/* Turn off a couple of warnings that the yacc generated code gives */
#pragma warning ( disable : 4305 4102)

using YYSTYPE = union
{
  STRING* sval;
};
#define TEXT	257
#define QTEXT	258
extern int strres_char;
extern YYSTYPE strres_lval;
#if YYDEBUG
enum YY_Types { YY_t_NoneDefined, YY_t_sval
};
#endif
#if YYDEBUG
yyTypedRules yyRules[] = {
	{ "&00: %01 &00",  0},
	{ "%01: %02",  0},
	{ "%01: %01 %02",  0},
	{ "%02: &02 &03",  0},
{ "$accept",  0},{ "error",  0}
};
yyNamedType yyTokenTypes[] = {
	{ "$end",  0,  0},
	{ "error",  256,  0},
	{ "TEXT",  257,  1},
	{ "QTEXT",  258,  1}

};
#endif
static short yydef[] = {-1};
static short yyex[] = {0, 0, 65535, 1};
static short yyact[] = {65534, 257, 65532, 258, -1};
static short yypact[] = {1, 3, 1};
static short yygo[] = {65535, 65530, 65531, 0, -1};
static short yypgo[] = {0, 0, 0, 2, 0, 0, 0};
static short yyrlen[] = {0, 0, 0, 2, 1, 2, 2};
#define YYS0	2
#define YYDELTA	0
#define YYNPACT	3
#define YYNDEF	1

#define YYr4	0
#define YYr5	1
#define YYr6	2
#define YYr3	3
#define YYrACCEPT	YYr4
#define YYrERROR	YYr5
#define YYrLR2	YYr6
#if YYDEBUG
char * yysvar[] = {
	"$accept",
	"file",
	"line",
	0
};
short yyrmap[] = {

	   4,    5,    6,    3,    1,    2,    0
};
short yysmap[] = {

	   3,    1,    0,    4,    2,    5
};
int yyntoken = 4;
int yynvar = 3;
int yynstate = 6;
int yynrule = 7;
#endif

#if YYDEBUG
/*
 * Package up YACC context for tracing
 */
typedef struct yyTraceItems_tag {
	int	state, lookahead, errflag, done;
	int	rule, npop;
	short	* states;
	int	nstates;
	YYSTYPE * values;
	int	nvalues;
	short	* types;
} yyTraceItems;
#endif


/*
 * Copyright 1985, 1990 by Mortice Kern Systems Inc.  All rights reserved.
 * 
 * Automaton to interpret LALR(1) tables.
 *
 * Macros:
 *	yyclearin - clear the lookahead token.
 *	yyerrok - forgive a pending error
 *	YYERROR - simulate an error
 *	YYACCEPT - halt and return 0
 *	YYABORT - halt and return 1
 *	YYRETURN(value) - halt and return value.  You should use this
 *		instead of return(value).
 *	YYREAD - ensure strres_char contains a lookahead token by reading
 *		one if it does not.  See also YYSYNC.
 *	YYRECOVERING - 1 if syntax error detected and not recovered
 *		yet; otherwise, 0.
 *
 * Preprocessor flags:
 *	YYDEBUG - includes debug code if 1.  The parser will print
 *		 a travelogue of the parse if this is defined as 1
 *		 and strres_debug is non-zero.
 *		yacc -t sets YYDEBUG to 1, but not strres_debug.
 *	YYTRACE - turn on YYDEBUG, and undefine default trace functions
 *		so that the interactive functions in 'ytrack.c' will
 *		be used.
 *	YYSSIZE - size of state and value stacks (default 150).
 *	YYSTATIC - By default, the state stack is an automatic array.
 *		If this is defined, the stack will be static.
 *		In either case, the value stack is static.
 *	YYALLOC - Dynamically allocate both the state and value stacks
 *		by calling malloc() and free().
 *	YYDYNAMIC - Dynamically allocate (and reallocate, if necessary)
 *		both the state and value stacks by calling malloc(),
 *		realloc(), and free().
 *	YYSYNC - if defined, yacc guarantees to fetch a lookahead token
 *		before any action, even if it doesnt need it for a decision.
 *		If YYSYNC is defined, YYREAD will never be necessary unless
 *		the user explicitly sets strres_char = -1
 *
 * Copyright (c) 1983, by the University of Waterloo
 */
/*
 * Prototypes
 */

extern int strres_lex YY_ARGS((void));
extern void strres_error YY_ARGS((const char *, ...));

#if YYDEBUG

#include <stdlib.h>		/* common prototypes */
#include <string.h>

extern char *	yyValue YY_ARGS((YYSTYPE, int));	/* print strres_lval */
extern void yyShowState YY_ARGS((yyTraceItems *));
extern void yyShowReduce YY_ARGS((yyTraceItems *));
extern void yyShowGoto YY_ARGS((yyTraceItems *));
extern void yyShowShift YY_ARGS((yyTraceItems *));
extern void yyShowErrRecovery YY_ARGS((yyTraceItems *));
extern void yyShowErrDiscard YY_ARGS((yyTraceItems *));

extern void yyShowRead YY_ARGS((int));
#endif

/*
 * If YYDEBUG defined and strres_debug set,
 * tracing functions will be called at appropriate times in strres_parse()
 * Pass state of YACC parse, as filled into yyTraceItems yyx
 * If yyx.done is set by the tracing function, strres_parse() will terminate
 * with a return value of -1
 */
#define YY_TRACE(fn) { \
	yyx.state = yystate; yyx.lookahead = strres_char; yyx.errflag =yyerrflag; \
	yyx.states = yys+1; yyx.nstates = yyps-yys; \
	yyx.values = yyv+1; yyx.nvalues = yypv-yyv; \
	yyx.types = yytypev+1; yyx.done = 0; \
	yyx.rule = yyi; yyx.npop = yyj; \
	fn(&yyx); \
	if (yyx.done) YYRETURN(-1); }

#ifndef I18N
#define m_textmsg(id, str, cls)	(str)
#else /*I18N*/
#include <m_nls.h>
#endif/*I18N*/

#ifndef YYSSIZE
# define YYSSIZE	150
#endif

#ifdef YYDYNAMIC
#define YYALLOC
char *getenv();
int atoi();
int yysinc = -1; /* stack size increment, <0 = double, 0 = none, >0 = fixed */
#endif

#ifdef YYALLOC
int yyssize = YYSSIZE;
#endif

#define YYERROR		goto yyerrlabel
#define yyerrok		yyerrflag = 0
#if YYDEBUG
#define yyclearin	{ if (strres_debug) yyShowRead(-1); strres_char = -1; }
#else
#define yyclearin	strres_char = -1
#endif
#define YYACCEPT	YYRETURN(0)
#define YYABORT		YYRETURN(1)
#define YYRECOVERING()	(yyerrflag != 0)
#ifdef YYALLOC
#define YYRETURN(val)	{ retval = (val); goto yyReturn; }
#else
#define YYRETURN(val)	return(val);
#endif
#if YYDEBUG
/* The if..else makes this macro behave exactly like a statement */
# define YYREAD	if (strres_char < 0) {					\
			if ((strres_char = strres_lex()) < 0)	{		\
				if (strres_char == -2) YYABORT; \
				strres_char = 0;				\
			}	/* endif */			\
			if (strres_debug)					\
				yyShowRead(strres_char);			\
		} else
#else
# define YYREAD	if (strres_char < 0) {					\
			if ((strres_char = strres_lex()) < 0) {			\
				if (strres_char == -2) YYABORT; \
				strres_char = 0;				\
			}	/* endif */			\
		} else
#endif

#define YYERRCODE	256		/* value of `error' */
#define YYTOKEN_BASE	256
#define	YYQYYP	yyq[yyq-yyp]

/*
 * Simulate bitwise negation as if was done on a two's complement machine.
 * This makes the generated code portable to machines with different
 * representations of integers (ie. signed magnitude).
 */
#define	yyneg(s)	(-((s)+1))

static YYSTYPE yyval;				/* $ */
static YYSTYPE* yypvt;				/* $n */
YYSTYPE strres_lval;				/* strres_lex() sets this */

int strres_char;
static int yyerrflag;
static int yynerrs;

#if YYDEBUG
int strres_debug = 0;		/* debug if this flag is set */
extern char	*yysvar[];	/* table of non-terminals (aka 'variables') */
extern yyNamedType yyTokenTypes[];	/* table of terminals & their types */
extern short	yyrmap[], yysmap[];	/* map internal rule/states */
extern int	yynstate, yynvar, yyntoken, yynrule;

extern int	yyGetType YY_ARGS((int));	/* token type */
extern char	*yyptok YY_ARGS((int));	/* printable token string */
extern int	yyExpandName YY_ARGS((int, int, char *, int));
				  /* expand yyRules[] or yyStates[] */
static char *	yygetState YY_ARGS((int));

#define yyassert(condition, msg, arg) \
	if (!(condition)) { \
		printf(m_textmsg(2824, "\nyacc bug: ", "E")); \
		printf(msg, arg); \
		YYABORT; }
#else /* !YYDEBUG */
#define yyassert(condition, msg, arg)
#endif

/*
 * A simple error reporting routine
 */

void strres_error(const char* pMessage, ...)
{
  int line;
  char* pText;

  strresGetErrorData(&line, &pText);
  DBERROR(("RES file parse error:\n%s at line %d\nToken: %d, Text: '%s'\n", pMessage, line, strres_char, pText));
}

/*
 * we are not compiling a windows resource
 * based parser, so call strres_parse() the old
 * standard way.
 */

int strres_parse()
{
  register short* yyp;	/* for table lookup */
  register short* yyq;
  register short yyi;
  register short* yyps;		/* top of state stack */
  register short yystate;	/* current state */
  register YYSTYPE* yypv;		/* top of value stack */
  register int yyj;
	static short	yys[YYSSIZE + 1];
	static YYSTYPE	yyv[YYSSIZE + 1];

  yynerrs = 0;
  yyerrflag = 0;
  yyclearin;
  yyps = yys;
  yypv = yyv;
  *yyps = yystate = YYS0;		/* start state */

yyStack: yyassert((unsigned)yystate < yynstate, m_textmsg(587, "state %d\n", ""), yystate);
  if (++yyps > &yys[YYSSIZE])
  {
    strres_error(m_textmsg(4968, "Parser stack overflow", "E"));
    YYABORT;
  }
  *yyps = yystate;	/* stack current state */
  *++yypv = yyval;	/* ... and value */

  /*
   *	Look up next action in action table.
   */
yyEncore:
  if (yystate >= sizeof yypact / sizeof yypact[0]) 	/* simple state */
    yyi = yystate - YYDELTA;	/* reduce in any case */
  else
  {
    if (*(yyp = &yyact[yypact[yystate]]) >= 0)
    {
      /* Look for a shift on strres_char */
#ifndef YYSYNC
      YYREAD;
#endif
      yyq = yyp;
      yyi = strres_char;
      while (yyi < *yyp++);
      if (yyi == yyp[-1])
      {
        yystate = yyneg(YYQYYP);
#if YYDEBUG
				if (strres_debug) {
					yyruletype = yyGetType(strres_char);
					YY_TRACE(yyShowShift)
				}
#endif
        yyval = strres_lval;	/* stack what strres_lex() set */
        yyclearin;		/* clear token */
        if (yyerrflag)
          yyerrflag--;	/* successful shift */
        goto yyStack;
      }
    }

    /*
      *	Fell through - take default action
      */

#ifdef YACC_WINDOWS
		if (yystate >= Sizeof_yydef)
#else /* YACC_WINDOWS */
    if (yystate >= sizeof yydef / sizeof yydef[0])
#endif /* YACC_WINDOWS */
      goto yyError;
    if ((yyi = yydef[yystate]) < 0)
    { /* default == reduce? */
      /* Search exception table */
#ifdef YACC_WINDOWS
			yyassert((unsigned)yyneg(yyi) < Sizeof_yyex,
				m_textmsg(2825, "exception %d\n", "I num"), yystate);
#else /* YACC_WINDOWS */
      yyassert((unsigned)yyneg(yyi) < sizeof yyex/sizeof yyex[0], m_textmsg(2825, "exception %d\n", "I num"), yystate);
#endif /* YACC_WINDOWS */
      yyp = &yyex[yyneg(yyi)];
#ifndef YYSYNC
      YYREAD;
#endif
      while ((yyi = *yyp) >= 0 && yyi != strres_char)
        yyp += 2;
      yyi = yyp[1];
      yyassert(yyi >= 0, m_textmsg(2826, "Ex table not reduce %d\n", "I num"), yyi);
    }
  }

  yyassert((unsigned)yyi < yynrule, m_textmsg(2827, "reduce %d\n", "I num"), yyi);
  yyj = yyrlen[yyi];
#if YYDEBUG
	if (strres_debug)
		YY_TRACE(yyShowReduce)
	yytp -= yyj;
#endif
  yyps -= yyj;		/* pop stacks */
  yypvt = yypv;		/* save top */
  yypv -= yyj;
  yyval = yypv[1];	/* default action $ = $1 */
#if YYDEBUG
	yyruletype = yyRules[yyrmap[yyi]].type;
#endif

  switch (yyi)
  {		/* perform semantic action */

    case YYr3:
      {	/* line :  TEXT QTEXT */

        if (!strresStoreString(psCurrRes, yypvt[-1].sval, yypvt[0].sval)) { YYABORT; }
      }
      break;
    case YYrACCEPT: YYACCEPT;
    case YYrERROR:
      goto yyError;
  }

  /*
   *	Look up next state in goto table.
   */

  yyp = &yygo[yypgo[yyi]];
  yyq = yyp++;
  yyi = *yyps;
  while (yyi < *yyp++);

  yystate = yyneg(yyi == *--yyp? YYQYYP: *yyq);
#if YYDEBUG
	if (strres_debug)
		YY_TRACE(yyShowGoto)
#endif
  goto yyStack;

yyerrlabel: ;		/* come here from YYERROR	*/
  /*
  #pragma used yyerrlabel
   */
  yyerrflag = 1;
  if (yyi == YYrERROR)
  {
    yyps--;
    yypv--;
#if YYDEBUG
		yytp--;
#endif
  }

yyError: switch (yyerrflag)
  {
    case 0:		/* new error */
      yynerrs++;
      yyi = strres_char;
      strres_error(m_textmsg(4969, "Syntax error", "E"));
      if (yyi != strres_char)
      {
        /* user has changed the current token */
        /* try again */
        yyerrflag++;	/* avoid loops */
        goto yyEncore;
      }

    case 1:		/* partially recovered */
    case 2:
      yyerrflag = 3;	/* need 3 valid shifts to recover */

    /*
     *	Pop states, looking for a
     *	shift on `error'.
     */

      for (; yyps > yys; yyps--, yypv--
#if YYDEBUG
					, yytp--
#endif
      )
      {
#ifdef YACC_WINDOWS
			if (*yyps >= Sizeof_yypact)
#else /* YACC_WINDOWS */
        if (*yyps >= sizeof yypact / sizeof yypact[0])
#endif /* YACC_WINDOWS */
          continue;
        yyp = &yyact[yypact[*yyps]];
        yyq = yyp;
        do
        {
          if (YYERRCODE == *yyp)
          {
            yyp++;
            yystate = yyneg(YYQYYP);
            goto yyStack;
          }
        }
        while (*yyp++ > YYTOKEN_BASE);

        /* no shift in this state */
#if YYDEBUG
			if (strres_debug && yyps > yys+1)
				YY_TRACE(yyShowErrRecovery)
#endif
        /* pop stacks; try again */
      }
    /* no shift on error - abort */
      break;

    case 3:
      /*
       *	Erroneous token after
       *	an error - discard it.
       */

      if (strres_char == 0)  /* but not EOF */
        break;
#if YYDEBUG
		if (strres_debug)
			YY_TRACE(yyShowErrDiscard)
#endif
      yyclearin;
      goto yyEncore;	/* try again in same state */
  }
  YYABORT;
}
