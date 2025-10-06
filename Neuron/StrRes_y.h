using YYSTYPE = union
{
  char* sval;
};
#undef TEXT
#define TEXT	257
#define QTEXT	258
extern YYSTYPE strres_lval;
