using YYSTYPE = union
{
  STRING* sval;
};
#define TEXT_TOKEN	257
#define QTEXT	258
#define DIRECTORY	259
#define FILETOKEN	260
extern YYSTYPE res_lval;
