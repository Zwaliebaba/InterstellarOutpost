#include "pch.h"
#include "Renderer.h"
#include "Bar.h"
#include "Form.h"
#include "Color.h"
#include "Tip.h"
#include "Vid.h"
#include "Widget.h"
#include "WidgInt.h"
#include "pieBlitFunc.h"

/* Create a barGraph widget data structure */
bool barGraphCreate(W_BARGRAPH** ppsWidget, W_BARINIT* psInit)
{
  if (psInit->style & ~(WBAR_PLAIN | WBAR_TROUGH | WBAR_DOUBLE | WIDG_HIDDEN))
  {
    Fatal("Unknown bar graph style");
  }

  if (psInit->orientation < WBAR_LEFT || psInit->orientation > WBAR_BOTTOM)
  {
    Fatal("barGraphCreate: Unknown orientation");
  }

  if (psInit->size > WBAR_SCALE)
  {
    Fatal("barGraphCreate: Bar size out of range");
  }
  if ((psInit->style & WBAR_DOUBLE) && (psInit->minorSize > WBAR_SCALE))
  {
    Fatal("barGraphCreate: Minor bar size out of range");
  }

  /* Allocate the required memory */
  *ppsWidget = new(std::nothrow) W_BARGRAPH{};
  if (*ppsWidget == nullptr)
  {
    Fatal("barGraphCreate: Out of memory");
    return false;
  }

  /* Allocate the memory for the tip and copy it if necessary */
  if (psInit->pTip)
  {
    (*ppsWidget)->pTip = psInit->pTip;
  }
  else
    (*ppsWidget)->pTip = nullptr;

  /* Initialize the structure */
  (*ppsWidget)->type = WIDG_BARGRAPH;
  (*ppsWidget)->id = psInit->id;
  (*ppsWidget)->formID = psInit->formID;
  (*ppsWidget)->style = psInit->style;
  (*ppsWidget)->x = psInit->x;
  (*ppsWidget)->y = psInit->y;
  (*ppsWidget)->width = psInit->width;
  (*ppsWidget)->height = psInit->height;
  (*ppsWidget)->callback = psInit->pCallback;
  (*ppsWidget)->pUserData = psInit->pUserData;
  (*ppsWidget)->UserData = psInit->UserData;
  (*ppsWidget)->barPos = psInit->orientation;
  (*ppsWidget)->majorSize = psInit->size;
  (*ppsWidget)->minorSize = psInit->minorSize;
  (*ppsWidget)->iRange = psInit->iRange;

  /* Set the display function */
  if (psInit->pDisplay)
    (*ppsWidget)->display = psInit->pDisplay;
  else if (psInit->style & WBAR_TROUGH)
    (*ppsWidget)->display = barGraphDisplayTrough;
  else if (psInit->style & WBAR_DOUBLE)
    (*ppsWidget)->display = barGraphDisplayDouble;
  else
    (*ppsWidget)->display = barGraphDisplay;

  (*ppsWidget)->majorCol = Color::FROM_RGBA(psInit->sCol.red, psInit->sCol.green, psInit->sCol.blue, 255);

  /* Set the minor colour if necessary */
  if (psInit->style & WBAR_DOUBLE)
    (*ppsWidget)->minorCol = Color::FROM_RGBA(psInit->sMinorCol.red, psInit->sMinorCol.green, psInit->sMinorCol.blue, 255);

  barGraphInitialize(*ppsWidget);

  return true;
}

/* Free the memory used by a barGraph */
void barGraphFree(W_BARGRAPH* psWidget)
{
  delete psWidget;
}

/* Initialize a barGraph widget before running it */
void barGraphInitialize(W_BARGRAPH* psWidget) { (void)psWidget; }

/* Set the current size of a bar graph */
void widgSetBarSize(W_SCREEN* psScreen, uint32_t id, uint32_t iValue)
{

  W_BARGRAPH* psBGraph = (W_BARGRAPH*)widgGetFromID(psScreen, id);
  if (psBGraph == nullptr || psBGraph->type != WIDG_BARGRAPH)
  {
    Fatal("widgSetBarSize: Couldn't find widget from id");
    return;
  }

  if (iValue < psBGraph->iRange)
    psBGraph->iValue = static_cast<uint16_t>(iValue);
  else
    psBGraph->iValue = psBGraph->iRange;

  uint32_t size = WBAR_SCALE * psBGraph->iValue / WBAR_SCALE;

  psBGraph->majorSize = static_cast<uint16_t>(size);
}

/* Set the current size of a minor bar on a double graph */
void widgSetMinorBarSize(W_SCREEN* psScreen, uint32_t id, uint32_t iValue)
{

  W_BARGRAPH* psBGraph = (W_BARGRAPH*)widgGetFromID(psScreen, id);
  if (psBGraph == nullptr || psBGraph->type != WIDG_BARGRAPH)
  {
    Fatal("widgSetBarSize: Couldn't find widget from id");
  }

  uint32_t size = WBAR_SCALE * iValue / psBGraph->iRange;
  if (size > WBAR_SCALE)
    size = WBAR_SCALE;

  psBGraph->minorSize = static_cast<uint16_t>(size);
}

/* Respond to a mouse moving over a barGraph */
void barGraphHiLite(W_BARGRAPH* psWidget, W_CONTEXT* psContext)
{
  if (psWidget->pTip)
    TipStart((WIDGET*)psWidget, psWidget->pTip, psContext->psScreen->TipFontID, (uint32_t*)psContext->psForm->aColours,
             psWidget->x + psContext->xOffset, psWidget->y + psContext->yOffset, psWidget->width, psWidget->height);
}

/* Respond to the mouse moving off a barGraph */
void barGraphHiLiteLost(W_BARGRAPH* psWidget) { tipStop((WIDGET*)psWidget); }

/* The simple bar graph display function */
void barGraphDisplay(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;

  W_BARGRAPH* psBGraph = (W_BARGRAPH*)psWidget;

  /* figure out which way the bar graph fills */
  switch (psBGraph->barPos)
  {
    case WBAR_LEFT:
      x0 = xOffset + psWidget->x;
      y0 = yOffset + psWidget->y;
      x1 = x0 + psWidget->width * psBGraph->majorSize / WBAR_SCALE;
      y1 = y0 + psWidget->height;
      break;
    case WBAR_RIGHT:
      y0 = yOffset + psWidget->y;
      x1 = xOffset + psWidget->x + psWidget->width;
      x0 = x1 - psWidget->width * psBGraph->majorSize / WBAR_SCALE;
      y1 = y0 + psWidget->height;
      break;
    case WBAR_TOP:
      x0 = xOffset + psWidget->x;
      y0 = yOffset + psWidget->y;
      x1 = x0 + psWidget->width;
      y1 = y0 + psWidget->height * psBGraph->majorSize / WBAR_SCALE;
      break;
    case WBAR_BOTTOM:
      x0 = xOffset + psWidget->x;
      x1 = x0 + psWidget->width;
      y1 = yOffset + psWidget->y + psWidget->height;
      y0 = y1 - psWidget->height * psBGraph->majorSize / WBAR_SCALE;
      break;
  }

  /* Now draw the graph */
  Renderer::DrawFilledBoxIndex(x0, y0, x1, y1, psBGraph->majorCol);
  iV_Line(x0, y1, x0, y0, *(pColours + WCOL_LIGHT));
  iV_Line(x0, y0, x1, y0, *(pColours + WCOL_LIGHT));
  iV_Line(x1, y0, x1, y1, *(pColours + WCOL_DARK));
  iV_Line(x0, y1, x1, y1, *(pColours + WCOL_DARK));
}

/* The double bar graph display function */
void barGraphDisplayDouble(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0, x2 = 0, y2 = 0, x3 = 0, y3 = 0;

  W_BARGRAPH* psBGraph = (W_BARGRAPH*)psWidget;

  /* figure out which way the bar graph fills */
  switch (psBGraph->barPos)
  {
    case WBAR_LEFT:
      /* Calculate the major bar */
      x0 = xOffset + psWidget->x;
      y0 = yOffset + psWidget->y;
      x1 = x0 + psWidget->width * psBGraph->majorSize / WBAR_SCALE;
      y1 = y0 + 2 * psWidget->height / 3;

    /* Calculate the minor bar */
      x2 = x0;
      y2 = y0 + psWidget->height / 3;
      x3 = x2 + psWidget->width * psBGraph->minorSize / WBAR_SCALE;
      y3 = y0 + psWidget->height;
      break;
    case WBAR_RIGHT:
      /* Calculate the major bar */
      y0 = yOffset + psWidget->y;
      x1 = xOffset + psWidget->x + psWidget->width;
      x0 = x1 - psWidget->width * psBGraph->majorSize / WBAR_SCALE;
      y1 = y0 + 2 * psWidget->height / 3;

    /* Calculate the minor bar */
      x3 = x1;
      y2 = y0 + psWidget->height / 3;
      x2 = x3 - psWidget->width * psBGraph->minorSize / WBAR_SCALE;
      y3 = y0 + psWidget->height;
      break;
    case WBAR_TOP:
      /* Calculate the major bar */
      x0 = xOffset + psWidget->x;
      y0 = yOffset + psWidget->y;
      x1 = x0 + 2 * psWidget->width / 3;
      y1 = y0 + psWidget->height * psBGraph->majorSize / WBAR_SCALE;

    /* Calculate the minor bar */
      x2 = x0 + psWidget->width / 3;
      y2 = y0;
      x3 = x0 + psWidget->width;
      y3 = y2 + psWidget->height * psBGraph->minorSize / WBAR_SCALE;
      break;
    case WBAR_BOTTOM:
      /* Calculate the major bar */
      x0 = xOffset + psWidget->x;
      x1 = x0 + 2 * psWidget->width / 3;
      y1 = yOffset + psWidget->y + psWidget->height;
      y0 = y1 - psWidget->height * psBGraph->majorSize / WBAR_SCALE;

    /* Calculate the minor bar */
      x2 = x0 + psWidget->width / 3;
      x3 = x0 + psWidget->width;
      y3 = y1;
      y2 = y3 - psWidget->height * psBGraph->minorSize / WBAR_SCALE;
      break;
  }

  /* Draw the minor bar graph */
  if (psBGraph->minorSize > 0)
  {
    Renderer::DrawFilledBoxIndex(x2, y2, x3, y3, psBGraph->minorCol);
    iV_Line(x2, y3, x2, y2, *(pColours + WCOL_LIGHT));
    iV_Line(x2, y2, x3, y2, *(pColours + WCOL_LIGHT));
    iV_Line(x3, y2, x3, y3, *(pColours + WCOL_DARK));
    iV_Line(x2, y3, x3, y3, *(pColours + WCOL_DARK));
  }

  /* Draw the major bar graph */
  Renderer::DrawFilledBoxIndex(x0, y0, x1, y1, psBGraph->majorCol);
  iV_Line(x0, y1, x0, y0, *(pColours + WCOL_LIGHT));
  iV_Line(x0, y0, x1, y0, *(pColours + WCOL_LIGHT));
  iV_Line(x1, y0, x1, y1, *(pColours + WCOL_DARK));
  iV_Line(x0, y1, x1, y1, *(pColours + WCOL_DARK));
}

/* The trough bar graph display function */
void barGraphDisplayTrough(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;		// Position of the bar
  int32_t tx0 = 0, ty0 = 0, tx1 = 0, ty1 = 0;	// Position of the trough
  bool showBar = true, showTrough = true;

  W_BARGRAPH* psBGraph = (W_BARGRAPH*)psWidget;

  /* figure out which way the bar graph fills */
  switch (psBGraph->barPos)
  {
    case WBAR_LEFT:
      x0 = xOffset + psWidget->x;
      y0 = yOffset + psWidget->y;
      x1 = x0 + psWidget->width * psBGraph->majorSize / WBAR_SCALE;
      y1 = y0 + psWidget->height;
      if (x0 == x1)
        showBar = false;
      tx0 = x1 + 1;
      ty0 = y0;
      tx1 = x0 + psWidget->width;
      ty1 = y1;
      if (tx0 >= tx1)
        showTrough = false;
      break;
    case WBAR_RIGHT:
      y0 = yOffset + psWidget->y;
      x1 = xOffset + psWidget->x + psWidget->width;
      x0 = x1 - psWidget->width * psBGraph->majorSize / WBAR_SCALE;
      y1 = y0 + psWidget->height;
      if (x0 == x1)
        showBar = false;
      tx0 = xOffset + psWidget->x;
      ty0 = y0;
      tx1 = x0 - 1;
      ty1 = y1;
      if (tx0 >= tx1)
        showTrough = false;
      break;
    case WBAR_TOP:
      x0 = xOffset + psWidget->x;
      y0 = yOffset + psWidget->y;
      x1 = x0 + psWidget->width;
      y1 = y0 + psWidget->height * psBGraph->majorSize / WBAR_SCALE;
      if (y0 == y1)
        showBar = false;
      tx0 = x0;
      ty0 = y1 + 1;
      tx1 = x1;
      ty1 = y0 + psWidget->height;
      if (ty0 >= ty1)
        showTrough = false;
      break;
    case WBAR_BOTTOM:
      x0 = xOffset + psWidget->x;
      x1 = x0 + psWidget->width;
      y1 = yOffset + psWidget->y + psWidget->height;
      y0 = y1 - psWidget->height * psBGraph->majorSize / WBAR_SCALE;
      if (y0 == y1)
        showBar = false;
      tx0 = x0;
      ty0 = yOffset + psWidget->y;
      tx1 = x1;
      ty1 = y0 - 1;
      if (ty0 >= ty1)
        showTrough = false;
      break;
  }

  /* Now draw the graph */
  if (showBar)
    Renderer::DrawFilledBoxIndex(x0, y0, x1, y1, psBGraph->majorCol);
  if (showTrough)
  {
    Renderer::DrawFilledBoxIndex(tx0, ty0, tx1, ty1, WCOL_BKGRND);
    iV_Line(tx0, ty1, tx0, ty0, *(pColours + WCOL_DARK));
    iV_Line(tx0, ty0, tx1, ty0, *(pColours + WCOL_DARK));
    iV_Line(tx1, ty0, tx1, ty1, *(pColours + WCOL_LIGHT));
    iV_Line(tx0, ty1, tx1, ty1, *(pColours + WCOL_LIGHT));
  }
}
