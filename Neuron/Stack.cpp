#include "pch.h"
#include "Stack.h"
#include "CodePrint.h"
#include "Interp.h"
#include "Script.h"

/* number of values in each stack chunk */
#define INIT_SIZE		15
#define EXT_SIZE		2

/* store for a 'chunk' of the stack */
struct STACK_CHUNK
{
  INTERP_VAL* aVals;
  uint32_t size;

  STACK_CHUNK* psNext,* psPrev;
};

/* The first chunk of the stack */
static STACK_CHUNK* psStackBase = nullptr;

/* The current stack chunk */
static STACK_CHUNK* psCurrChunk = nullptr;

/* The current free entry on the current stack chunk */
static uint32_t currEntry = 0;

/* Check if the stack is empty */
bool stackEmpty(void) { return psCurrChunk == psStackBase && currEntry == 0; }

/* Allocate a new chunk for the stack */
static bool stackNewChunk(uint32_t size)
{
  /* see if a chunk has already been alocated */
  if (psCurrChunk->psNext != nullptr)
  {
    psCurrChunk = psCurrChunk->psNext;
    currEntry = 0;
  }
  else
  {
    /* Allocate a new chunk */
    psCurrChunk->psNext = static_cast<STACK_CHUNK*>(malloc(sizeof(STACK_CHUNK)));
    if (!psCurrChunk->psNext)
      return false;
    psCurrChunk->psNext->aVals = static_cast<INTERP_VAL*>(malloc(sizeof(INTERP_VAL) * size));
    if (!psCurrChunk->psNext->aVals)
    {
      free(psCurrChunk->psNext);
      return false;
    }

    psCurrChunk->psNext->size = size;
    psCurrChunk->psNext->psPrev = psCurrChunk;
    psCurrChunk->psNext->psNext = nullptr;
    psCurrChunk = psCurrChunk->psNext;
    currEntry = 0;
  }

  return true;
}

/* Push a value onto the stack */
bool stackPush(const INTERP_VAL* psVal)
{
  /* Store the value in the stack - psCurrChunk/currEntry always point to
     valid space */
  memcpy(&(psCurrChunk->aVals[currEntry]), psVal, sizeof(INTERP_VAL));

  /* Now update psCurrChunk and currEntry */
  currEntry++;
  if (currEntry == psCurrChunk->size)
    /* At the end of this chunk, need a new one */
    if (!stackNewChunk(EXT_SIZE))
      /* Out of memory */
      return false;

  return true;
}

/* Pop a value off the stack */
bool stackPop(INTERP_VAL* psVal)
{
  if ((psCurrChunk->psPrev == nullptr) && (currEntry == 0))
  {
    Fatal("stackPop: stack empty");
    return false;
  }

  /* move the stack pointer down one */
  if (currEntry == 0)
  {
    /* have to move onto the previous chunk. */
    psCurrChunk = psCurrChunk->psPrev;
    currEntry = psCurrChunk->size - 1;
  }
  else
    currEntry--;

  /* copy the value off the stack */
  memcpy(psVal, &(psCurrChunk->aVals[currEntry]), sizeof(INTERP_VAL));

  return true;
}

/* Pop a value off the stack, checking that the type matches what is passed in */
bool stackPopType(INTERP_VAL* psVal)
{
  INTERP_VAL* psTop;

  if ((psCurrChunk->psPrev == nullptr) && (currEntry == 0))
  {
    Fatal("stackPopType: stack empty");
    return false;
  }

  /* move the stack pointer down one */
  if (currEntry == 0)
  {
    /* have to move onto the previous chunk. */
    psCurrChunk = psCurrChunk->psPrev;
    currEntry = psCurrChunk->size - 1;
  }
  else
    currEntry--;

  psTop = psCurrChunk->aVals + currEntry;
  if (!interpCheckEquiv(psVal->type, psTop->type))
  {
    Fatal("stackPopType: type mismatch");
  }

  /* copy the value off the stack */
  psVal->v.ival = psTop->v.ival;

  return true;
}

/* Pop a number of values off the stack checking their types
 * This is used by instinct functions to get their parameters
 */
bool stackPopParams(int32_t numParams, ...)
{
  va_list args;
  int32_t i;
  INTERP_TYPE type;
  uint32_t* pData;
  INTERP_VAL* psVal;
  uint32_t index, params;
  STACK_CHUNK* psCurr;

  va_start(args, numParams);

  // Find the position of the first parameter, and set
  // the stack top to it
  if (static_cast<uint32_t>(numParams) <= currEntry)
  {
    // parameters are all on current chunk
    currEntry = currEntry - numParams;
    psCurr = psCurrChunk;
  }
  else
  {
    // Have to work down the previous chunks to find the first param
    params = numParams - currEntry;

    for (psCurr = psCurrChunk->psPrev; psCurr != nullptr; psCurr = psCurr->psPrev)
    {
      if (params <= psCurr->size)
      {
        // found the first param
        currEntry = psCurr->size - params;
        psCurrChunk = psCurr;
        break;
      }
      params -= psCurr->size;
    }
  }
  if (!psCurr)
  {
    Fatal("stackPopParams: not enough parameters on stack");
    return false;
  }

  // Get the values, checking their types
  index = currEntry;
  for (i = 0; i < numParams; i++)
  {
    type = va_arg(args, INTERP_TYPE);
    pData = va_arg(args, uint32_t *);

    psVal = psCurr->aVals + index;
    if (!interpCheckEquiv(type, psVal->type))
    {
      Fatal("stackPopParams: type mismatch");
      va_end(args);
      return false;
    }
    *pData = static_cast<uint32_t>(psVal->v.ival);

    index += 1;
    if (index >= psCurr->size)
    {
      psCurr = psCurr->psNext;
      index = 0;
    }
  }

  va_end(args);
  return true;
}

/* Push a value onto the stack without using a value structure */
bool stackPushResult(INTERP_TYPE type, int32_t data)
{
  // Store the value
  psCurrChunk->aVals[currEntry].type = type;
  psCurrChunk->aVals[currEntry].v.ival = data;

  // Now update psCurrChunk and currEntry
  currEntry++;
  if (currEntry == psCurrChunk->size)
    // At the end of this chunk, need a new one
    if (!stackNewChunk(EXT_SIZE))
      // Out of memory
      return false;

  return true;
}

/* Look at a value on the stack without removing it.
 * index is how far down the stack to look.
 * Index 0 is the top entry on the stack.
 */
bool stackPeek(INTERP_VAL* psVal, uint32_t index)
{
  STACK_CHUNK* psCurr;

  if (index < currEntry)
  {
    /* Looking at entry on current chunk */
    memcpy(psVal, &(psCurrChunk->aVals[currEntry - index - 1]), sizeof(INTERP_VAL));
    return true;
  }
  /* Have to work down the previous chunks to find the entry */
  index -= currEntry;

  for (psCurr = psCurrChunk->psPrev; psCurr != nullptr; psCurr = psCurr->psPrev)
  {
    if (index < psCurr->size)
    {
      /* found the entry */
      memcpy(psVal, &(psCurr->aVals[psCurr->size - 1 - index]), sizeof(INTERP_VAL));
      return true;
    }
    index -= psCurr->size;
  }

  /* If we got here the index is off the bottom of the stack */
  Fatal("stackPeek: index too large");
  return false;
}

/* Print the top value on the stack */
void stackPrintTop(void)
{
#ifndef NOSCRIPT
  INTERP_VAL sVal;
  if (stackPeek(&sVal, 0))
    cpPrintVal(&sVal);
  else
    DebugTrace("STACK EMPTY");
#endif
}

/* Do binary operations on the top of the stack
 * This effectively pops two values and pushes the result
 */
bool stackBinaryOp(OPCODE opcode)
{
  STACK_CHUNK* psChunk;
  INTERP_VAL* psV1,* psV2;

  // Get the parameters
  if (psCurrChunk->psPrev == nullptr && currEntry < 2)
  {
    Fatal("stackBinaryOp: not enough entries on stack");
    return false;
  }

  if (currEntry > 1)
  {
    psV1 = psCurrChunk->aVals + currEntry - 2;
    psV2 = psCurrChunk->aVals + currEntry - 1;
    currEntry -= 1;
  }
  else if (currEntry == 1)
  {
    // One value is on the previous chunk
    psChunk = psCurrChunk->psPrev;
    psV1 = psChunk->aVals + psChunk->size - 1;
    psV2 = psCurrChunk->aVals + currEntry - 1;
    currEntry -= 1;
  }
  else
  {
    // both on the previous chunk, pop to the previous chunk
    psCurrChunk = psCurrChunk->psPrev;
    currEntry = psCurrChunk->size - 1;
    psV1 = psCurrChunk->aVals + psCurrChunk->size - 2;
    psV2 = psCurrChunk->aVals + psCurrChunk->size - 1;
  }

  if (!interpCheckEquiv(psV1->type, psV2->type))
  {
    Fatal("stackBinaryOp: type mismatch");
    return false;
  }

  // do the operation
  switch (opcode)
  {
    case OP_ADD:
      psV1->v.ival = psV1->v.ival + psV2->v.ival;
      break;
    case OP_SUB:
      psV1->v.ival = psV1->v.ival - psV2->v.ival;
      break;
    case OP_MUL:
      psV1->v.ival = psV1->v.ival * psV2->v.ival;
      break;
    case OP_DIV:
      psV1->v.ival = psV1->v.ival / psV2->v.ival;
      break;
    case OP_AND:
      psV1->v.bval = psV1->v.bval && psV2->v.bval;
      break;
    case OP_OR:
      psV1->v.bval = psV1->v.bval || psV2->v.bval;
      break;
    case OP_EQUAL:
      psV1->type = VAL_BOOL;
      psV1->v.ival = psV1->v.ival == psV2->v.ival;
      break;
    case OP_NOTEQUAL:
      psV1->type = VAL_BOOL;
      psV1->v.ival = psV1->v.ival != psV2->v.ival;
      break;
    case OP_GREATEREQUAL:
      psV1->type = VAL_BOOL;
      psV1->v.bval = psV1->v.ival >= psV2->v.ival;
      break;
    case OP_LESSEQUAL:
      psV1->type = VAL_BOOL;
      psV1->v.bval = psV1->v.ival <= psV2->v.ival;
      break;
    case OP_GREATER:
      psV1->type = VAL_BOOL;
      psV1->v.bval = psV1->v.ival > psV2->v.ival;
      break;
    case OP_LESS:
      psV1->type = VAL_BOOL;
      psV1->v.bval = psV1->v.ival < psV2->v.ival;
      break;
    default: Fatal("stackBinaryOp: unknown opcode");
      return false;
      break;
  }

  return true;
}

/* Perform a unary operation on the top of the stack
 * This effectively pops a value and pushes the result
 */
bool stackUnaryOp(OPCODE opcode)
{
  STACK_CHUNK* psChunk;
  INTERP_VAL* psVal;

  // Get the value
  if (psCurrChunk->psPrev == nullptr && currEntry == 0)
  {
    Fatal("stackUnaryOp: not enough entries on stack");
    return false;
  }

  if (currEntry > 0)
    psVal = psCurrChunk->aVals + currEntry - 1;
  else
  {
    // Value is on the previous chunk
    psChunk = psCurrChunk->psPrev;
    psVal = psChunk->aVals + psChunk->size - 1;
  }

  // Do the operation
  switch (opcode)
  {
    case OP_NEG:
      switch (psVal->type)
      {
        case VAL_INT:
          psVal->v.ival = - psVal->v.ival;
          break;
        default: Fatal("stackUnaryOp: invalid type for negation");
          break;
      }
      break;
    case OP_NOT:
      switch (psVal->type)
      {
        case VAL_BOOL:
          psVal->v.bval = !psVal->v.bval;
          break;
        default: Fatal("stackUnaryOp: invalid type for NOT");
          break;
      }
      break;
    default: Fatal("stackUnaryOp: unknown opcode");
      break;
  }

  return true;
}

/* Initialize the stack */
bool stackInitialize(void)
{
  psStackBase = static_cast<STACK_CHUNK*>(malloc(sizeof(STACK_CHUNK)));
  if (psStackBase == nullptr)
  {
    Fatal("Out of memory");
    return false;
  }
  psStackBase->aVals = static_cast<INTERP_VAL*>(malloc(sizeof(INTERP_VAL) * INIT_SIZE));
  if (!psStackBase->aVals)
  {
    Fatal("Out of memory");
    return false;
  }

  psStackBase->size = INIT_SIZE;
  psStackBase->psPrev = nullptr;
  psStackBase->psNext = nullptr;
  psCurrChunk = psStackBase;

  return true;
}

/* Shutdown the stack */
void stackShutDown(void)
{
  STACK_CHUNK* psCurr,* psNext;

  if ((psCurrChunk != psStackBase) && (currEntry != 0))
    DebugTrace("stackShutDown: stack is not empty on shutdown");

  for (psCurr = psStackBase; psCurr != nullptr; psCurr = psNext)
  {
    psNext = psCurr->psNext;
    free(psCurr->aVals);
    free(psCurr);
  }
}

/* Reset the stack to an empty state */
void stackReset(void)
{
  ASSERT_TEXT( ((psCurrChunk == psStackBase) && (currEntry == 0)), "stackReset: stack is not empty");

  psCurrChunk = psStackBase;
  currEntry = 0;
}
