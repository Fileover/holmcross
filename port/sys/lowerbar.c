// lowerbar.c -- the bar of the second screen: five buttons and the battery, at the same dots of it whatever page is below
//
// The user's wish (2026-12-26): the battery always to be seen, and the speed, the save states and the quick save always in the same place, large enough for a thumb. So
// the bar is no part of a page. It has the first rows of the screen, and the pages have the rest (lower.c). It is at the top for what a page has for the hands
// is at its foot: "Back", "OK", "Menu", "Tools". Whoever wants one of those is not to hit "Quick load".
//
//   "Speed"            what the Speed button does: fast forward on and off, in a battle the next speed. When fast forward is "Off" it becomes twice as fast.
//                      Where its mode is "Hold" it is no tap: the speed lasts for as long as a finger is on it (lowertouch.c), and the button says it then
//   "Encounters"       random battles off and on, and says which it is now (encounters.c)
//   "States"           opens the page of the save states
//   "Quick save", "Quick load"     want a second tap on the same button within three seconds, and say so. A finger on anything else, another page or the time takes it back
//
// A button that would do nothing now is dark and stays where it is: all of them on the logos, in a film and while a page of the port is open; the quick
// save where the game cannot be kept, as in the screen of the memory cards; "Quick load" as long as there is no quick save; "Speed" on "Hold" with no
// speed chosen.
// On the title "States" alone does something: a state can be loaded there.
//
// The battery is asked for by window.c, on Android only. Where it is not known, as on a desktop, nothing is drawn, but its place stays empty. Without the
// setting "Extra buttons" there is a thin bar with the battery alone, and without either there is none.
#include <stdio.h>
#include <string.h>
#include "port.h"
#include "../include/controller.h"
#include "../include/option.h"
#include "../include/portwords.h"
#include "lowerbar.h"
#include "lowertouch.h"
#include "setmenu.h"
#include "state.h"
#include "statefile.h"

// The console's dots; one of them is a quarter of a millimetre on the AYN Thor
#define GAP             2
#define PRESS_H         37                      // 9 mm
#define PRESS_MOST      94                      // wide
#define BAR_H           ( PRESS_H + 2 )
#define THIN_H          15
#define BATTERY_W       37                      // a bolt and "100%"
#define BODY_W          24                      // of its picture
#define BODY_H          12

#define AGAIN_FOR       180                     // vertical blanks
#define CANNOT_FOR      90                      // so long there is no moment for a quick save: then it is not just a door or the way into a battle
#define LOW             15                      // per cent, and less

#define BACK            0x181828
#define PRESSED         0xFFE070
#define ARMED           0xFF8030
#define BODY            0xC8C8D0
#define HOLLOW          0x303038
#define FULL            0x60C860
#define ALMOST_EMPTY    0xF04038
#define BOLT            0xFFE070

#define OFF             0xC84850                // no battles come

#define BUTTONS         5

static const lowerOn_t  what[BUTTONS] = { ON_SPEED, ON_ENCOUNTERS, ON_STATES, ON_SAVE, ON_LOAD };
static const char *const    words[BUTTONS] = { PORT_WORD( "Speed (bar)" ), PORT_WORD( "Encounters" ), PORT_WORD( "States" ), PORT_WORD( "Quick\nsave" ), PORT_WORD( "Quick\nload" ) };

static enum { NO_BAR, THIN, WHOLE } kind;
static int              isDark[BUTTONS];
static lowerOn_t        armed;                  // the first tap was on that one; ON_NOTHING: there is none
static int              armedAt;                // vertical blank
static int              cannotSince;            // the same; 0: there can be a quick save

/* ===== The battery ===== */

static volatile int     battery = -1;           // per cent, and CHARGING; -1: not known
#define CHARGING        256

void Lower_SetBattery( int percent, int isCharging )
{
    battery = percent < 0 ? -1 : ( percent > 100 ? 100 : percent ) | ( isCharging ? CHARGING : 0 );
}

int Lower_ParseBattery( const char *text )
{
    int     percent, length = 0;
    char    more[16] = "";

    if ( sscanf( text, "%d%n", &percent, &length ) != 1 || percent < 0 || percent > 100 || ( text[length] && ( sscanf( &text[length], ",%15s", more ) != 1 || strcmp( more, "charging" ) ) ) ) {
        return 0;
    }
    Lower_SetBattery( percent, *more != 0 );
    return 1;
}

static void DrawBolt( const lowerSheet_t *to, int x, int y )
{
    static const unsigned char  rows[9] = { 0x06, 0x0C, 0x18, 0x3E, 0x0C, 0x18, 0x10, 0x20, 0x00 };
    int                         i, j;

    for ( j = 0; j < 9; j++ ) {
        for ( i = 0; i < 7; i++ ) {
            if ( rows[j] >> ( 6 - i ) & 1 ) {
                Lower_Fill( to, x + i * to->by, y + j * to->by, to->by, to->by, BOLT );
            }
        }
    }
}

static void DrawBody( const lowerSheet_t *to, int x, int y, int percent )
{
    int         by = to->by, room = ( BODY_W - 4 ) * by, has = room * percent / 100;
    unsigned    body = percent <= LOW ? ALMOST_EMPTY : BODY;

    has = percent && has < by ? by : has;
    Lower_Fill( to, x, y, BODY_W * by, BODY_H * by, body );
    Lower_Fill( to, x + BODY_W * by, y + 3 * by, 2 * by, ( BODY_H - 6 ) * by, body );
    Lower_Fill( to, x + by, y + by, ( BODY_W - 2 ) * by, ( BODY_H - 2 ) * by, HOLLOW );
    Lower_Fill( to, x + 2 * by, y + 2 * by, has, ( BODY_H - 4 ) * by, percent <= LOW ? ALMOST_EMPTY : FULL );
}

// In the whole bar the figures are below the picture, in the thin one before it.
static void DrawBattery( const lowerSheet_t *to )
{
    int     now = battery, by = to->by, percent = now & 255, isCharging = now & CHARGING, bodyW = BODY_W + 2, textW, x;
    char    text[8];

    if ( now < 0 ) {
        return;
    }
    snprintf( text, sizeof( text ), "%d%%", percent );
    textW = (int)strlen( text ) * MENU_LETTER_STEP;
    if ( kind == THIN ) {
        x = to->w - ( bodyW + 6 ) * by;
        DrawBody( to, x, by + by / 2, percent );
        x -= ( textW + 5 ) * by;
        Lower_Write( to, x, by + by / 2, LETTERS_WHITE, text );
        x -= 9 * by;
        if ( isCharging ) {
            DrawBolt( to, x, 3 * by );
        }
        return;
    }
    x = to->w - ( BATTERY_W + GAP ) * by;
    DrawBody( to, x + ( BATTERY_W - bodyW ) * by / 2, 6 * by, percent );
    textW += isCharging ? 9 : 0;
    x += ( BATTERY_W - textW ) * by / 2;
    if ( isCharging ) {
        DrawBolt( to, x, 23 * by );
        x += 9 * by;
    }
    Lower_Write( to, x, 21 * by, LETTERS_WHITE, text );
}

/* ===== The buttons ===== */

// A frame and the longest word. With their gaps the five just fit into 310 dots, the narrowest screen there is, and have to in every language: they have 31 letters.
static const char *WordOf( int which )
{
    return which ? PortWord( words[which] ) : PortWord_As( "Speed", words[which] );
}

static int LeastOf( int which )
{
    const char  *word = WordOf( which );
    int         first = strcspn( word, "\n" ), second = word[first] ? strlen( &word[first + 1] ) : 0;

    return ( first > second ? first : second ) * MENU_LETTER_STEP + 8;
}

// Where one begins and how wide it is, in the console's dots. What room there is beyond the least they share.
static void Place( const lowerSheet_t *whole, int which, int *x, int *w )
{
    int more = whole->w / whole->by - GAP - BATTERY_W - 2 * GAP, i;

    for ( i = 0; i < BUTTONS; i++ ) {
        more -= LeastOf( i ) + GAP;
    }
    more = more > 0 ? more / BUTTONS : 0;
    for ( i = 0, *x = GAP, *w = 0; i <= which; i++ ) {
        *x += i ? *w + GAP : 0;
        *w = LeastOf( i ) + more > PRESS_MOST ? PRESS_MOST : LeastOf( i ) + more;
    }
}

int LowerBar_Choose( const lowerSheet_t *whole )
{
    kind = secondButtons ? WHOLE : battery >= 0 ? THIN : NO_BAR;
    return ( kind == WHOLE ? BAR_H : kind == THIN ? THIN_H : 0 ) * whole->by;
}

int LowerBar_Has( lowerOn_t on )
{
    return on >= ON_SPEED && on <= ON_LOAD;
}

int LowerBar_IsDark( lowerOn_t on )
{
    return LowerBar_Has( on ) && isDark[on - ON_SPEED];
}

void LowerBar_Disarm( void )
{
    armed = ON_NOTHING;
}

static int CannotKeep( int now )
{
    if ( !State_CannotKeep() ) {
        cannotSince = 0;
        return 0;
    }
    cannotSince = cannotSince ? cannotSince : now ? now : 1;
    return now - cannotSince >= CANNOT_FOR;
}

// On "Hold" nothing changes the setting, so without a speed there is nothing to hold.
static int HasNoSpeed( void )
{
    return Speed_IsHold() && !( BattleSpeed_InBattle() ? battleSpeed : forwardSpeed );
}

void LowerBar_Frame( void )
{
    int now = Clock_HostVBlanks(), hasQuick = QuickSave_IsThere(), cannot = CannotKeep( now ), i;
    int isIdle = !Program_IsPlayed() || Screen_ShowsFilm() || setMenuOpen || controllerOpen, hasFolder = *StateFiles_Folder() != 0;

    for ( i = 0; i < BUTTONS; i++ ) {
        isDark[i] = ( isIdle && !( what[i] == ON_STATES && StartLine_IsTitle() ) ) || ( what[i] == ON_SAVE && ( !hasFolder || cannot ) ) || ( what[i] == ON_LOAD && !hasQuick )
                    || ( what[i] == ON_SPEED && HasNoSpeed() );
        if ( armed == what[i] && ( isDark[i] || ( now - armedAt >= AGAIN_FOR && !LowerTouch_IsPressed( armed ) ) ) ) {
            armed = ON_NOTHING;
        }
    }
}

lowerSpot_t LowerBar_At( const lowerSheet_t *whole, int x, int y )
{
    lowerSpot_t on = { ON_NOTHING, 0 };
    int         i, left, w;

    for ( i = 0; i < BUTTONS && kind == WHOLE && y >= 0 && y < BAR_H * whole->by; i++ ) {
        Place( whole, i, &left, &w );
        if ( x >= left * whole->by && x < ( left + w + GAP ) * whole->by && !isDark[i] ) {
            on.what = what[i];
        }
    }
    return on;
}

void LowerBar_Down( lowerOn_t on )
{
    if ( on != armed ) {
        LowerBar_Disarm();
    }
}

static void Say( const char *text )
{
    Log_Print( LOG_SYS, "second screen: a finger, %s", text );
}

void LowerBar_Tap( lowerOn_t on )
{
    int isSecond = on == armed;

    LowerBar_Disarm();
    switch ( on ) {
    case ON_SPEED:
        Say( "speed" );
        if ( BattleSpeed_InBattle() ) {
            BattleSpeed_Next();
        } else {
            Forward_Toggle();
        }
        break;
    case ON_ENCOUNTERS:
        Say( "encounters" );
        Encounters_Toggle();
        break;
    case ON_STATES:
        Say( "states" );
        SetMenu_AskPage( PAGE_STATES );
        break;
    case ON_SAVE:
    case ON_LOAD:
        if ( isSecond ) {
            Say( on == ON_LOAD ? "quick load" : "quick save" );
            QuickSave_Ask( on == ON_LOAD );
        } else {
            armed = on;
            armedAt = Clock_HostVBlanks();
        }
        break;
    default:
        break;
    }
}

/* ===== The picture ===== */

static int SpeedNow( void )
{
    return BattleSpeed_InBattle() ? BattleSpeed_OfFights() : Forward_IsOn() ? forwardSpeed + 1 : 1;
}

unsigned LowerBar_Key( const lowerSheet_t *whole )
{
    lowerSpot_t on = LowerTouch_Pressed();
    int         all[] = { whole->w, whole->by, kind, battery, LowerBar_Has( on.what ) ? on.what : ON_NOTHING, SpeedNow(), armed, encounterRate != 0, LowerTouch_IsPressed( ON_SPEED ), 0 }, i;

    for ( i = 0; i < BUTTONS; i++ ) {
        all[9] |= isDark[i] << i;
    }
    return Lower_Sum( LOWER_SUM, all, sizeof( all ) ) | 1;
}

static void WriteMiddle( const lowerSheet_t *to, int x, int y, int w, int letters, const char *text )
{
    Lower_Write( to, x + ( w - (int)strlen( text ) * MENU_LETTER_STEP * to->by ) / 2, y, letters, text );
}

static void DrawButton( const lowerSheet_t *to, int i )
{
    static const char *const    again[BUTTONS] = { [3] = PORT_WORD( "to save" ), [4] = PORT_WORD( "to load" ) };
    int                         by = to->by, w, h = PRESS_H * by, x, y = by, isArmed = armed == what[i], isOff = what[i] == ON_ENCOUNTERS && !encounterRate;
    int                         top, letters = LETTERS_WHITE;
    char                        speed[8], first[32], *below;
    const char                  *second;

    snprintf( first, sizeof( first ), "%s", WordOf( i ) );
    below = strchr( first, '\n' );
    if ( below ) {
        *below++ = 0;
    }
    second = isArmed ? PortWord( again[i] ) : below;
    if ( what[i] == ON_SPEED ) {
        snprintf( speed, sizeof( speed ), "%dx", SpeedNow() );
        letters = SpeedNow() > 1 ? LETTERS_DONE : LETTERS_WHITE;
        second = speed;
    } else if ( what[i] == ON_ENCOUNTERS ) {
        letters = isOff ? LETTERS_RED : LETTERS_WHITE;
        second = isOff ? PortWord( "off" ) : PortWord( "on" );
    }
    Place( to, i, &x, &w );
    if ( isArmed && (int)strlen( second ) * MENU_LETTER_STEP > w - 4 ) {
        second = below;                             // "Again", "save"
    }
    x *= by;
    w *= by;
    top = y + ( PRESS_H - ( second ? 2 * MENU_LETTER_H + 1 : MENU_LETTER_H ) ) * by / 2;
    SetMenu_WriteWindow( to->dots, to->w, to->h, x, y, by, w / by, h / by );
    WriteMiddle( to, x, top, w, isArmed ? LETTERS_DONE : LETTERS_WHITE, isArmed ? PortWord( "Again" ) : first );
    if ( second ) {
        WriteMiddle( to, x, top + ( MENU_LETTER_H + 1 ) * by, w, isArmed ? LETTERS_DONE : letters, second );
    }
    if ( isDark[i] ) {
        Lower_Dim( to, x, y, w, h );
        Lower_Dim( to, x, y, w, h );
    } else if ( isArmed ) {
        Lower_Edge( to, x, y, w, h, 3 * by, ARMED );
    } else if ( isOff ) {
        Lower_Edge( to, x, y, w, h, by, OFF );
    }
    if ( LowerTouch_IsPressed( what[i] ) ) {
        Lower_Edge( to, x, y, w, h, 2 * by, PRESSED );
    }
}

void LowerBar_Draw( const lowerSheet_t *to )
{
    int i;

    Lower_Fill( to, 0, 0, to->w, to->h, BACK );
    for ( i = 0; i < BUTTONS && kind == WHOLE; i++ ) {
        DrawButton( to, i );
    }
    DrawBattery( to );
}
