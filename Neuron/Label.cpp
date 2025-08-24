#include "pch.h"
#include "Label.h"
#include "Form.h"
#include "TextDraw.h"
#include "Tip.h"
#include "Widget.h"
#include "WidgInt.h"

/* The widget heaps */
OBJ_HEAP* psLabHeap;

/* Create a button widget data structure */
BOOL labelCreate(W_LABEL** ppsWidget, W_LABINIT* psInit)
{
  /* Do some validation on the initialisation struct */
  if (psInit->style & ~(WLAB_PLAIN | WLAB_ALIGNLEFT | WLAB_ALIGNRIGHT | WLAB_ALIGNCENTRE | WIDG_HIDDEN))
  {
    ASSERT((FALSE, "Unknown button style"));
    return FALSE;
  }

  /* Allocate the required memory */
	*ppsWidget = (W_LABEL *)MALLOC(sizeof(W_LABEL));
	if (*ppsWidget == NULL)
  {
    ASSERT((FALSE, "Out of memory"));
    return FALSE;
  }
  /* Allocate the memory for the tip and copy it if necessary */
  if (psInit->pTip)
  {
    (*ppsWidget)->pTip = psInit->pTip;
  }
  else
    (*ppsWidget)->pTip = nullptr;

  /* Initialise the structure */
  (*ppsWidget)->type = WIDG_LABEL;
  (*ppsWidget)->id = psInit->id;
  (*ppsWidget)->formID = psInit->formID;
  (*ppsWidget)->style = psInit->style;
  (*ppsWidget)->x = psInit->x;
  (*ppsWidget)->y = psInit->y;
  (*ppsWidget)->width = psInit->width;
  (*ppsWidget)->height = psInit->height;
  if (psInit->pDisplay)
    (*ppsWidget)->display = psInit->pDisplay;
  else
    (*ppsWidget)->display = labelDisplay;
  (*ppsWidget)->callback = psInit->pCallback;
  (*ppsWidget)->pUserData = psInit->pUserData;
  (*ppsWidget)->UserData = psInit->UserData;
  //	(*ppsWidget)->psFont = psInit->psFont;
  (*ppsWidget)->FontID = psInit->FontID;

  if (psInit->pText)
    widgCopyString((*ppsWidget)->aText, psInit->pText);
  else
    *(*ppsWidget)->aText = 0;

  return TRUE;
}

/* Free the memory used by a button */
void labelFree(W_LABEL* psWidget)
{
	FREE(psWidget);
}

/* label display function */
void labelDisplay(WIDGET* psWidget, UDWORD xOffset, UDWORD yOffset, UDWORD* pColours)
{
  SDWORD fx, fy, fw;
  W_LABEL* psLabel;
  //	PROP_FONT	*psFont;
  int FontID;

  psLabel = (W_LABEL*)psWidget;
  //	psFont = psLabel->psFont;
  FontID = psLabel->FontID;

  iV_SetFont(FontID);
  //	fontSetCacheColour(*(pColours + WCOL_TEXT));
  iV_SetTextColour(static_cast<UWORD>(*(pColours + WCOL_TEXT)));
  if (psLabel->style & WLAB_ALIGNCENTRE)
  {
    fw = iV_GetTextWidth(psLabel->aText);
    fx = xOffset + psLabel->x + (psLabel->width - fw) / 2;
  }
  else if (psLabel->style & WLAB_ALIGNRIGHT)
  {
    fw = iV_GetTextWidth(psLabel->aText);
    fx = xOffset + psLabel->x + psLabel->width - fw;
  }
  else
    fx = xOffset + psLabel->x;
  fy = yOffset + psLabel->y + (psLabel->height - iV_GetTextLineSize()) / 2 - iV_GetTextAboveBase();
  //	fy = yOffset + psLabel->y + (psLabel->height -
  //			psFont->height + psFont->baseLine) / 2;
  iV_DrawText(psLabel->aText, fx, fy);
  //	fontPrint(fx,fy, psLabel->aText);
}

/* Respond to a mouse moving over a label */
void labelHiLite(W_LABEL* psWidget, W_CONTEXT* psContext)
{
  psWidget->state |= WLABEL_HILITE;

  /* If there is a tip string start the tool tip */
  if (psWidget->pTip)
    TipStart((WIDGET*)psWidget, psWidget->pTip, psContext->psScreen->TipFontID, (UDWORD*)psContext->psForm->aColours,
             psWidget->x + psContext->xOffset, psWidget->y + psContext->yOffset, psWidget->width, psWidget->height);
}

/* Respond to the mouse moving off a label */
void labelHiLiteLost(W_LABEL* psWidget)
{
  psWidget->state &= ~(WLABEL_HILITE);
  if (psWidget->pTip)
    tipStop((WIDGET*)psWidget);
}
