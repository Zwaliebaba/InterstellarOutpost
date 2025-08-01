typedef union {
	STRING  *sval;
} YYSTYPE;

#undef TEXT

#define TEXT	257
#define QTEXT	258
#define DIRECTORY	259
#define FILETOKEN	260
extern YYSTYPE res_lval;
