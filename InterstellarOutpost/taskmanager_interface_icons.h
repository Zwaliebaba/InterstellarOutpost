#ifndef _included_taskmanagerinterfaceicons_h
#define _included_taskmanagerinterfaceicons_h

#include "entity.h"
#include "llist.h"
#include "taskmanager_interface.h"

class QuickUnitButton;

#define NUM_TASKMANAGER_ICONS_PARTICLES 256

class TaskManagerParticle
{
  public:
    float alpha;
    float size;
    Vector2 speed;
    Vector2 pos;

    TaskManagerParticle()
      : alpha(0.0f),
        size(0.0f)
    {
      speed = Vector2(0.0f, 0.0f);
      pos = Vector2(0.0f, 0.0f);
    }
};

class TaskManagerInterfaceIcons : public TaskManagerInterface
{
  protected:
    enum
    {
      ScreenOverlay,                  // On all screens
      ScreenTaskManager,
      ScreenObjectives,
      ScreenResearch
    };

    int m_screenId;

    float m_screenY;
    float m_desiredScreenY;
    float m_screenW;
    float m_screenH;

    float m_chatLogY;

    LList<ScreenZone*> m_screenZones;               // All clickable areas on-screen
    LList<ScreenZone*> m_newScreenZones;            // New zones generated this frame
    LList<KeyboardShortcut*> m_keyboardShortcuts;         // Keyboard shortcuts to screenzones
    int m_currentScreenZone;
    int m_currentMouseScreenZone;
    int m_currentScrollZone;
    float m_screenZoneTimer;
    double m_taskManagerDownTime;

    bool* m_objectivesChanged;
    TaskManagerParticle m_objectiveParticles[256];
    LList<UnicodeString*> m_progressBarList;
    bool m_progressBarCompleted[256];
    float m_progressBarFontSize;
    float m_progressBarLongestStrSize;
    int m_currentParticlesIndex;

    void AdvanceScrolling();
    void AdvanceScreenEdges();
    void AdvanceScreenZones();
    void AdvanceKeyboardShortcuts();
    void AdvanceTerminate();
    void AdvanceProgressBar();

    void HideTaskManager();

    bool ScreenZoneHighlighted(ScreenZone* _zone);
    void RunScreenZone(const char* _name, int _data);          // Occurs during click or keypress

    void SetupRenderMatrices(int _screenId);
    void ConvertMousePosition(float& _x, float& _y);
    void RestoreRenderMatrices();

    void RenderTargetAreas();
    void RenderMessages();
    void RenderRunningTasks();
    void RenderOverview();
    void RenderTaskManager();
    void RenderObjectives();
    void RenderResearch();
    void RenderTitleBar();
    void RenderScreenZones();
    void RenderTooltip();
    void RenderCreateTaskMenu();
    void RenderProgressBar();

    void RenderCompass(float _screenX, float _screenY, const Vector3& _worldPos, bool selected, float _size);

    bool ButtonHeld();
    bool ButtonHeldAndReleased();

    void InitProgressBarList();

  public:
    TaskManagerInterfaceIcons();
    ~TaskManagerInterfaceIcons() override;

    void Advance() override;
    void Render() override;

    bool ControlEvent(TMControl _type) override;
    bool AdviseCreateControlHelpBlue() override;
    bool AdviseCreateControlHelpGreen() override;
    bool AdviseCloseControlHelp() override;
    bool AdviseOverSelectableZone() override;
};

#endif
