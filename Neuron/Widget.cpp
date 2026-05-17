#include "pch.h"
#include "Widget.h"
#include "Bar.h"
#include "Button.h"
#include "EditBox.h"
#include "Form.h"
#include "FrameInt.h"
#include "Label.h"
#include "Slider.h"
#include "Tip.h"
#include "WidgInt.h"

/* The initial and extension number of strings to allocate in the string heap */
#define WIDG_STRINIT		100
#define WIDG_STREXT			10

/* the widget to be returned by widgRunScreen */
static WIDGET *psRetWidget;

static bool bWidgetsActive = true;

/* The widget the mouse is over this update */
static WIDGET *psMouseOverWidget;

static uint32_t pressed, released;

static WIDGET_AUDIOCALLBACK AudioCallback = nullptr;
static int16_t HilightAudioID = -1;
static int16_t ClickedAudioID = -1;

/* Function prototypes */
void widgHiLite(WIDGET *psWidget, W_CONTEXT *psContext);
void widgHiLiteLost(WIDGET *psWidget, W_CONTEXT *psContext);
static void widgClicked(WIDGET *psWidget, uint32_t key, W_CONTEXT *psContext);
static void widgReleased(WIDGET *psWidget, uint32_t key, W_CONTEXT *psContext);
static void widgRun(WIDGET *psWidget, W_CONTEXT *psContext);
static void widgDisplayForm(W_FORM *psForm, uint32_t xOffset, uint32_t yOffset);

/* Buffer to return strings in */
static char aStringRetBuffer[WIDG_MAXSTR];

/* Initialize the widget module */
bool widgInitialize(W_HEAPINIT *psInit)
{

  tipInitialize();

  psInit = psInit;
  return true;
}

// Reset the widgets.
//
void widgReset(void) { tipInitialize(); }

/* Shut down the widget module */
void widgShutDown(void) {}

/* Get a string from the string heap */
bool widgAllocString(char **ppStr)
{
  *ppStr = static_cast<char *>(malloc(WIDG_MAXSTR));
  if (!*ppStr) return false;

  return true;
}

/* Copy one string to another
 * The string to copy will be truncated if it is longer than WIDG_MAXSTR.
 */
void widgCopyString(char *pDest, const char *pSrc)
{
  /* See if we need to clip the string, then copy */
  if (strlen(pSrc) >= WIDG_MAXSTR)
  {
    memcpy(pDest, pSrc, WIDG_MAXSTR - 1);
    *(pDest + WIDG_MAXSTR - 1) = 0;
  }
  else strcpy(pDest, pSrc);
}

/* Get a string from the heap and copy in some data.
 * The string to copy will be truncated if it is too long.
 */
bool widgAllocCopyString(char **ppDest, char *pSrc)
{
  *ppDest = static_cast<char *>(malloc(WIDG_MAXSTR));
  if (!*ppDest)
  {
    *ppDest = nullptr;
    return false;
  }

  widgCopyString(*ppDest, pSrc);

  return true;
}

/* Return a string to the string heap */
void widgFreeString(char *pStr) { free(pStr); }

/* Create an empty widget screen */
bool widgCreateScreen(W_SCREEN **ppsScreen)
{
  W_FORM *psForm;
  W_FORMINIT sInit;

  *ppsScreen = static_cast<W_SCREEN *>(malloc(sizeof(W_SCREEN)));
  if (*ppsScreen == nullptr)
  {
    Fatal("Out of memory");
    return false;
  }

  memset(&sInit, 0, sizeof(W_FORMINIT));
  sInit.id = 0;
  sInit.style = WFORM_PLAIN | WFORM_INVISIBLE;
  sInit.x = 0;
  sInit.y = 0;
  sInit.width = static_cast<uint16_t>(screenWidth - 1);
  sInit.height = static_cast<uint16_t>(screenHeight - 1);
  if (!formCreate(&psForm, &sInit)) return false;

  (*ppsScreen)->psForm = static_cast<WIDGET *>(psForm);
  (*ppsScreen)->psFocus = nullptr;
  (*ppsScreen)->TipFontID = 0;

  return true;
}

/* Release a list of widgets */
void widgReleaseWidgetList(WIDGET *psWidgets)
{
  WIDGET *psCurr, *psNext;

  for (psCurr = psWidgets; psCurr; psCurr = psNext)
  {
    psNext = psCurr->psNext;
    switch (psCurr->type)
    {
      case WIDG_FORM:
        formFree(static_cast<W_FORM *>(psCurr));
        break;
      case WIDG_LABEL:
        labelFree(static_cast<W_LABEL *>(psCurr));
        break;
      case WIDG_BUTTON:
        buttonFree(static_cast<W_BUTTON *>(psCurr));
        break;
      case WIDG_EDITBOX:
        editBoxFree(static_cast<W_EDITBOX *>(psCurr));
        break;
      case WIDG_BARGRAPH:
        barGraphFree(static_cast<W_BARGRAPH *>(psCurr));
        break;
      case WIDG_SLIDER:
        sliderFree(static_cast<W_SLIDER *>(psCurr));
        break;
      default: ASSERT_TEXT(false, "widgReleaseWidgetList: Unknown widget type");
        break;
    }
  }
}

/* Release a screen and all its associated data */
void widgReleaseScreen(W_SCREEN *psScreen)
{

  formFree(static_cast<W_FORM *>(psScreen->psForm));

  free(psScreen);
}

/* Release a widget */
void widgRelease(WIDGET *psWidget)
{
  switch (psWidget->type)
  {
    case WIDG_FORM:
      formFree(static_cast<W_FORM *>(psWidget));
      break;
    case WIDG_LABEL:
      labelFree(static_cast<W_LABEL *>(psWidget));
      break;
    case WIDG_BUTTON:
      buttonFree(static_cast<W_BUTTON *>(psWidget));
      break;
    case WIDG_EDITBOX:
      editBoxFree(static_cast<W_EDITBOX *>(psWidget));
      break;
    case WIDG_BARGRAPH:
      barGraphFree(static_cast<W_BARGRAPH *>(psWidget));
      break;
    case WIDG_SLIDER:
      sliderFree(static_cast<W_SLIDER *>(psWidget));
      break;
    default: ASSERT_TEXT(false, "widgRelease: Unknown widget type");
      break;
  }
}

/* Check whether an ID has been used on a form */
static bool widgCheckIDForm(W_FORM *psForm, uint32_t id)
{
  WIDGET *psCurr;
  W_FORMGETALL sGetAll;

  /* Check the widgets on the form */
  formInitGetAllWidgets(psForm, &sGetAll);
  psCurr = formGetAllWidgets(&sGetAll);
  while (psCurr != nullptr)
  {
    if (psCurr->id == id) return true;

    if (psCurr->type == WIDG_FORM)
    {
      /* Another form so recurse */
      if (widgCheckIDForm(static_cast<W_FORM *>(psCurr), id)) return true;
    }

    psCurr = psCurr->psNext;
    if (!psCurr)
      /* Got to the end of this list see if there is another */
      psCurr = formGetAllWidgets(&sGetAll);
  }

  return false;
}

/* Set the tool tip font for a screen */
void widgSetTipFont(W_SCREEN *psScreen, int FontID) { psScreen->TipFontID = FontID; }

/* Add a form to the widget screen */
bool widgAddForm(W_SCREEN *psScreen, W_FORMINIT *psInit)
{
  W_FORM *psParent, *psForm;

  if (widgCheckIDForm(static_cast<W_FORM *>(psScreen->psForm), psInit->id))
  {
    Fatal("widgAddForm: ID number has already been used");
    return false;
  }

  /* Find the form to add the widget to */
  if (psInit->formID == 0)
  /* Add to the base form */
    psParent = static_cast<W_FORM *>(psScreen->psForm);
  else
  {
    psParent = static_cast<W_FORM *>(widgGetFromID(psScreen, psInit->formID));
    if (!psParent || psParent->type != WIDG_FORM)
    {
      Fatal("widgAddForm: Could not find parent form from formID");
      return false;
    }
  }

  /* Create the form structure */
  if (!formCreate(&psForm, psInit)) return false;

  /* Add it to the screen */
  if (!formAddWidget(psParent, psForm, (W_INIT *) psInit)) return false;

  return true;
}

/* Add a label to the widget screen */
bool widgAddLabel(W_SCREEN *psScreen, W_LABINIT *psInit)
{
  W_LABEL *psLabel;
  W_FORM *psForm;

  if (widgCheckIDForm(static_cast<W_FORM *>(psScreen->psForm), psInit->id))
  {
    Fatal("widgAddLabel: ID number has already been used");
    return false;
  }

  /* Find the form to put the button on */
  if (psInit->formID == 0) psForm = static_cast<W_FORM *>(psScreen->psForm);
  else
  {
    psForm = static_cast<W_FORM *>(widgGetFromID(psScreen, psInit->formID));
    if (psForm == nullptr || psForm->type != WIDG_FORM)
    {
      Fatal("widgAddLabel: Could not find parent form from formID");
      return false;
    }
  }

  /* Create the button structure */
  if (!labelCreate(&psLabel, psInit)) return false;

  /* Add it to the form */
  if (!formAddWidget(psForm, psLabel, (W_INIT *) psInit)) return false;

  return true;
}

/* Add a button to the widget screen */
bool widgAddButton(W_SCREEN *psScreen, W_BUTINIT *psInit)
{
  W_BUTTON *psButton;
  W_FORM *psForm;

  if (widgCheckIDForm(static_cast<W_FORM *>(psScreen->psForm), psInit->id))
  {
    Fatal("widgAddButton: ID number has already been used");
    return false;
  }

  /* Find the form to put the button on */
  if (psInit->formID == 0) psForm = static_cast<W_FORM *>(psScreen->psForm);
  else
  {
    psForm = static_cast<W_FORM *>(widgGetFromID(psScreen, psInit->formID));
    if (psForm == nullptr || psForm->type != WIDG_FORM)
    {
      Fatal("widgAddButton: Could not find parent form from formID");
      return false;
    }
  }

  /* Create the button structure */
  if (!buttonCreate(&psButton, psInit)) return false;

  /* Add it to the form */
  if (!formAddWidget(psForm, psButton, (W_INIT *) psInit)) return false;

  return true;
}

/* Add an edit box to the widget screen */
bool widgAddEditBox(W_SCREEN *psScreen, W_EDBINIT *psInit)
{
  W_EDITBOX *psEdBox;
  W_FORM *psForm;

  if (widgCheckIDForm(static_cast<W_FORM *>(psScreen->psForm), psInit->id))
  {
    Fatal("widgAddEditBox: ID number has already been used");
    return false;
  }

  /* Find the form to put the edit box on */
  if (psInit->formID == 0) psForm = static_cast<W_FORM *>(psScreen->psForm);
  else
  {
    psForm = static_cast<W_FORM *>(widgGetFromID(psScreen, psInit->formID));
    if (!psForm || psForm->type != WIDG_FORM)
    {
      Fatal("widgAddEditBox: Could not find parent form from formID");
      return false;
    }
  }

  /* Create the edit box structure */
  if (!editBoxCreate(&psEdBox, psInit)) return false;

  /* Add it to the form */
  if (!formAddWidget(psForm, psEdBox, (W_INIT *) psInit)) return false;

  return true;
}

/* Add a bar graph to the widget screen */
bool widgAddBarGraph(W_SCREEN *psScreen, W_BARINIT *psInit)
{
  W_BARGRAPH *psBarGraph;
  W_FORM *psForm;

  if (widgCheckIDForm(static_cast<W_FORM *>(psScreen->psForm), psInit->id))
  {
    Fatal("widgAddBarGraph: ID number has already been used");
    return false;
  }

  /* Find the form to put the bar graph on */
  if (psInit->formID == 0) psForm = static_cast<W_FORM *>(psScreen->psForm);
  else
  {
    psForm = static_cast<W_FORM *>(widgGetFromID(psScreen, psInit->formID));
    if (!psForm || psForm->type != WIDG_FORM)
    {
      Fatal("widgAddBarGraph: Could not find parent form from formID");
      return false;
    }
  }

  /* Create the bar graph structure */
  if (!barGraphCreate(&psBarGraph, psInit)) return false;

  /* Add it to the form */
  if (!formAddWidget(psForm, psBarGraph, (W_INIT *) psInit)) return false;

  return true;
}

/* Add a slider to a form */
bool widgAddSlider(W_SCREEN *psScreen, W_SLDINIT *psInit)
{
  W_SLIDER *psSlider;
  W_FORM *psForm;

  if (widgCheckIDForm(static_cast<W_FORM *>(psScreen->psForm), psInit->id))
  {
    Fatal("widgSlider: ID number has already been used");
    return false;
  }

  /* Find the form to put the slider on */
  if (psInit->formID == 0) psForm = static_cast<W_FORM *>(psScreen->psForm);
  else
  {
    psForm = static_cast<W_FORM *>(widgGetFromID(psScreen, psInit->formID));
    if (!psForm || psForm->type != WIDG_FORM)
    {
      Fatal("widgAddSlider: Could not find parent form from formID");
      return false;
    }
  }

  /* Create the slider structure */
  if (!sliderCreate(&psSlider, psInit)) return false;

  /* Add it to the form */
  if (!formAddWidget(psForm, psSlider, (W_INIT *) psInit)) return false;

  return true;
}

/* Delete a widget from a form */
bool widgDeleteFromForm(W_FORM *psForm, uint32_t id, W_CONTEXT *psContext)
{
  WIDGET *psPrev = nullptr, *psCurr, *psNext;
  W_TABFORM *psTabForm;
  uint32_t minor, major;
  W_MAJORTAB *psMajor;
  W_MINORTAB *psMinor;
  W_CONTEXT sNewContext;

  /* Clear the last hilite if necessary */
  if ((psForm->psLastHiLite != nullptr) && (psForm->psLastHiLite->id == id))
  {
    widgHiLiteLost(psForm->psLastHiLite, psContext);
    psForm->psLastHiLite = nullptr;
  }

  if (psForm->style & WFORM_TABBED)
  {
    psTabForm = static_cast<W_TABFORM *>(psForm);

    /* loop through all the tabs */
    psMajor = psTabForm->asMajor;
    for (major = 0; major < psTabForm->numMajor; major++)
    {
      psMinor = psMajor->asMinor;
      for (minor = 0; minor < psMajor->numMinor; minor++)
      {
        if (psMinor->psWidgets && psMinor->psWidgets->id == id)
        {
          /* The widget is the first on this tab */
          psNext = psMinor->psWidgets->psNext;
          widgRelease(psMinor->psWidgets);
          psMinor->psWidgets = psNext;

          return true;
        }
        for (psCurr = psMinor->psWidgets; psCurr; psCurr = psCurr->psNext)
        {
          if (psCurr->id == id)
          {
            psPrev->psNext = psCurr->psNext;
            widgRelease(psCurr);

            return true;
          }
          if (psCurr->type == WIDG_FORM)
          {
            /* Recurse down to other form */
            sNewContext.psScreen = psContext->psScreen;
            sNewContext.psForm = static_cast<W_FORM *>(psCurr);
            sNewContext.xOffset = psContext->xOffset - psCurr->x;
            sNewContext.yOffset = psContext->yOffset - psCurr->y;
            sNewContext.mx = psContext->mx - psCurr->x;
            sNewContext.my = psContext->my - psCurr->y;
            if (widgDeleteFromForm(static_cast<W_FORM *>(psCurr), id, &sNewContext)) return true;
          }
          psPrev = psCurr;
        }
        psMinor++;
      }
      psMajor++;
    }
  }
  else
  {

    /* Delete from a normal form */
    if (psForm->psWidgets && psForm->psWidgets->id == id)
    {
      /* The widget is the first in the list */
      psNext = psForm->psWidgets->psNext;
      widgRelease(psForm->psWidgets);
      psForm->psWidgets = psNext;

      return true;
    }
    /* Search the rest of the list */
    for (psCurr = psForm->psWidgets; psCurr; psCurr = psCurr->psNext)
    {
      if (psCurr->id == id)
      {
        psPrev->psNext = psCurr->psNext;
        widgRelease(psCurr);

        return true;
      }
      if (psCurr->type == WIDG_FORM)
      {
        /* Recurse down to other form */
        sNewContext.psScreen = psContext->psScreen;
        sNewContext.psForm = static_cast<W_FORM *>(psCurr);
        sNewContext.xOffset = psContext->xOffset - psCurr->x;
        sNewContext.yOffset = psContext->yOffset - psCurr->y;
        sNewContext.mx = psContext->mx - psCurr->x;
        sNewContext.my = psContext->my - psCurr->y;
        if (widgDeleteFromForm(static_cast<W_FORM *>(psCurr), id, &sNewContext)) return true;
      }
      psPrev = psCurr;
    }
  }

  return false;
}

/* Delete a widget from the screen */
void widgDelete(W_SCREEN *psScreen, uint32_t id)
{
  W_CONTEXT sContext;

  /* Clear the keyboard focus if necessary */
  if ((psScreen->psFocus != nullptr) && (psScreen->psFocus->id == id)) screenClearFocus(psScreen);

  /* Set up the initial context */
  sContext.psScreen = psScreen;
  sContext.psForm = static_cast<W_FORM *>(psScreen->psForm);
  sContext.xOffset = 0;
  sContext.yOffset = 0;
  sContext.mx = mouseX();
  sContext.my = mouseY();
  (void) widgDeleteFromForm(static_cast<W_FORM *>(psScreen->psForm), id, &sContext);
}

/* Initialize a form and all it's widgets */
static void widgStartForm(W_FORM *psForm)
{
  WIDGET *psCurr;
  W_FORMGETALL sGetAll;

  /* Initialize this form */
  formInitialize(psForm);

  /*Initialize the widgets on the form */
  formInitGetAllWidgets(psForm, &sGetAll);
  psCurr = formGetAllWidgets(&sGetAll);
  while (psCurr != nullptr)
  {
    switch (psCurr->type)
    {
      case WIDG_FORM:
        widgStartForm(static_cast<W_FORM *>(psCurr));
        break;
      case WIDG_LABEL:
        break;
      case WIDG_BUTTON:
        buttonInitialize(static_cast<W_BUTTON *>(psCurr));
        break;
      case WIDG_EDITBOX:
        editBoxInitialize(static_cast<W_EDITBOX *>(psCurr));
        break;
      case WIDG_BARGRAPH:
        break;
      case WIDG_SLIDER:
        sliderInitialize(static_cast<W_SLIDER *>(psCurr));
        break;
      default: ASSERT_TEXT(false, "widgStartScreen: Unknown widget type");
        break;
    }

    psCurr = psCurr->psNext;
    if (!psCurr)
      /* Got to the end of this list see if there is another */
      psCurr = formGetAllWidgets(&sGetAll);
  }
}

/* Initialize the set of widgets that make up a screen */
void widgStartScreen(W_SCREEN *psScreen)
{
  psScreen->psFocus = nullptr;
  widgStartForm(static_cast<W_FORM *>(psScreen->psForm));
}

/* Clean up after a screen has been run */
void widgEndScreen(W_SCREEN *psScreen) { (void) psScreen; }

/* Find a widget on a form from it's id number */
static WIDGET *widgFormGetFromID(W_FORM *psForm, uint32_t id)
{
  WIDGET *psCurr, *psFound;
  W_FORMGETALL sGetAll;

  /* See if the form matches the ID */
  if (psForm->id == id) return psForm;

  /* Now search the widgets on the form */
  psFound = nullptr;
  formInitGetAllWidgets(psForm, &sGetAll);
  psCurr = formGetAllWidgets(&sGetAll);
  while (psCurr && !psFound)
  {
    if (psCurr->id == id) psFound = psCurr;
    else if (psCurr->type == WIDG_FORM) psFound = widgFormGetFromID(static_cast<W_FORM *>(psCurr), id);

    psCurr = psCurr->psNext;
    if (!psCurr)
      /* Got to the end of this list see if there is another */
      psCurr = formGetAllWidgets(&sGetAll);
  }

  return psFound;
}

/* Find a widget in a screen from its ID number */
WIDGET *widgGetFromID(W_SCREEN *psScreen, uint32_t id) { return widgFormGetFromID(static_cast<W_FORM *>(psScreen->psForm), id); }

/* Hide a widget */
void widgHide(W_SCREEN *psScreen, uint32_t id)
{
  WIDGET *psWidget;

  psWidget = widgGetFromID(psScreen, id);
  if (psWidget) psWidget->style |= WIDG_HIDDEN;
}

/* Reveal a widget */
void widgReveal(W_SCREEN *psScreen, uint32_t id)
{
  WIDGET *psWidget;

  psWidget = widgGetFromID(psScreen, id);
  if (psWidget) psWidget->style &= ~WIDG_HIDDEN;
}

/* Get the current position of a widget */
void widgGetPos(W_SCREEN *psScreen, uint32_t id, int16_t *pX, int16_t *pY)
{
  WIDGET *psWidget;

  /* Find the widget */
  psWidget = widgGetFromID(psScreen, id);
  if (psWidget != nullptr)
  {
    *pX = psWidget->x;
    *pY = psWidget->y;
  }
  else
  {
    Fatal("widgGetPos: Couldn't find widget from ID");
    *pX = 0;
    *pY = 0;
  }
}

/* Return the ID of the widget the mouse was over this frame */
uint32_t widgGetMouseOver(W_SCREEN *psScreen)
{
  /* Don't actually need the screen parameter at the moment - but it might be
     handy if psMouseOverWidget needs to stop being a static and moves into
     the screen structure */
  (void) psScreen;

  if (psMouseOverWidget == nullptr) return 0;

  return psMouseOverWidget->id;
}

/* Return the user data for a widget */
void *widgGetUserData(W_SCREEN *psScreen, uint32_t id)
{
  WIDGET *psWidget;

  psWidget = widgGetFromID(psScreen, id);
  if (psWidget) return psWidget->pUserData;

  return nullptr;
}

/* Return the user data for a widget */
uint32_t widgGetUserData2(W_SCREEN *psScreen, uint32_t id)
{
  WIDGET *psWidget;

  psWidget = widgGetFromID(psScreen, id);
  if (psWidget) return psWidget->UserData;

  return 0;
}

/* Set user data for a widget */
void widgSetUserData(W_SCREEN *psScreen, uint32_t id, void *UserData)
{
  WIDGET *psWidget;

  psWidget = widgGetFromID(psScreen, id);
  if (psWidget) psWidget->pUserData = UserData;
}

/* Set user data for a widget */
void widgSetUserData2(W_SCREEN *psScreen, uint32_t id, uint32_t UserData)
{
  WIDGET *psWidget;

  psWidget = widgGetFromID(psScreen, id);
  if (psWidget) psWidget->UserData = UserData;
}

/* Return the user data for the returned widget */
void *widgGetLastUserData(W_SCREEN *psScreen)
{
  /* Don't actually need the screen parameter at the moment - but it might be
     handy if psRetWidget needs to stop being a static and moves into
     the screen structure */
  (void) psScreen;

  if (psRetWidget) return psRetWidget->pUserData;

  return nullptr;
}

/* Set tip string for a widget */
void widgSetTip(W_SCREEN *psScreen, uint32_t id, char *pTip)
{
  WIDGET *psWidget;

  psWidget = widgGetFromID(psScreen, id);
  if (psWidget)
  {
    switch (psWidget->type)
    {
      case WIDG_FORM:
        if (psWidget->style & WFORM_CLICKABLE) static_cast<W_CLICKFORM *>(psWidget)->pTip = pTip;
        else if (psWidget->style & WFORM_TABBED) Fatal("widgSetTip: tabbed forms do not have a tip");
        else Fatal("widgSetTip: plain forms do not have a tip");
        break;

      case WIDG_LABEL:
        static_cast<W_LABEL *>(psWidget)->pTip = pTip;
        break;

      case WIDG_BUTTON:
        static_cast<W_BUTTON *>(psWidget)->pTip = pTip;
        break;

      case WIDG_BARGRAPH:
        static_cast<W_BARGRAPH *>(psWidget)->pTip = pTip;
        break;

      case WIDG_SLIDER:
        static_cast<W_SLIDER *>(psWidget)->pTip = pTip;
        break;

      case WIDG_EDITBOX:
        Fatal("widgSetTip: edit boxes do not have a tip");
        break;

      default: ASSERT_TEXT(false, "widgSetTip: Unknown widget type");
        break;
    }
  }
}

/* Return which key was used to press the last returned widget */
uint32_t widgGetButtonKey(W_SCREEN *psScreen)
{
  /* Don't actually need the screen parameter at the moment - but it might be
     handy if released needs to stop being a static and moves into
     the screen structure */
  (void) psScreen;

  return released;
}

/* Get a button or clickable form's state */
uint32_t widgGetButtonState(W_SCREEN *psScreen, uint32_t id)
{
  WIDGET *psWidget;

  /* Get the button */
  psWidget = widgGetFromID(psScreen, id);
  if (psWidget == nullptr) Fatal("widgGetButtonState: Couldn't find button/click form from ID");
  if (psWidget->type == WIDG_BUTTON) return buttonGetState(static_cast<W_BUTTON *>(psWidget));
  if ((psWidget->type == WIDG_FORM) && (psWidget->style & WFORM_CLICKABLE)) return formGetClickState(static_cast<W_CLICKFORM *>(psWidget));
  Fatal("widgGetButtonState: Couldn't find button/click form from ID");
}

void widgSetButtonFlash(W_SCREEN *psScreen, uint32_t id)
{
  WIDGET *psWidget;

  /* Get the button */
  psWidget = widgGetFromID(psScreen, id);
  if (psWidget == nullptr) Fatal("widgSetButtonFlash: Couldn't find button/click form from ID");
  if (psWidget->type == WIDG_BUTTON) buttonSetFlash(static_cast<W_BUTTON *>(psWidget));
  else if ((psWidget->type == WIDG_FORM) && (psWidget->style & WFORM_CLICKABLE)) formSetFlash(static_cast<W_FORM *>(psWidget));
  else if (psWidget->type != WIDG_EDITBOX) Fatal("widgSetButtonFlash: Couldn't find button/click form from ID");
}

void formClearFlash(W_FORM *psWidget);

void widgClearButtonFlash(W_SCREEN *psScreen, uint32_t id)
{
  WIDGET *psWidget;

  /* Get the button */
  psWidget = widgGetFromID(psScreen, id);
  if (psWidget == nullptr) Fatal("widgSetButtonFlash: Couldn't find button/click form from ID");
  if (psWidget->type == WIDG_BUTTON) buttonClearFlash(static_cast<W_BUTTON *>(psWidget));
  else if ((psWidget->type == WIDG_FORM) && (psWidget->style & WFORM_CLICKABLE)) formClearFlash(static_cast<W_FORM *>(psWidget));
  else if ((psWidget->type == WIDG_EDITBOX)) {}
  else Fatal("widgClearButtonFlash: Couldn't find button/click form from ID");
}

/* Set a button or clickable form's state */
void widgSetButtonState(W_SCREEN *psScreen, uint32_t id, uint32_t state)
{
  WIDGET *psWidget;

  /* Get the button */
  psWidget = widgGetFromID(psScreen, id);
  if (psWidget == nullptr) Fatal("widgSetButtonState: Couldn't find button/click form from ID");
  if (psWidget->type == WIDG_BUTTON) buttonSetState(static_cast<W_BUTTON *>(psWidget), state);
  else if ((psWidget->type == WIDG_FORM) && (psWidget->style & WFORM_CLICKABLE)) formSetClickState(static_cast<W_CLICKFORM *>(psWidget), state);
  else if ((psWidget->type == WIDG_EDITBOX)) editBoxSetState(static_cast<W_EDITBOX *>(psWidget), state);
  else Fatal("widgSetButtonState: Couldn't find button/click form from ID");
}

/* Return a pointer to a buffer containing the current string of a widget.
 * NOTE: The string must be copied out of the buffer
 */
char *widgGetString(W_SCREEN *psScreen, uint32_t id)
{
  WIDGET *psWidget;

  /* Get the widget */
  psWidget = widgGetFromID(psScreen, id);
  if (psWidget != nullptr)
  {
    switch (psWidget->type)
    {
      case WIDG_FORM:
        Fatal("widgGetString: Forms do not have a string");
        aStringRetBuffer[0] = 0;
        break;
      case WIDG_LABEL:
        strcpy(aStringRetBuffer, static_cast<W_LABEL *>(psWidget)->aText);
        break;
      case WIDG_BUTTON:
        if (static_cast<W_BUTTON *>(psWidget)->pText) strcpy(aStringRetBuffer, static_cast<W_BUTTON *>(psWidget)->pText);
        else aStringRetBuffer[0] = 0;
        break;
      case WIDG_EDITBOX:
        strcpy(aStringRetBuffer, static_cast<W_EDITBOX *>(psWidget)->aText);
        break;
      case WIDG_BARGRAPH:
        Fatal("widgGetString: Bar Graphs do not have a string");
        aStringRetBuffer[0] = 0;
        break;
      case WIDG_SLIDER:
        Fatal("widgGetString: Sliders do not have a string");
        aStringRetBuffer[0] = 0;
        break;
      default: ASSERT_TEXT(false, "widgGetString: Unknown widget type");
        aStringRetBuffer[0] = 0;
        break;
    }
  }
  else
  {
    Fatal("widgGetString: couldn't get widget from id");
    aStringRetBuffer[0] = 0;
  }

  return aStringRetBuffer;
}

/* Set the text in a widget */
void widgSetString(W_SCREEN *psScreen, uint32_t id, const char *pText)
{
  WIDGET *psWidget;

  /* Get the widget */
  psWidget = widgGetFromID(psScreen, id);
  if (psWidget != nullptr)
  {
    switch (psWidget->type)
    {
      case WIDG_FORM:
        Fatal("widgSetString: forms do not have a string");
        break;
      case WIDG_LABEL:
        widgCopyString(static_cast<W_LABEL *>(psWidget)->aText, pText);
        break;
      case WIDG_BUTTON:
        static_cast<W_BUTTON *>(psWidget)->pText = pText;
        break;
      case WIDG_EDITBOX:
        if (psScreen->psFocus == psWidget) screenClearFocus(psScreen);
        editBoxSetString(static_cast<W_EDITBOX *>(psWidget), pText);
        break;
      case WIDG_BARGRAPH:
        Fatal("widgGetString: Bar graphs do not have a string");
        break;
      case WIDG_SLIDER:
        Fatal("widgGetString: Sliders do not have a string");
        break;
      default: ASSERT_TEXT(false, "widgSetString: Unknown widget type");
        break;
    }
  }
  else Fatal("widgSetString: couldn't get widget from id");
}

/* Call any callbacks for the widgets on a form */
static void widgProcessCallbacks(W_CONTEXT *psContext)
{
  WIDGET *psCurr;
  W_CONTEXT sFormContext, sWidgContext;
  int32_t xOrigin, yOrigin;
  W_FORMGETALL sFormCtl;

  /* Initialize the form context */
  sFormContext.psScreen = psContext->psScreen;

  /* Initialize widget context */
  formGetOrigin(psContext->psForm, &xOrigin, &yOrigin);
  sWidgContext.psScreen = psContext->psScreen;
  sWidgContext.psForm = psContext->psForm;
  sWidgContext.mx = psContext->mx - xOrigin;
  sWidgContext.my = psContext->my - yOrigin;
  sWidgContext.xOffset = psContext->xOffset + xOrigin;
  sWidgContext.yOffset = psContext->yOffset + yOrigin;

  /* Go through all the widgets on the form */
  formInitGetAllWidgets(psContext->psForm, &sFormCtl);
  psCurr = formGetAllWidgets(&sFormCtl);
  while (psCurr)
  {
    for (; psCurr; psCurr = psCurr->psNext)
    {
      /* Skip any hidden widgets */
      /*  Not sure if we want to skip hidden widgets or not ....
            if (psCurr->style & WIDG_HIDDEN)
            {
              continue;
            }*/

      /* Call the callback */
      if (psCurr->callback) psCurr->callback(psCurr, &sWidgContext);

      /* and then recurse */
      if (psCurr->type == WIDG_FORM)
      {
        sFormContext.psForm = static_cast<W_FORM *>(psCurr);
        sFormContext.mx = sWidgContext.mx - psCurr->x;
        sFormContext.my = sWidgContext.my - psCurr->y;
        sFormContext.xOffset = sWidgContext.xOffset + psCurr->x;
        sFormContext.yOffset = sWidgContext.yOffset + psCurr->y;
        widgProcessCallbacks(&sFormContext);
      }
    }

    /* See if the form has any more widgets on it */
    psCurr = formGetAllWidgets(&sFormCtl);
  }
}

/* Process all the widgets on a form.
 * mx and my are the coords of the mouse relative to the form origin.
 */
static void widgProcessForm(W_CONTEXT *psContext)
{
  WIDGET *psCurr, *psOver;
  int32_t mx, my, omx, omy, xOffset, yOffset, xOrigin, yOrigin;
  W_FORM *psForm;
  W_CONTEXT sFormContext, sWidgContext;

  /* Note current form */
  psForm = psContext->psForm;

  //	if(psForm->disableChildren == TRUE) {
  //		return;
  //	}

  /* Note the current mouse position */
  mx = psContext->mx;
  my = psContext->my;

  /* Note the current offset */
  xOffset = psContext->xOffset;
  yOffset = psContext->yOffset;

  /* Initialize the form context */
  sFormContext.psScreen = psContext->psScreen;

  /* Initialize widget context */
  formGetOrigin(psForm, &xOrigin, &yOrigin);
  sWidgContext.psScreen = psContext->psScreen;
  sWidgContext.psForm = psForm;
  sWidgContext.mx = mx - xOrigin;
  sWidgContext.my = my - yOrigin;
  sWidgContext.xOffset = xOffset + xOrigin;
  sWidgContext.yOffset = yOffset + yOrigin;

  /* Process the form's widgets */
  psOver = nullptr;
  for (psCurr = formGetWidgets(psForm); psCurr; psCurr = psCurr->psNext)
  {
    /* Skip any hidden widgets */
    if (psCurr->style & WIDG_HIDDEN) continue;

    if (psCurr->type == WIDG_FORM)
    {
      /* Found a sub form, so set up the context */
      sFormContext.psForm = static_cast<W_FORM *>(psCurr);
      sFormContext.mx = mx - psCurr->x - xOrigin;
      sFormContext.my = my - psCurr->y - yOrigin;
      sFormContext.xOffset = xOffset + psCurr->x + xOrigin;
      sFormContext.yOffset = yOffset + psCurr->y + yOrigin;

      /* Process it */
      widgProcessForm(&sFormContext);
    }
    else
    /* Run the widget */
      widgRun(psCurr, &sWidgContext);
  }

  /* Now check for mouse clicks */
  omx = mx - xOrigin;
  omy = my - yOrigin;
  if (mx >= 0 && mx <= psForm->width && my >= 0 && my <= psForm->height)
  {
    /* Update for the origin */

    /* Mouse is over the form - is it over any of the widgets */
    for (psCurr = formGetWidgets(psForm); psCurr; psCurr = psCurr->psNext)
    {
      /* Skip any hidden widgets */
      if (psCurr->style & WIDG_HIDDEN) continue;

      if (omx >= psCurr->x && omy >= psCurr->y && omx <= psCurr->x + psCurr->width && omy <= psCurr->y + psCurr->height)
      {
        /* Note the widget the mouse is over */
        if (!psMouseOverWidget) psMouseOverWidget = psCurr;
        psOver = psCurr;

        /* Don't check the widgets if it is a clickable form */
        if (!(psForm->style & WFORM_CLICKABLE))
        {
          if (pressed != WKEY_NONE && psCurr->type != WIDG_FORM)
            /* Tell the widget it has been clicked */
            widgClicked(psCurr, pressed, &sWidgContext);
          if (released != WKEY_NONE && psCurr->type != WIDG_FORM)
            /* Tell the widget the mouse button has gone up */
            widgReleased(psCurr, released, &sWidgContext);
        }
      }
    }
    /* Note that the mouse is over this form */
    if (!psMouseOverWidget) psMouseOverWidget = static_cast<WIDGET *>(psForm);

    /* Only send the Clicked or Released messages if a widget didn't get the message */
    if (pressed != WKEY_NONE && (psOver == nullptr || (psForm->style & WFORM_CLICKABLE)))
      /* Tell the form it has been clicked */
      widgClicked(psForm, pressed, psContext);
    if (released != WKEY_NONE && (psOver == nullptr || (psForm->style & WFORM_CLICKABLE)))
      /* Tell the form the mouse button has gone up */
      widgReleased(psForm, released, psContext);
  }

  /* See if the mouse has moved onto or off a widget */
  if (psForm->psLastHiLite != psOver)
  {
    if (psOver != nullptr) widgHiLite(psOver, &sWidgContext);
    if (psForm->psLastHiLite != nullptr) widgHiLiteLost(psForm->psLastHiLite, &sWidgContext);
    psForm->psLastHiLite = psOver;
  }

  /* Run this form */
  widgRun(psForm, psContext);
}

/* Execute a set of widgets for one cycle.
 * Return the id of the widget that was activated, or 0 for none.
 */
uint32_t widgRunScreen(W_SCREEN *psScreen)
{
  W_CONTEXT sContext;
  uint32_t returnID;

  psRetWidget = nullptr;

  // Note which keys have been pressed
  pressed = WKEY_NONE;
  if (getWidgetsStatus())
  {
    if (mousePressed(MOUSE_LMB)) pressed = WKEY_PRIMARY;
    else if (mousePressed(MOUSE_RMB)) pressed = WKEY_SECONDARY;
    released = WKEY_NONE;
    if (mouseReleased(MOUSE_LMB)) released = WKEY_PRIMARY;
    else if (mouseReleased(MOUSE_RMB)) released = WKEY_SECONDARY;
  }
  /* Initialize the context */
  sContext.psScreen = psScreen;
  sContext.psForm = static_cast<W_FORM *>(psScreen->psForm);
  sContext.xOffset = 0;
  sContext.yOffset = 0;
  sContext.mx = mouseX();
  sContext.my = mouseY();
  psMouseOverWidget = nullptr;

  /* Process the screen's widgets */
  widgProcessForm(&sContext);

  /* Process any user callback functions */
  widgProcessCallbacks(&sContext);

  /* Return the ID of a pressed button or finished edit box if any */
  if (psRetWidget) returnID = psRetWidget->id;
  else returnID = 0;
  return returnID;
}

/* Set the id number for widgRunScreen to return */
void widgSetReturn(WIDGET *psWidget) { psRetWidget = psWidget; }

/* Display the widgets on a form */
static void _widgDisplayForm(W_FORM *psForm, uint32_t xOffset, uint32_t yOffset)
{
  WIDGET *psCurr;
  int32_t xOrigin, yOrigin;

  /* Display the form */
  psForm->display(static_cast<WIDGET *>(psForm), xOffset, yOffset, (uint32_t *) psForm->aColours);
  if (psForm->disableChildren == true) return;

  /* Update the offset from the current form's position */
  formGetOrigin(psForm, &xOrigin, &yOrigin);
  xOffset += psForm->x + xOrigin;
  yOffset += psForm->y + yOrigin;

  /* If this is a clickable form, the widgets on it have to move when it's down */
  if (!(psForm->style & WFORM_NOCLICKMOVE))
  {
    if ((psForm->style & WFORM_CLICKABLE) && (static_cast<W_CLICKFORM *>(psForm)->state & (WCLICK_DOWN | WCLICK_LOCKED | WCLICK_CLICKLOCK)))
    {
      xOffset += 1;
      yOffset += 1;
    }
  }

  /* Display the widgets on the form */
  for (psCurr = formGetWidgets(psForm); psCurr; psCurr = psCurr->psNext)
  {
    /* Skip any hidden widgets */
    if (psCurr->style & WIDG_HIDDEN) continue;

    if (psCurr->type == WIDG_FORM) widgDisplayForm(static_cast<W_FORM *>(psCurr), xOffset, yOffset);
    else psCurr->display(psCurr, xOffset, yOffset, (uint32_t *) psForm->aColours);
  }
}

static void widgDisplayForm(W_FORM *psForm, uint32_t xOffset, uint32_t yOffset) { _widgDisplayForm(psForm, xOffset, yOffset); }

/* Display the screen's widgets in their current state
 * (Call after calling widgRunScreen, this allows the input
 *  processing to be seperated from the display of the widgets).
 */
void widgDisplayScreen(W_SCREEN *psScreen)
{
  /* Display the widgets */
  widgDisplayForm(static_cast<W_FORM *>(psScreen->psForm), 0, 0);

  /* Display the tool tip if there is one */
  tipDisplay();
}

/* Set the keyboard focus for the screen */
void screenSetFocus(W_SCREEN *psScreen, WIDGET *psWidget)
{
  if (psScreen->psFocus != nullptr) widgFocusLost(psScreen->psFocus);
  psScreen->psFocus = psWidget;
}

/* Clear the keyboard focus */
void screenClearFocus(W_SCREEN *psScreen)
{
  if (psScreen->psFocus != nullptr)
  {
    widgFocusLost(psScreen->psFocus);
    psScreen->psFocus = nullptr;
  }
}

/* Call the correct function for loss of focus */
void widgFocusLost(WIDGET *psWidget)
{
  switch (psWidget->type)
  {
    case WIDG_FORM:
      break;
    case WIDG_LABEL:
      break;
    case WIDG_BUTTON:
      break;
    case WIDG_EDITBOX:
      editBoxFocusLost(static_cast<W_EDITBOX *>(psWidget));
      break;
    case WIDG_BARGRAPH:
      break;
    case WIDG_SLIDER:
      break;
    default: ASSERT_TEXT(false, "widgFocusLost: Unknown widget type");
      break;
  }
}

/* Call the correct function for mouse over */
void widgHiLite(WIDGET *psWidget, W_CONTEXT *psContext)
{
  (void) psContext;
  switch (psWidget->type)
  {
    case WIDG_FORM:
      formHiLite(static_cast<W_FORM *>(psWidget), psContext);
      break;
    case WIDG_LABEL:
      labelHiLite(static_cast<W_LABEL *>(psWidget), psContext);
      break;
    case WIDG_BUTTON:
      buttonHiLite(static_cast<W_BUTTON *>(psWidget), psContext);
      break;
    case WIDG_EDITBOX:
      editBoxHiLite(static_cast<W_EDITBOX *>(psWidget));
      break;
    case WIDG_BARGRAPH:
      barGraphHiLite(static_cast<W_BARGRAPH *>(psWidget), psContext);
      break;
    case WIDG_SLIDER:
      sliderHiLite(static_cast<W_SLIDER *>(psWidget));
      break;
    default: ASSERT_TEXT(false, "widgHiLite: Unknown widget type");
      break;
  }
}

/* Call the correct function for mouse moving off */
void widgHiLiteLost(WIDGET *psWidget, W_CONTEXT *psContext)
{
  (void) psContext;
  switch (psWidget->type)
  {
    case WIDG_FORM:
      formHiLiteLost(static_cast<W_FORM *>(psWidget), psContext);
      break;
    case WIDG_LABEL:
      labelHiLiteLost(static_cast<W_LABEL *>(psWidget));
      break;
    case WIDG_BUTTON:
      buttonHiLiteLost(static_cast<W_BUTTON *>(psWidget));
      break;
    case WIDG_EDITBOX:
      editBoxHiLiteLost(static_cast<W_EDITBOX *>(psWidget));
      break;
    case WIDG_BARGRAPH:
      barGraphHiLiteLost(static_cast<W_BARGRAPH *>(psWidget));
      break;
    case WIDG_SLIDER:
      sliderHiLiteLost(static_cast<W_SLIDER *>(psWidget));
      break;
    default: ASSERT_TEXT(false, "widgHiLiteLost: Unknown widget type");
      break;
  }
}

/* Call the correct function for mouse pressed */
static void widgClicked(WIDGET *psWidget, uint32_t key, W_CONTEXT *psContext)
{
  switch (psWidget->type)
  {
    case WIDG_FORM:
      formClicked(static_cast<W_FORM *>(psWidget), key);
      break;
    case WIDG_LABEL:
      break;
    case WIDG_BUTTON:
      buttonClicked(static_cast<W_BUTTON *>(psWidget), key);
      break;
    case WIDG_EDITBOX:
      editBoxClicked(static_cast<W_EDITBOX *>(psWidget), psContext);
      break;
    case WIDG_BARGRAPH:
      break;
    case WIDG_SLIDER:
      sliderClicked(static_cast<W_SLIDER *>(psWidget), psContext);
      break;
    default: ASSERT_TEXT(false, "widgClicked: Unknown widget type");
      break;
  }
}

/* Call the correct function for mouse released */
static void widgReleased(WIDGET *psWidget, uint32_t key, W_CONTEXT *psContext)
{
  switch (psWidget->type)
  {
    case WIDG_FORM:
      formReleased(static_cast<W_FORM *>(psWidget), key, psContext);
      break;
    case WIDG_LABEL:
      break;
    case WIDG_BUTTON:
      buttonReleased(static_cast<W_BUTTON *>(psWidget), key);
      break;
    case WIDG_EDITBOX:
      editBoxReleased(static_cast<W_EDITBOX *>(psWidget));
      break;
    case WIDG_BARGRAPH:
      break;
    case WIDG_SLIDER:
      sliderReleased(static_cast<W_SLIDER *>(psWidget));
      break;
    default: ASSERT_TEXT(false, "widgReleased: Unknown widget type");
      break;
  }
}

/* Call the correct function to run a widget */
static void widgRun(WIDGET *psWidget, W_CONTEXT *psContext)
{
  switch (psWidget->type)
  {
    case WIDG_FORM:
      formRun(static_cast<W_FORM *>(psWidget), psContext);
      break;
    case WIDG_LABEL:
      break;
    case WIDG_BUTTON:
      buttonRun(static_cast<W_BUTTON *>(psWidget));
      break;
    case WIDG_EDITBOX:
      editBoxRun(static_cast<W_EDITBOX *>(psWidget), psContext);
      break;
    case WIDG_BARGRAPH:
      break;
    case WIDG_SLIDER:
      sliderRun(static_cast<W_SLIDER *>(psWidget), psContext);
      break;
    default: ASSERT_TEXT(false, "widgRun: Unknown widget type");
      break;
  }
}

void WidgSetAudio(WIDGET_AUDIOCALLBACK Callback, int16_t HilightID, int16_t ClickedID)
{
  AudioCallback = Callback;
  HilightAudioID = HilightID;
  ClickedAudioID = ClickedID;
}

WIDGET_AUDIOCALLBACK WidgGetAudioCallback(void) { return AudioCallback; }

int16_t WidgGetHilightAudioID(void) { return HilightAudioID; }

int16_t WidgGetClickedAudioID(void) { return ClickedAudioID; }

void setWidgetsStatus(bool var) { bWidgetsActive = var; }

bool getWidgetsStatus(void) { return (bWidgetsActive); }