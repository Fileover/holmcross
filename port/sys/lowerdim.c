// lowerdim.c -- the picture of the field above gets a little less light while the main menu is open on the second screen (user, 2026-12-26): so one sees where to look
//
// It goes softly, with a step in each vertical blank, and back the same way. It lasts as long as the main menu, the tools or what the game asks (lowerask.c) are below, also from page to page and with one of the
// port's own pages over them, for the game's menu goes on being open behind that. A page that has to stay above (screen saver, place of the picture, "Load", the Magic Map)
// needs the picture, and has it as it is.
//
// Only the finished picture for the window is darkened, a row at a time and before the port writes anything over it. The game's own picture is never touched: so messages stay
// bright, the picture of a save state is the ordinary one, and without it every dot is as it was. The one thing of the game's to be read there is the name of a place on
// the map of the world, whose letters are left out.
//
// What it depends on is asked in every frame. So nothing has to put the light back when the program changes, another screen comes or a save state is taken up.
#include "port.h"
#include "../include/lower.h"

#define LESS_LIGHT      25                      // per cent
#define STEPS           10                      // until it is as dark as that
#define ONE             256

static int  step;                               // 0: as the game has it
static int  steppedAt;                          // vertical blank
static int  shownStep;                          // of the picture that the window has
static int  nameX, nameY, nameW;                // of the place, in the console's dots from the corner of the picture; nameW is 0: none

static int IsWanted( void )
{
    lowerMainKind_t kind;

    if ( !( lowerTakes & TAKES_MENU ) || !Program_IsPlayed() || Screen_ShowsFilm() ) {
        return 0;
    }
    kind = LowerMain_Kind();
    if ( LowerAsk_IsBlack() ) {                 // the game has made the field black itself, and what is there is to be read
        return 0;
    }
    return ( kind != MAIN_NONE && kind != MAIN_ABOVE ) || LowerAsk_Kind() != ASK_NONE;
}

void LowerDim_Frame( void )
{
    int now = Clock_HostVBlanks(), by = now - steppedAt, to = IsWanted() ? STEPS : 0;

    steppedAt = now;
    by = by < 1 ? 0 : by > STEPS ? 1 : by;          // after a while without a frame it begins with one step
    step = step < to ? ( step + by < to ? step + by : to ) : step - by > to ? step - by : to;
    nameW = step && LowerMain_ReadPlaceName( &nameX, &nameY, &nameW ) ? nameW : 0;
}

// At once: the picture from before the save state fades over into the new one anyway (Rush_Cover).
void LowerDim_TakenUp( void )
{
    step = IsWanted() ? STEPS : 0;
}

int LowerDim_HasChanged( void )
{
    int was = shownStep;

    shownStep = step;
    return was != step;
}

// Whether the letters of the name have a dot there: they lie in video memory as the game draws them, two dots in a byte.
static int IsOfName( int x, int y )
{
    return x >= 0 && x < nameW && y >= 0 && y < PLACE_NAME_H && vram[PLACE_NAME_Y + y][PLACE_NAME_X + x / 4] >> x % 4 * 4 & 15;
}

void LowerDim_Row( unsigned *restrict dots, int row, int w, int more, int by )
{
    int light = ONE - ONE * LESS_LIGHT / 100 * step / STEPS, count = w * by, y = row / by - nameY, i;

    if ( !step ) {
        return;
    }
    if ( nameW && y >= 0 && y < PLACE_NAME_H ) {
        for ( i = 0; i < count; i++ ) {
            if ( !IsOfName( i / by - more / 2 - nameX, y ) ) {
                dots[i] = ( ( dots[i] & 0xFF00FF ) * light >> 8 & 0xFF00FF ) | ( ( dots[i] & 0xFF00 ) * light >> 8 & 0xFF00 );
            }
        }
        return;
    }
    for ( i = 0; i < count; i++ ) {
        dots[i] = ( ( dots[i] & 0xFF00FF ) * light >> 8 & 0xFF00FF ) | ( ( dots[i] & 0xFF00 ) * light >> 8 & 0xFF00 );
    }
}
