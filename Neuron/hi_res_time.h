#ifndef HI_RES_TIME_H
#define HI_RES_TIME_H

void InitialiseHighResTime();
float GetHighResTime();        // Return value in seconds

void SetFakeTimeMode();
void SetRealTimeMode();
void IncrementFakeTime(float _increment);

#endif
