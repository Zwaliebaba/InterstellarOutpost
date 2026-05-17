#include "pch.h"
#include "CodePrint.h"
#include "Interp.h"
#include "Parse.h"
#include "Script.h"

#ifndef NOSCRIPT

/* Display a value type */
void cpPrintType(INTERP_TYPE type)
{
  bool ref = false;

  if (type & VAL_REF)
  {
    ref = true;
    type = static_cast<INTERP_TYPE>(static_cast<int>(type) & ~VAL_REF);
  }

  switch (type)
  {
    case VAL_BOOL: DebugTrace("BOOL");
      break;
    case VAL_INT: DebugTrace("INT");
      break;
    case VAL_STRING: DebugTrace("STRING");
      break;
    case VAL_TRIGGER: DebugTrace("TRIGGER");
      break;
    case VAL_EVENT: DebugTrace("EVENT");
      break;
    case VAL_VOID: DebugTrace("void");
      break;
    default:
      // See if it is a user defined type
      if (asScrTypeTab)
        for (uint32_t i = 0; asScrTypeTab[i].typeID != 0; i++)
          if (asScrTypeTab[i].typeID == type)
          {
            DebugTrace("{}", asScrTypeTab[i].pIdent);
            return;
          }
      Fatal("cpPrintType: Unknown type");
      break;
  }

  if (ref)
    DebugTrace(" REF");
}

/* Display a value  */
void cpPrintVal(INTERP_VAL* psVal)
{
  if (psVal->type & VAL_REF)
  {
    DebugTrace("type: ");
    cpPrintType(psVal->type);
    DebugTrace(" value: {:x}", psVal->v.ival);
    return;
  }

  switch (psVal->type)
  {
    case VAL_BOOL: DebugTrace("type: BOOL    value: {}", psVal->v.bval ? "true" : "false");
      break;
    case VAL_INT: DebugTrace("type: INT     value: {}", psVal->v.ival);
      break;
    case VAL_STRING: DebugTrace("type: STRING  value: {}", psVal->v.sval);
      break;
    case VAL_TRIGGER: DebugTrace("type: TRIGGER value: {}", psVal->v.ival);
      break;
    case VAL_EVENT: DebugTrace("type: EVENT   value: {}", psVal->v.ival);
      break;
    default:
      // See if it is a user defined type
      if (asScrTypeTab)
        for (uint32_t i = 0; asScrTypeTab[i].typeID != 0; i++)
          if (asScrTypeTab[i].typeID == psVal->type)
          {
            DebugTrace("type: {} value: {:x}", asScrTypeTab[i].pIdent, psVal->v.ival);
            return;
          }
      Fatal("cpPrintVal: Unknown value type");
      break;
  }
}

/* Display a value from a program that has been packed with an opcode */
void cpPrintPackedVal(uint32_t* ip)
{
  auto type = static_cast<INTERP_TYPE>((*ip) & OPCODE_DATAMASK);
  uint32_t data = *(ip + 1);

  if (type & VAL_REF)
  {
    DebugTrace("type: ");
    cpPrintType(type);
    DebugTrace(" value: {:x}", data);
    return;
  }

  switch (type)
  {
    case VAL_BOOL: DebugTrace("BOOL   : {}", (static_cast<bool>(data)) ? "true" : "false");
      break;
    case VAL_INT: DebugTrace("INT     : {}", static_cast<int32_t>(data));
      break;
    case VAL_STRING: DebugTrace("STRING  : {}", (char *)data);
      break;
    case VAL_TRIGGER: DebugTrace("TRIGGER : {}", static_cast<int32_t>(data));
      break;
    case VAL_EVENT: DebugTrace("EVENT   : {}", static_cast<int32_t>(data));
      break;
    default:
      // See if it is a user defined type
      if (asScrTypeTab)
        for (uint32_t i = 0; asScrTypeTab[i].typeID != 0; i++)
          if (asScrTypeTab[i].typeID == type)
          {
            DebugTrace("type: {} value: {:x}", asScrTypeTab[i].pIdent, data);
            return;
          }
      Fatal("cpPrintVal: Unknown value type");
      break;
  }
}

/* Display a maths operator */
void cpPrintMathsOp(uint32_t opcode)
{
  switch (opcode)
  {
    case OP_ADD: DebugTrace("ADD         ");
      break;
    case OP_SUB: DebugTrace("SUB         ");
      break;
    case OP_MUL: DebugTrace("MUL         ");
      break;
    case OP_DIV: DebugTrace("DIV         ");
      break;
    case OP_NEG: DebugTrace("NEG         ");
      break;
    case OP_AND: DebugTrace("&&         ");
      break;
    case OP_OR: DebugTrace("||          ");
      break;
    case OP_NOT: DebugTrace("NOT         ");
      break;
    case OP_EQUAL: DebugTrace("EQUAL       ");
      break;
    case OP_NOTEQUAL: DebugTrace("NOT_EQUAL   ");
      break;
    case OP_GREATEREQUAL: DebugTrace("GRT_EQUAL   ");
      break;
    case OP_LESSEQUAL: DebugTrace("LESS_EQUAL  ");
      break;
    case OP_GREATER: DebugTrace("GREATER     ");
      break;
    case OP_LESS: DebugTrace("LESS        ");
      break;
    default: Fatal("cpPrintMathsOp: unknown operator");
      break;
  }
}

/* Print a function name */
void cpPrintFunc(SCRIPT_FUNC pFunc)
{
  int32_t i;

  // Search the instinct functions
  if (asScrInstinctTab)
    for (i = 0; asScrInstinctTab[i].pFunc != nullptr; i++)
      if (asScrInstinctTab[i].pFunc == pFunc)
      {
        DebugTrace("{}", asScrInstinctTab[i].pIdent);
        return;
      }

  // Search the callback functions
  if (asScrCallbackTab)
    for (i = 0; asScrCallbackTab[i].type != 0; i++)
      if (asScrCallbackTab[i].pFunc == pFunc)
      {
        DebugTrace("{}", asScrCallbackTab[i].pIdent);
        return;
      }
}

/* Print a variable access function name */
void cpPrintVarFunc(SCRIPT_VARFUNC pFunc, uint32_t index)
{
  int32_t i;

  // Search the external variable functions
  if (asScrExternalTab)
    for (i = 0; asScrExternalTab[i].pIdent != nullptr; i++)
    {
      if (asScrExternalTab[i].set == pFunc && asScrExternalTab[i].index == index)
      {
        DebugTrace("{} (set)", asScrExternalTab[i].pIdent);
        return;
      }
      if (asScrExternalTab[i].get == pFunc && asScrExternalTab[i].index == index)
      {
        DebugTrace("{} (get)", asScrExternalTab[i].pIdent);
        return;
      }
    }

  // Search the object functions
  if (asScrObjectVarTab)
    for (i = 0; asScrObjectVarTab[i].pIdent != nullptr; i++)
    {
      if (asScrObjectVarTab[i].set == pFunc && asScrObjectVarTab[i].index == index)
      {
        DebugTrace("{} (set)", asScrObjectVarTab[i].pIdent);
        return;
      }
      if (asScrObjectVarTab[i].get == pFunc && asScrObjectVarTab[i].index == index)
      {
        DebugTrace("{} (get)", asScrObjectVarTab[i].pIdent);
        return;
      }
    }
}

/* Print the array information */
void cpPrintArrayInfo(uint32_t** pip, SCRIPT_CODE* psProg)
{
  //	SDWORD		elementDWords;
  //	uint8_t		*pElem;
  uint32_t* ip = *pip;

  // get the base index of the array
  uint32_t base = (*ip) & ARRAY_BASE_MASK;

  // get the number of dimensions
  int32_t dimensions = ((*ip) & ARRAY_DIMENSION_MASK) >> ARRAY_DIMENSION_SHIFT;

  // get the number of elements for each dimension
  /*	pElem = (uint8_t *) (ip + 1);
    for(i=0; i<dimensions; i+=1)
    {
      elements[i] = *pElem;
  
      pElem += 1;
    }*/

  DebugTrace("{}->", base);
  for (int32_t i = 0; i < psProg->psArrayInfo[base].dimensions; i += 1)
    DebugTrace("[{}]", psProg->psArrayInfo[base].elements[i]);
  // calculate the number of DWORDs needed to store the number of elements for each dimension of the array
  //	elementDWords = (dimensions - 1)/4 + 1;

  // update the insrtuction pointer
  *pip += 1;// + elementDWords;
}

/* Display the contents of a program in readable form */
void cpPrintProgram(SCRIPT_CODE* psProg)
{
  uint32_t* ip;
  uint32_t i;
  SCRIPT_DEBUG* psCurrDebug = nullptr;
  uint32_t jumpOffset;

  
  bool debugInfo = psProg->psDebug != nullptr;

  if (debugInfo)
  {
    // Print out the global variables
    if (psProg->numGlobals > 0)
    {
      DebugTrace("index  storage  type variable name\n");
      VAR_DEBUG* psCurrVar = psProg->psVarDebug;
      for (i = 0; i < psProg->numGlobals; i++)
      {
        DebugTrace("{:-6x} {}  %-4d {}\n", (uintptr_t)psCurrVar - (uintptr_t)psProg->psVarDebug, psCurrVar->storage == ST_PUBLIC ? "Public " : "Private", (int)psProg-> pGlobals[i], psCurrVar->pIdent);
        psCurrVar++;
      }
    }

    if (psProg->numArrays > 0)
    {
      DebugTrace("\narrays\n");
      ARRAY_DATA* psCurrArray = psProg->psArrayInfo;
      ARRAY_DEBUG* psCurrArrayDebug = psProg->psArrayDebug;
      for (i = 0; i < psProg->numArrays; i++)
      {
        DebugTrace("%-6d {}  %-4d {}", i, psCurrArrayDebug->storage == ST_PUBLIC ? "Public " : "Private", psCurrArray->type, psCurrArrayDebug->
                   pIdent);
        for (uint32_t dim = 0; dim < psCurrArray->dimensions; dim += 1)
          DebugTrace("[{}]", psCurrArray->elements[dim]);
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
    if (psProg->psTriggerData[jumpOffset].type == TR_CODE)
      break;

  ip = psProg->pCode;
  bool triggerCode = psProg->numTriggers > 0 ? true : false;
  auto end = (uint32_t*)(((uint8_t*)ip) + psProg->size);
  auto opcode = static_cast<OPCODE>((*ip) >> OPCODE_SHIFT);
  uint32_t data = (*ip) & OPCODE_DATAMASK;
  while (ip < end)
  {
    // display a label if there is one
    if (debugInfo)
      if (static_cast<uint32_t>(ip - psProg->pCode) == psCurrDebug->offset && psCurrDebug->pLabel != nullptr)
        DebugTrace("{}\n", psCurrDebug->pLabel);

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
          triggerCode = false;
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
      if (static_cast<uint32_t>(ip - psProg->pCode) == psCurrDebug->offset)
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
      case OP_PUSH: DebugTrace("PUSH        ");
        cpPrintPackedVal(ip);
        DebugTrace("\n");
        ip += aOpSize[opcode];
        break;
      case OP_PUSHREF: DebugTrace("PUSHREF     ");
        cpPrintPackedVal(ip);
        DebugTrace("\n");
        ip += aOpSize[opcode];
        break;
      case OP_POP: DebugTrace("POP\n");
        ip += aOpSize[opcode];
        break;
      case OP_PUSHGLOBAL: DebugTrace("PUSHGLOBAL  {}\n", data);
        ip += aOpSize[opcode];
        break;
      case OP_POPGLOBAL: DebugTrace("POPGLOBAL   {}\n", data);
        ip += aOpSize[opcode];
        break;
      case OP_PUSHARRAYGLOBAL: DebugTrace("PUSHARRAYGLOBAL  ");
        cpPrintArrayInfo(&ip, psProg);
        DebugTrace("\n");
        break;
      case OP_POPARRAYGLOBAL: DebugTrace("POPARRAYGLOBAL   ");
        cpPrintArrayInfo(&ip, psProg);
        DebugTrace("\n");
        break;
      case OP_CALL: DebugTrace("CALL        ");
        cpPrintFunc((SCRIPT_FUNC)(*(ip + 1)));
        DebugTrace("\n");
        ip += aOpSize[opcode];
        break;
      case OP_VARCALL: DebugTrace("VARCALL     ");
        cpPrintVarFunc((SCRIPT_VARFUNC)(*(ip + 1)), data);
        DebugTrace("({})\n", data);
        ip += aOpSize[opcode];
        break;
      case OP_JUMP: DebugTrace("JUMP        {} ({})\n", static_cast<int16_t>(data), ip - psProg->pCode + static_cast<int16_t>(data));
        ip += aOpSize[opcode];
        break;
      case OP_JUMPTRUE: DebugTrace("JUMPTRUE    {} ({})\n", static_cast<int16_t>(data), ip - psProg->pCode + static_cast<int16_t>(data));
        ip += aOpSize[opcode];
        break;
      case OP_JUMPFALSE: DebugTrace("JUMPFALSE   {} ({})\n", static_cast<int16_t>(data), ip - psProg->pCode + static_cast<int16_t>(data));
        ip += aOpSize[opcode];
        break;
      case OP_BINARYOP:
      case OP_UNARYOP:
        cpPrintMathsOp(data);
        DebugTrace("\n");
        ip += aOpSize[opcode];
        break;
      case OP_EXIT: DebugTrace("EXIT\n");
        ip += aOpSize[opcode];
        break;
      case OP_PAUSE: DebugTrace("PAUSE       {}\n", data);
        ip += aOpSize[opcode];
        break;
      default: ASSERT_TEXT(false,"cpPrintProgram: Unknown opcode: %x", *ip);
        break;
    }

    opcode = static_cast<OPCODE>((*ip) >> OPCODE_SHIFT);
    data = (*ip) & OPCODE_DATAMASK;
  }
}

#endif
