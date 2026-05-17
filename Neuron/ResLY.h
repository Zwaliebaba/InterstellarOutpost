/*
 * ResLY.h
 *
 * Interface to the RES file lex and yacc functions.
 */
#ifndef _resly_h
#define _resly_h

/* Maximum number of characters in a directory entry */
#define FILE_MAXCHAR		255

/* Maximum number of TEXT items in any one Yacc rule */
#define TEXT_BUFFERS	10

/* The initial resource directory and the current resource directory */
extern char aResDir[FILE_MAXCHAR];
extern char aCurrResDir[FILE_MAXCHAR];

/* Set the current input buffer for the lexer - used by resLoad */
void resSetInputBuffer(uint8_t* pBuffer, uint32_t size);

/* Give access to the line number and current text for error messages */
void resGetErrorData(int* pLine, char** ppText);

int res_parse(void);

#endif
