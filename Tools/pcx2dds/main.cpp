#include "pch.h"
#include "Color.h"
#include "DirectXTex.h"
#include "Pcx.h"

using namespace winrt;
using namespace Windows::Foundation;

ColorIndex* g_pix;
Color* g_hipix;
int g_mapsize, g_width, g_height;

void CopyImage(int w, int h, uint8_t* p)
{
  g_pix = new ColorIndex[g_mapsize];
  memcpy(g_pix, p, g_mapsize);
}

void CopyHighColorImage(int w, int h, uint32_t* p)
{
  g_hipix = new Color[g_mapsize];
  memcpy(g_hipix, p, g_mapsize * sizeof(uint32_t));
}

void CopyAlphaImage(int w, int h, uint8_t* a)
{
  Color* p = g_hipix;

  for (int i = 0; i < g_mapsize; i++)
  {
    p->SetAlpha(*a);
    p++;
    a++;
  }
}

void CopyAlphaRedChannel(int w, int h, uint32_t* a)
{
  if (!g_hipix || g_width != w || g_height != h)
    return;

  Color* p = g_hipix;

  for (int i = 0; i < g_mapsize; i++)
  {
    p->SetAlpha(static_cast<uint8_t>((*a & Color::RMask) >> Color::RShift));
    p++;
    a++;
  }
}

void MakeHighColor()
{
  g_hipix = new Color[g_mapsize];

  ColorIndex* src = g_pix;
  Color* dst = g_hipix;

  for (int y = 0; y < g_height; y++)
    for (int x = 0; x < g_width; x++)
    {
      *dst++ = src->Index();
      src++;
    }
}

int main(int argc, char* argv[])
{
  PcxImage pcx;
  PcxImage pcxAlpha;
  std::string hrName, alphaName(argv[1]);
  std::wstring outFile;
  int ret;

  init_apartment();

  if (argc != 2)
  {
    printf("Usage: pcx2dds [pcxfile]");
    return 0;
  }

  auto ext = alphaName.find_last_of('.');
  if (ext == std::string::npos)
  {
    printf("Incorrect file");
    return 0;
  }
  std::string basename = alphaName.substr(0, ext);

  hrName = basename + "+.pcx";

  struct _stat64 fileStat {};
  if (_stat64(hrName.c_str(), &fileStat))
    ret = pcx.Load(hrName.c_str());
  else
    ret = pcx.Load(argv[1]);

  if (ret != PCX_OK)
  {
    printf("Incorrect file");
    return 0;
  }


  g_mapsize = pcx.width * pcx.height;
  g_width = pcx.width;
  g_height = pcx.height;

  if (pcx.bitmap)
  {
    CopyImage(pcx.width, pcx.height, pcx.bitmap);
  }
  else if (pcx.himap)
  {
    CopyHighColorImage(pcx.width, pcx.height, (uint32_t*)pcx.himap);
  }

  alphaName = basename + "@.pcx";
  outFile = std::wstring(basename.begin(), basename.end()) + L".dds";

  ret = pcxAlpha.Load(alphaName.c_str());
  if (ret == PCX_OK)
  {
    if (pcxAlpha.bitmap)
      CopyAlphaImage(pcxAlpha.width, pcxAlpha.height, pcxAlpha.bitmap);
    else if (pcxAlpha.himap)
      CopyAlphaRedChannel(pcxAlpha.width, pcxAlpha.height, (uint32_t*)pcxAlpha.himap);
  }

  if (pcx.bitmap)
    MakeHighColor();

  DDS_FLAGS ddsFlags = DDS_FLAGS_NONE;

  Image ddsImage;
  ddsImage.height = g_height;
  ddsImage.width = g_width;
  ddsImage.format = DXGI_FORMAT_B8G8R8A8_UNORM;
  ddsImage.pixels = (uint8_t*)g_hipix;

  ComputePitch(DXGI_FORMAT_R8G8B8A8_UNORM, g_width, g_height, ddsImage.rowPitch, ddsImage.slicePitch);

  SaveToDDSFile(ddsImage, ddsFlags, outFile.c_str());
}
