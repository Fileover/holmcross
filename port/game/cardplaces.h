// cardplaces.h -- the variables of the memory card's screens (UT0.OVR), for port/game/
//
// port/game/ is compiled as a part of main, which does not know them, and the part of the program that they are in is only there while one of its screens is open.
// So they are reached by their places, under the names that include/ut0/ut0.h has them by, and only while such a screen is open.
#ifndef GAME_CARDPLACES_H
#define GAME_CARDPLACES_H

#include "ut0/ut0.h"

#define OF_OVERLAY( type, place )   ( *(type *)( place ) )

#define startCharOrder      ( (s16 (*)[3])0x801BE3E0 )
#define cardMode            OF_OVERLAY( s16, 0x801BE4B0 )
#define cardPick            OF_OVERLAY( s16, 0x801BE4B4 )
#define cardDirs            ( (cardFile_t (*)[CARD_FILES])0x801BE6C0 )
#define curCard             OF_OVERLAY( s16, 0x801BF3B0 )
#define cardCounter         OF_OVERLAY( s32, 0x801BF3E4 )
#define cardCursor          OF_OVERLAY( s16, 0x801BF3E8 )
#define chosenFile          OF_OVERLAY( s16, 0x801BF3F0 )
#define chosenCard          OF_OVERLAY( s16, 0x801BF3F4 )
#define cardSaves           ( (cardSave_t (*)[CARD_FILES])0x801BF408 )
#define cardScreenState     OF_OVERLAY( s16, 0x801BFA02 )
#define cardStatus          ( (s16 *)0x801BFA08 )
#define fileOpStep          OF_OVERLAY( s16, 0x801BFA16 )
#define cardStep            OF_OVERLAY( s16, 0x801BFA1E )

#endif
