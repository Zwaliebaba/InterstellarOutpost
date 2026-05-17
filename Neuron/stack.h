/*
 * Stack.h
 *
 * Interface to the stack system
 */
#ifndef _stack_h
#define _stack_h
#include "Interp.h"

/* Initialize the stack */
BOOL stackInitialize(void);

/* Shutdown the stack */
void stackShutDown(void);

/* Push a value onto the stack */
BOOL stackPush(const INTERP_VAL * psVal);

/* Pop a value off the stack */
BOOL stackPop(INTERP_VAL * psVal);

/* Pop a value off the stack, checking that the type matches what is passed in */
BOOL stackPopType(INTERP_VAL * psVal);

/* Look at a value on the stack without removing it.
 * index is how far down the stack to look.
 * Index 0 is the top entry on the stack.
 */
BOOL stackPeek(INTERP_VAL* psVal, UDWORD index);

/* Print the top value on the stack */
void stackPrintTop(void);

/* Check if the stack is empty */
BOOL stackEmpty(void);

/* Do binary operations on the top of the stack
 * This effectively pops two values and pushes the result
 */
BOOL stackBinaryOp(OPCODE opcode);

/* Perform a unary operation on the top of the stack
 * This effectively pops a value and pushes the result
 */
BOOL stackUnaryOp(OPCODE opcode);

/* Reset the stack to an empty state */
void stackReset(void);

#endif
