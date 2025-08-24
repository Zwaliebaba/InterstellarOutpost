using YYSTYPE = union
{
  STRING* sval;
};
#undef TEXT
#define TEXT	257
#define QTEXT	258
extern YYSTYPE strres_lval;
