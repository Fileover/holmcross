// savenames.c -- the spells' names in a save, when the disc that is played has them at other places than the American one, or the disc that has saved had
//
// The player can give the first 64 spells and the last ARM a name of their own, and the game writes its whole table of them into a save. In the American program the 64
// have as much room as their names want, in the Spanish one 22 bytes each. Each table begins at the same address (port/sys/relay.c), so the one put over the other
// gives names cut into pieces. Therefore:
//
// - before a save is written, a disc whose table is not like the American one puts its names there with 22 bytes each, which is what fits into the save. A name that is
//   the disc's own, and not the player's, gets a mark behind its end;
// - before a save goes back into the memory, whichever of the two it has becomes the table of the disc that is played. A name that nobody has given, by that
//   mark or by the sum that the American one has, becomes that disc's own.
//
// With the American disc and a save of its own nothing of the kind happens, so its saves are the console's to the byte.
#include "common.h"
#include <memory.h>
#include <strings.h>
#include "main/main.h"
#include "../sys/relaynames.h"
#include "../include/mapview.h"
#include "state.h"

#define SPELLS          RELAY_SPELLS
#define TABLE_BYTES     0x580                   // of a save, and SPELLS times:
#define SLOT            0x16                    // an icon, a name of at most 20 letters, and its end
#define SAVED_SPELLS    0xF14                   // in workBuffer (saveData_t of UT0.OVR)
#define SAVED_ARM       0x1494
#define ARM             7
#define OWN_NAME        1                       // the mark
#define OVERLAY         "\\SYS\\UT0.OVR;1"      // it has the names that a new game begins with
#define OVERLAY_AT      0x801B0000
#define DEFAULTS_AT     0x801BE23C              // defaultSpellNames
#define PROGRAM         "\\EXE\\WILDARMS.EXE;1"
#define PROGRAM_AT      ( 0x80011420 - 0x800 )

static u8   own[SPELLS + 1][SLOT];              // of the disc, the last one the ARM's, each with its icon
static s16  armRoom;                            // bytes that the disc has for that one
static s8   isRead;
STATE_OUT( "of the disc", own, armRoom, isRead );

static int IsLikeAmerican( void )
{
    s32 i, at = 0;

    for ( i = 0; i < SPELLS; at += relayNames.spells[i++].size ) {
        if ( spellNames[i] - spellNames[0] != at ) {
            return 0;
        }
    }
    return 1;
}

static int ReadOwn( void )
{
    u32 at;
    s32 i;

    if ( isRead ) {
        return isRead > 0;
    }
    isRead = -1;
    for ( i = 0; i < SPELLS; i++ ) {
        own[i][0] = spellNames[i][0];
        if ( !Disc_ReadPart( OVERLAY, DEFAULTS_AT - OVERLAY_AT + i * 4, &at, 4 ) || !Disc_ReadPart( OVERLAY, at - OVERLAY_AT, &own[i][1], SLOT - 1 ) ) {
            return 0;
        }
        own[i][SLOT - 1] = 0;
    }
    if ( !Disc_ReadPart( PROGRAM, (u32)armNames[ARM] - PROGRAM_AT, own[SPELLS], SLOT ) ) {
        return 0;
    }
    for ( i = 1; i < SLOT - 1 && own[SPELLS][i]; i++ ) {
    }
    for ( i++; i < SLOT && !own[SPELLS][i]; i++ ) {
    }
    armRoom = IsLikeAmerican() || i == SLOT ? i : i - 1;    // the next text may begin with a 0 too
    own[SPELLS][SLOT - 1] = 0;
    isRead = 1;
    return 1;
}

static int IsSame( const char *one, const u8 *other )
{
    return strlen( one ) == strlen( (const char *)other ) && !memcmp( one, other, strlen( one ) );
}

// An icon and a name into so many bytes, all of which it fills.
static void Put( u8 *to, s32 room, const u8 *name, s32 isOwn )
{
    s32 i;

    to[0] = name[0];
    for ( i = 1; i < room - 1 && name[i]; i++ ) {
        to[i] = name[i];
    }
    memset( to + i, 0, room - i );
    if ( isOwn && i + 1 < room ) {
        to[i + 1] = OWN_NAME;
    }
}

// The save is ready in workBuffer, and may be so more than once.
void SaveNames_BeforeWrite( void )
{
    u8  *saved = (u8 *)workBuffer;
    s32 i;

    if ( IsLikeAmerican() || !ReadOwn() ) {
        return;
    }
    for ( i = 0; i < SPELLS; i++ ) {
        Put( saved + SAVED_SPELLS + i * SLOT, SLOT, (u8 *)spellNames[i], IsSame( spellNames[i] + 1, &own[i][1] ) );
    }
    Put( saved + SAVED_ARM, SLOT, (u8 *)armNames[ARM], IsSame( armNames[ARM] + 1, &own[SPELLS][1] ) );
}

static u32 SumOf( const u8 *name )
{
    u32 sum = 0;

    while ( *name ) {
        sum = Relay_Add( sum, *name++ );
    }
    return sum;
}

// Whether a save has the names 22 bytes each: then all the icons are there.
static int IsInSlots( const u8 *saved )
{
    s32 i, at = 0, slots = 0, american = 0;

    for ( i = 0; i < SPELLS; at += relayNames.spells[i++].size ) {
        slots += saved[i * SLOT] == spellNames[i][0] && saved[i * SLOT + 1] >= ' ' && saved[i * SLOT + SLOT - 1] < ' ';
        american += saved[at] == spellNames[i][0];
    }
    return slots == SPELLS && american < SPELLS;
}

// The name goes over the one in "table" if it is the player's; else the disc's own does.
static void TakeName( u8 *table, s32 room, const u8 *from, s32 size, int inSlots, u32 americanSum, const u8 *ownName )
{
    u8  name[SLOT];
    s32 length;

    memcpy( name, from, size < SLOT ? size : SLOT );
    name[( size < SLOT ? size : SLOT ) - 1] = 0;
    length = 1 + strlen( (char *)name + 1 );
    if ( inSlots ? length + 1 < SLOT && from[length + 1] == OWN_NAME : SumOf( name + 1 ) == americanSum ) {
        memcpy( name, ownName, SLOT );
    }
    name[0] = ownName[0];
    Put( table, room, name, 0 );
}

// A save is in workBuffer and goes to its places next.
void SaveNames_BeforeRestore( void )
{
    static u8   table[TABLE_BYTES], arm[SLOT];
    STATE_OUT( "used at once", table, arm );
    u8          *saved = (u8 *)workBuffer;
    s32         isAmerican = IsLikeAmerican(), inSlots = IsInSlots( saved + SAVED_SPELLS ), i, at = 0;

    if ( ( isAmerican && !inSlots ) || !ReadOwn() ) {
        return;
    }
    memcpy( table, spellNames[0], TABLE_BYTES );            // the American one has other names behind the 64
    for ( i = 0; i < SPELLS; at += relayNames.spells[i++].size ) {
        s32 to = spellNames[i] - spellNames[0], size = relayNames.spells[i].size;

        TakeName( table + to, isAmerican ? size : SLOT, saved + SAVED_SPELLS + ( inSlots ? i * SLOT : at ), inSlots ? SLOT : size, inSlots, relayNames.spells[i].sum, own[i] );
    }
    memcpy( arm, armNames[ARM], SLOT );
    TakeName( arm, armRoom, saved + SAVED_ARM, inSlots ? SLOT : relayNames.arm.size, inSlots, relayNames.arm.sum, own[SPELLS] );
    memcpy( saved + SAVED_SPELLS, table, TABLE_BYTES );
    memcpy( saved + SAVED_ARM, arm, SLOT );
}
