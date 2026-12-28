// battlespeed.c -- the option "Battle Speed": a battle at two, three or four times its speed, its menus and messages as fast as ever
//
// A battle goes faster in the way of fast forward (forward.c): its vertical blanks come sooner (clock.c), and the game notices nothing. So each
// battle goes as it would have gone, frame by frame. The music and the sound effects have a clock of their own and sound as always.
// What the player has to choose or to read keeps its pace; port/game/battlepace.c says when that is. Fast forward rests
// meanwhile.
//
// At twice the speed a battle has 60 pictures a second by itself, so the pictures between of the option "60 fps" are left out (middle.c) and
// come back whenever the pace is the usual one.
//
// The button is fast forward's (forward.c), but what it does here has a setting of its own, "Battle Speed mode". On "Toggle" a press goes to
// the next speed. That changes the setting, so the next battle has that speed too. On "Hold" a battle goes at its usual speed, and at the one
// that is set for as long as the button is down; nothing is changed by it.
//
// The sign with the speed stands where fast forward's does, in a battle, and not over a window. On "Hold" it is there while the button is down.
#include "port.h"
#include "../include/battlepace.h"
#include "../include/controller.h"
#include "../include/enemies.h"
#include "../include/state.h"

#define SPEEDS          4
#define SIGN_STAYS      75                              // vertical blanks, after a change to the usual speed

int             battleSpeed;                            // 0: as the game was made, 1: twice as fast, up to 3: four times
int             battleSpeedMode;                        // SPEED_TOGGLE, SPEED_HOLD

static int      pace;                                   // BattlePace_Now, at the last vertical blank
static int      signTime;

/* ===== The button ===== */

static press_t  press;
static int      isHeld;                                 // on "Hold": it is down

void BattleSpeed_Next( void )
{
    battleSpeed = ( battleSpeed + 1 ) % SPEEDS;
    signTime = SIGN_STAYS;
    Log_Print( LOG_SYS, "battle speed: %d x", battleSpeed + 1 );
}

// The buttons now, on the game's thread; without those it keeps from the game. Where the button could do nothing, it is the game's. After
// Forward_Look, which knows about the sticks.
unsigned BattleSpeed_Look( unsigned held )
{
    int         isOthers = pace == PACE_NONE || rushing || setMenuOpen || controllerOpen || ( held & TO_TITLE ) == TO_TITLE;
    int         isHold = battleSpeedMode == SPEED_HOLD;
    unsigned    own = isOthers || ( isHold && !battleSpeed ) ? 0 : Speed_Buttons();

    isHeld = isHold && Speed_IsDown( held, own );
    if ( Press_Counts( &press, held, isHold ? 0 : own ) ) {
        BattleSpeed_Next();
    }
    if ( forwardMode == SPEED_HOLD ) {
        press.before |= Forward_Held();                 // fast forward has kept it from here: no new press when a battle begins
    }
    return held & ~own;
}

/* ===== The speed ===== */

// What the fights go at now: 1 to 4.
int BattleSpeed_OfFights( void )
{
    return battleSpeedMode == SPEED_HOLD && !isHeld ? 1 : battleSpeed + 1;
}

// For the next vertical blank.
int BattleSpeed_Now( void )
{
    pace = Program_IsPlayed() ? BattlePace_Now() : PACE_NONE;
    signTime -= signTime > 0;
    return pace == PACE_FASTER ? BattleSpeed_OfFights() : 1;
}

int BattleSpeed_InBattle( void )
{
    return pace != PACE_NONE;
}

/* ===== The sign ===== */

#define DIGIT_W         5                               // of the console's dots
#define GLYPH_H         9

static const unsigned char digits[SPEEDS][GLYPH_H] = {
    { 0x04, 0x0C, 0x14, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1F },
    { 0x0E, 0x11, 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F },
    { 0x0E, 0x11, 0x01, 0x01, 0x06, 0x01, 0x01, 0x11, 0x0E },
    { 0x02, 0x06, 0x0A, 0x12, 0x12, 0x1F, 0x02, 0x02, 0x02 },
};
static const unsigned char times[GLYPH_H] = { 0, 0, 0, 0, 0x11, 0x0A, 0x04, 0x0A, 0x11 };

static int IsWhite( int x, int y )
{
    if ( y < 1 || y > GLYPH_H ) {
        return 0;
    }
    if ( x >= 1 && x <= DIGIT_W ) {
        return digits[BattleSpeed_OfFights() - 1][y - 1] >> ( DIGIT_W - x ) & 1;
    }
    return x > DIGIT_W + 1 && x <= 2 * DIGIT_W + 1 && ( times[y - 1] >> ( 2 * DIGIT_W + 1 - x ) & 1 );
}

static int coverNext, coverReady, coverShown;           // a window is in its place: in the game's picture, the one before, on the screen

static void Look( void )
{
    cover_t covers[COVERS_MOST];
    int     x, count, i;

    coverReady = coverNext;
    coverNext = 0;
    if ( ( !battleSpeed && !signTime ) || !Program_IsPlayed() || BattlePace_Now() == PACE_NONE ) {
        return;
    }
    x = Forward_SignLeft( 320 + 2 * wideBy ) - wideBy;
    count = Enemies_Covers( covers, wideBy );
    for ( i = 0; i < count; i++ ) {
        coverNext |= covers[i].x0 < x + SIGN_W && covers[i].x1 > x && covers[i].y0 < SIGN_TOP + SIGN_H && covers[i].y1 > SIGN_TOP;
    }
}

// The game waits for the screen.
void BattleSpeed_Frame( void )
{
    Port_Apart( Look );
}

// The screen gets the picture of the frame before.
void BattleSpeed_NextPicture( void )
{
    coverShown = coverReady;
}

// Into one row of a picture for the screen, as Forward_DrawSign, whose place it has when that is not there.
void BattleSpeed_DrawSign( unsigned *dots, int row, int w, int h, int more, int by )
{
    int isLate = signTime && battleSpeedMode == SPEED_TOGGLE;

    if ( pace != PACE_NONE && ( BattleSpeed_OfFights() > 1 || isLate ) && !coverShown ) {
        Forward_DrawInCorner( IsWhite, dots, row, w, h, more, by );
    }
}

STATE_OUT( "settings", battleSpeed, battleSpeedMode );
STATE_OUT( "of this moment, looked at again at each vertical blank", pace, signTime, coverNext, coverReady, coverShown );
STATE_OUT( "of the buttons that are held now", press, isHeld );
