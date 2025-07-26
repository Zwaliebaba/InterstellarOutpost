#ifndef INCLUDED_MAIN_H
#define INCLUDED_MAIN_H

extern float g_gameTime;					  // Updated from GetHighResTime every frame
extern float g_advanceTime;                // How long the last frame took
extern int g_lastProcessedSequenceId;
extern int g_sliceNum;					  // Most recently advanced slice

extern bool IsRunningVista();
extern bool IsRunningAtLeast2k();

void AppMain();
void UpdateAdvanceTime();

void RequestBootloaderSequence();

bool IsFirsttimeSequencing();
void RemoveAllWindows();

#endif
