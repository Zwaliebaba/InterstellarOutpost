#include "pch.h"
#include "Interp.h"
#include "CodePrint.h"
#include "Script.h"
#include "Stack.h"

// the maximum number of instructions to execute before assuming
// an infinite loop
#define INTERP_MAXINSTRUCTIONS		100000

/* The size of each opcode */
int32_t aOpSize[] = {
  2,	// OP_PUSH | type, value
  2,	// OP_PUSHREF | type, value
  1,	// OP_POP

  1,	// OP_PUSHGLOBAL | var_num
  1,	// OP_POPGLOBAL | var_num

  1,	// OP_PUSHARRAYGLOBAL | array_dimensions | array_base
  1,	// OP_POPARRAYGLOBAL | array_dimensions | array_base

  2,	// OP_CALL, func_pointer
  2,  // OP_VARCALL, func_pointer

  1,	// OP_JUMP | offset
  1,  // OP_JUMPTRUE | offset
  1,	// OP_JUMPFALSE | offset

  1,  // OP_BINARYOP | secondary op
  1,  // OP_UNARYOP | secondary op

  1,	// OP_EXIT
  1,  // OP_PAUSE
};

/* The type equivalence table */
static TYPE_EQUIV* asInterpTypeEquiv;

// whether the interpreter is running
static bool bInterpRunning = false;

/* Whether to output trace information */
bool interpTrace;

/* Print out trace info if tracing is turned on */
#define TRCPRINTF(x) \
	if (interpTrace) \
		DebugTrace x

#ifndef NOSCRIPT

#define TRCPRINTVAL(x) \
	if (interpTrace) \
		cpPrintVal(x)

#define TRCPRINTMATHSOP(x) \
	if (interpTrace) \
		cpPrintMathsOp(x)

#define TRCPRINTSTACKTOP() \
	if (interpTrace) \
		stackPrintTop()

#define TRCPRINTFUNC(x) \
	if (interpTrace) \
		cpPrintFunc(x)

#define TRCPRINTVARFUNC(x, data) \
	if (interpTrace) \
		cpPrintVarFunc(x, data)

#else

#define TRCPRINTVAL(x) 
#define TRCPRINTMATHSOP(x) 
#define TRCPRINTSTACKTOP() 
#define TRCPRINTFUNC(x)
#define TRCPRINTVARFUNC(x,data)

#endif

// TRUE if the interpreter is currently running
bool interpProcessorActive(void) { return bInterpRunning; }

/* Find the value store for a global variable */
__inline INTERP_VAL* interpGetVarData(VAL_CHUNK* psGlobals, uint32_t index)
{
  VAL_CHUNK* psChunk = psGlobals;
  while (index >= CONTEXT_VALS)
  {
    index -= CONTEXT_VALS;
    psChunk = psChunk->psNext;
  }

  return psChunk->asVals + index;
}

// get the array data for an array operation
bool interpGetArrayVarData(uint32_t** pip, VAL_CHUNK* psGlobals, SCRIPT_CODE* psProg, INTERP_VAL** ppsVal)
{
  int32_t i, vals[VAR_MAX_DIMENSIONS];
  int32_t val;//, elementDWords;
  uint32_t* ip = *pip;

  // get the base index of the array
  uint32_t base = (*ip) & ARRAY_BASE_MASK;

  // get the number of dimensions
  int32_t dimensions = ((*ip) & ARRAY_DIMENSION_MASK) >> ARRAY_DIMENSION_SHIFT;

  if (base >= psProg->numArrays)
  {
    Fatal("interpGetArrayVarData: array base index out of range");
    return false;
  }
  if (dimensions != psProg->psArrayInfo[base].dimensions)
  {
    Fatal("interpGetArrayVarData: dimensions do not match");
    return false;
  }

  // get the number of elements for each dimension
  uint8_t* elements = psProg->psArrayInfo[base].elements;
  /*	pElem = (uint8_t *) (ip + 1);
    for(i=0; i<dimensions; i+=1)
    {
      elements[i] = *pElem;
  
      pElem += 1;
    }*/

  // calculate the index of the array element
  int32_t size = 1;
  uint32_t index = 0;
  for (i = dimensions - 1; i >= 0; i -= 1)
  {
    if (!stackPopParams(1, VAL_INT, &val))
      return false;

    if ((val < 0) || (val >= elements[i]))
    {
      Fatal("interpGetArrayVarData: Array index for dimension %d out of range", i);
      return false;
    }

    index += val * size;
    size *= psProg->psArrayInfo[base].elements[i];
    vals[i] = val;
  }

  // print out the debug trace
  if (interpTrace)
  {
    DebugTrace("{}->", base);
    for (i = 0; i < dimensions; i += 1)
      DebugTrace("[{}/{}]", vals[i], elements[i]);
    DebugTrace("({}) ", index);
  }

  // check the index is valid
  if (index > psProg->arraySize)
  {
    Fatal("interpGetArrayVarData: Array indexes out of variable space");
    return false;
  }

  // get the variable data
  *ppsVal = interpGetVarData(psGlobals, psProg->psArrayInfo[base].base + index);

  // calculate the number of DWORDs needed to store the number of elements for each dimension of the array
  //	elementDWords = (dimensions - 1)/4 + 1;

  // update the insrtuction pointer
  *pip += 1;// + elementDWords;

  return true;
}

// Initialize the interpreter
bool interpInitialize(void)
{
  asInterpTypeEquiv = nullptr;

  return true;
}

/* Run a compiled script */
bool interpRunScript(SCRIPT_CONTEXT* psContext, INTERP_RUNTYPE runType, uint32_t index, uint32_t offset)
{
  uint32_t* ip, data;
  INTERP_VAL sVal,* psVar;
  uint32_t* pCodeStart,* pCodeEnd,* pCodeBase;
  SCRIPT_FUNC scriptFunc;
  SCRIPT_VARFUNC scriptVarFunc;

  SCRIPT_CODE* psProg = psContext->psCode;
  
  if (bInterpRunning)
  {
    Fatal("interpRunScript: interpreter already running" "                 - callback being called from within a script function?");
  }

  // note that the interpreter is running to stop recursive script calls
  bInterpRunning = true;

  // Reset the stack in case another script messed up
  stackReset();

  // Turn off tracing initially
  interpTrace = false;

  /* Get the global variables */
  uint32_t numGlobals = psProg->numGlobals;
  VAL_CHUNK* psGlobals = psContext->psGlobals;

  // Find the code range
  switch (runType)
  {
    case IRT_TRIGGER:
      if (index > psProg->numTriggers)
      {
        Fatal("interpRunScript: trigger index out of range");
      }
      pCodeBase = psProg->pCode + psProg->pTriggerTab[index];
      pCodeStart = pCodeBase;
      pCodeEnd = psProg->pCode + psProg->pTriggerTab[index + 1];
      break;
    case IRT_EVENT:
      if (index > psProg->numEvents)
      {
        Fatal("interpRunScript: trigger index out of range");
      }
      pCodeBase = psProg->pCode + psProg->pEventTab[index];
      pCodeStart = pCodeBase + offset;
      pCodeEnd = psProg->pCode + psProg->pEventTab[index + 1];
      break;
    default: Fatal("interpRunScript: unknown run type");
      return false;
  }

  // Get the first opcode
  ip = pCodeStart;
  uint32_t opcode = (*ip) >> OPCODE_SHIFT;
  int32_t instructionCount = 0;

  // Run the code
  while (ip < pCodeEnd)// && opcode != OP_EXIT)
  {
    if (instructionCount > INTERP_MAXINSTRUCTIONS)
    {
      Fatal("interpRunScript: max instruction count exceeded - infinite loop ?");
    }
    instructionCount += 1;

    TRCPRINTF(("%-6d  ", ip - psProg->pCode));
    opcode = (*ip) >> OPCODE_SHIFT;
    data = (*ip) & OPCODE_DATAMASK;
    switch (opcode)
    {
      case OP_PUSH:
        // The type of the value is stored in with the opcode
        sVal.type = static_cast<INTERP_TYPE>((*ip) & OPCODE_DATAMASK);
      // Copy the data as a DWORD
        sVal.v.ival = static_cast<int32_t>(*(ip + 1));
        TRCPRINTF(("PUSH        "));
        TRCPRINTVAL(&sVal);
        TRCPRINTF(("\n"));
        if (!stackPush(&sVal))
          // Eeerk, out of memory
          goto exit_with_error;
        ip += aOpSize[opcode];
        break;
      case OP_PUSHREF:
        // The type of the variable is stored in with the opcode
        sVal.type = static_cast<INTERP_TYPE>((*ip) & OPCODE_DATAMASK);
      // store the pointer
        psVar = interpGetVarData(psGlobals, *(ip + 1));
        sVal.v.oval = &(psVar->v.ival);
        TRCPRINTF(("PUSHREF     "));
        TRCPRINTVAL(&sVal);
        TRCPRINTF(("\n"));
        if (!stackPush(&sVal))
          // Eeerk, out of memory
          goto exit_with_error;
        ip += aOpSize[opcode];
        break;
      case OP_POP: TRCPRINTF(("POP\n"));
        if (!stackPop(&sVal))
          goto exit_with_error;
        ip += aOpSize[opcode];
        break;
      case OP_BINARYOP: TRCPRINTMATHSOP(data);
        if (!stackBinaryOp(static_cast<OPCODE>(data)))
          goto exit_with_error;
        TRCPRINTSTACKTOP();
        TRCPRINTF(("\n"));
        ip += aOpSize[opcode];
        break;
      case OP_UNARYOP: TRCPRINTMATHSOP(data);
        if (!stackUnaryOp(static_cast<OPCODE>(data)))
          goto exit_with_error;
        TRCPRINTSTACKTOP();
        TRCPRINTF(("\n"));
        ip += aOpSize[opcode];
        break;
      case OP_PUSHGLOBAL: TRCPRINTF(("PUSHGLOBAL  %d\n", data));
        if (data >= numGlobals)
        {
          Fatal("interpRunScript: variable index out of range");
          goto exit_with_error;
        }
        if (!stackPush(interpGetVarData(psGlobals, data)))
          goto exit_with_error;
        ip += aOpSize[opcode];
        break;
      case OP_POPGLOBAL: TRCPRINTF(("POPGLOBAL   %d ", data));
        TRCPRINTSTACKTOP();
        TRCPRINTF(("\n"));
        if (data >= numGlobals)
        {
          Fatal("interpRunScript: variable index out of range");
          goto exit_with_error;
        }
        if (!stackPopType(interpGetVarData(psGlobals, data)))
          goto exit_with_error;
        ip += aOpSize[opcode];
        break;
      case OP_PUSHARRAYGLOBAL:
        TRCPRINTF(("PUSHARRAYGLOBAL  "));
        if (!interpGetArrayVarData(&ip, psGlobals, psProg, &psVar))
          goto exit_with_error;
        TRCPRINTF(("\n"));
        if (!stackPush(psVar))
          goto exit_with_error;
        break;
      case OP_POPARRAYGLOBAL:
        TRCPRINTF(("POPARRAYGLOBAL   "));
        if (!interpGetArrayVarData(&ip, psGlobals, psProg, &psVar))
          goto exit_with_error;
        TRCPRINTSTACKTOP();
        TRCPRINTF(("\n"));
        if (!stackPopType(psVar))
          goto exit_with_error;
        break;
      case OP_JUMPFALSE: TRCPRINTF(("JUMPFALSE   %d (%d)", static_cast<int16_t>(data), ip - psProg->pCode + static_cast<int16_t>(data)));
        if (!stackPop(&sVal))
          goto exit_with_error;
        if (!sVal.v.bval)
        {
          // Do the jump
          TRCPRINTF((" - done -\n"));
          ip += static_cast<int16_t>(data);
          if (ip < pCodeStart || ip > pCodeEnd)
          {
            Fatal("interpRunScript: jump out of range");
          }
        }
        else
        {
          TRCPRINTF(("\n"));
          ip += aOpSize[opcode];
        }
        break;
      case OP_JUMP: TRCPRINTF(("JUMP        %d (%d)\n", static_cast<int16_t>(data), ip - psProg->pCode + static_cast<int16_t>(data)));
      // Do the jump
        ip += static_cast<int16_t>(data);
        if (ip < pCodeStart || ip > pCodeEnd)
        {
          Fatal("interpRunScript: jump out of range");
        }
        break;
      case OP_CALL: TRCPRINTF(("CALL        "));
        TRCPRINTFUNC((SCRIPT_FUNC)(*(ip+1)));
        TRCPRINTF(("\n"));
        scriptFunc = (SCRIPT_FUNC)*(ip + 1);
        if (!scriptFunc())
          goto exit_with_error;
        ip += aOpSize[opcode];
        break;
      case OP_VARCALL: TRCPRINTF(("VARCALL     "));
        TRCPRINTVARFUNC((SCRIPT_VARFUNC)(*(ip+1)), data);
        TRCPRINTF(("(%d)\n", data));
        scriptVarFunc = (SCRIPT_VARFUNC)*(ip + 1);
        if (!scriptVarFunc(data))
          goto exit_with_error;
        ip += aOpSize[opcode];
        break;
      case OP_EXIT:
        // jump out of the code
        ip = pCodeEnd;
        break;
      case OP_PAUSE: TRCPRINTF(("PAUSE       %d\n", data));
        ASSERT_TEXT(stackEmpty(), "interpRunScript: OP_PAUSE without empty stack");
        ip += aOpSize[opcode];
      // tell the event system to reschedule this event
        if (!eventAddPauseTrigger(psContext, index, ip - pCodeBase, data))
          goto exit_with_error;
      // now jump out of the event
        ip = pCodeEnd;
        break;
      default: Fatal("interpRunScript: unknown opcode");
    }
  }
  TRCPRINTF(("%-6d  EXIT\n", ip - psProg->pCode));

  bInterpRunning = false;
  return true;

exit_with_error:
  // Deal with the script crashing or running out of memory
  TRCPRINTF(("*** ERROR EXIT ***\n"));
  bInterpRunning = false;
  return false;
}

/* Set the type equivalence table */
void scriptSetTypeEquiv(TYPE_EQUIV* psTypeTab)
{
#ifdef _DEBUG

  for (int32_t i = 0; psTypeTab[i].base != 0; i++)
    ASSERT_TEXT(psTypeTab[i].base >= VAL_USERTYPESTART, "scriptSetTypeEquiv: can only set type equivalence for user types");
#endif

  asInterpTypeEquiv = psTypeTab;
}

/* Check if two types are equivalent */
bool interpCheckEquiv(INTERP_TYPE to, INTERP_TYPE from)
{
  bool toRef = false, fromRef = false;

  // check for the VAL_REF flag
  if (to & VAL_REF)
  {
    toRef = true;
    to = static_cast<INTERP_TYPE>((int)to & ~VAL_REF);
  }
  if (from & VAL_REF)
  {
    fromRef = true;
    from = static_cast<INTERP_TYPE>((int)from & ~VAL_REF);
  }
  if (toRef != fromRef)
    return false;

  if (to == from)
    return true;
  if (asInterpTypeEquiv)
    for (int32_t i = 0; asInterpTypeEquiv[i].base != 0; i++)
      if (asInterpTypeEquiv[i].base == to)
        for (int32_t j = 0; j < asInterpTypeEquiv[i].numEquiv; j++)
          if (asInterpTypeEquiv[i].aEquivTypes[j] == from)
            return true;

  return false;
}

/* Instinct function to turn on tracing */
bool interpTraceOn(void)
{
  interpTrace = true;

  return true;
}

/* Instinct function to turn off tracing */
bool interpTraceOff(void)
{
  interpTrace = false;

  return true;
}
