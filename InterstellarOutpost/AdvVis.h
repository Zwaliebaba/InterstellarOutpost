#pragma once

#include "BaseObj.h"

void	avInformOfChange(SDWORD x, SDWORD y);
void	avUpdateTiles( void );
UDWORD avGetObjLightLevel(const BASE_OBJECT *psObj, UDWORD origLevel);
void	avGetStats(UDWORD *considered, UDWORD *ignored, UDWORD *calculated);
void	setRevealStatus( BOOL val );
BOOL	getRevealStatus( void );
void	preProcessVisibility( void );
void	avSetStatus(BOOL var);

