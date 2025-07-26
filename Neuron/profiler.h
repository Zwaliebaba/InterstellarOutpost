#ifndef INCLUDED_PROFILER_H
#define INCLUDED_PROFILER_H

#include "llist.h"
#include "sorting_hash_table.h"

class ProfiledElement;

//*****************************************************************************
// Class Profiler
//*****************************************************************************

class Profiler
{
  bool m_insideRenderSection;	                    // Used to decide whether to do a glFinish for each call to EndProfile

  public:
    ProfiledElement* m_currentElement;		                    // Stores the currently active profiled element
    ProfiledElement* m_rootElement;
    bool m_doGlFinish;
    float m_endOfSecond;
    float m_lengthOfLastSecond;	                    // Will be somewhere between 1.0 and (1.0 + g_advanceTime)
    float m_lastFrameStart;
    float m_maxFound;

    LList<int> m_frameTimes;

    Profiler();
    ~Profiler();

    static void Start();
    static void Stop();
    void Advance();

    void RenderStarted();
    void RenderEnded();

    void StartProfile(const char* _name);
    void EndProfile(const char* _name);

    void ExpandAll();
    void ResetHistory();

    ProfiledElement* LookupElement(const char* _name);
};

extern Profiler* g_profiler;

#ifdef NO_PROFILER
#define START_PROFILE(itemName)
#define END_PROFILE(itemName)
#else
#define START_PROFILE(itemName)             if(g_profiler) g_profiler->StartProfile(itemName)
#define END_PROFILE(itemName)               if(g_profiler) g_profiler->EndProfile(itemName)
#endif

//*****************************************************************************
// Class ProfiledElement
//*****************************************************************************

class ProfiledElement
{
  public:
    float m_currentTotalTime;		                    // Values used for accumulating the profile for the current second
    int m_currentNumCalls;                          // In seconds
    float m_lastTotalTime;		                    // Values used for storing the profile for the previous second
    int m_lastNumCalls;                             // In seconds		
    float m_historyTotalTime;		                    // Values used for storing history data (accumulation of all m_lastTotalTime
    float m_historyNumSeconds;                        // and m_lastNumCalls values since last reset)
    int m_historyNumCalls;                          // In seconds
    float m_shortest;                                 // Values used for storing the longest and shortest duration spent inside
    float m_longest;                                  // this elements profile. These values are reset when the history is reset
    float m_callStartTime;
    bool m_isExpanded;			                    // Bit of data that a tree view display can use
    bool m_wasExpanded;
    char* m_name;

    SortingHashTable<ProfiledElement*> m_children;
    ProfiledElement* m_parent;

    ProfiledElement(const char* _name, ProfiledElement* _parent);
    ~ProfiledElement();

    void Start();
    void End();
    void Advance();
    void ResetHistory();
    void ResetTotalTime();

    float GetMaxChildTime();
};

#endif
