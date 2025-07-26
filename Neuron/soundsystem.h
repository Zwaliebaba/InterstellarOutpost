#ifndef _included_soundsystem_h
#define _included_soundsystem_h

#include "fast_darray.h"
#include "llist.h"
#include "net_mutex.h"
#include "text_stream_readers.h"
#include "vector3.h"

#include "sound_instance.h"
#include "sound_parameter.h"

#include "worldobject.h"

class Entity;
class Building;
class TextReader;
class SoundInstance;
class Profiler;
class TextFileWriter;
class NetEvent;
class WorkQueue;

//*****************************************************************************
// Class SoundEventBlueprint
//*****************************************************************************

class SoundEventBlueprint
{
  public:
    char* m_eventName;
    SoundInstance* m_instance;

    SoundEventBlueprint();
    ~SoundEventBlueprint();

    bool TeamMatch(int _teamId);
    void SetEventName(char* _name);
};

//*****************************************************************************
// Class SoundSourceBlueprint
//*****************************************************************************

class SoundSourceBlueprint
{
  public:
    enum                    // Other types of Sound Source
    {
      TypeLaser,
      TypeGrenade,
      TypeRocket,
      TypeAirstrikeBomb,
      TypeSpirit,
      TypeSepulveda,
      TypeGesture,
      TypeAmbience,
      TypeMusic,
      TypeInterface,
      TypeCratePowerup,
      TypeMultiwiniaInterface,
      NumOtherSoundSources
    };

    ~SoundSourceBlueprint();
    LList<SoundEventBlueprint*> m_events;

    static int GetSoundSoundType(const char* _name);
    static const char* GetSoundSourceName(int _type);
    static void ListSoundEvents(int _type, LList<char*>* _list);
};

//*****************************************************************************
// Class DspParameterBlueprint
//*****************************************************************************

class DspParameterBlueprint
{
  public:
    char m_name[256];
    float m_min;
    float m_max;
    float m_default;
    int m_dataType;                     // 0 = float, 1 = long
};

//*****************************************************************************
// Class DspBlueprint
//*****************************************************************************

class DspBlueprint
{
  public:
    ~DspBlueprint();

    char m_name[256];
    DArray<DspParameterBlueprint*> m_params;

    char* GetParameter(int _param, float* _min = nullptr, float* _max = nullptr, float* _default = nullptr,
                       int* _dataType = nullptr);
};

//*****************************************************************************
// Class SampleGroup
//*****************************************************************************

class SampleGroup
{
  public:
    char m_name[256];
    LList<char*> m_samples;

    ~SampleGroup();
    void SetName(char* _name);
    void AddSample(char* _sample);
};

//*****************************************************************************
// Class SoundSystem
//*****************************************************************************

class SoundSystem
{
  public:
    enum
    {
      SoundSourceNoError,											// Remember to update g_soundSourceErrors in soundsystem.cpp
      SoundSourceNotMono,
      SoundSourceFileDoesNotExist,
      SoundSourceFilenameHasSpace,
      SoundSourceNumErrors
    };

    float m_timeSync;
    bool m_propagateBlueprints;                          // If true, looping sounds will sync with blueprints
    Profiler* m_mainProfiler;
    Profiler* m_eventProfiler;
    bool m_quitWithoutSave;

    Vector3 m_editorPos;
    SoundInstanceId m_editorInstanceId;

    FastDArray<SoundInstance*> m_sounds;						// All the sounds that want to play
    SoundInstance* m_music;										// There can only be one piece of music at a time
    SoundInstance* m_requestedMusic;

    SoundInstanceId* m_channels;
    int m_numChannels;

    DArray<SoundSourceBlueprint*> m_entityBlueprints;        // Indexed on Entity::m_type
    DArray<SoundSourceBlueprint*> m_buildingBlueprints;      // Indexed on Building::m_type
    DArray<SoundSourceBlueprint*> m_otherBlueprints;         // Indexed on SoundSourceBlueprint    
    DArray<DspBlueprint*> m_filterBlueprints;        // Indexed on SoundLibrary3d::FX types

    DArray<SampleGroup*> m_sampleGroups;

#ifdef INVOKE_CALLBACK_FROM_SOUND_THREAD
	// The OS X sound system uses a pull model where samples are obtained from a callback
	// on a secondary thread. This requires a lock to avoid conflicts with the main
	// game loop.
	NetMutex	m_mutex;
#endif

  private:
    bool m_isInitialized;
    NetEvent* m_initializedEvent;
    bool m_isPreloaded;

  protected:
    void ParseSoundEvent(TextReader* _in, SoundSourceBlueprint* _source, const char* _entityName);
    void ParseSoundEffect(TextReader* _in, SoundEventBlueprint* _blueprint);
    void ParseSampleGroup(TextReader* _in, SampleGroup* _group);

    void WriteSoundEvent(TextFileWriter* _file, SoundEventBlueprint* _event);
    void WriteSampleGroup(TextFileWriter* _file, SampleGroup* _group);

    void SaveBlueprints(const char* _filename);

    int FindBestAvailableChannel();

    static bool SoundLibraryMainCallback(unsigned int _channel, signed short* _data, int _dataCapacity, unsigned int _numSamples,
                                         int* _silenceRemaining);
    static bool SoundLibraryMusicCallback(signed short* _data, int _dataCapacity, unsigned int _numSamples, int* _silenceRemaining);

    void RestartSoundLibraryInternal();

  public:
    SoundSystem();
    ~SoundSystem();

    void Initialize();
    void RestartSoundLibrary();
    bool IsInitialized();

    void WaitIsInitialized();
    void TriggerInitialize();

    void LoadEffects();
    void LoadBlueprints();
    void SaveBlueprints();
    bool AreBlueprintsModified();

    void Advance();

    bool InitializeSound(SoundInstance* _instance);                   // Sets up sound, adds to instance list
    void ShutdownSound(SoundInstance* _instance);                   // Stops / deletes sound + removes refs

    int IsSoundPlaying(SoundInstanceId _id);
    int NumInstancesPlaying(WorldObjectId _id, char* _eventName);
    int NumInstances(WorldObjectId _id, const char* _eventName);

    int NumSoundInstances();
    int NumChannelsUsed();
    int NumSoundsDiscarded();

    void TriggerEntityEvent(Entity* _entity, const char* _eventName);
    void TriggerBuildingEvent(const Building* _building, const char* _eventName);
    void TriggerOtherEvent(const WorldObject* _other, const char* _eventName, int _type);
    void TriggerOtherEvent(const Vector3& pos, const char* _eventName, int _type, int _teamId);

    void StopAllSounds(WorldObjectId _id, const char* _eventName = nullptr);        // Pass in NULL to stop every event. 
    // Full event name required, eg "Darwinian SeenThreat"

    void StopAllDSPEffects();

    void TriggerDuplicateSound(SoundInstance* _instance);

    void PropagateBlueprints();                                             // Call this to update all looping sounds
    void RuntimeVerify();												// Verifies that the sound system has screwed it's own datastructures
    void LoadtimeVerify();												// Verifies that the data load from sounds.txt is OK
    const char*
    IsSoundSourceOK(
      const char*
      _soundName);						// Tests that file names and file formats are OK, returns an error code from the SoundSource enum
    bool IsSampleUsed(const char* _soundName);                       // Looks to see if that sound name is used in any blueprints 

    SampleGroup* GetSampleGroup(const char* _name);
    SampleGroup* NewSampleGroup(char* _name = nullptr);
    bool RenameSampleGroup(char* _oldName, char* _newName);

    SoundInstance* GetSoundInstance(SoundInstanceId id);

    static bool NotReadyForGameSoundsYet();
};

#endif
