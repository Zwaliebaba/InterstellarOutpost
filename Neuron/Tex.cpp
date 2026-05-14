#include "pch.h"
#include "ivisdef.h"
#include "dx6TexMan.h"
#include "bug.h"
#include "ivispatch.h"
#include "pcx.h"
#include "rendmode.h"
#include "tex.h"
#include "d3drender.h"

static void texInitPage(iTexPage* psPage, const char* filename, int type, iBool bColourKeyed, iBool bResource)
{
  strcpy(psPage->name, filename);
  psPage->bResource = bResource;
  psPage->type = static_cast<uint8>(type);
  psPage->source = TEXPAGE_SOURCE_PCX;
  psPage->pNativeTexture = nullptr;
  psPage->tex.bmp = nullptr;
  psPage->tex.width = 256;
  psPage->tex.height = 256;
  psPage->tex.xshift = 0;
  psPage->tex.bColourKeyed = bColourKeyed;
}

static int texFindPage(const char* filename)
{
  for (int i = 0; i < _TEX_INDEX; i++)
    if (_stricmp(filename, _TEX_PAGE[i].name) == 0)
      return i;

  return -1;
}


//*************************************************************************

iTexPage _TEX_PAGE[iV_TEX_MAX];

//*************************************************************************

int _TEX_INDEX;

//*************************************************************************

static int _tex_get_top_bit(uint32 n)

{
  int i;
  uint32 mask = 0x80000000;

  for (i = 31; (n & mask) == 0; mask >>= 1, i--);

  return i;
}

//*************************************************************************
//*** load texture file or return index if already loaded
//*
//* params	filename = texture file name
//*			type		= 0 -> pcx
//*
//* returns	-1			= error
//*			else		= texture slot
//*
//******

/*
	Alex's shiny new texture loader. Will first check to see if the filename
	you're trying to load already resides in either memory (software) or in
	3dfx texture memory (3dfx). If it does, it'll send back the page number. If
	not, then it'll load it in for you. Also, it'll try and get it from the resource
	handler. If the resource handler doesn't know about this file then, the old
	texture load function is called. Should still work on PSX as the resource stuff isn't in
	there yet, so it'll default through to the old version 
*/

int pie_AddBMPtoTexPages(iSprite* s, const char* filename, int type, iBool bColourKeyed, iBool bResource)
{
  int i3d = 0;
  /* Get next available texture page */
  int i = _TEX_INDEX;
  /* Have we used up too many? */
  if (_TEX_INDEX >= iV_TEX_MAX)
  {
    iV_DEBUG1("tex[TexLoad] = too many texture pages '%s'\n", buffer);
    return -1;
  }

  texInitPage(&_TEX_PAGE[i], filename, type, bColourKeyed, bResource);

  if (s != nullptr)
  {
    _TEX_PAGE[i].tex.bmp = s->bmp;
    _TEX_PAGE[i].tex.width = s->width;
    _TEX_PAGE[i].tex.height = s->height;
    _TEX_PAGE[i].tex.xshift = _tex_get_top_bit(s->width);
  }

  if (rendSurface.usr >= REND_D3D_RGB && rendSurface.usr <= REND_D3D_REF)
    /* set pie texture pointer */
    if (dtm_LoadTexSurface(&_TEX_PAGE[i].tex, i) == FALSE)
      return -1;

  /* Send back the texpage number so we can store it in the IMD */

  _TEX_INDEX++;
  return (i);
}

int pie_AddNativeTextureToTexPages(IDirect3DTexture9* pTexture, UDWORD width, UDWORD height, const char* filename, int type, iBool bResource)
{
  int i = texFindPage(filename);
  const bool bReuse = (i >= 0);
  if (!bReuse)
  {
    i = _TEX_INDEX;
    if (_TEX_INDEX >= iV_TEX_MAX)
    {
      iV_DEBUG1("tex[TexLoad] = too many texture pages '%s'\n", buffer);
      return -1;
    }
  }

  texInitPage(&_TEX_PAGE[i], filename, type, FALSE, bResource);
  _TEX_PAGE[i].source = TEXPAGE_SOURCE_DDS;
  _TEX_PAGE[i].pNativeTexture = pTexture;
  _TEX_PAGE[i].tex.width = width;
  _TEX_PAGE[i].tex.height = height;
  _TEX_PAGE[i].tex.xshift = _tex_get_top_bit(width);

  if (rendSurface.usr >= REND_D3D_RGB && rendSurface.usr <= REND_D3D_REF)
  {
    if (dtm_SetNativeTexturePage(i, pTexture, width, height) == FALSE)
    {
      DebugTrace("pie_AddNativeTextureToTexPages: dtm_SetNativeTexturePage failed for '{}' slot {}\n", filename, i);
      return -1;
    }
  }

  if (!bReuse)
    _TEX_INDEX++;

  DebugTrace("pie_AddNativeTextureToTexPages: '{}' -> slot {} ({}x{}, {})\n",
             filename, i, width, height, bReuse ? "reused" : "new");
  return i;
}

int iV_TexLoadNew(char* path, char* filename, int type, iBool palkeep, iBool bColourKeyed)
{
  char fname[MAX_FILE_PATH];
  int i;
  // pointer to the resource texture page structure   ... palette stuff is BACK !!!!!

  /* If it's not a resource - use old way!  - PSX does not need this check because it MUST have been loaded allready by the resource loader */
  if (!resPresent("TEXPAGE", filename))
  {
    Fatal("Texture not in resources; {}.\n", filename);
  }


  /* Ensure upper case for tex file names */
  ASSERT_TEXT(strlen(filename)<MAX_FILE_PATH,"Texture file path too long");

  /* Get a copy of the name */
  // if we convert it to upper case ... the resource loading will not work

  for (i = 0; i < static_cast<int>(strlen(filename)); i++)
  {
    fname[i] = filename[i];
  }

  /* Terminate it */
  fname[i] = '\0';

  /* Back to beginning */
  i = 0;

  /* Have we already loaded this one then? */
  while (i < _TEX_INDEX)
  {
    if (_stricmp(fname, _TEX_PAGE[i].name) == 0)
    {
      /* Send back 3dfx texpage number if we're on 3dfx - they're NOT the same */
      if (rendSurface.usr == REND_GLIDE_3DFX)
        return (_TEX_PAGE[i].textPage3dfx);
      /* Otherwise send back the software one */
      return i;
    }
    i++;
  }

  /* Get a pointer to the texpage in memory - we KNOW it's there from the check at start */
  TEXTUREPAGE* TextPage = static_cast<TEXTUREPAGE*>(resGetData("TEXPAGE", filename));
  iSprite* s = TextPage->Texture;

  return pie_AddBMPtoTexPages(s, fname, type, bColourKeyed, TRUE);
}

int pie_ReloadTexPage(char* filename, uint8_t* pBuffer)
{
  char fname[MAX_FILE_PATH];
  int i;
  iSprite s;

  /* Ensure upper case for tex file names */
  ASSERT_TEXT(strlen(filename)<MAX_FILE_PATH,"Texture file path too long");

  /* Get a copy of the name */
  // if we convert it to upper case ... the resource loading will not work
  for (i = 0; i < static_cast<int>(strlen(filename)); i++)
  {
    fname[i] = filename[i];
  }
  /* Terminate it */
  fname[i] = '\0';

  /* Back to beginning */
  i = 0;
  /* Have we already loaded this one then? */
  while (_stricmp(fname, _TEX_PAGE[i].name) != 0)
  {
    i++;
    if (i >= _TEX_INDEX)
    {
      Fatal("Texture not in resources\n", filename);
      return -1;
    }
  }

  if (_TEX_PAGE[i].source != TEXPAGE_SOURCE_PCX)
  {
    DebugTrace("pie_ReloadTexPage: '{}' is not PCX-backed, skipping legacy reload\n", fname);
    return i;
  }

  //got the old texture page so load bmp straight in
  s.width = _TEX_PAGE[i].tex.width;
  s.height = _TEX_PAGE[i].tex.height;
  s.bmp = _TEX_PAGE[i].tex.bmp;

  pie_PCXLoadMemToBuffer((int8*)pBuffer, &s, nullptr);
  dtm_LoadTexSurface(&_TEX_PAGE[i].tex, i);


  return i;
}

int iV_TexLoad(const char* path, const char* filename, int type, iBool palkeep, iBool bColourKeyed)
{
  int i;
  char buffer[MAX_FILE_PATH], fname[MAX_FILE_PATH];
  iSprite s;
  //	iPalette		pal, *pPal;

  // ensure upper case for tex file names
  ASSERT_TEXT(strlen(filename)<MAX_FILE_PATH,"Texture file path too long");

  for (i = 0; i < static_cast<int>(strlen(filename)); i++)
    fname[i] = filename[i];

  fname[i] = '\0';
  i = 0;

  while (i < _TEX_INDEX)
  {
    if (_stricmp(fname, _TEX_PAGE[i].name) == 0)
      return i;
    i++;
  }

  strcpy(buffer, path);
  strcat(buffer, fname);

  i = _TEX_INDEX;

  switch (type)
  {
    case 0: // pcx

      // load texture

      //			if (!iV_PCXLoad(buffer,&s,&pal[0])) 
      if (!iV_PCXLoad(buffer, &s, nullptr))
      {
        iV_DEBUG1("WARNING: tex[TexLoad] = failed to load pcx file '{}' \n", buffer);
        // the bspimd tool just needs to return a warning if the texture is not found
        // otherwise return an error					
        return -1;
      }
      return pie_AddBMPtoTexPages(&s, fname, type, bColourKeyed, FALSE);
      break;
    default: iV_DEBUG1("tex[TexLoad] = unrecognised texture page type {}\n", type);
      return -1;
  }
  return -1;
}

// Routine to generate TEXpages 
//
// Called from the resource loading stuff
//
//  currently only for PSX but would make sense for the PC (?)
//


int8_t GetTextureNumber(char* Name)
{
  char Letter;
  // find first digit
  int8_t Num = -1;

  do
  {
    Letter = *Name++;
    if ((Letter >= '0') && (Letter <= '9'))
    {
      char NextLetter = *Name++;
      if ((NextLetter >= '0') && (NextLetter <= '9'))
        Num = ((Letter - '0') * 10) + (NextLetter - '0');	// 2 digit number
      else		// single digit number
        Num = Letter - '0';
      break;
    }
  }
  while (Letter != 0);

  return (Num);
}

/*
	Alex - fixed this so it doesn't try to free up the memory if it got the page from resource
	handler - this is because the resource handler will deal with freeing it, and in all probability
	will have already done so by the time this is called, thus avoiding an 'already freed' moan.
*/
void pie_TexShutDown(void)

{

  int i = 0;
  int j = 0;

  while (i < _TEX_INDEX)
  {
    /*	Only free up the ones that were NOT allocated through resource handler cos they'll already
      be free */
    if (_TEX_PAGE[i].bResource == FALSE)
      if (_TEX_PAGE[i].tex.bmp)
      {
        j++;
        iV_HeapFree(_TEX_PAGE[i].tex.bmp, _TEX_PAGE[i].tex.width * _TEX_PAGE[i].tex.height);
      }
    _TEX_PAGE[i].pNativeTexture = nullptr;
    i++;
  }

  DebugTrace("pie_TexShutDown successful - freed {} texture pages\n", j);
}

void pie_TexInit(void)
{

  int i = 0;

  while (i < _TEX_INDEX)
  {
    _TEX_PAGE[i].tex.bmp = nullptr;
    _TEX_PAGE[i].tex.width = 0;
    _TEX_PAGE[i].tex.height = 0;
    _TEX_PAGE[i].tex.xshift = 0;
    _TEX_PAGE[i].source = TEXPAGE_SOURCE_PCX;
    _TEX_PAGE[i].pNativeTexture = nullptr;
    i++;
  }
}

// Check that a texture is  <= 256x256 and 2^n x 2^n in size.
//

// Return TRUE if the given value is 2^n.
//
BOOL iV_IsPower2(UDWORD Value)
{
  int Bits = 0;

  while (Value)
  {
    if (Value & 1)
      Bits++;
    Value = Value >> 1;
  }

  if (Bits != 1)
    return FALSE;

  return TRUE;
}
