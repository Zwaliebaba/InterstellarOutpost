/***************************************************************************/

BOOL	arrowInit( void );
void	arrowShutDown( void );
BOOL	arrowAdd( SDWORD iBaseX, SDWORD iBaseY, SDWORD iBaseZ, SDWORD iHeadX,
					SDWORD iHeadY, SDWORD iHeadZ, UBYTE iColour );
void	arrowDrawAll( void );
extern void	draw3dLine(const iVector *src, const iVector *dest, UBYTE col);

/***************************************************************************/
