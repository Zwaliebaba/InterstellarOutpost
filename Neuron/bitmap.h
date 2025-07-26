#ifndef INCLUDED_BITMAP_H
#define INCLUDED_BITMAP_H

class RGBAColour;
class jpeg_decoder;
class BitmapFileHeader;
class BitmapInfoHeader;
class BinaryReader;

class BitmapRGBA
{
  void ReadBMPFileHeader(BinaryReader* f, BitmapFileHeader* fileheader);
  void ReadWinBMPInfoHeader(BinaryReader* f, BitmapInfoHeader* infoheader);
  void ReadOS2BMPInfoHeader(BinaryReader* f, BitmapInfoHeader* infoheader);

  void ReadBMPPalette(int ncols, RGBAColour pal[256], BinaryReader* f, int win_flag);
  void Read4BitLine(int length, BinaryReader* f, RGBAColour* pal, int line);
  void Read8BitLine(int length, BinaryReader* f, RGBAColour* pal, int line);
  void Read24BitLine(int length, BinaryReader* f, int line);
  void Read32BitLine(int length, BinaryReader* f, int line);
  void LoadBmp(BinaryReader* _in);

  public:
    int m_width;
    int m_height;
    RGBAColour* m_pixels;
    RGBAColour** m_lines;

    BitmapRGBA();
    BitmapRGBA(const BitmapRGBA& _other);
    BitmapRGBA(int _width, int _height);
    BitmapRGBA(const char* _filename);
    BitmapRGBA(BinaryReader* _reader, const char* _type);
    ~BitmapRGBA();

    void Initialize(int _width, int _height);
    void Initialize(const char* _filename);
    void Initialize(BinaryReader* _reader, const char* _type);

    void Clear(const RGBAColour& colour);

    void PutPixel(int x, int y, const RGBAColour& colour);
    void PutPixelOr(int x, int y, const RGBAColour& colour);
    RGBAColour GetPixel(int x, int y) const;

    void PutPixelClipped(int x, int y, const RGBAColour& colour);
    const RGBAColour& GetPixelClipped(int x, int y) const;

    void DrawLine(int x1, int y1, int x2, int y2, const RGBAColour& colour);

    RGBAColour GetInterpolatedPixel(float x, float y) const;

    void Blit(int srcX, int srcY, int srcW, int srcH, const BitmapRGBA* _srcBmp, int destX, int destY, int destW, int destH,
              bool _bilinear);

    void BlitOr(int srcX, int srcY, int srcW, int srcH, const BitmapRGBA* _srcBmp, int destX, int destY, int destW, int destH,
                bool _bilinear);

    void ApplyBlurFilter(float _scale);
    void ApplyDilateFilter();

    void ConvertPinkToTransparent();
    void ConvertColourToAlpha();	// Luminance of rgb data is copied into the alpha channel and the rgb data is set to 255,255,255

    void ConvertToGreyScale();		// Colour is averaged out
    void ConvertToColour(RGBAColour _col,
                         int _threshold =
                           0);    // any colour in the image is replaced - white is left white and black is totally replaced
    void ConvertColour(RGBAColour oldColour, RGBAColour newColour);
    void ConvertRedChannel(RGBAColour newColour);
    void SwapRB();
    int ConvertToTexture(bool _mipmapping = true, bool _compressed = false) const;
    int ConvertToTextureAsync(bool _mipmapping = true, bool _compressed = false) const;

    static void SetMaxTextureSize(int size);
    static int GetMaxTextureSize(void);

    void CheckGLError() const;
};

#endif
