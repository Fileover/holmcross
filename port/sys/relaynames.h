// relaynames.h -- what port/game/savenames.c wants of the list of the American disc's layout (relaylist.c, relay.h)
#ifndef SYS_RELAYNAMES_H
#define SYS_RELAYNAMES_H

unsigned Relay_Add( unsigned sum, unsigned word );                      // the sum of the words of an anchor, or of letters

// The names that the player can change and that a save has with their places (port/game/savenames.c): the bytes of the American program for each, and the sum of
// the letters of the one it has there itself.
#define RELAY_SPELLS        64
typedef struct { unsigned size, sum; } relayName_t;
typedef struct { relayName_t spells[RELAY_SPELLS], arm; } relayNames_t;
extern const relayNames_t relayNames;

#endif
