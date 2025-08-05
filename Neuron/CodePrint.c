#include "pch.h"

#ifndef NOSCRIPT
/*
 * CodePrint.c
 *
 * Routines for displaying compiled scripts
 */

#include "CodePrint.h"

#include "Interp.h"
#include "Parse.h"
#include "Script.h"

/* Display a value type */
void cpPrintType(INTERP_TYPE type)
{
  BOOL ref = FALSE;

  if (type & VAL_REF)
  {
    ref = TRUE;
    type = type & ~VAL_REF;
  }

  switch (type)
  {
    case VAL_BOOL:
      DebugTrace("BOOL");
      break;
    case VAL_INT:
      DebugTrace("INT");
      break;
    /*	case VAL_FLOAT:
        DebugTrace("FLOAT");
        break;*/
    case VAL_STRING:
      DebugTrace("STRING");
      break;
    case VAL_TRIGGER:
      DebugTrace("TRIGGER");
      break;
    case VAL_EVENT:
      DebugTrace("EVENT");
      break;
    case VAL_VOID:
      DebugTrace("VOID");
      break;
    default:
      // See if it is a user defined type
      if (asScrTypeTab)
      {
        for (UDWORD i = 0; asScrTypeTab[i].typeID != 0; i++)
        {
          if (asScrTypeTab[i].typeID == type)
          {
            DebugTrace("%s", asScrTypeTab[i].pIdent);
            return;
          }
        }
      }
      Fatal("cpPrintType: Unknown type");
      break;
  }

  if (ref)
    DebugTrace(" REF");
}

/* Display a value  */
void cpPrintVal(const INTERP_VAL* psVal)
{
  if (psVal->type & VAL_REF)
  {
    DebugTrace("type: ");
    cpPrintType(psVal->type);
    DebugTrace(" value: %x", psVal->v.ival);
    return;
  }

  switch (psVal->type)
  {
    case VAL_BOOL:
      DebugTrace("type: BOOL    value: %s", psVal->v.bval ? "true" : "false");
      break;
    case VAL_INT:
      DebugTrace("type: INT     value: %d", psVal->v.ival);
      break;
    /*	case VAL_FLOAT:
        DebugTrace("type: FLOAT   value: %f", psVal->v.fval ));
        break;*/
    case VAL_STRING:
      DebugTrace("type: STRING  value: %s", psVal->v.sval);
      break;
    case VAL_TRIGGER:
      DebugTrace("type: TRIGGER value: %d", psVal->v.ival);
      break;
    case VAL_EVENT:
      DebugTrace("type: EVENT   value: %d", psVal->v.ival);
      break;
    default:
      // See if it is a user defined type
      if (asScrTypeTab)
      {
        for (UDWORD i = 0; asScrTypeTab[i].typeID != 0; i++)
        {
          if (asScrTypeTab[i].typeID == psVal->type)
          {
            DebugTrace("type: %s value: %x", asScrTypeTab[i].pIdent, psVal->v.ival);
            return;
          }
        }
      }
      Fatal("cpPrintVal: Unknown value type");
      break;
  }
}

/* Display a value from a program that has been packed with an opcode */
void cpPrintPackedVal(const UDWORD* ip)
{
  INTERP_TYPE type = (*ip) & OPCODE_DATAMASK;
  UDWORD data = *(ip + 1);

  if (type & VAL_REF)
  {
    DebugTrace("type: ");
    cpPrintType(type);
    DebugTrace(" value: %x", data);
    return;
  }

  switch (type)
  {
    case VAL_BOOL:
      DebugTrace("BOOL   : %s", ((BOOL)data) ? "true" : "false");
      break;
    case VAL_INT:
      DebugTrace("INT     : %d", (SDWORD)data);
      break;
    /*	case VAL_FLOAT:
        DebugTrace("FLOAT   : %f", (float)data ));
        break;*/
    case VAL_STRING:
      DebugTrace("STRING  : %s", (STRING*)data);
      break;
    case VAL_TRIGGER:
      DebugTrace("TRIGGER : %d", (SDWORD)data);
      break;
    case VAL_EVENT:
      DebugTrace("EVENT   : %d", (SDWORD)data);
      break;
    default:
      // See if it is a user defined type
      if (asScrTypeTab)
      {
        for (UDWORD i = 0; asScrTypeTab[i].typeID != 0; i++)
        {
          if (asScrTypeTab[i].typeID == type)
          {
            DebugTrace("type: %s value: %x", asScrTypeTab[i].pIdent, data);
            return;
          }
        }
      }
      Fatal("cpPrintVal: Unknown value type");
      break;
  }
}

/* Display a maths operator */
void cpPrintMathsOp(const UDWORD opcode)
{
  switch (opcode)
  {
    case OP_ADD:
      DebugTrace("ADD         ");
      break;
    case OP_SUB:
      DebugTrace("SUB         ");
      break;
    case OP_MUL:
      DebugTrace("MUL         ");
      break;
    case OP_DIV:
      DebugTrace("DIV         ");
      break;
    case OP_NEG:
      DebugTrace("NEG         ");
      break;
    case OP_AND:
      DebugTrace("AND         ");
      break;
    case OP_OR:
      DebugTrace("OR          ");
      break;
    case OP_NOT:
      DebugTrace("NOT         ");
      break;
    case OP_EQUAL:
      DebugTrace("EQUAL       ");
      break;
    case OP_NOTEQUAL:
      DebugTrace("NOT_EQUAL   ");
      break;
    case OP_GREATEREQUAL:
      DebugTrace("GRT_EQUAL   ");
      break;
    case OP_LESSEQUAL:
      DebugTrace("LESS_EQUAL  ");
      break;
    case OP_GREATER:
      DebugTrace("GREATER     ");
      break;
    case OP_LESS:
      DebugTrace("LESS        ");
      break;
    default:
      Fatal("cpPrintMathsOp: unknown operator");
      break;
  }
}

/* Print a function name */
void cpPrintFunc(const SCRIPT_FUNC pFunc)
{
  SDWORD i;

  // Search the instinct functions
  if (asScrInstinctTab)
  {
    for (i = 0; asScrInstinctTab[i].pFunc != NULL; i++)
    {
      if (asScrInstinctTab[i].pFunc == pFunc)
      {
        DebugTrace("%s", asScrInstinctTab[i].pIdent);
        return;
      }
    }
  }

  // Search the callback functions
  if (asScrCallbackTab)
  {
    for (i = 0; asScrCallbackTab[i].type != 0; i++)
    {
      if (asScrCallbackTab[i].pFunc == pFunc)
      {
        DebugTrace("%s", asScrCallbackTab[i].pIdent);
        return;
      }
    }
  }
}

/* Print a variable access function name */
void cpPrintVarFunc(const SCRIPT_VARFUNC pFunc, const UDWORD index)
{
  SDWORD i;

  // Search the external variable functions
  if (asScrExternalTab)
  {
    for (i = 0; asScrExternalTab[i].pIdent != NULL; i++)
    {
      if (asScrExternalTab[i].set == pFunc && asScrExternalTab[i].index == index)
      {
        DebugTrace("%s (set)", asScrExternalTab[i].pIdent);
        return;
      }
      if (asScrExternalTab[i].get == pFunc && asScrExternalTab[i].index == index)
      {
        DebugTrace("%s (get)", asScrExternalTab[i].pIdent);
        return;
      }
    }
  }

  // Search the object functions
  if (asScrObjectVarTab)
  {
    for (i = 0; asScrObjectVarTab[i].pIdent != NULL; i++)
    {
      if (asScrObjectVarTab[i].set == pFunc && asScrObjectVarTab[i].index == index)
      {
        DebugTrace("%s (set)", asScrObjectVarTab[i].pIdent);
        return;
      }
      if (asScrObjectVarTab[i].get == pFunc && asScrObjectVarTab[i].index == index)
      {
        DebugTrace("%s (get)", asScrObjectVarTab[i].pIdent);
        return;
      }
    }
  }
}

/* Print the array information */
void cpPrintArrayInfo(UDWORD** pip, const SCRIPT_CODE* psProg)
{
  //, elements[VAR_MAX_DIMENSIONS];
  //	SDWORD		elementDWords;
  //	UBYTE		*pElem;
  UDWORD* ip = *pip;

  // get the base index of the array
  UDWORD base = (*ip) & ARRAY_BASE_MASK;

  // get the number of dimensions
  SDWORD dimensions = ((*ip) & ARRAY_DIMENSION_MASK) >> ARRAY_DIMENSION_SHIFT;

  // get the number of elements for each dimension
  /*	pElem = (UBYTE *) (ip + 1);
    for(i=0; i<dimensions; i+=1)
    {
      elements[i] = *pElem;
  
      pElem += 1;
    }*/

  DebugTrace("%d->", base);
  for (SDWORD i = 0; i < psProg->psArrayInfo[base].dimensions; i += 1)
    DebugTrace("[%d]", psProg->psArrayInfo[base].elements[i]);
  // calculate the number of DWORDs needed to store the number of elements for each dimension of the array
  //	elementDWords = (dimensions - 1)/4 + 1;

  // update the insrtuction pointer
  *pip += 1;// + elementDWords;
}

/* Display the contents of a program in readable form */
void cpPrintProgram(SCRIPT_CODE* psProg)
{
  UDWORD *ip, *end;
  OPCODE opcode;
  UDWORD data, i, dim;
  SCRIPT_DEBUG* psCurrDebug = NULL;
  BOOL debugInfo, triggerCode;
  UDWORD jumpOffset;
  VAR_DEBUG* psCurrVar;
  ARRAY_DATA* psCurrArray;
  ARRAY_DEBUG* psCurrArrayDebug;

  ASSERT_TEXT(PTRVALID(psProg, sizeof(SCRIPT_CODE)), "cpPrintProgram: Invalid program pointer");

  debugInfo = psProg->psDebug != NULL;

  if (debugInfo)
  {
    // Print out the global variables
    if (psProg->numGlobals > 0)
    {
      DebugTrace("index  storage  type variable name\n");
      psCurrVar = psProg->psVarDebug;
      for (i = 0; i < psProg->numGlobals; i++)
      {
        DebugTrace("%-6d %s  %-4d %s\n", psCurrVar - psProg->psVarDebug, psCurrVar->storage == ST_PUBLIC ? "Public " : "Private",
                   psProg->pGlobals[i], psCurrVar->pIdent);
        psCurrVar++;
      }
    }

    if (psProg->numArrays > 0)
    {
      DebugTrace("\narrays\n");
      psCurrArray = psProg->psArrayInfo;
      psCurrArrayDebug = psProg->psArrayDebug;
      for (i = 0; i < psProg->numArrays; i++)
      {
        DebugTrace("%-6d %s  %-4d %s", i, psCurrArrayDebug->storage == ST_PUBLIC ? "Public " : "Private", psCurrArray->type,
                   psCurrArrayDebug->pIdent);
        for (dim = 0; dim < psCurrArray->dimensions; dim += 1)
          DebugTrace("[%d]", psCurrArray->elements[dim]);
        DebugTrace("\n");
        psCurrArray++;
        psCurrArrayDebug++;
      }
    }

    DebugTrace("\nindex  line   offset\n");
    psCurrDebug = psProg->psDebug;
  }
  else
    DebugTrace("index         offset\n");

  // Find the first trigger with code
  for (jumpOffset = 0; jumpOffset < psProg->numTriggers; jumpOffset++)
  {
    if (psProg->psTriggerData[jumpOffset].type == TR_CODE)
      break;
  }

  ip = psProg->pCode;
  triggerCode = psProg->numTriggers > 0 ? TRUE : FALSE;
  end = (UDWORD*)(((UBYTE*)ip) + psProg->size);
  opcode = (*ip) >> OPCODE_SHIFT;
  data = (*ip) & OPCODE_DATAMASK;
  while (ip < end)
  {
    // display a label if there is one
    if (debugInfo)
    {
      if ((UDWORD)(ip - psProg->pCode) == psCurrDebug->offset && psCurrDebug->pLabel != NULL)
        DebugTrace("%s\n", psCurrDebug->pLabel);
    }

    // Display the trigger/event index
    if (triggerCode)
    {
      if (ip - psProg->pCode == psProg->pTriggerTab[jumpOffset])
      {
        DebugTrace("%-6d ", jumpOffset);
        jumpOffset += 1;
        // Find the next trigger with code
        while (jumpOffset < psProg->numTriggers)
        {
          if (psProg->psTriggerData[jumpOffset].type == TR_CODE)
            break;
          jumpOffset++;
        }
        if (jumpOffset >= psProg->numTriggers)
        {
          // Got to the end of the triggers
          triggerCode = FALSE;
          jumpOffset = 0;
        }
      }
      else
        DebugTrace("       ");
    }
    else
    {
      if (ip - psProg->pCode == psProg->pEventTab[jumpOffset])
      {
        DebugTrace("%-6d ", jumpOffset);
        jumpOffset += 1;
      }
      else
        DebugTrace("       ");
    }

    // Display the line number
    if (debugInfo)
    {
      if ((UDWORD)(ip - psProg->pCode) == psCurrDebug->offset)
      {
        DebugTrace("%-6d ", psCurrDebug->line);
        psCurrDebug++;
      }
      else
        DebugTrace("       ");
    }

    // Display the code offset
    DebugTrace("%-6d  ", ip - psProg->pCode);
    switch (opcode)
    {
      case OP_PUSH:
        DebugTrace("PUSH        ");
        cpPrintPackedVal(ip);
        DebugTrace("\n");
        ip += aOpSize[opcode];
        break;
      case OP_PUSHREF:
        DebugTrace("PUSHREF     ");
        cpPrintPackedVal(ip);
        DebugTrace("\n");
        ip += aOpSize[opcode];
        break;
      case OP_POP:
        DebugTrace("POP\n");
        ip += aOpSize[opcode];
        break;
      case OP_PUSHGLOBAL:
        DebugTrace("PUSHGLOBAL  %d\n", data);
        ip += aOpSize[opcode];
        break;
      case OP_POPGLOBAL:
        DebugTrace("POPGLOBAL   %d\n", data);
        ip += aOpSize[opcode];
        break;
      case OP_PUSHARRAYGLOBAL:
        DebugTrace("PUSHARRAYGLOBAL  ");
        cpPrintArrayInfo(&ip, psProg);
        DebugTrace("\n");
        break;
      case OP_POPARRAYGLOBAL:
        DebugTrace("POPARRAYGLOBAL   ");
        cpPrintArrayInfo(&ip, psProg);
        DebugTrace("\n");
        break;
      case OP_CALL:
        DebugTrace("CALL        ");
        cpPrintFunc((SCRIPT_FUNC)(*(ip + 1)));
        DebugTrace("\n");
        ip += aOpSize[opcode];
        break;
      case OP_VARCALL:
        DebugTrace("VARCALL     ");
        cpPrintVarFunc((SCRIPT_VARFUNC)(*(ip + 1)), data);
        DebugTrace("(%d)\n", data);
        ip += aOpSize[opcode];
        break;
      case OP_JUMP:
        DebugTrace("JUMP        %d (%d)\n", (SWORD)data, ip - psProg->pCode + (SWORD)data);
        ip += aOpSize[opcode];
        break;
      case OP_JUMPTRUE:
        DebugTrace("JUMPTRUE    %d (%d)\n", (SWORD)data, ip - psProg->pCode + (SWORD)data);
        ip += aOpSize[opcode];
        break;
      case OP_JUMPFALSE:
        DebugTrace("JUMPFALSE   %d (%d)\n", (SWORD)data, ip - psProg->pCode + (SWORD)data);
        ip += aOpSize[opcode];
        break;
      case OP_BINARYOP:
      case OP_UNARYOP:
        cpPrintMathsOp(data);
        DebugTrace("\n");
        ip += aOpSize[opcode];
        break;
      case OP_EXIT:
        DebugTrace("EXIT\n");
        ip += aOpSize[opcode];
        break;
      case OP_PAUSE:
        DebugTrace("PAUSE       %d\n", data);
        ip += aOpSize[opcode];
        break;
      default: ASSERT_TEXT(FALSE, "cpPrintProgram: Unknown opcode: %x", *ip);
        break;
    }

    ASSERT_TEXT((ip <= end) || PTRVALID(ip, sizeof(UDWORD)), "cpPrintProgram: instruction pointer no longer valid");

    opcode = (*ip) >> OPCODE_SHIFT;
    data = (*ip) & OPCODE_DATAMASK;
  }
}

#endif
