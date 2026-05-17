using YYSTYPE = union
{
  bool bval;
  INTERP_TYPE tval;
  char* sval;
  uint32_t vindex;
  int32_t ival;
  VAR_INIT sInit;
  ARRAY_INDEXES* arrayIndex;
};
#define BOOLEAN	257
#define INTEGER	258
#define IDENT	259
#define QTEXT	260
#define TYPE	261
#define VAR	262
#define ARRAY	263
#define SCRIPT	264
#define STORE	265
#define RUN	266
extern YYSTYPE scrv_lval;
