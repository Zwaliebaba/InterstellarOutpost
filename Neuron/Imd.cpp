#include "pch.h"
#include "imd.h"
#include "ivisdef.h"
#include "bug.h"
#include "ivispatch.h"
#include "tex.h"

//*************************************************************************
//*** free IMD shape memory
//*
//* pre		shape successfully allocated
//*
//* params	shape = pointer to IMD shape
//*
//******

void iV_IMDRelease(iIMDShape* s)
{
  while (s)
  {
    iIMDShape* next = s->next;

    if (!(s->flags & (iV_IMD_BINARY | iV_IMD_XEFFECT)))
    {
      free(s->points);
      free(s->connectors);
    }

    free(s);
    s = next;
  }
}
