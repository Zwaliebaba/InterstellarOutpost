#ifndef _included_mapfile_h
#define _included_mapfile_h

#include "directory.h"

#define MAPFILE_MAPDATA                 "MapData"
#define MAPFILE_LANDSCAPETEX            "MapLandscapeTexture"
#define MAPFILE_WAVESTEX                "MapWavesTexture"
#define MAPFILE_WATERTEX                "MapWaterTexture"
#define MAPFILE_TEXTUREWIDTH            "TextureWidth"
#define MAPFILE_TEXTUREHEIGHT           "TextureHeight"
#define MAPFILE_THUMBNAIL               "MapThumbnail"

class TextReader;

class MapFile
{
  public:
    int m_levelDataLength;
    char* m_levelData;
    char* m_filename;
    char* m_landscapeTextureFilename;
    char* m_thumbnailTextureFilename;
    char* m_wavesTextureFilename;
    char* m_waterTextureFilename;

    MapFile();
    ~MapFile();

    TextReader* GetTextReader();

    void LoadTextures(Directory* directory);   /* Pull out any textures from the Directory and stick them in the resource system */
    bool LoadTexture(Directory* _directory, const char* _texName, int _texNum, char** _newFilename);
};

#endif
