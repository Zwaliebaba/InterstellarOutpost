#ifndef _included_animatedpanel_h
#define _included_animatedpanel_h

#include "darray.h"
#include "llist.h"
#include "text_file_writer.h"
#include "text_stream_readers.h"

class AnimatedPanelObject;
class AnimatedPanelKeyframe;

// ============================================================================
// AnimatedPanelObject

class AnimatedPanel
{
  public:
    LList<AnimatedPanelObject*> m_objects;

    int m_width;
    int m_height;
    float m_start;
    float m_stop;

    float m_time;

    AnimatedPanel();
    ~AnimatedPanel();

    int NewObject();
    void DeleteObject(int objId);

    int NewKeyframe(int objId, float timeIndex);
    int GetKeyframe(int objId, float timeIndex, float maxTimeDiff);
    void DeleteKeyframe(int objId, int keyframeId);

    bool CalculateObjectProperties(int objId, float timeIndex, AnimatedPanelKeyframe& result);

    void Read(TextReader* reader);
    void Write(TextFileWriter* writer);
};

// ============================================================================
// AnimatedPanelObject

class AnimatedPanelObject
{
  public:
    LList<AnimatedPanelKeyframe*> m_keyframes;

    ~AnimatedPanelObject();

    void Read(TextReader* reader);
};

// ============================================================================
// AnimatedPanelKeyframe

class AnimatedPanelKeyframe
{
  public:
    float m_timeIndex;
    char m_imageName[256];
    float m_x;
    float m_y;
    int m_colour;
    float m_scale;
    float m_angle;
    int m_flipHoriz;
    int m_alpha;

    enum
    {
      ColourNone,
      ColourFriendly,
      ColourEnemy,
      ColourInvisible
    };

    AnimatedPanelKeyframe();

    void Read(TextReader* reader);
};

#endif
