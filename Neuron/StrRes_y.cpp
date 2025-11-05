#include "pch.h"

#pragma warning(disable: 4309 4838) 

/* yacc -v -D StrRes_y.h -p strres_ -o StrRes_y.c StrRes.y */
#define YYDEBUG 0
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



#include "LegacyDebug.h"
#include "StrResLY.h"

/* Turn off a couple of warnings that the yacc generated code gives */
#pragma warning ( disable : 4305 4102)

union YYSTYPE
{
  char* sval;
};
#undef TEXT
#define TEXT	257
#define QTEXT	258
extern int strres_char;
extern YYSTYPE strres_lval;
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


#define YYERROR		goto yyerrlabel
#define yyerrok		yyerrflag = 0
#define yyclearin	strres_char = -1
#define YYACCEPT	YYRETURN(0)
#define YYABORT		YYRETURN(1)
#define YYRECOVERING()	(yyerrflag != 0)
#define YYRETURN(val)	return(val);
# define YYREAD	if (strres_char < 0) {					\
			if ((strres_char = strres_lex()) < 0) {			\
				if (strres_char == -2) YYABORT; \
				strres_char = 0;				\
			}	/* endif */			\
		} else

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

#define yyassert(condition, msg, arg)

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
  short* yyp;	/* for table lookup */
  short* yyq;
  short yyi;
  short* yyps;		/* top of state stack */
  short yystate;	/* current state */
  YYSTYPE* yypv;		/* top of value stack */
  int yyj;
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

    if (yystate >= sizeof yydef / sizeof yydef[0])
      goto yyError;
    if ((yyi = yydef[yystate]) < 0)
    { /* default == reduce? */
      /* Search exception table */
      yyassert((unsigned)yyneg(yyi) < sizeof yyex/sizeof yyex[0], m_textmsg(2825, "exception %d\n", "I num"), yystate);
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
  yyps -= yyj;		/* pop stacks */
  yypvt = yypv;		/* save top */
  yypv -= yyj;
  yyval = yypv[1];	/* default action $ = $1 */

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
      )
      {
        if (*yyps >= sizeof yypact / sizeof yypact[0])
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
      yyclearin;
      goto yyEncore;	/* try again in same state */
  }
  YYABORT;
}
