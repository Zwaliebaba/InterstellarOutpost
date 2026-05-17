#pragma once

#include "Interp.h"

/* Display a value type */
void cpPrintType(INTERP_TYPE type);

/* Display a value  */
void cpPrintVal(INTERP_VAL* psVal);

/* Display a value from a program that has been packed with an opcode */
void cpPrintPackedVal(uint32_t* ip);

/* Print a function name */
void cpPrintFunc(SCRIPT_FUNC pFunc);

/* Print a variable access function name */
void cpPrintVarFunc(SCRIPT_VARFUNC pFunc, uint32_t index);

/* Display a maths operator */
void cpPrintMathsOp(uint32_t opcode);
