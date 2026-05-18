#include "pch.h"
#include "Renderer.h"
#include "Form.h"
#include "Color.h"
#include "Tip.h"
#include "Vid.h"
#include "Widget.h"
#include "WidgInt.h"
#include "pieBlitFunc.h"

/* Control whether single tabs are displayed */
#define NO_DISPLAY_SINGLE_TABS 1

static void formFreeTips(W_TABFORM* psForm);

/* Store the position of a tab */
struct TAB_POS
{
  int32_t index;
  int32_t x, y;
  uint32_t width, height;
};

/* Set default colours for a form */
static void formSetDefaultColours(W_FORM* psForm)
{
  static bool bDefaultsSet = false;
  static int32_t wcol_bkgrnd;
  static int32_t wcol_text;
  static int32_t wcol_light;
  static int32_t wcol_dark;
  static int32_t wcol_hilite;
  static int32_t wcol_cursor;
  static int32_t wcol_tipbkgrnd;
  static int32_t wcol_disable;

  if (bDefaultsSet)
  {
    psForm->aColours[WCOL_BKGRND] = wcol_bkgrnd;
    psForm->aColours[WCOL_TEXT] = wcol_text;
    psForm->aColours[WCOL_LIGHT] = wcol_light;
    psForm->aColours[WCOL_DARK] = wcol_dark;
    psForm->aColours[WCOL_HILITE] = wcol_hilite;
    psForm->aColours[WCOL_CURSOR] = wcol_cursor;
    psForm->aColours[WCOL_TIPBKGRND] = wcol_tipbkgrnd;
    psForm->aColours[WCOL_DISABLE] = wcol_disable;
  }
  else
  {
    wcol_bkgrnd = Color::FROM_RGBA(0x7f, 0x7f, 0x7f, 255);
    wcol_text = -1;
    wcol_light = Color::FROM_RGBA(0xff, 0xff, 0xff, 255);
    wcol_dark = Color::FROM_RGBA(0, 0, 0, 255);
    wcol_hilite = Color::FROM_RGBA(0x40, 0x40, 0x40, 255);
    wcol_cursor = Color::FROM_RGBA(0xff, 0x00, 0x00, 255);
    wcol_tipbkgrnd = Color::FROM_RGBA(0x30, 0x30, 0x60, 255);
    wcol_disable = Color::FROM_RGBA(0xbf, 0xbf, 0xbf, 255);

    bDefaultsSet = true;

    psForm->aColours[WCOL_BKGRND] = wcol_bkgrnd;
    psForm->aColours[WCOL_TEXT] = wcol_text;
    psForm->aColours[WCOL_LIGHT] = wcol_light;
    psForm->aColours[WCOL_DARK] = wcol_dark;
    psForm->aColours[WCOL_HILITE] = wcol_hilite;
    psForm->aColours[WCOL_CURSOR] = wcol_cursor;
    psForm->aColours[WCOL_TIPBKGRND] = wcol_tipbkgrnd;
    psForm->aColours[WCOL_DISABLE] = wcol_disable;
  }
  //old colours ??
  //	psForm->aColours[WCOL_BKGRND] = screenGetCacheColour(0xbf,0xbf,0xbf);
  //	psForm->aColours[WCOL_TEXT] = -1;	// use bmp colours  was screenGetCacheColour(0,0,0);
  //	psForm->aColours[WCOL_LIGHT] = screenGetCacheColour(0xff,0xff,0xff);
  //	psForm->aColours[WCOL_DARK] = screenGetCacheColour(0,0,0);
  //	psForm->aColours[WCOL_HILITE] = screenGetCacheColour(0x44,0x44,0x44);
  //	psForm->aColours[WCOL_CURSOR] = screenGetCacheColour(0xff,0,0);
  //	psForm->aColours[WCOL_TIPBKGRND] = screenGetCacheColour(50,50,100); //was screenGetCacheColour(0xcc,0xcc,0xcc);
  //	psForm->aColours[WCOL_DISABLE] = screenGetCacheColour(0x7f,0x7f,0x7f);
}

/* Create a plain form widget */
static bool formCreatePlain(W_FORM** ppsWidget, W_FORMINIT* psInit)
{
  *ppsWidget = new(std::nothrow) W_FORM{};
  if (*ppsWidget == nullptr)
  {
    Fatal("formCreatePlain: Out of memory");
    return false;
  }

  (*ppsWidget)->type = WIDG_FORM;
  (*ppsWidget)->id = psInit->id;
  (*ppsWidget)->formID = psInit->formID;
  (*ppsWidget)->style = psInit->style;
  (*ppsWidget)->disableChildren = psInit->disableChildren;
  (*ppsWidget)->animCount = 0;
  (*ppsWidget)->x = psInit->x;
  (*ppsWidget)->y = psInit->y;
  (*ppsWidget)->width = psInit->width;
  (*ppsWidget)->height = psInit->height;
  if (psInit->pDisplay)
    (*ppsWidget)->display = psInit->pDisplay;
  else
    (*ppsWidget)->display = formDisplay;
  (*ppsWidget)->callback = psInit->pCallback;
  (*ppsWidget)->pUserData = psInit->pUserData;
  (*ppsWidget)->UserData = psInit->UserData;
  (*ppsWidget)->psWidgets = nullptr;
  (*ppsWidget)->psLastHiLite = nullptr;
  formSetDefaultColours(*ppsWidget);

  formInitialize(*ppsWidget);

  return true;
}

/* Free a plain form widget */
static void formFreePlain(W_FORM* psWidget)
{
  widgReleaseWidgetList(psWidget->psWidgets);
  delete psWidget;
}

/* Create a plain form widget */
static bool formCreateClickable(W_CLICKFORM** ppsWidget, W_FORMINIT* psInit)
{
  /* Allocate the required memory */
  *ppsWidget = new(std::nothrow) W_CLICKFORM{};
  if (*ppsWidget == nullptr)
  {
    Fatal("formCreateClickable: Out of memory");
    return false;
  }

  (*ppsWidget)->type = WIDG_FORM;
  (*ppsWidget)->id = psInit->id;
  (*ppsWidget)->formID = psInit->formID;
  (*ppsWidget)->style = psInit->style;
  (*ppsWidget)->disableChildren = psInit->disableChildren;
  (*ppsWidget)->animCount = 0;
  (*ppsWidget)->x = psInit->x;
  (*ppsWidget)->y = psInit->y;
  (*ppsWidget)->width = psInit->width;
  (*ppsWidget)->height = psInit->height;
  (*ppsWidget)->callback = psInit->pCallback;
  (*ppsWidget)->pUserData = psInit->pUserData;
  (*ppsWidget)->UserData = psInit->UserData;
  (*ppsWidget)->AudioCallback = WidgGetAudioCallback();
  (*ppsWidget)->HilightAudioID = WidgGetHilightAudioID();
  (*ppsWidget)->ClickedAudioID = WidgGetClickedAudioID();

  if (psInit->pDisplay)
    (*ppsWidget)->display = psInit->pDisplay;
  else
    (*ppsWidget)->display = formDisplayClickable;
  (*ppsWidget)->psWidgets = nullptr;
  (*ppsWidget)->psLastHiLite = nullptr;
  if (psInit->pTip)
  {
    (*ppsWidget)->pTip = psInit->pTip;
  }
  else
    (*ppsWidget)->pTip = nullptr;
  formSetDefaultColours((W_FORM*)*ppsWidget);

  formInitialize((W_FORM*)*ppsWidget);

  return true;
}

/* Free a plain form widget */
static void formFreeClickable(W_CLICKFORM* psWidget)
{
  widgReleaseWidgetList(psWidget->psWidgets);
  delete psWidget;
}

/* Create a tabbed form widget */
static bool formCreateTabbed(W_TABFORM** ppsWidget, W_FORMINIT* psInit)
{
  uint32_t major, minor;
  W_MAJORTAB* psMajor;

  if (psInit->numMajor == 0)
  {
    Fatal("formCreateTabbed: Must have at least one major tab on a tabbed form");
    return false;
  }
  if (psInit->majorPos != 0 && psInit->majorPos == psInit->minorPos)
  {
    Fatal("formCreateTabbed: Cannot have major and minor tabs on same side");
    return false;
  }
  if (psInit->numMajor >= WFORM_MAXMAJOR)
  {
    Fatal("formCreateTabbed: Too many Major tabs");
    return false;
  }
  for (major = 0; major < psInit->numMajor; major++)
  {
    if (psInit->aNumMinors[major] >= WFORM_MAXMINOR)
    {
      Fatal("formCreateTabbed: Too many Minor tabs for Major %d", major);
      return false;
    }
    if (psInit->aNumMinors[major] == 0)
    {
      Fatal("formCreateTabbed: Must have at least one Minor tab for each major");
      return false;
    }
  }

  /* Allocate the required memory */
  *ppsWidget = new(std::nothrow) W_TABFORM{};
  if (*ppsWidget == nullptr)
  {
    Fatal("formCreateTabbed: Out of memory");
    return false;
  }

  /* Allocate the memory for tool tips and copy them in */
  psMajor = (*ppsWidget)->asMajor;
  for (major = 0; major < psInit->numMajor; major++)
  {
    /* Check for a tip for the major tab */
    if (psInit->apMajorTips[major])
    {
      psMajor->pTip = psInit->apMajorTips[major];
    }
    /* Check for tips for the minor tab */
    for (minor = 0; minor < psInit->aNumMinors[major]; minor++)
      if (psInit->apMinorTips[major][minor])
      {
        psMajor->asMinor[minor].pTip = psInit->apMinorTips[major][minor];
      }
    psMajor++;
  }

  /* Initialize the structure */
  (*ppsWidget)->type = WIDG_FORM;
  (*ppsWidget)->id = psInit->id;
  (*ppsWidget)->formID = psInit->formID;
  (*ppsWidget)->style = psInit->style;
  (*ppsWidget)->disableChildren = psInit->disableChildren;
  (*ppsWidget)->animCount = 0;
  (*ppsWidget)->x = psInit->x;
  (*ppsWidget)->y = psInit->y;
  (*ppsWidget)->width = psInit->width;
  (*ppsWidget)->height = psInit->height;
  if (psInit->pDisplay)
    (*ppsWidget)->display = psInit->pDisplay;
  else
    (*ppsWidget)->display = formDisplayTabbed;
  (*ppsWidget)->callback = psInit->pCallback;
  (*ppsWidget)->pUserData = psInit->pUserData;
  (*ppsWidget)->UserData = psInit->UserData;
  (*ppsWidget)->psLastHiLite = nullptr;
  (*ppsWidget)->majorSize = psInit->majorSize;
  (*ppsWidget)->minorSize = psInit->minorSize;
  (*ppsWidget)->tabMajorThickness = psInit->tabMajorThickness;
  (*ppsWidget)->tabMinorThickness = psInit->tabMinorThickness;
  (*ppsWidget)->tabMajorGap = psInit->tabMajorGap;
  (*ppsWidget)->tabMinorGap = psInit->tabMinorGap;
  (*ppsWidget)->tabVertOffset = psInit->tabVertOffset;
  (*ppsWidget)->tabHorzOffset = psInit->tabHorzOffset;
  (*ppsWidget)->majorOffset = psInit->majorOffset;
  (*ppsWidget)->minorOffset = psInit->minorOffset;
  (*ppsWidget)->majorPos = psInit->majorPos;
  (*ppsWidget)->minorPos = psInit->minorPos;
  (*ppsWidget)->pTabDisplay = psInit->pTabDisplay;
  (*ppsWidget)->pFormDisplay = psInit->pFormDisplay;
  formSetDefaultColours((W_FORM*)(*ppsWidget));

  /* Set up the tab data.
   * All widget pointers have been zeroed by value-initialization above.
   */
  (*ppsWidget)->numMajor = psInit->numMajor;
  for (major = 0; major < psInit->numMajor; major++)
    (*ppsWidget)->asMajor[major].numMinor = psInit->aNumMinors[major];

  formInitialize((W_FORM*)*ppsWidget);

  return true;
}

/* Free the tips strings for a tabbed form */
static void formFreeTips(W_TABFORM* psForm)
{
  psForm = psForm;
}

/* Free a tabbed form widget */
static void formFreeTabbed(W_TABFORM* psWidget)
{
  WIDGET* psCurr;
  W_FORMGETALL sGetAll;

  
  formFreeTips(psWidget);

  formInitGetAllWidgets((W_FORM*)psWidget, &sGetAll);
  psCurr = formGetAllWidgets(&sGetAll);
  while (psCurr)
  {
    widgReleaseWidgetList(psCurr);
    psCurr = formGetAllWidgets(&sGetAll);
  }
  delete psWidget;
}

/* Create a form widget data structure */
bool formCreate(W_FORM** ppsWidget, W_FORMINIT* psInit)
{
  /* Check the style bits are OK */
  if (psInit->style & ~(WFORM_TABBED | WFORM_INVISIBLE | WFORM_CLICKABLE | WFORM_NOCLICKMOVE | WFORM_NOPRIMARY | WFORM_SECONDARY | WIDG_HIDDEN))
  {
    Fatal("formCreate: Unknown style bit");
    return false;
  }
  if ((psInit->style & WFORM_TABBED) && (psInit->style & (WFORM_INVISIBLE | WFORM_CLICKABLE)))
  {
    Fatal("formCreate: Tabbed form cannot be invisible or clickable");
    return false;
  }
  if ((psInit->style & WFORM_INVISIBLE) && (psInit->style & WFORM_CLICKABLE))
  {
    Fatal("formCreate: Cannot have an invisible clickable form");
    return false;
  }
  if (!(psInit->style & WFORM_CLICKABLE) && ((psInit->style & WFORM_NOPRIMARY) || (psInit->style & WFORM_SECONDARY)))
  {
    Fatal("formCreate: Cannot set keys if the form isn't clickable");
    return false;
  }

  /* Create the correct type of form */
  if (psInit->style & WFORM_TABBED)
    return formCreateTabbed((W_TABFORM**)ppsWidget, psInit);
  if (psInit->style & WFORM_CLICKABLE)
    return formCreateClickable((W_CLICKFORM**)ppsWidget, psInit);
  return formCreatePlain(ppsWidget, psInit);

  return false;
}

/* Free the memory used by a form */
void formFree(W_FORM* psWidget)
{
  if (psWidget->style & WFORM_TABBED)
    formFreeTabbed((W_TABFORM*)psWidget);
  else if (psWidget->style & WFORM_CLICKABLE)
    formFreeClickable((W_CLICKFORM*)psWidget);
  else
    formFreePlain(psWidget);
}

/* Add a widget to a form */
bool formAddWidget(W_FORM* psForm, WIDGET* psWidget, W_INIT* psInit)
{
  W_TABFORM* psTabForm;
  WIDGET** ppsList;
  W_MAJORTAB* psMajor;

  if (psForm->style & WFORM_TABBED)
  {
    psTabForm = (W_TABFORM*)psForm;
    if (psInit->majorID >= psTabForm->numMajor)
    {
      Fatal("formAddWidget: Major tab does not exist");
      return false;
    }
    psMajor = psTabForm->asMajor + psInit->majorID;
    if (psInit->minorID >= psMajor->numMinor)
    {
      Fatal("formAddWidget: Minor tab does not exist");
      return false;
    }
    ppsList = &(psMajor->asMinor[psInit->minorID].psWidgets);
    psWidget->psNext = *ppsList;
    *ppsList = psWidget;
  }
  else
  {
        psWidget->psNext = psForm->psWidgets;
    psForm->psWidgets = psWidget;
  }

  return true;
}

/* Get the button state of a click form */
uint32_t formGetClickState(W_CLICKFORM* psForm)
{
  uint32_t State = 0;

  if (psForm->state & WCLICK_GREY)
    State |= WBUT_DISABLE;

  if (psForm->state & WCLICK_LOCKED)
    State |= WBUT_LOCK;

  if (psForm->state & WCLICK_CLICKLOCK)
    State |= WBUT_CLICKLOCK;

  return State;
}

/* Set the button state of a click form */
void formSetClickState(W_CLICKFORM* psForm, uint32_t state)
{
  ASSERT_TEXT(!((state & WBUT_LOCK) && (state & WBUT_CLICKLOCK)), "widgSetButtonState: Cannot have WBUT_LOCK and WBUT_CLICKLOCK");

  if (state & WBUT_DISABLE)
    psForm->state |= WCLICK_GREY;
  else
    psForm->state &= ~WCLICK_GREY;
  if (state & WBUT_LOCK)
    psForm->state |= WCLICK_LOCKED;
  else
    psForm->state &= ~WCLICK_LOCKED;
  if (state & WBUT_CLICKLOCK)
    psForm->state |= WCLICK_CLICKLOCK;
  else
    psForm->state &= ~WCLICK_CLICKLOCK;
}

/* Return the widgets currently displayed by a form */
WIDGET* formGetWidgets(W_FORM* psWidget)
{
  W_TABFORM* psTabForm;
  W_MAJORTAB* psMajor;

  if (psWidget->style & WFORM_TABBED)
  {
    psTabForm = (W_TABFORM*)psWidget;
    psMajor = psTabForm->asMajor + psTabForm->majorT;
    return psMajor->asMinor[psTabForm->minorT].psWidgets;
  }
  return psWidget->psWidgets;
}

/* Initialize the formGetAllWidgets function */
void formInitGetAllWidgets(W_FORM* psWidget, W_FORMGETALL* psCtrl)
{
  if (psWidget->style & WFORM_TABBED)
  {
    psCtrl->psGAWList = nullptr;
    psCtrl->psGAWForm = (W_TABFORM*)psWidget;
    psCtrl->psGAWMajor = psCtrl->psGAWForm->asMajor;
    psCtrl->GAWMajor = 0;
    psCtrl->GAWMinor = 0;
  }
  else
  {
    psCtrl->psGAWList = psWidget->psWidgets;
    psCtrl->psGAWForm = nullptr;
  }
}

/* Repeated calls to this function will return widget lists
 * until all widgets in a form have been returned.
 * When a NULL list is returned, all widgets have been seen.
 */
WIDGET* formGetAllWidgets(W_FORMGETALL* psCtrl)
{
  WIDGET* psRetList;

  if (psCtrl->psGAWForm == nullptr)
  {
    /* Not a tabbed form, return the list */
    psRetList = psCtrl->psGAWList;
    psCtrl->psGAWList = nullptr;
  }
  else
  {
    /* Working with a tabbed form - search for the first widget list */
    psRetList = nullptr;
    while (psRetList == nullptr && psCtrl->GAWMajor < psCtrl->psGAWForm->numMajor)
    {
      psRetList = psCtrl->psGAWMajor->asMinor[psCtrl->GAWMinor++].psWidgets;
      if (psCtrl->GAWMinor >= psCtrl->psGAWMajor->numMinor)
      {
        psCtrl->GAWMinor = 0;
        psCtrl->GAWMajor ++;
        psCtrl->psGAWMajor ++;
      }
    }
  }

  return psRetList;
}

/* Set the current tabs for a tab form */
void widgSetTabs(W_SCREEN* psScreen, uint32_t id, uint16_t major, uint16_t minor)
{
  W_TABFORM* psForm;

  psForm = (W_TABFORM*)widgGetFromID(psScreen, id);
  if (psForm == nullptr || !(psForm->style & WFORM_TABBED))
  {
    ASSERT_TEXT(false,"widgSetTabs: couldn't find tabbed form from id");
    return;
  }
  
  if (major >= psForm->numMajor || minor >= psForm->asMajor[major].numMinor)
  {
    Fatal("widgSetTabs: invalid major or minor id");
    return;
  }

  psForm->majorT = major;
  psForm->minorT = minor;
  psForm->asMajor[major].lastMinor = minor;
}

/* Get the current tabs for a tab form */
void widgGetTabs(W_SCREEN* psScreen, uint32_t id, uint16_t* pMajor, uint16_t* pMinor)
{
  W_TABFORM* psForm;

  psForm = (W_TABFORM*)widgGetFromID(psScreen, id);
  if (psForm == nullptr || psForm->type != WIDG_FORM || !(psForm->style & WFORM_TABBED))
  {
    ASSERT_TEXT(false,"widgGetTabs: couldn't find tabbed form from id");
    return;
  }
  
  *pMajor = psForm->majorT;
  *pMinor = psForm->minorT;
}

/* Set a colour on a form */
void widgSetColour(W_SCREEN* psScreen, uint32_t id, uint32_t colour, uint8_t red, uint8_t green, uint8_t blue)
{
  W_TABFORM* psForm;

  psForm = (W_TABFORM*)widgGetFromID(psScreen, id);
  if (psForm == nullptr || psForm->type != WIDG_FORM)
  {
    ASSERT_TEXT(false,"widgSetColour: couldn't find form from id");
    return;
  }
  
  if (colour >= WCOL_MAX)
  {
    Fatal("widgSetColour: Colour id out of range");
    return;
  }
  psForm->aColours[colour] = Color::FROM_RGBA(red, green, blue, 255);
}

/* Return the origin on the form from which button locations are calculated */
void formGetOrigin(W_FORM* psWidget, int32_t* pXOrigin, int32_t* pYOrigin)
{
  W_TABFORM* psTabForm;

  
  if (psWidget->style & WFORM_TABBED)
  {
    psTabForm = (W_TABFORM*)psWidget;
    if (psTabForm->majorPos == WFORM_TABTOP)
      *pYOrigin = psTabForm->tabMajorThickness;
    else if (psTabForm->minorPos == WFORM_TABTOP)
      *pYOrigin = psTabForm->tabMinorThickness;
    else
      *pYOrigin = 0;
    if (psTabForm->majorPos == WFORM_TABLEFT)
      *pXOrigin = psTabForm->tabMajorThickness;
    else if (psTabForm->minorPos == WFORM_TABLEFT)
      *pXOrigin = psTabForm->tabMinorThickness;
    else
      *pXOrigin = 0;
    //		if ((psTabForm->majorPos == WFORM_TABTOP) ||
    //			(psTabForm->minorPos == WFORM_TABTOP))
    //		{
    //			*pYOrigin = psTabForm->tabThickness;
    //		}
    //		else
    //		{
    //			*pYOrigin = 0;
    //		}
    //		if ((psTabForm->majorPos == WFORM_TABLEFT) ||
    //			(psTabForm->minorPos == WFORM_TABLEFT))
    //		{
    //			*pXOrigin = psTabForm->tabThickness;
    //		}
    //		else
    //		{
    //			*pXOrigin = 0;
    //		}
  }
  else
  {
    *pXOrigin = 0;
    *pYOrigin = 0;
  }
}

/* Initialize a form widget before running it */
void formInitialize(W_FORM* psWidget)
{
  W_TABFORM* psTabForm;
  W_CLICKFORM* psClickForm;
  uint32_t i;

  if (psWidget->style & WFORM_TABBED)
  {
        psTabForm = (W_TABFORM*)psWidget;
    psTabForm->majorT = 0;
    psTabForm->minorT = 0;
    psTabForm->tabHiLite = static_cast<uint16_t>(-1);
    for (i = 0; i < psTabForm->numMajor; i++)
      psTabForm->asMajor[i].lastMinor = 0;
  }
  else if (psWidget->style & WFORM_CLICKABLE)
  {
        psClickForm = (W_CLICKFORM*)psWidget;
    psClickForm->state = WCLICK_NORMAL;
  }
  else
    
  psWidget->psLastHiLite = nullptr;
}

/* Choose a horizontal tab from a coordinate */
static bool formPickHTab(TAB_POS* psTabPos, int32_t x0, int32_t y0, uint32_t width, uint32_t height, uint32_t gap, uint32_t number, int32_t fx, int32_t fy)
{
  int32_t x, y1;
  uint32_t i;

#if NO_DISPLAY_SINGLE_TABS
  if (number == 1)
    /* Don't have single tabs */
    return false;
#endif

  x = x0;
  y1 = y0 + height;
  for (i = 0; i < number; i++)
  {
    //		if (fx >= x && fx <= x + (SDWORD)(width - gap) &&
    if (fx >= x && fx <= x + static_cast<int32_t>(width) && fy >= y0 && fy <= y1)
    {
      /* found a tab under the coordinate */
      psTabPos->index = i;
      psTabPos->x = x;
      psTabPos->y = y0;
      psTabPos->width = width;
      psTabPos->height = height;
      return true;
    }

    x += width + gap;
  }

  /* Didn't find any  */
  return false;
}

/* Choose a vertical tab from a coordinate */
static bool formPickVTab(TAB_POS* psTabPos, int32_t x0, int32_t y0, uint32_t width, uint32_t height, uint32_t gap, uint32_t number, int32_t fx, int32_t fy)
{
  int32_t x1, y;
  uint32_t i;

#if NO_DISPLAY_SINGLE_TABS
  if (number == 1)
    /* Don't have single tabs */
    return false;
#endif

  x1 = x0 + width;
  y = y0;
  for (i = 0; i < static_cast<int32_t>(number); i++)
  {
    if (fx >= x0 && fx <= x1 && fy >= y && fy <= y + static_cast<int32_t>(height))
    //			fy >= y && fy <= y + (SDWORD)(height - gap))
    {
      /* found a tab under the coordinate */
      psTabPos->index = i;
      psTabPos->x = x0;
      psTabPos->y = y;
      psTabPos->width = width;
      psTabPos->height = height;
      return true;
    }

    y += height + gap;
  }

  /* Didn't find any */
  return false;
}

/* Find which tab is under a form coordinate */
static bool formPickTab(W_TABFORM* psForm, uint32_t fx, uint32_t fy, TAB_POS* psTabPos)
{
  int32_t x0, y0, x1, y1;
  W_MAJORTAB* psMajor;
  int32_t xOffset, yOffset;
  int32_t xOffset2, yOffset2;

  /* Get the basic position of the form */
  x0 = 0;
  y0 = 0;
  x1 = psForm->width;
  y1 = psForm->height;

  /* Adjust for where the tabs are */
  if (psForm->majorPos == WFORM_TABLEFT)
    x0 += psForm->tabMajorThickness;
  else if (psForm->minorPos == WFORM_TABLEFT)
    x0 += psForm->tabMinorThickness;
  if (psForm->majorPos == WFORM_TABRIGHT)
    x1 -= psForm->tabMajorThickness;
  else if (psForm->minorPos == WFORM_TABRIGHT)
    x1 -= psForm->tabMinorThickness;
  if (psForm->majorPos == WFORM_TABTOP)
    y0 += psForm->tabMajorThickness;
  else if (psForm->minorPos == WFORM_TABTOP)
    y0 += psForm->tabMinorThickness;
  if (psForm->majorPos == WFORM_TABBOTTOM)
    y1 -= psForm->tabMajorThickness;
  else if (psForm->minorPos == WFORM_TABBOTTOM)
    y1 -= psForm->tabMinorThickness;

  //		/* Adjust for where the tabs are */
  //	if (psForm->majorPos == WFORM_TABLEFT || psForm->minorPos == WFORM_TABLEFT)
  //	{
  //		x0 += psForm->tabThickness;
  //	}
  //	if (psForm->majorPos == WFORM_TABRIGHT || psForm->minorPos == WFORM_TABRIGHT)
  //	{
  //		x1 -= psForm->tabThickness;
  //	}
  //	if (psForm->majorPos == WFORM_TABTOP || psForm->minorPos == WFORM_TABTOP)
  //	{
  //		y0 += psForm->tabThickness;
  //	}
  //	if (psForm->majorPos == WFORM_TABBOTTOM || psForm->minorPos == WFORM_TABBOTTOM)
  //	{
  //		y1 -= psForm->tabThickness;
  //	}

  xOffset = yOffset = 0;
  switch (psForm->minorPos)
  {
    case WFORM_TABTOP:
      yOffset = psForm->tabVertOffset;
      break;

    case WFORM_TABLEFT:
      xOffset = psForm->tabHorzOffset;
      break;

    case WFORM_TABBOTTOM:
      yOffset = psForm->tabVertOffset;
      break;

    case WFORM_TABRIGHT:
      xOffset = psForm->tabHorzOffset;
      break;
  }

  xOffset2 = yOffset2 = 0;
  /* Check the major tabs */
  switch (psForm->majorPos)
  {
    case WFORM_TABTOP:
      if (formPickHTab(psTabPos, x0 + psForm->majorOffset - xOffset, y0 - psForm->tabMajorThickness, psForm->majorSize, psForm->tabMajorThickness,
                       psForm->tabMajorGap, psForm->numMajor, fx, fy))
        return true;
      yOffset2 = -psForm->tabVertOffset;
      break;
    case WFORM_TABBOTTOM:
      if (formPickHTab(psTabPos, x0 + psForm->majorOffset - xOffset, y1, psForm->majorSize, psForm->tabMajorThickness, psForm->tabMajorGap,
                       psForm->numMajor, fx, fy))
        return true;
      break;
    case WFORM_TABLEFT:
      if (formPickVTab(psTabPos, x0 - psForm->tabMajorThickness, y0 + psForm->majorOffset - yOffset, psForm->tabMajorThickness, psForm->majorSize,
                       psForm->tabMajorGap, psForm->numMajor, fx, fy))
        return true;
      xOffset2 = psForm->tabHorzOffset;
      break;
    case WFORM_TABRIGHT:
      if (formPickVTab(psTabPos, x1, y0 + psForm->majorOffset - yOffset, psForm->tabMajorThickness, psForm->majorSize, psForm->tabMajorGap,
                       psForm->numMajor, fx, fy))
        return true;
      break;
    case WFORM_TABNONE: Fatal("formDisplayTabbed: Cannot have a tabbed form with no major tabs");
      break;
  }

  /* Draw the minor tabs */
  psMajor = psForm->asMajor + psForm->majorT;
  switch (psForm->minorPos)
  {
    case WFORM_TABTOP:
      if (formPickHTab(psTabPos, x0 + psForm->minorOffset - xOffset2, y0 - psForm->tabMinorThickness, psForm->minorSize, psForm->tabMinorThickness,
                       psForm->tabMinorGap, psMajor->numMinor, fx, fy))
      {
        psTabPos->index += psForm->numMajor;
        return true;
      }
      break;
    case WFORM_TABBOTTOM:
      if (formPickHTab(psTabPos, x0 + psForm->minorOffset - xOffset2, y1, psForm->minorSize, psForm->tabMinorThickness, psForm->tabMinorGap,
                       psMajor->numMinor, fx, fy))
      {
        psTabPos->index += psForm->numMajor;
        return true;
      }
      break;
    case WFORM_TABLEFT:
      if (formPickVTab(psTabPos, x0 + xOffset - psForm->tabMinorThickness, y0 + psForm->minorOffset - yOffset2, psForm->tabMinorThickness,
                       psForm->minorSize, psForm->tabMinorGap, psMajor->numMinor, fx, fy))
      {
        psTabPos->index += psForm->numMajor;
        return true;
      }
      break;
    case WFORM_TABRIGHT:
      if (formPickVTab(psTabPos, x1 + xOffset, y0 + psForm->minorOffset - yOffset2, psForm->tabMinorThickness, psForm->minorSize, psForm->tabMinorGap,
                       psMajor->numMinor, fx, fy))
      {
        psTabPos->index += psForm->numMajor;
        return true;
      }
      break;
    /* case WFORM_TABNONE - no minor tabs so nothing to display */
  }

  return false;
}

extern uint32_t gameTime2;

/* Run a form widget */
void formRun(W_FORM* psWidget, W_CONTEXT* psContext)
{
  int32_t mx, my;
  TAB_POS sTabPos;
  char* pTip;
  W_TABFORM* psTabForm;

  if (psWidget->style & WFORM_CLICKABLE)
    if (((W_CLICKFORM*)psWidget)->state & WCLICK_FLASH)
    {
      if (((gameTime2 / 250) % 2) == 0)
        ((W_CLICKFORM*)psWidget)->state &= ~WCLICK_FLASHON;
      else
        ((W_CLICKFORM*)psWidget)->state |= WCLICK_FLASHON;
    }

  if (psWidget->style & WFORM_TABBED)
  {
    mx = psContext->mx;
    my = psContext->my;
    psTabForm = (W_TABFORM*)psWidget;

    /* If the mouse is over the form, see if any tabs need to be hilited */
    if (mx >= 0 && mx <= psTabForm->width && my >= 0 && my <= psTabForm->height)
    {
      if (formPickTab(psTabForm, mx, my, &sTabPos))
      {
        if (psTabForm->tabHiLite != static_cast<uint16_t>(sTabPos.index))
        {
          /* Got a new tab - start the tool tip if there is one */
          psTabForm->tabHiLite = static_cast<uint16_t>(sTabPos.index);
          if (sTabPos.index >= psTabForm->numMajor)
            pTip = psTabForm->asMajor[psTabForm->majorT].asMinor[sTabPos.index - psTabForm->numMajor].pTip;
          else
            pTip = psTabForm->asMajor[sTabPos.index].pTip;
          if (pTip)
            /* Got a tip - start it off */
            TipStart((WIDGET*)psTabForm, pTip, psContext->psScreen->TipFontID, (uint32_t*)psTabForm->aColours, sTabPos.x + psContext->xOffset,
                     sTabPos.y + psContext->yOffset, sTabPos.width, sTabPos.height);
          else
            /* No tip - clear any old tip */
            tipStop((WIDGET*)psWidget);
        }
      }
      else
      {
        /* No tab - clear the tool tip */
        tipStop((WIDGET*)psWidget);
        /* And clear the hilite */
        psTabForm->tabHiLite = static_cast<uint16_t>(-1);
      }
    }
  }
}

void formSetFlash(W_FORM* psWidget)
{
  if (psWidget->style & WFORM_CLICKABLE)
    ((W_CLICKFORM*)psWidget)->state |= WCLICK_FLASH;
}

void formClearFlash(W_FORM* psWidget)
{
  if (psWidget->style & WFORM_CLICKABLE)
  {
    ((W_CLICKFORM*)psWidget)->state &= ~WCLICK_FLASH;
    ((W_CLICKFORM*)psWidget)->state &= ~WCLICK_FLASHON;
  }
}

/* Respond to a mouse click */
void formClicked(W_FORM* psWidget, uint32_t key)
{
  W_CLICKFORM* psClickForm;

  /* Stop the tip if there is one */
  tipStop((WIDGET*)psWidget);

  if (psWidget->style & WFORM_CLICKABLE)
    /* Can't click a button if it is disabled or locked down */
    if (!(((W_CLICKFORM*)psWidget)->state & (WCLICK_GREY | WCLICK_LOCKED)))
      // Check this is the correct key
      if ((!(psWidget->style & WFORM_NOPRIMARY) && key == WKEY_PRIMARY) || ((psWidget->style & WFORM_SECONDARY) && key == WKEY_SECONDARY))
      {
        ((W_CLICKFORM*)psWidget)->state &= ~WCLICK_FLASH;	// Stop it flashing
        ((W_CLICKFORM*)psWidget)->state &= ~WCLICK_FLASHON;
        ((W_CLICKFORM*)psWidget)->state |= WCLICK_DOWN;

        psClickForm = (W_CLICKFORM*)psWidget;

        if (psClickForm->AudioCallback)
          psClickForm->AudioCallback(psClickForm->ClickedAudioID);
      }
}

/* Respond to a mouse form up */
void formReleased(W_FORM* psWidget, uint32_t key, W_CONTEXT* psContext)
{
  W_TABFORM* psTabForm;
  W_CLICKFORM* psClickForm;
  TAB_POS sTabPos;

  if (psWidget->style & WFORM_TABBED)
  {
    psTabForm = (W_TABFORM*)psWidget;
    /* See if a tab has been clicked on */
    if (formPickTab(psTabForm, psContext->mx, psContext->my, &sTabPos))
    {
      if (sTabPos.index >= psTabForm->numMajor)
      {
        /* Clicked on a minor tab */
        psTabForm->minorT = static_cast<uint16_t>(sTabPos.index - psTabForm->numMajor);
        psTabForm->asMajor[psTabForm->majorT].lastMinor = psTabForm->minorT;
        widgSetReturn((WIDGET*)psWidget);
      }
      else
      {
        /* Clicked on a major tab */
        psTabForm->majorT = static_cast<uint16_t>(sTabPos.index);
        psTabForm->minorT = psTabForm->asMajor[sTabPos.index].lastMinor;
        widgSetReturn((WIDGET*)psWidget);
      }
    }
  }
  else if (psWidget->style & WFORM_CLICKABLE)
  {
    psClickForm = (W_CLICKFORM*)psWidget;
    if (psClickForm->state & WCLICK_DOWN)
      // Check this is the correct key
      if ((!(psWidget->style & WFORM_NOPRIMARY) && key == WKEY_PRIMARY) || ((psWidget->style & WFORM_SECONDARY) && key == WKEY_SECONDARY))
      {
        widgSetReturn((WIDGET*)psClickForm);
        psClickForm->state &= ~WCLICK_DOWN;
      }
  }
}

/* Respond to a mouse moving over a form */
void formHiLite(W_FORM* psWidget, W_CONTEXT* psContext)
{
  W_CLICKFORM* psClickForm;

  if (psWidget->style & WFORM_CLICKABLE)
  {
    psClickForm = (W_CLICKFORM*)psWidget;

    psClickForm->state |= WCLICK_HILITE;

    /* If there is a tip string start the tool tip */
    if (psClickForm->pTip)
      TipStart((WIDGET*)psClickForm, psClickForm->pTip, psContext->psScreen->TipFontID, (uint32_t*)psContext->psForm->aColours,
               psWidget->x + psContext->xOffset, psWidget->y + psContext->yOffset, psWidget->width, psWidget->height);

    if (psClickForm->AudioCallback)
      psClickForm->AudioCallback(psClickForm->HilightAudioID);
  }
}

/* Respond to the mouse moving off a form */
void formHiLiteLost(W_FORM* psWidget, W_CONTEXT* psContext)
{
  /* If one of the widgets were hilited that has to loose it as well */
  if (psWidget->psLastHiLite != nullptr)
    widgHiLiteLost(psWidget->psLastHiLite, psContext);
  if (psWidget->style & WFORM_TABBED)
    ((W_TABFORM*)psWidget)->tabHiLite = static_cast<uint16_t>(-1);
  if (psWidget->style & WFORM_CLICKABLE)
    ((W_CLICKFORM*)psWidget)->state &= ~(WCLICK_DOWN | WCLICK_HILITE);
  /* Clear the tool tip if there is one */
  tipStop((WIDGET*)psWidget);
}

/* Display a form */
void formDisplay(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  uint32_t x0, y0, x1, y1;

  if (!(psWidget->style & WFORM_INVISIBLE))
  {
    x0 = psWidget->x + xOffset;
    y0 = psWidget->y + yOffset;
    x1 = x0 + psWidget->width;
    y1 = y0 + psWidget->height;

    Renderer::DrawFilledBoxIndex(x0 + 1, y0 + 1, x1 - 1, y1 - 1, WCOL_BKGRND);
    iV_Line(x0, y1, x0, y0, *(pColours + WCOL_LIGHT));
    iV_Line(x0, y0, x1, y0, *(pColours + WCOL_LIGHT));
    iV_Line(x1, y0, x1, y1, *(pColours + WCOL_DARK));
    iV_Line(x1, y1, x0, y1, *(pColours + WCOL_DARK));
  }
}

/* Display a clickable form */
void formDisplayClickable(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  uint32_t x0, y0, x1, y1;
  W_CLICKFORM* psForm;

  psForm = (W_CLICKFORM*)psWidget;
  x0 = psWidget->x + xOffset;
  y0 = psWidget->y + yOffset;
  x1 = x0 + psWidget->width;
  y1 = y0 + psWidget->height;

  /* Fill the background */
  Renderer::DrawFilledBoxIndex(x0 + 1, y0 + 1, x1 - 1, y1 - 1, WCOL_BKGRND);

  /* Display the border */
  if (psForm->state & (WCLICK_DOWN | WCLICK_LOCKED | WCLICK_CLICKLOCK))
  {
    /* Form down */
    iV_Line(x0, y1, x0, y0, *(pColours + WCOL_DARK));
    iV_Line(x0, y0, x1, y0, *(pColours + WCOL_DARK));
    iV_Line(x1, y0, x1, y1, *(pColours + WCOL_LIGHT));
    iV_Line(x1, y1, x0, y1, *(pColours + WCOL_LIGHT));
  }
  else
  {
    /* Form up */
    iV_Line(x0, y1, x0, y0, *(pColours + WCOL_LIGHT));
    iV_Line(x0, y0, x1, y0, *(pColours + WCOL_LIGHT));
    iV_Line(x1, y0, x1, y1, *(pColours + WCOL_DARK));
    iV_Line(x1, y1, x0, y1, *(pColours + WCOL_DARK));
  }
}

/* Draw top tabs */
static void formDisplayTTabs(W_TABFORM* psForm, int32_t x0, int32_t y0, uint32_t width, uint32_t height, uint32_t number, uint32_t selected, uint32_t hilite,
                             uint32_t* pColours, uint32_t TabType, uint32_t TabGap)
{
  int32_t x, x1, y1;
  uint32_t i;

#if NO_DISPLAY_SINGLE_TABS
  if (number == 1)
    /* Don't display single tabs */
    return;
#endif

  x = x0 + 2;
  x1 = x + width - 2;
  y1 = y0 + height;
  for (i = 0; i < number; i++)
  {
    if (psForm->pTabDisplay)
      psForm->pTabDisplay((WIDGET*)psForm, TabType,WFORM_TABTOP, i, i == selected, i == hilite, x, y0, width, height);
    else
    {
      if (i == selected)
      {
        /* Fill in the tab */
        Renderer::DrawFilledBoxIndex(x + 1, y0 + 1, x1 - 1, y1, WCOL_BKGRND);
        /* Draw the outline */
        iV_Line(x, y0 + 2, x, y1 - 1, *(pColours + WCOL_LIGHT));
        iV_Line(x, y0 + 2, x + 2, y0, *(pColours + WCOL_LIGHT));
        iV_Line(x + 2, y0, x1 - 1, y0, *(pColours + WCOL_LIGHT));
        iV_Line(x1, y0 + 1, x1, y1, *(pColours + WCOL_DARK));
      }
      else
      {
        /* Fill in the tab */
        Renderer::DrawFilledBoxIndex(x + 1, y0 + 2, x1 - 1, y1 - 1, WCOL_BKGRND);
        /* Draw the outline */
        iV_Line(x, y0 + 3, x, y1 - 1, *(pColours + WCOL_LIGHT));
        iV_Line(x, y0 + 3, x + 2, y0 + 1, *(pColours + WCOL_LIGHT));
        iV_Line(x + 2, y0 + 1, x1 - 1, y0 + 1, *(pColours + WCOL_LIGHT));
        iV_Line(x1, y0 + 2, x1, y1 - 1, *(pColours + WCOL_DARK));
      }
      if (i == hilite)
        /* Draw the hilite box */
        iV_Box(x + 2, y0 + 4, x1 - 3, y1 - 3, *(pColours + WCOL_HILITE));
    }
    x += width + TabGap;
    x1 += width + TabGap;
  }
}

/* Draw bottom tabs */
static void formDisplayBTabs(W_TABFORM* psForm, int32_t x0, int32_t y0, uint32_t width, uint32_t height, uint32_t number, uint32_t selected, uint32_t hilite,
                             uint32_t* pColours, uint32_t TabType, uint32_t TabGap)
{
  int32_t x, x1, y1;
  uint32_t i;

#if NO_DISPLAY_SINGLE_TABS
  if (number == 1)
    /* Don't display single tabs */
    return;
#endif

  x = x0 + 2;
  x1 = x + width - 2;
  y1 = y0 + height;
  for (i = 0; i < number; i++)
  {
    if (psForm->pTabDisplay)
      psForm->pTabDisplay((WIDGET*)psForm, TabType,WFORM_TABBOTTOM, i, i == selected, i == hilite, x, y0, width, height);
    else
    {
      if (i == selected)
      {
        /* Fill in the tab */
        Renderer::DrawFilledBoxIndex(x + 1, y0, x1 - 1, y1 - 1, WCOL_BKGRND);
        /* Draw the outline */
        iV_Line(x, y0, x, y1 - 1, *(pColours + WCOL_LIGHT));
        iV_Line(x, y1, x1 - 3, y1, *(pColours + WCOL_DARK));
        iV_Line(x1 - 2, y1, x1, y1 - 2, *(pColours + WCOL_DARK));
        iV_Line(x1, y1 - 3, x1, y0 + 1, *(pColours + WCOL_DARK));
      }
      else
      {
        /* Fill in the tab */
        Renderer::DrawFilledBoxIndex(x + 1, y0 + 1, x1 - 1, y1 - 2, WCOL_BKGRND);
        /* Draw the outline */
        iV_Line(x, y0 + 1, x, y1 - 1, *(pColours + WCOL_LIGHT));
        iV_Line(x + 1, y1 - 1, x1 - 3, y1 - 1, *(pColours + WCOL_DARK));
        iV_Line(x1 - 2, y1 - 1, x1, y1 - 3, *(pColours + WCOL_DARK));
        iV_Line(x1, y1 - 4, x1, y0 + 1, *(pColours + WCOL_DARK));
      }
      if (i == hilite)
        /* Draw the hilite box */
        iV_Box(x + 2, y0 + 3, x1 - 3, y1 - 4, *(pColours + WCOL_HILITE));
    }
    x += width + TabGap;
    x1 += width + TabGap;
  }
}

/* Draw left tabs */
static void formDisplayLTabs(W_TABFORM* psForm, int32_t x0, int32_t y0, uint32_t width, uint32_t height, uint32_t number, uint32_t selected, uint32_t hilite,
                             uint32_t* pColours, uint32_t TabType, uint32_t TabGap)
{
  int32_t x1, y, y1;
  uint32_t i;

#if NO_DISPLAY_SINGLE_TABS
  if (number == 1)
    /* Don't display single tabs */
    return;
#endif

  x1 = x0 + width;
  y = y0 + 2;
  y1 = y + height - 2;
  for (i = 0; i < static_cast<int32_t>(number); i++)
  {
    if (psForm->pTabDisplay)
      psForm->pTabDisplay((WIDGET*)psForm, TabType,WFORM_TABLEFT, i, i == selected, i == hilite, x0, y, width, height);
    else
    {
      if (i == selected)
      {
        /* Fill in the tab */
        Renderer::DrawFilledBoxIndex(x0 + 1, y + 1, x1, y1 - 1, WCOL_BKGRND);
        /* Draw the outline */
        iV_Line(x0, y, x1 - 1, y, *(pColours + WCOL_LIGHT));
        iV_Line(x0, y + 1, x0, y1 - 2, *(pColours + WCOL_LIGHT));
        iV_Line(x0 + 1, y1 - 1, x0 + 2, y1, *(pColours + WCOL_DARK));
        iV_Line(x0 + 3, y1, x1, y1, *(pColours + WCOL_DARK));
      }
      else
      {
        /* Fill in the tab */
        Renderer::DrawFilledBoxIndex(x0 + 2, y + 1, x1 - 1, y1 - 1, WCOL_BKGRND);
        /* Draw the outline */
        iV_Line(x0 + 1, y, x1 - 1, y, *(pColours + WCOL_LIGHT));
        iV_Line(x0 + 1, y + 1, x0 + 1, y1 - 2, *(pColours + WCOL_LIGHT));
        iV_Line(x0 + 2, y1 - 1, x0 + 3, y1, *(pColours + WCOL_DARK));
        iV_Line(x0 + 4, y1, x1 - 1, y1, *(pColours + WCOL_DARK));
      }
      if (i == hilite)
        iV_Box(x0 + 4, y + 2, x1 - 2, y1 - 3, *(pColours + WCOL_HILITE));
    }
    y += height + TabGap;
    y1 += height + TabGap;
  }
}

/* Draw right tabs */
static void formDisplayRTabs(W_TABFORM* psForm, int32_t x0, int32_t y0, uint32_t width, uint32_t height, uint32_t number, uint32_t selected, uint32_t hilite,
                             uint32_t* pColours, uint32_t TabType, uint32_t TabGap)
{
  int32_t x1, y, y1;
  uint32_t i;

#if NO_DISPLAY_SINGLE_TABS
  if (number == 1)
    /* Don't display single tabs */
    return;
#endif

  x1 = x0 + width;
  y = y0 + 2;
  y1 = y + height - 2;
  for (i = 0; i < static_cast<int32_t>(number); i++)
  {
    if (psForm->pTabDisplay)
      psForm->pTabDisplay((WIDGET*)psForm, TabType,WFORM_TABRIGHT, i, i == selected, i == hilite, x0, y, width, height);
    else
    {
      if (i == selected)
      {
        /* Fill in the tab */
        Renderer::DrawFilledBoxIndex(x0, y + 1, x1 - 1, y1 - 1, *(pColours + WCOL_BKGRND));
        /* Draw the outline */
        iV_Line(x0, y, x1 - 1, y, *(pColours + WCOL_LIGHT));
        iV_Line(x1, y, x1, y1 - 2, *(pColours + WCOL_DARK));
        iV_Line(x1 - 1, y1 - 1, x1 - 2, y1, *(pColours + WCOL_DARK));
        iV_Line(x1 - 3, y1, x0, y1, *(pColours + WCOL_DARK));
      }
      else
      {
        /* Fill in the tab */
        Renderer::DrawFilledBoxIndex(x0 + 1, y + 1, x1 - 2, y1 - 1, *(pColours + WCOL_BKGRND));
        /* Draw the outline */
        iV_Line(x0 + 1, y, x1 - 1, y, *(pColours + WCOL_LIGHT));
        iV_Line(x1 - 1, y, x1 - 1, y1 - 2, *(pColours + WCOL_DARK));
        iV_Line(x1 - 2, y1 - 1, x1 - 3, y1, *(pColours + WCOL_DARK));
        iV_Line(x1 - 4, y1, x0 + 1, y1, *(pColours + WCOL_DARK));
      }
      if (i == hilite)
        iV_Box(x0 + 2, y + 2, x1 - 4, y1 - 3, *(pColours + WCOL_HILITE));
    }
    y += height + TabGap;
    y1 += height + TabGap;
  }
}

/* Display a tabbed form */
void formDisplayTabbed(WIDGET* psWidget, uint32_t xOffset, uint32_t yOffset, uint32_t* pColours)
{
  uint32_t x0, y0, x1, y1;
  W_TABFORM* psForm;
  W_MAJORTAB* psMajor;

  psForm = (W_TABFORM*)psWidget;

  /* Get the basic position of the form */
  x0 = psForm->x + xOffset;
  y0 = psForm->y + yOffset;
  x1 = x0 + psForm->width;
  y1 = y0 + psForm->height;

  /* Adjust for where the tabs are */
  if (psForm->majorPos == WFORM_TABLEFT)
    x0 += psForm->tabMajorThickness - psForm->tabHorzOffset;
  else if (psForm->minorPos == WFORM_TABLEFT)
    x0 += psForm->tabMinorThickness - psForm->tabHorzOffset;
  if (psForm->majorPos == WFORM_TABRIGHT)
    x1 -= psForm->tabMajorThickness - psForm->tabHorzOffset;
  else if (psForm->minorPos == WFORM_TABRIGHT)
    x1 -= psForm->tabMinorThickness - psForm->tabHorzOffset;
  if (psForm->majorPos == WFORM_TABTOP)
    y0 += psForm->tabMajorThickness - psForm->tabVertOffset;
  else if (psForm->minorPos == WFORM_TABTOP)
    y0 += psForm->tabMinorThickness - psForm->tabVertOffset;
  if (psForm->majorPos == WFORM_TABBOTTOM)
    y1 -= psForm->tabMajorThickness - psForm->tabVertOffset;
  else if (psForm->minorPos == WFORM_TABBOTTOM)
    y1 -= psForm->tabMinorThickness - psForm->tabVertOffset;

  /* Adjust for where the tabs are */
  //	if (psForm->majorPos == WFORM_TABLEFT || psForm->minorPos == WFORM_TABLEFT)
  //	{
  //		x0 += psForm->tabThickness - psForm->tabHorzOffset;
  //	}
  //	if (psForm->majorPos == WFORM_TABRIGHT || psForm->minorPos == WFORM_TABRIGHT)
  //	{
  //		x1 -= psForm->tabThickness - psForm->tabHorzOffset;
  //	}
  //	if (psForm->majorPos == WFORM_TABTOP || psForm->minorPos == WFORM_TABTOP)
  //	{
  //		y0 += psForm->tabThickness - psForm->tabVertOffset;
  //	}
  //	if (psForm->majorPos == WFORM_TABBOTTOM || psForm->minorPos == WFORM_TABBOTTOM)
  //	{
  //		y1 -= psForm->tabThickness - psForm->tabVertOffset;
  //	}

  if (psForm->pFormDisplay)
    psForm->pFormDisplay((WIDGET*)psForm, xOffset, yOffset, (uint32_t*)psForm->aColours);
  else
  {
    /* Draw the form outline */
    if (!(psForm->style & WFORM_INVISIBLE))
    {
      Renderer::DrawFilledBoxIndex(x0, y0, x1, y1, WCOL_BKGRND);
      iV_Line(x0, y1, x0, y0, *(pColours + WCOL_LIGHT));
      iV_Line(x0, y0, x1, y0, *(pColours + WCOL_LIGHT));
      iV_Line(x1, y0, x1, y1, *(pColours + WCOL_DARK));
      iV_Line(x1, y1, x0, y1, *(pColours + WCOL_DARK));
    }
  }

  /* Draw the major tabs */
  switch (psForm->majorPos)
  {
    case WFORM_TABTOP:
      formDisplayTTabs(psForm, x0 + psForm->majorOffset, y0 - psForm->tabMajorThickness + psForm->tabVertOffset, psForm->majorSize,
                       psForm->tabMajorThickness, psForm->numMajor, psForm->majorT, psForm->tabHiLite, pColours,TAB_MAJOR, psForm->tabMajorGap);
      break;
    case WFORM_TABBOTTOM:
      formDisplayBTabs(psForm, x0 + psForm->majorOffset, y1 + psForm->tabVertOffset, psForm->majorSize, psForm->tabMajorThickness, psForm->numMajor,
                       psForm->majorT, psForm->tabHiLite, pColours,TAB_MAJOR, psForm->tabMajorGap);
      break;
    case WFORM_TABLEFT:
      formDisplayLTabs(psForm, x0 - psForm->tabMajorThickness + psForm->tabHorzOffset, y0 + psForm->majorOffset, psForm->tabMajorThickness,
                       psForm->majorSize, psForm->numMajor, psForm->majorT, psForm->tabHiLite, pColours,TAB_MAJOR, psForm->tabMajorGap);
      break;
    case WFORM_TABRIGHT:
      formDisplayRTabs(psForm, x1 - psForm->tabHorzOffset, y0 + psForm->majorOffset, psForm->tabMajorThickness, psForm->majorSize, psForm->numMajor,
                       psForm->majorT, psForm->tabHiLite, pColours,TAB_MAJOR, psForm->tabMajorGap);
      break;
    case WFORM_TABNONE: Fatal("formDisplayTabbed: Cannot have a tabbed form with no major tabs");
      break;
  }

  /* Draw the minor tabs */
  psMajor = psForm->asMajor + psForm->majorT;
  switch (psForm->minorPos)
  {
    case WFORM_TABTOP:
      formDisplayTTabs(psForm, x0 + psForm->minorOffset, y0 - psForm->tabMinorThickness + psForm->tabVertOffset, psForm->minorSize,
                       psForm->tabMinorThickness, psMajor->numMinor, psForm->minorT, psForm->tabHiLite - psForm->numMajor, pColours,TAB_MINOR,
                       psForm->tabMinorGap);
      break;
    case WFORM_TABBOTTOM:
      formDisplayBTabs(psForm, x0 + psForm->minorOffset, y1 + psForm->tabVertOffset, psForm->minorSize, psForm->tabMinorThickness, psMajor->numMinor,
                       psForm->minorT, psForm->tabHiLite - psForm->numMajor, pColours,TAB_MINOR, psForm->tabMinorGap);
      break;
    case WFORM_TABLEFT:
      formDisplayLTabs(psForm, x0 - psForm->tabMinorThickness + psForm->tabHorzOffset + psForm->minorOffset, y0 + psForm->minorOffset,
                       psForm->tabMinorThickness, psForm->minorSize, psMajor->numMinor, psForm->minorT, psForm->tabHiLite - psForm->numMajor,
                       pColours,TAB_MINOR, psForm->tabMinorGap);
      break;
    case WFORM_TABRIGHT:
      formDisplayRTabs(psForm, x1 + psForm->tabHorzOffset, y0 + psForm->minorOffset, psForm->tabMinorThickness, psForm->minorSize, psMajor->numMinor,
                       psForm->minorT, psForm->tabHiLite - psForm->numMajor, pColours,TAB_MINOR, psForm->tabMinorGap);
      break;
    /* case WFORM_TABNONE - no minor tabs so nothing to display */
  }
}
