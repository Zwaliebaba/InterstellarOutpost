/*
 * PowerCrypt.h
 *
 * Set up a seperate encrypted copy of each players power.
 *
 */
#ifndef _powercrypt_h

// set the current power value
void pwrcSetPlayerCryptPower(uint32_t player, uint32_t power);
// check the current power value
bool pwrcCheckPlayerCryptPower(uint32_t player, uint32_t power);
// check the valid flags and scream if the power isn't valid
void pwrcUpdate(void);

#endif
