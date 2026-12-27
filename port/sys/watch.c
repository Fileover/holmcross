// watch.c -- the black box: when the game stands still, the log says where and with what in its variables
//
// The picture, the sound and the game have a thread each. When the game's hangs, the player sees the last picture and hears the music go on, and
// nothing tells what happened. So the window's thread looks in each of its turns whether there has been a new frame. Everything the game does
// draws frames all the time: the field, battles, films, the settings menu, the maps, a black screen that waits. After five seconds without one the
// log gets the calls that the game's thread is in (Crash_PrintGame) and the game's main variables (port/game/watch.c); once, until it goes on again,
// and then for how long it was. Nothing else happens: when it was only a slow disk, the player does not notice.
//
// Only time that this thread has seen pass counts, in small pieces: not the sleep of the computer, nor the time in which a phone or a debugger
// stops all of the program. And none while nobody sees the game, for then it stands still because it is told to (Clock_StandStill).
//
// Without a window there is no such thread: tests end by themselves, and "timeout" says where they were.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "port.h"
#include "mods.h"
#include "../include/watch.h"

#define TOO_LONG        5000000             // microseconds without a frame
#define WORTH_A_LINE    2000000             // that long is for the log of a package: how near it came
#define TURN_MOST       100000              // more than that at once has not been seen

static unsigned             lastTurn;
static int                  lastFrame;
static unsigned long long   stood;          // without a frame
static int                  hasSaid;
static volatile int         isOver;         // the program ends, or a box says why it has stopped

void Watch_Print( const char *format, ... )
{
    va_list args;
    char    text[600];

    va_start( args, format );
    vsnprintf( text, sizeof( text ), format, args );
    va_end( args );
    Log_Always( "%s", text );
    fflush( stderr );                       // the player ends the program next
}

int Watch_ModsAreOn( void )
{
    char names[4];

    Mods_NamesInForce( names, sizeof( names ) );
    return *names != 0;
}

void Watch_End( void )
{
    isOver = 1;
}

static void Tell( void )
{
    Watch_Print( "watch: the game has stood still for %d seconds, at frame %d of %s; it is in", TOO_LONG / 1000000, frameCount, Program_Name() );
    Crash_PrintGame();
    fflush( stderr );
    if ( !strcmp( Program_Name(), "main" ) ) {
        Watch_PrintGame();
    }
}

// On the window's thread, all the time.
void Watch_Turn( void )
{
    unsigned    now = Clock_Microseconds(), passed = now - lastTurn;
    int         frame = frameCount;

    lastTurn = now;
    if ( isOver ) {
        return;
    }
    if ( frame != lastFrame ) {
        if ( hasSaid ) {
            Watch_Print( "watch: the game goes on, after %.1f seconds", stood / 1e6 );
        } else if ( stood > WORTH_A_LINE ) {
            Log_Print( LOG_SYS, "watch: no new frame for %.1f seconds", stood / 1e6 );
        }
        lastFrame = frame;
        stood = 0;
        hasSaid = 0;
        return;
    }
    if ( Clock_StandsStill() ) {
        return;
    }
    stood += passed < TURN_MOST ? passed : TURN_MOST;
    if ( stood > TOO_LONG && !hasSaid ) {
        hasSaid = 1;
        Tell();
    }
}
