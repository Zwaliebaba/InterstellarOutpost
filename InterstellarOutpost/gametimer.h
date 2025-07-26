#ifndef _included_gametimer_h
#define _included_gametimer_h

// Game Timer
//
// A network-safe timer to keep track of the exact time
// Allows the rate of time to change
// (eg proper pause support, 1/2 speed, 2x speed etc)
//
// Replaces g_gameTime, GetNetworkTime, SERVER_ADVANCE_PERIOD etc
//

#define    SERVER_ADVANCE_PERIOD       g_gameTimer.GetServerAdvancePeriod()
#define    g_predictionTime            g_gameTimer.GetPredictionTime()
#define    GetNetworkTime              g_gameTimer.GetGameTime

class GameTimer
{
  public:
    float m_gameSpeed;
    float m_gameTime;
    float m_accurateTime;
    float m_lastClientAdvance;
    float m_estimatedServerStartTime;

  protected:
    float m_requestedSpeed;
    float m_requestedSpeedOfChange;
    float m_requestedSpeedLength;

    float m_lastCallToAccurateTime;

    bool m_lockSpeedChange;

  public:
    GameTimer();

    void Reset();
    void Tick();

    float GetGameSpeed();
    float GetGameTime();
    float GetAccurateTime();                      // NOT net-safe, NOT thread-safe
    float GetAccurateTime(float _futureTime);  // NOT net-safe, thread-safe
    float GetServerAdvancePeriod();
    float GetPredictionTime();
    float GetRequestedGameSpeed();

    bool IsPaused();

    void RequestSpeedChange(float newSpeed, float speedOfChange,
                            float totalTimeOfChange);          // speedOfChange : 1=immediate, < 1 = slower

    void DebugRender();

    void LockSpeedChange();
};

inline float GameTimer::GetGameTime() { return m_gameTime; }

extern GameTimer g_gameTimer;

#endif
