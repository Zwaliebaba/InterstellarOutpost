/*
 * types.h
 *
 * Simple type definitions.
 *
 */
#ifndef _types_h
#define _types_h

/* Check the header files have been included from frame.h if they
 * are used outside of the framework library.
 */

/* Basic numeric types */
using UWORD = unsigned short;
using SWORD = signed short;
using UDWORD = unsigned int;
using SDWORD = signed int;

/* Numeric size defines */
#define UBYTE_MAX	0xff
#define SBYTE_MIN	(-128) //(0x80)
#define SBYTE_MAX	0x7f
#define UWORD_MAX	0xffff
#define SWORD_MAX	0x7fff
#define UDWORD_MAX	0xffffffff
#define SDWORD_MIN	(0x80000000)
#define SDWORD_MAX	0x7fffffff

/* locale types */

#define	ONEINTWO				rand()%2==0
#define ONEINTHREE				rand()%3==0
#define ONEINFOUR				rand()%4==0
#define ONEINFIVE				rand()%5==0
#define ONEINEIGHT				rand()%8==0
#define ONEINTEN				rand()%10==0

#define	ABSDIF(a,b) ((a)>(b) ? (a)-(b) : (b)-(a))

/* Boolean operators */

#define	AND &&
#define OR ||
#define NOT !

#endif
