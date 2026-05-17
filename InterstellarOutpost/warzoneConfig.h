#pragma once

using WAR_REND_MODE = enum WAR_REND_MODE
{
  REND_MODE_SOFTWARE,
  REND_MODE_GLIDE,
  REND_MODE_RGB,
  REND_MODE_HAL,
  REND_MODE_HAL2,
  REND_MODE_REF,
};

/*
typedef	enum	TEX_MODE
				{
					TEX_1MEG,
					TEX_2MEG,
					TEX_4MEG,
					TEX_8BIT
				}
				TEX_MODE;
*/

using SEQ_MODE = enum SEQ_MODE
{
  SEQ_FULL,
  SEQ_SMALL,
  SEQ_SKIP
};

/*
 *	Global Variables
 */

/*
 *	Global ProtoTypes
 */

void war_SetRendMode(WAR_REND_MODE mode);
WAR_REND_MODE war_GetRendMode(void);
void war_SetDefaultStates(void);
void war_SetFog(bool val);
bool war_GetFog(void);
void war_SetTranslucent(bool val);
bool war_GetTranslucent(void);
void war_SetAdditive(bool val);
bool war_GetAdditive(void);
void war_SetSeqMode(SEQ_MODE mode);
SEQ_MODE war_GetSeqMode(void);
void war_SetDirectDrawDeviceName(char* pDDDeviceName);
char* war_GetDirectDrawDeviceName(void);
void war_SetDirect3DDeviceName(char* pD3DDeviceName);
char* war_GetDirect3DDeviceName(void);
