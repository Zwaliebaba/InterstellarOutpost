#include "pch.h"
#include "d3d.h"
#include "d3drender.h"
#include "imd.h"
#include "ivisdef.h"
#include "pieClip.h"
#include "pieFunc.h"
#include "pieMatrix.h"
#include "pieState.h"
#include "piedef.h"
#include "rendmode.h"
#include "tex.h"

#define MIST

static PIEPIXEL scrPoints[pie_MAX_POINTS];
static PIEVERTEX pieVrts[pie_MAX_POLY_VERTS];
static PIEVERTEX clippedVrts[pie_MAX_POLY_VERTS];
static D3DTLVERTEX d3dVrts[pie_MAX_POLY_VERTS];
static iVertex imdVrts[pie_MAX_POLY_VERTS];
static SDWORD pieCount = 0;
static SDWORD tileCount = 0;
static SDWORD polyCount = 0;

//old ivis style draw poly (low level) software mode only
static void pie_IvisPoly(SDWORD texPage, iIMDPoly* poly, BOOL bClip);
static void pie_IvisPolyFrame(SDWORD texPage, iIMDPoly* poly, SDWORD frame, BOOL bClip);
//d3d draw poly (low level) D3D mode only
void pie_D3DPoly(PIED3DPOLY* poly);
//pievertex draw poly (low level) //all modes from PIEVERTEX data
static void pie_PiePoly(PIEPOLY* poly, BOOL bClip);
static void pie_PiePolyFrame(PIEPOLY* poly, SDWORD frame, BOOL bClip);

#ifdef BSPIMD
extern iIMDShape* BSPimd;	// global defined here for speed 
extern iIMDPoly* BSPScrVertices;
UDWORD ShapeTexPage;
UDWORD ShapeFrame;

// This is a BSP routine that draws a linked list of polygon
// BSP object position
static iVector BSPObject;
static iVector BSPCamera;
static SDWORD BSPObject_Yaw = 0, BSPObject_Pitch = 0;

void SetBSPObjectPos(const SDWORD x, const SDWORD y, const SDWORD z)
{
  BSPObject.x = x;
  BSPObject.y = y;
  BSPObject.z = z;
  // Reset the yaw & pitch

  // these values must be set every time they are used ...
  BSPObject_Yaw = 0;
  BSPObject_Pitch = 0;
}

// This MUST be called after SetBSPObjectPos ...

void SetBSPObjectRot(const SDWORD Yaw, const SDWORD Pitch)
{
  BSPObject_Yaw = Yaw;
  BSPObject_Pitch = Pitch;
}

// This must be called once per frame after the terrainMidX & player.p values have been updated
void SetBSPCameraPos(const SDWORD x, const SDWORD y, const SDWORD z)
{
  BSPCamera.x = x;
  BSPCamera.y = y;
  BSPCamera.z = z;
}

#endif

/***************************************************************************
 * pie_Draw3dShape
 *
 * Project and render a pumpkin image to render surface
 * Will support zbuffering, texturing, coloured lighting and alpha effects
 * Avoids recalculating vertex projections for every poly 
 ***************************************************************************/

void pie_Draw3DShape(iIMDShape* shape, int frame, int team, UDWORD col, UDWORD spec, int pieFlag, int pieFlagData)
{
  // needed for intel
  int32 rx, ry, rz;
  int32 tzx, tzy;
  int32 tempY;

  int i, n;
  iVector* pVertices;
  PIEPIXEL* pPixels;
  iIMDPoly* pPolys;
  PIEPOLY piePoly;
  iIMDPoly imdPoly;
  VERTEXID* index;
  PIELIGHT colour, specular;
  UBYTE alpha;

  pieCount++;

  // Fix for transparent buildings and features!! */
  if ((pieFlag & pie_TRANSLUCENT) AND (pieFlagData > 220))
    pieFlag = pieFlagData = 0;	// force to bilinear and non-transparent
  // Fix for transparent buildings and features!! */

  // WARZONE light as byte passed in colour so expand
  if (col <= MAX_UB_LIGHT)
  {
      colour.byte.a = 255;//no fog
    colour.byte.r = (UBYTE)col;
    colour.byte.g = (UBYTE)col;
    colour.byte.b = (UBYTE)col;
  }
  else
    colour.argb = col;
  specular.argb = spec;

  if (frame == 0)
    frame = team;

  if (!pie_Translucent())
  {
    if ((pieFlag & pie_ADDITIVE) || (pieFlag & pie_TRANSLUCENT))
    {
      pieFlag &= (pie_FLAG_MASK - pie_TRANSLUCENT - pie_ADDITIVE);
      pieFlag |= pie_NO_BILINEAR;
    }
  }
  else if (!pie_Additive())
  {
    if (pieFlag & pie_ADDITIVE)//Assume also translucent
    {
      pieFlag -= pie_ADDITIVE;
      pieFlag |= pie_TRANSLUCENT;
      pieFlag |= pie_NO_BILINEAR;
      pieFlagData /= 2;
    }
  }
  /* Set tranlucency */
  if (pieFlag & pie_ADDITIVE)//Assume also translucent
  {
    pie_SetFogStatus(FALSE);
    pie_SetRendMode(REND_ADDITIVE_TEX);

    alpha = 255 - specular.byte.a;
    alpha = pie_ByteScale(alpha, (UBYTE)pieFlagData);//scale transparency by fog value
    colour.byte.a = alpha;
    colour.byte.r = pie_ByteScale(alpha, colour.byte.r);
    colour.byte.g = pie_ByteScale(alpha, colour.byte.g);
    colour.byte.b = pie_ByteScale(alpha, colour.byte.b);
    specular.argb = 0;
    pie_SetBilinear(TRUE);
  }
  else if (pieFlag & pie_TRANSLUCENT)
  {
    pie_SetFogStatus(FALSE);
    pie_SetRendMode(REND_ALPHA_TEX);
    alpha = 255 - specular.byte.a;
    alpha = pie_ByteScale(alpha, (UBYTE)pieFlagData);//scale transparency by fog value
    colour.byte.a = alpha;
    specular.argb = 0;
    pie_SetBilinear(FALSE);//never bilinear with constant alpha, gives black edges 
  }
  else
  {
    if (pieFlag & pie_BUTTON)
    {
      pie_SetFogStatus(FALSE);
      pie_SetDepthBufferStatus(DEPTH_CMP_LEQ_WRT_ON);
    }
    else
      pie_SetFogStatus(TRUE);
    pie_SetRendMode(REND_GOURAUD_TEX);
    //if hardware fog then alpha is set else unused in decal mode
    //colour.byte.a = MAX_UB_LIGHT;
    if (pieFlag & pie_NO_BILINEAR)
      pie_SetBilinear(FALSE);
    else
      pie_SetBilinear(TRUE);
  }

  if (pieFlag & pie_RAISE)
    pieFlagData = (shape->ymax * (pie_RAISE_SCALE - pieFlagData)) / pie_RAISE_SCALE;

  pie_SetTexturePage(shape->texpage);

  //now draw the shape	
  //rotate and project points from shape->points to scrPoints
  pVertices = shape->points;
  pPixels = &scrPoints[0];

  //--
  for (i = 0; i < shape->npoints; i++, pVertices++, pPixels++)
  {
    tempY = pVertices->y;
    if (pieFlag & pie_RAISE)
    {
      tempY = pVertices->y - pieFlagData;
      if (tempY < 0)
        tempY = 0;
    }
    else if (pieFlag & pie_HEIGHT_SCALED)
    {
      if (pVertices->y > 0)
        tempY = (pVertices->y * pieFlagData) / pie_RAISE_SCALE;
      //if (tempY < 0) tempY = 0;
    }
    rx = pVertices->x * psMatrix->a + tempY * psMatrix->d + pVertices->z * psMatrix->g + psMatrix->j;
    ry = pVertices->x * psMatrix->b + tempY * psMatrix->e + pVertices->z * psMatrix->h + psMatrix->k;
    rz = pVertices->x * psMatrix->c + tempY * psMatrix->f + pVertices->z * psMatrix->i + psMatrix->l;

    pPixels->d3dz = D3DVAL((rz>>STRETCHED_Z_SHIFT));

    tzx = rz >> psRendSurface->xpshift;
    tzy = rz >> psRendSurface->ypshift;

    if ((tzx <= 0) || (tzy <= 0))
    {
      pPixels->d3dx = (float)LONG_WAY;//just along way off screen
      pPixels->d3dy = (float)LONG_WAY;
    }
    else if (pPixels->d3dz < D3DVAL(MIN_STRETCHED_Z))
    {
      pPixels->d3dx = (float)LONG_WAY;//just along way off screen
      pPixels->d3dy = (float)LONG_WAY;
    }
    else
    {
      pPixels->d3dx = D3DVAL((psRendSurface->xcentre + (rx / tzx)));
      pPixels->d3dy = D3DVAL((psRendSurface->ycentre - (ry / tzy)));
    }
  }

  //build and render polygons
  pPolys = shape->polys;
  for (i = 0; i < shape->npolys; i++, pPolys++)
  {
    index = pPolys->pindex;
    piePoly.flags = pPolys->flags;
    if (pieFlag & pie_TRANSLUCENT)
      piePoly.flags |= PIE_ALPHA;
    else if (pieFlag & pie_ADDITIVE)
      piePoly.flags &= (0xffffffff - PIE_COLOURKEYED);//dont treat additive images as colour keyed
    for (n = 0; n < pPolys->npnts; n++, index++)
    {
      pieVrts[n].sx = MAKEINT(scrPoints[*index].d3dx);
      pieVrts[n].sy = MAKEINT(scrPoints[*index].d3dy);
      //cull triangles with off screen points
      if (scrPoints[*index].d3dy > (float)LONG_TEST)
        piePoly.flags = 0;
      pieVrts[n].sz = MAKEINT(scrPoints[*index].d3dz);
      pieVrts[n].tu = pPolys->vrt[n].u;
      pieVrts[n].tv = pPolys->vrt[n].v;
      pieVrts[n].light.argb = colour.argb;
      pieVrts[n].specular.argb = specular.argb;
    }
    piePoly.nVrts = pPolys->npnts;
    piePoly.pVrts = &pieVrts[0];
#ifndef PIEPSX   // was #ifdef _WIN32
    piePoly.pTexAnim = pPolys->pTexAnim;
#endif
    if (piePoly.flags > 0)
      pie_PiePolyFrame(&piePoly, frame,TRUE);	   // draw the polygon ... this is an inline function
  }
  if (pieFlag & pie_BUTTON)
    pie_SetDepthBufferStatus(DEPTH_CMP_ALWAYS_WRT_ON);
}

/***************************************************************************
 * pie_Drawimage
 *
 * General purpose blit function
 * Will support zbuffering, non_textured, coloured lighting and alpha effects
 *
 * replaces all ivis blit functions 
 *
 ***************************************************************************/
//d3d loses edge pixels in triangle draw
//this is a temporary correction that may become an option 

# define EDGE_CORRECTION 0

void pie_DrawImage(const PIEIMAGE* image, const PIERECT* dest, PIESTYLE* style)
{
  /* Set transparent color to be 0 red, 0 green, 0 blue, 0 alpha */
  polyCount++;

  pie_SetTexturePage(image->texPage);

  style->colour.argb = pie_GetColour();
  style->specular.argb = 0x00000000;

  //set up 4 pie verts
  pieVrts[0].sx = dest->x;
  pieVrts[0].sy = dest->y;
  pieVrts[0].sz = (SDWORD)INTERFACE_DEPTH;
  pieVrts[0].tu = image->tu;
  pieVrts[0].tv = image->tv;
  pieVrts[0].light.argb = style->colour.argb;
  pieVrts[0].specular.argb = style->specular.argb;

  pieVrts[1].sx = dest->x + dest->w + EDGE_CORRECTION;
  pieVrts[1].sy = dest->y;
  pieVrts[1].sz = (SDWORD)INTERFACE_DEPTH;
  pieVrts[1].tu = image->tu + image->tw + EDGE_CORRECTION;
  pieVrts[1].tv = image->tv;
  pieVrts[1].light.argb = style->colour.argb;
  pieVrts[1].specular.argb = style->specular.argb;

  pieVrts[2].sx = dest->x + dest->w + EDGE_CORRECTION;
  pieVrts[2].sy = dest->y + dest->h + EDGE_CORRECTION;
  pieVrts[2].sz = (SDWORD)INTERFACE_DEPTH;
  pieVrts[2].tu = image->tu + image->tw + EDGE_CORRECTION;
  pieVrts[2].tv = image->tv + image->th + EDGE_CORRECTION;
  pieVrts[2].light.argb = style->colour.argb;
  pieVrts[2].specular.argb = style->specular.argb;

  pieVrts[3].sx = dest->x;
  pieVrts[3].sy = dest->y + dest->h + EDGE_CORRECTION;
  pieVrts[3].sz = (SDWORD)INTERFACE_DEPTH;
  pieVrts[3].tu = image->tu;
  pieVrts[3].tv = image->tv + image->th + EDGE_CORRECTION;
  pieVrts[3].light.argb = style->colour.argb;
  pieVrts[3].specular.argb = style->specular.argb;
  D3D_PIEPolygon(4, pieVrts);
}

/***************************************************************************
 * pie_Drawimage270
 *
 * General purpose blit function
 * Will support zbuffering, non_textured, coloured lighting and alpha effects
 *
 * replaces all ivis blit functions 
 *
 ***************************************************************************/

void pie_DrawImage270(const PIEIMAGE* image, const PIERECT* dest, PIESTYLE* style)
{
  /* Set transparent color to be 0 red, 0 green, 0 blue, 0 alpha */
  polyCount++;

  pie_SetTexturePage(image->texPage);

  style->colour.argb = pie_GetColour();
  style->specular.argb = 0x00000000;

  //set up 4 pie verts
  //set up 4 pie verts
  pieVrts[0].sx = dest->x;
  pieVrts[0].sy = dest->y;
  pieVrts[0].sz = (SDWORD)INTERFACE_DEPTH;
  pieVrts[3].tu = image->tu;
  pieVrts[3].tv = image->tv;
  pieVrts[0].light.argb = style->colour.argb;
  pieVrts[0].specular.argb = style->specular.argb;

  pieVrts[1].sx = dest->x + dest->h + EDGE_CORRECTION;
  pieVrts[1].sy = dest->y;
  pieVrts[1].sz = (SDWORD)INTERFACE_DEPTH;
  pieVrts[0].tu = image->tu + image->tw + EDGE_CORRECTION;
  pieVrts[0].tv = image->tv;
  pieVrts[1].light.argb = style->colour.argb;
  pieVrts[1].specular.argb = style->specular.argb;

  pieVrts[2].sx = dest->x + dest->h + EDGE_CORRECTION;
  pieVrts[2].sy = dest->y + dest->w + EDGE_CORRECTION;
  pieVrts[2].sz = (SDWORD)INTERFACE_DEPTH;
  pieVrts[1].tu = image->tu + image->tw + EDGE_CORRECTION;
  pieVrts[1].tv = image->tv + image->th + EDGE_CORRECTION;
  pieVrts[2].light.argb = style->colour.argb;
  pieVrts[2].specular.argb = style->specular.argb;

  pieVrts[3].sx = dest->x;
  pieVrts[3].sy = dest->y + dest->w + EDGE_CORRECTION;
  pieVrts[3].sz = (SDWORD)INTERFACE_DEPTH;
  pieVrts[2].tu = image->tu;
  pieVrts[2].tv = image->tv + image->th + EDGE_CORRECTION;
  pieVrts[3].light.argb = style->colour.argb;
  pieVrts[3].specular.argb = style->specular.argb;
  D3D_PIEPolygon(4, pieVrts);
}

/***************************************************************************
 * pie_DrawLine
 *
 * universal line function for hardware
 *
 * Assumes render mode set up externally
 *
 ***************************************************************************/

void pie_DrawLine(const SDWORD x0, const SDWORD y0, const SDWORD x1, const SDWORD y1, const UDWORD colour, const BOOL bClip)
{
  polyCount++;

  pie_SetTexturePage(-1);

  if (bClip)
  {
    SDWORD n = pie_ClipFlat2dLine(x0, y0, x1, y1);
    if (n != 2)
      return;
  }
  d3dVrts[0].sx = (float)x0;
  d3dVrts[0].sy = (float)y0;

  d3dVrts[0].sz = (INTERFACE_DEPTH) * INV_MAX_Z;
  d3dVrts[0].rhw = (float)1.0 / d3dVrts[0].sz;

  d3dVrts[0].tu = (float)0.0;
  d3dVrts[0].tv = (float)0.0;
  d3dVrts[0].color = colour;
  d3dVrts[0].specular = 0;

  memcpy(&d3dVrts[1], &d3dVrts[0], sizeof(D3DTLVERTEX));
  d3dVrts[1].sx = (float)x1;
  d3dVrts[1].sy = (float)y1;

#ifndef NO_RENDER
  D3DDrawPoly(2, &d3dVrts[0]);
#endif
}

/***************************************************************************
 * pie_DrawRect
 *
 * universal rectangle function for hardware
 *
 * Assumes render mode set up externally, draws filled rectangle
 *
 ***************************************************************************/
# define D3D_RECT_CORRECTION 0

void pie_DrawRect(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1, const UDWORD colour, const BOOL bClip)
{
  SDWORD swap;
  polyCount++;

  if (bClip)
  {
    if (x0 > psRendSurface->clip.right || x1 < psRendSurface->clip.left || y0 > psRendSurface->clip.bottom || y1 < psRendSurface->
      clip.top)
      return;

    if (x0 < psRendSurface->clip.left)
      x0 = psRendSurface->clip.left;
    if (x1 > psRendSurface->clip.right)
      x1 = psRendSurface->clip.right;
    if (y0 < psRendSurface->clip.top)
      y0 = psRendSurface->clip.top;
    if (y1 > psRendSurface->clip.bottom)
      y1 = psRendSurface->clip.bottom;
  }

  if (x1 < x0)
  {
    swap = x0;
    x0 = x1;
    x1 = swap;
  }
  if (y1 < y0)
  {
    swap = y0;
    y0 = y1;
    y1 = swap;
  }
  d3dVrts[0].sx = (float)x0;
  d3dVrts[0].sy = (float)y0;
  //cull triangles with off screen points
  d3dVrts[0].sz = (INTERFACE_DEPTH) * INV_MAX_Z;
  d3dVrts[0].rhw = (float)1.0 / d3dVrts[0].sz;

  d3dVrts[0].tu = (float)0.0;
  d3dVrts[0].tv = (float)0.0;
  d3dVrts[0].color = colour;
  d3dVrts[0].specular = 0;

  memcpy(&d3dVrts[1], &d3dVrts[0], sizeof(D3DTLVERTEX));
  memcpy(&d3dVrts[2], &d3dVrts[0], sizeof(D3DTLVERTEX));
  memcpy(&d3dVrts[3], &d3dVrts[0], sizeof(D3DTLVERTEX));
  memcpy(&d3dVrts[4], &d3dVrts[0], sizeof(D3DTLVERTEX));

  d3dVrts[1].sx = (float)x1 + D3D_RECT_CORRECTION;
  d3dVrts[1].sy = (float)y0;

  d3dVrts[2].sx = (float)x1 + D3D_RECT_CORRECTION;
  d3dVrts[2].sy = (float)y1 + D3D_RECT_CORRECTION;

  d3dVrts[3].sx = (float)x0;
  d3dVrts[3].sy = (float)y1 + D3D_RECT_CORRECTION;

#ifndef NO_RENDER
  D3DDrawPoly(3, &d3dVrts[2]);
  D3DDrawPoly(3, &d3dVrts[0]);
#endif
}

/***************************************************************************
 * pie_PiePoly
 *
 * universal poly draw function for hardware
 *
 * Assumes render mode set up externally
 *
 ***************************************************************************/

static void pie_PiePoly(PIEPOLY* poly, const BOOL bClip)
{
  static BOOL bBilinear;

  polyCount++;
  // handle texture animated polygons
  if (!(poly->flags & PIE_NO_CULL) && (poly->nVrts >= 3))
  {
    //cull if backfaced
    if (!pie_PieClockwise(poly->pVrts))
      return;//culled
  }

  if (bClip)
  {
    SDWORD n = pie_ClipTextured(poly->nVrts, poly->pVrts, &clippedVrts[0],TRUE);
    poly->nVrts = n;
    poly->pVrts = &clippedVrts[0];
  }
  if (poly->nVrts >= 3)
  {
    if (poly->flags & PIE_COLOURKEYED)
    {
      bBilinear = pie_GetBilinear();
      pie_SetBilinear(FALSE);
      D3D_PIEPolygon(poly->nVrts, poly->pVrts);
      pie_SetBilinear(bBilinear);
    }
    else
      D3D_PIEPolygon(poly->nVrts, poly->pVrts);
  }
}

static void pie_PiePolyFrame(PIEPOLY* poly, int frame, const BOOL bClip)
{
  int uFrame, vFrame, framesPerLine;

  // handle texture animated polygons
  if (!(poly->flags & PIE_NO_CULL) && (poly->nVrts >= 3))
  {
    //cull if backfaced
    if (!pie_PieClockwise(poly->pVrts))
      return;//culled
    poly->flags |= PIE_NO_CULL;//dont check culling again for this poly
  }

  if ((poly->flags & iV_IMD_TEXANIM) && (frame != 0))
  {
#ifndef PIEPSX   // was #ifdef _WIN32
    if (poly->pTexAnim != NULL)
    {
      if (poly->pTexAnim->nFrames >= 0)
        frame %= poly->pTexAnim->nFrames;
      else //frame is colour key
        frame %= (-poly->pTexAnim->nFrames);
      if (frame > 0)
      {
        // HACK - fix this!!!!
        framesPerLine = 256 / poly->pTexAnim->textureWidth;
        //should be		framesPerLine = iV_TEXTEX(texPage)->width / poly->pTexAnim->textureWidth;
        vFrame = 0;
        while (frame >= framesPerLine)
        {
          frame -= framesPerLine;
          vFrame += poly->pTexAnim->textureHeight;
        }
        uFrame = frame * poly->pTexAnim->textureWidth;

        for (int j = 0; j < poly->nVrts; j++)
        {
          poly->pVrts[j].tu += uFrame;
          poly->pVrts[j].tv += vFrame;
        }
      }
    }
#endif
  }
#ifndef NO_RENDER
  //draw with new texture data
  pie_PiePoly(poly, bClip);
#endif
}

/***************************************************************************
 * pie_D3DPoly
 *
 * D3D specific poly draw function should change to use hardpoly
 *
 * Assumes render mode NOT set up externally
 *                     ---   
 ***************************************************************************/

void pie_D3DPoly(PIED3DPOLY* poly)
{
  polyCount++;
  D3DDrawPoly(poly->nVrts, &poly->pVrts[0]);
}

//ivis style draw function
void pie_DrawTriangle(iVertex* pv, iTexture* texPage, UDWORD renderFlags, iPoint* offset)
{
  iVertex clip[iV_POLY_MAX_POINTS];

  if (!PIE_CLOCKWISE(pv[0].x, pv[0].y, pv[1].x, pv[1].y, pv[2].x, pv[2].y))
    return;

  UDWORD n = pie_PolyClipTex2D(3, pv, &clip[0]);
  if (n == 0)
    return;

  // Dealing with triangles?
  if (n == 3)
  {
    if ((rendSurface.usr == iV_MODE_4101) || (rendSurface.usr == REND_GLIDE_3DFX))
      iV_tgTriangle(clip, texPage);
  }
  else if (n > 3) // If not, then it's a n sided polygon with n > 3
  {
    if ((rendSurface.usr == iV_MODE_4101) || (rendSurface.usr == REND_GLIDE_3DFX))
      iV_tgPolygon(n, clip, texPage);
  }
}

void pie_DrawFastTriangle(PIEVERTEX* v1, PIEVERTEX* v2, PIEVERTEX* v3, iTexture* texPage, const int pieFlag, const int pieFlagData)
{
  UBYTE alpha;

  if ((v2->sy - v1->sy) * (v3->sx - v2->sx) > (v2->sx - v1->sx) * (v3->sy - v2->sy))
    return;

  tileCount++;

  UDWORD n = pie_ClipTexturedTriangleFast(v1, v2, v3, &clippedVrts[0], FALSE);//no specular for glide

  if (n < 3)
  {
    /* Offscreen, so do one */
    return;
  }

  /* Set tranlucency */
  if (pieFlag & pie_ADDITIVE)//Assume also translucent
  {
    pie_SetFogStatus(FALSE);
    pie_SetRendMode(REND_ADDITIVE_TEX);
    alpha = (UBYTE)pieFlagData;
    pie_SetBilinear(TRUE);
  }
  else if (pieFlag & pie_TRANSLUCENT)
  {
    pie_SetFogStatus(FALSE);
    pie_SetRendMode(REND_ALPHA_TEX);
    alpha = (UBYTE)pieFlagData;
    pie_SetBilinear(FALSE);//never bilinear with constant alpha, gives black edges 
  }
  else
  {
    pie_SetFogStatus(TRUE);
    pie_SetRendMode(REND_GOURAUD_TEX);
    alpha = MAX_UB_LIGHT;
    if (pieFlag & pie_NO_BILINEAR)
      pie_SetBilinear(FALSE);
    else
      pie_SetBilinear(TRUE);
  }
}

void pie_DrawPoly(const SDWORD numVrts, PIEVERTEX* aVrts, const SDWORD texPage, void* psEffects)
{
  SDWORD i;
  iIMDPoly imdPoly;
  PIED3DPOLY renderPoly;

  /*	Since this is only used from within source for the terrain draw - we can backface cull the
		polygons.


	*/
  if ((aVrts[1].sy - aVrts[0].sy) * (aVrts[2].sx - aVrts[1].sx) > (aVrts[1].sx - aVrts[0].sx) * (aVrts[2].sy - aVrts[1].sy))
    return;

  tileCount++;
  pie_SetTexturePage(texPage);
  pie_SetFogStatus(TRUE);
  if (psEffects == NULL)//jps 15apr99 translucent water code
    pie_SetRendMode(REND_GOURAUD_TEX);//jps 15apr99 old solid water code
  else//jps 15apr99 translucent water code
    pie_SetRendMode(REND_ALPHA_TEX);//jps 15apr99 old solid water code
  pie_SetBilinear(TRUE);

  renderPoly.nVrts = pie_ClipTextured(numVrts, &aVrts[0], &clippedVrts[0], TRUE);
  renderPoly.flags = 0x08;
  renderPoly.pVrts = &d3dVrts[0];
  for (i = 0; i < renderPoly.nVrts; i++)
  {
    d3dVrts[i].sx = (float)clippedVrts[i].sx;
    d3dVrts[i].sy = (float)clippedVrts[i].sy;
    //cull triangles with off screen points
    if (d3dVrts[i].sy > (float)LONG_TEST)
      renderPoly.flags = 0;
    d3dVrts[i].sz = (float)clippedVrts[i].sz * INV_MAX_Z;
    d3dVrts[i].rhw = (float)1.0 / (float)clippedVrts[i].sz;
    d3dVrts[i].tu = (float)clippedVrts[i].tu * INV_TEX_SIZE;
    d3dVrts[i].tv = (float)clippedVrts[i].tv * INV_TEX_SIZE;
    if (psEffects == NULL)//jps 15apr99 translucent water code
    {
      d3dVrts[i].color = clippedVrts[i].light.argb;//jps 15apr99 old solid water code
      d3dVrts[i].specular = clippedVrts[i].specular.argb;//jps 15apr99 old solid water code
    }
    else//jps 15apr99 translucent water code
    {
      UBYTE* psAlpha = psEffects;
      UBYTE alpha = *psAlpha;//dont scale transparency by fog value
      clippedVrts[i].light.byte.a = alpha;
      d3dVrts[i].color = clippedVrts[i].light.argb;
      d3dVrts[i].specular = clippedVrts[i].specular.argb;
    }
  }
  if (renderPoly.nVrts >= 3)
    pie_D3DPoly(&renderPoly);	   // draw the polygon ... this is an inline function
}

void pie_DrawTile(PIEVERTEX* pv0, PIEVERTEX* pv1, PIEVERTEX* pv2, PIEVERTEX* pv3, const SDWORD texPage)
{
  SDWORD i;
  PIED3DPOLY renderPoly;

  tileCount++;

  pie_SetRendMode(TRANS_DECAL);
  pie_SetTexturePage(texPage);
  pie_SetBilinear(TRUE);

  memcpy(&pieVrts[0], pv0, sizeof(PIEVERTEX));
  memcpy(&pieVrts[1], pv1, sizeof(PIEVERTEX));
  memcpy(&pieVrts[2], pv2, sizeof(PIEVERTEX));
  memcpy(&pieVrts[3], pv3, sizeof(PIEVERTEX));
  renderPoly.nVrts = pie_ClipTextured(4, &pieVrts[0], &clippedVrts[0], TRUE);
  renderPoly.flags = 0x08;
  renderPoly.pVrts = &d3dVrts[0];
  for (i = 0; i < renderPoly.nVrts; i++)
  {
    DWORD colour = (clippedVrts[i].light.byte.a << 24) + (clippedVrts[i].light.byte.r << 16) + (clippedVrts[i].light.byte.g << 8)
      + clippedVrts[i].light.byte.b;
    DWORD specular = (clippedVrts[i].specular.byte.a << 24) + (clippedVrts[i].specular.byte.r << 16) + (clippedVrts[i].specular.
      byte.g << 8) + clippedVrts[i].specular.byte.b;

    d3dVrts[i].sx = (float)clippedVrts[i].sx;
    d3dVrts[i].sy = (float)clippedVrts[i].sy;
    //cull triangles with off screen points
    if (d3dVrts[i].sy > (float)LONG_TEST)
      renderPoly.flags = 0;
    d3dVrts[i].sz = (float)clippedVrts[i].sz * INV_MAX_Z;
    d3dVrts[i].rhw = (float)1.0 / d3dVrts[i].sz;
    d3dVrts[i].tu = (float)clippedVrts[i].tu * INV_TEX_SIZE;
    d3dVrts[i].tv = (float)clippedVrts[i].tv * INV_TEX_SIZE;
    d3dVrts[i].color = colour;
    d3dVrts[i].specular = specular;
  }
  pie_D3DPoly(&renderPoly);	  
}

void pie_GetResetCounts(SDWORD* pPieCount, SDWORD* pTileCount, SDWORD* pPolyCount, SDWORD* pStateCount)
{
  *pPieCount = pieCount;
  *pTileCount = tileCount;
  *pPolyCount = polyCount;
  *pStateCount = pieStateCount;

  pieCount = 0;
  tileCount = 0;
  polyCount = 0;
  pieStateCount = 0;
}
