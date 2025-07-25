#ifndef _INCLUDED_APP_H
#define _INCLUDED_APP_H

#include "net_lib.h"
#include "rgb_colour.h"
#include "llist.h"

class Camera;
class Location;
class Server;
class ClientToServer;
class Renderer;
class UserInput;
class Resource;
class SoundSystem;
class LocationInput;
class LangTable;
class EffectProcessor;
class GlobalWorld;
class ParticleSystem;
class TaskManagerInterface;
class Script;
class GameCursor;
class GameMenu;
class StartSequence;
class AttractMode;
class BitmapRGBA;
class Multiwinia;
class ShamanInterface;
class MarkerSystem;
class QNetManager;
class NetLib;
class AchievementTracker;
class WorkQueue;
class DelayedJob;
class TextFileWriter;
class TextReader;
class EntityGrid;
class Team;

#ifdef BENCHMARK_AND_FTP
    class BenchMark;
#endif

class App
{
  public:
    // Library Code Objects
    UserInput* m_userInput;
    Resource* m_resource;
    SoundSystem* m_soundSystem;
    ParticleSystem* m_particleSystem;
    LangTable* m_langTable;

    // Things that are the world
    GlobalWorld* m_globalWorld;
    Location* m_location;
    int m_locationId;

    // Everything else
    Camera* m_camera;
    Server* m_server;                  // Server process, can be NULL if client
    ClientToServer* m_clientToServer;          // Clients connection to Server
    NetMutex m_networkMutex;
    NetMutex m_delayedJobListMutex;

    NetLib* m_netLib;

    NetThreadId m_mainThreadId;
    Renderer* m_renderer;
    LocationInput* m_locationInput;
    EffectProcessor* m_effectProcessor;
    TaskManagerInterface* m_taskManagerInterface;
    Script* m_script;
    GameCursor* m_gameCursor;
    StartSequence* m_startSequence;
    AttractMode* m_attractMode;
    GameMenu* m_gameMenu;
    Multiwinia* m_multiwinia;
    ShamanInterface* m_shamanInterface;
    MarkerSystem* m_markerSystem;
#ifdef BENCHMARK_AND_FTP
    BenchMark           *m_benchMark;
#endif

    AchievementTracker* m_achievementTracker;

    int m_difficultyLevel;			// Cached from preferences
    bool m_largeMenus;

    bool m_usingFontCopies;
    bool m_steamInited;

    // State flags
    bool m_userRequestsPause;
    bool m_lostFocusPause;
    bool m_editing;

    // Requested state flags
    int m_requestedLocationId;		// -1 for global world
    bool m_requestToggleEditing;
    bool m_requestQuit;

    char m_userProfileName[256];
    char m_requestedMission[256];
    char m_requestedMap[256];
    bool m_levelReset;
    char m_gameDataFile[256];

    RGBAColour m_backgroundColour;

    bool m_atMainMenu;       // true when the player is viewing the darwinia/mutliwinia menu
    bool m_atLobby;			// Viewing Lobby (Multiplayer Page)
    int m_gameMode;
    bool m_loadingLocation;
    bool m_spectator;

    bool m_hideInterface;
    bool m_soundsLoaded;
    bool m_requireSoundsLoaded;

    bool m_doMenuTransition;
    bool m_checkedForPDLC;

    // these should be renamed once the list of achievements has been finalised
    enum
    {
      DarwiniaAchievementDominator = 0,       // domnation achievement
      DarwiniaAchievementHoarder,             // CTS achievement
      DarwiniaAchievementHailToTheKing,       // king of the hill achievement
      DarwiniaAchievementUncladSkies,         // rocket riot achievement
      DarwiniaAchievementAggravatedAssault,	// Assault achievement
      DarwiniaAchievementMasterPlayer,        // Beat someone who already has Master Player
      DarwiniaAchievementMasterOfMultiwinia,  // won a game on every single game map
      DarwiniaAchievementExplorer,            // played a game on every single map
      DarwiniaAchievementCarnage,             // killed more than 3000 enemy darwinians in a single game
      DarwiniaAchievementBlitzMaster,         // blitzkrieg achievement
      DarwiniaAchievementWrongGame,           // nuke one of your allies in a 4p coop game
      DarwiniaAchievementGenocide,			// Kill a total of 100,000 Darwinians
      NumAchievements
    };

#ifdef TARGET_OS_VISTA
	BitmapRGBA			*m_thumbnailScreenshot;
	bool				m_saveThumbnail;
#endif

    enum
    {
      GameModeNone,
      GameModePrologue,
      GameModeCampaign,
      GameModeMultiwinia,
      NumGameModes
    };

    App();
    ~App();

    void SetProfileName(const char* _profileName);
    bool LoadProfile();
    bool SaveProfile(bool _global, bool _local);
    void ResetLevel(bool _global);

    void HandleDelayedJobs();
    void AddDelayedJob(DelayedJob* _dJob);

    void StartNetwork(bool _iAmAServer, const char* _serverIp, int _serverPort);
    bool StartSinglePlayerServer();
    HRESULT StartMultiPlayerServer();
    void ShutdownCurrentGame();

    std::string GetFirstAvailableLanguage();
    const char* GetDefaultLanguage();
    void InitLanguage();
    void SetLanguage(const char* _language, bool _test);
    bool TrySetLanguage(const std::string& _language);

    void InitMetaServer();

    bool Multiplayer();
    bool IsSinglePlayer();

    static void UseProfileDirectory(bool _profileDirectory);
    static const char* GetProfileDirectory();
    static const char* GetPreferencesPath();
    static const char* GetScreenshotDirectory();
    static const char* GetMapDirectory();

    void UpdateDifficultyFromPreferences();

    bool ToggleGamePaused();
    bool GamePaused() const;

    bool EarnedAchievement(int _achievementId);
    void
    CheckMasterAchievement();  // check to see if the signed in player is on the master list, and give the acheivement if they are
    void GiveAchievement(int _achievementId);

    bool IsFullVersion();

    bool MultiplayerPermitted();
    bool HostGamePermitted();
    bool IsMapAvailableInDemo(int gameMode, int mapId);
    bool IsGameModePermitted(int gameMode);
    bool IsMapPermitted(int gameMode, int mapId);
    bool IsMapPermitted(int mapId);
    int GetMapID(int gameMode, int mapCrcId);

    const char* GetBuyNowURL() const;

#ifdef	TARGET_OS_VISTA
	void	SaveRichHeader();
	void	SaveThumbnailScreenshot();
#endif

    void CheckSounds();

    int GetMaxNumberofPlayers();
    bool UseChristmasMode();

  private:
    WorkQueue* m_soundsWorkQueue;

    LList<DelayedJob*> m_delayedJobs;

    void Initialise();
    void LoadSounds();

    LangTable* m_oldLangTable;
    void DeleteOldLangTable();

    void DoStartServer();
    void DoCheckForPDLC();
};

extern App* g_app;

#endif
