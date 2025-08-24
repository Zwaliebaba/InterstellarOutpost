
/* A Bison parser, made by GNU Bison 2.4.1.  */

/* Skeleton interface for Bison's Yacc-like parsers in C
   
      Copyright (C) 1984, 1989, 1990, 2000, 2001, 2002, 2003, 2004, 2005, 2006
   Free Software Foundation, Inc.
   
   This program is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
   (at your option) any later version.
   
   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.
   
   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <http://www.gnu.org/licenses/>.  */

/* As a special exception, you may create a larger work that contains
   part or all of the Bison parser skeleton and distribute that work
   under terms of your choice, so long as that work isn't itself a
   parser generator using the skeleton or a modified version thereof
   as a parser skeleton.  Alternatively, if you modify or redistribute
   the parser skeleton itself, you may (at your option) remove this
   special exception, which will cause the skeleton and the resulting
   Bison output files to be licensed under the GNU General Public
   License without this special exception.
   
   This special exception was added by the Free Software Foundation in
   version 2.2 of Bison.  */


/* Tokens.  */
#ifndef YYTOKENTYPE
# define YYTOKENTYPE
   /* Put the tokens into the symbol table, so that GDB and other debuggers
      know about them.  */
   enum yytokentype {
     FUNCTION = 258,
     TRIGGER = 259,
     EVENT = 260,
     WAIT = 261,
     EVERY = 262,
     INACTIVE = 263,
     INITIALISE = 264,
     LINK = 265,
     REF = 266,
     WHILE = 267,
     IF = 268,
     ELSE = 269,
     EXIT = 270,
     PAUSE = 271,
     BOOLEQUAL = 272,
     NOTEQUAL = 273,
     GREATEQUAL = 274,
     LESSEQUAL = 275,
     GREATER = 276,
     LESS = 277,
     _AND = 278,
     _OR = 279,
     _NOT = 280,
     UMINUS = 281,
     _BOOLEAN = 282,
     INTEGER = 283,
     QTEXT = 284,
     TYPE = 285,
     STORAGE = 286,
     IDENT = 287,
     VAR = 288,
     BOOL_VAR = 289,
     NUM_VAR = 290,
     OBJ_VAR = 291,
     VAR_ARRAY = 292,
     BOOL_ARRAY = 293,
     NUM_ARRAY = 294,
     OBJ_ARRAY = 295,
     BOOL_OBJVAR = 296,
     NUM_OBJVAR = 297,
     USER_OBJVAR = 298,
     OBJ_OBJVAR = 299,
     BOOL_CONSTANT = 300,
     NUM_CONSTANT = 301,
     USER_CONSTANT = 302,
     OBJ_CONSTANT = 303,
     FUNC = 304,
     BOOL_FUNC = 305,
     NUM_FUNC = 306,
     USER_FUNC = 307,
     OBJ_FUNC = 308,
     TRIG_SYM = 309,
     EVENT_SYM = 310,
     CALLBACK_SYM = 311
   };
#endif



#if ! defined YYSTYPE && ! defined YYSTYPE_IS_DECLARED
typedef union YYSTYPE
{


	/* Types returned by the lexer */
	BOOL			bval;
	/*	float			fval; */
	SDWORD			ival;
	STRING			*sval;
	INTERP_TYPE		tval;
	STORAGE_TYPE	stype;
	VAR_SYMBOL		*vSymbol;
	CONST_SYMBOL	*cSymbol;
	FUNC_SYMBOL		*fSymbol;
	TRIGGER_SYMBOL	*tSymbol;
	EVENT_SYMBOL	*eSymbol;
	CALLBACK_SYMBOL	*cbSymbol;

	/* Types only returned by rules */
	CODE_BLOCK		*cblock;
	COND_BLOCK		*condBlock;
	OBJVAR_BLOCK	*objVarBlock;
	ARRAY_BLOCK		*arrayBlock;
	PARAM_BLOCK		*pblock;
	PARAM_DECL		*pdecl;
	TRIGGER_DECL	*tdecl;
	VAR_DECL		*vdecl;
	VAR_IDENT_DECL	*videcl;



} YYSTYPE;
# define YYSTYPE_IS_TRIVIAL 1
# define yystype YYSTYPE /* obsolescent; will be withdrawn */
# define YYSTYPE_IS_DECLARED 1
#endif

extern YYSTYPE scr_lval;


