// controller.c -- the game's "Controller Config." with five rows more: the buttons of the speed (fast forward, and in battles theirs), of
// random battles off and on, of the maps, and of quick save and quick load
//
// The screen is src/main/menu_controller.c's in its looks, written again here, as the rows need room: they stand below "Dash", the window is that
// much higher and a little wider, and the places for the buttons lie further to the right. (The linker leads the calls here: WRAPPED in
// port/Makefile.) What it does is no longer the original's, which had these faults:
//  - It gave a place any button that was pressed there, so "Accept", pressed to choose a place, took it. Now a place is chosen first. Then it waits
//    for its button; the same one again, a direction, or some seconds without any leave it as it was. "Tools" makes a place empty.
//  - "Dash" stayed behind on its old button when "Accept", which has the same, got another one. Now it goes along: a button of "Dash" that it shares
//    with an action becomes what that action gets in its place. It can be given another one afterwards.
//  - An action could be left without a button, and then "Exit" only made a sound. Now that is refused at once, and a line says why.
//  - What was on the screen counted only after "Exit" with "Accept", by its old button, and was lost by "Cancel". Now it counts from the
//    moment it is there.
//
// The rule for all rows is the original's: a button has one meaning. Whoever gives it to another row takes it from the first, which gets
// the old one of the other row instead. Only "Dash" shares with the game's own five, and not with the port's; and
// "Quick save" shares with "Quick load": such a button saves when it is pressed, and loads when it is held. The port's rows
// take buttons the game does not know as well, such as the sticks pressed; the game's rows do not.
//
// The game's rows go into its table of actions and with that into the save, as they always did. Once the player has changed one they are in the settings
// too, and are put into that table before each look at the controller, whatever a save or a state has brought (port/sys/actions.c). The others
// are settings of the port (forward.c, encounters.c, minimap.c, quicksave.c).
//
// While the main menu is on a second screen, this one is there too, for a finger (menuview.h, at the end here), and nothing of it is above.
#include "common.h"
#include "main/main.h"
#include "controller.h"
#include "lower.h"
#include "menuview.h"
#include "../include/portwords.h"
#include "state.h"
#include "words.h"

extern int snprintf( char *text, unsigned size, const char *format, ... );

#define PORT_ROWS       5

enum {                                          // the game's first, CTRLROW_MENU to CTRLROW_DASH
    ROW_PORTS = CTRLROW_DASH + 1,
    ROW_SPEED = ROW_PORTS,
    ROW_ENCOUNTERS,
    ROW_MAP,
    ROW_SAVE,
    ROW_LOAD,
    ROW_RESET = ROW_PORTS + PORT_ROWS,
    ROW_EXIT,
    ROW_COUNT
};

#define PANEL_X         36                      // the game's: 48, 40, 224 x 160
#define PANEL_Y         10                      // of the 240 lines the picture has those from 8 to 231
#define PANEL_W         248
#define PANEL_H         221
#define COLUMN_X        104                     // 80
#define COLUMN_W        64
#define NAME_LETTERS    12                      // of a row, before the first place
#define ROW_Y( row )    ( ( row ) * 13 + ( ( row ) >= ROW_RESET ? 32 : 30 ) )
#define LINE_Y          203                     // what the buttons do

#define COLOUR_DIM      6

#define PATIENCE        300                     // vertical blanks that a place waits for its button
#define READING         180                     // and that the line says why something was refused

typedef s32 rows_t[ROW_RESET][2];               // buttons by number, 0 none

s32         controllerOpen = 0;
static rows_t buttons;                          // as they are in force
static s32  waiting;                            // so long the place under the cursor still waits for a button; 0: it does not
static s32  heldBefore;                         // the game's buttons
static s32  refused;                            // why, one of these, or the row that would be left without a button
static s32  refusedFor;                         // so long it still says so

enum { NOT_FOR_GAME = ROW_COUNT };

static const struct {
    char        *text;
    int         *buttons;                       // the two, by number
    const int   *on[2];                         // both 0: what they are for is off in the settings; NULL: it never is
} portRows[PORT_ROWS] = {
    { PORT_WORD( "Speed" ), speedButtons },
    { PORT_WORD( "Encounters" ), encounterButtons },
    { PORT_WORD( "Map" ), mapButtons, { &largeMap, &smallMap } },
    { PORT_WORD( "Quick save" ), quickSaveButtons },
    { PORT_WORD( "Quick load" ), quickLoadButtons },
};

/* ===== Pictures ===== */

#define MOST_TILES      1000
#define SYMBOL_H        12
#define SYMBOL_W        40

static TILE tiles[2][MOST_TILES];
static TILE lastTile[2];                        // nothing to see: what the game draws next points at it, whatever the symbols look like
static s32  tileCount;

// A button without a picture on the disc: dots beside each other of one colour are one rectangle.
static void DrawExtra( u_long *ot, s32 buf, s32 number, s32 x, s32 y )
{
    static u8   picture[SYMBOL_H][SYMBOL_W];
    STATE_OUT( "used at once", picture );
    u16         colours[16];
    s32         w, i, j, from, colour;
    TILE        *tile;

    w = Buttons_DrawExtra( number, picture );
    ButtonArt_Colours( colours );
    x += gameSettings.screenX + screenPanel.rect.x + ( 48 - w ) / 2;
    y += gameSettings.screenY + screenPanel.rect.y;
    for ( j = 0; j < SYMBOL_H; j++ ) {
        for ( from = 0; from < w; from = i ) {
            for ( i = from + 1; i < w && picture[j][i] == picture[j][from]; i++ ) {
            }
            if ( picture[j][from] == 0 || tileCount == MOST_TILES ) {
                continue;
            }
            tile = &tiles[buf][tileCount++];
            colour = colours[picture[j][from]];
            SetTile( tile );
            setRGB0( tile, ( colour & 31 ) * 8 * screenPanel.bright / 128, ( colour >> 5 & 31 ) * 8 * screenPanel.bright / 128,
                     ( colour >> 10 & 31 ) * 8 * screenPanel.bright / 128 );
            setXY0( tile, x + from, y + j );
            setWH( tile, i - from, 1 );
            AddPrim( ot, tile );
        }
    }
}

static s32 IsOff( s32 row )
{
    return portRows[row].on[0] && !*portRows[row].on[0] && !*portRows[row].on[1];
}

static const char *NameOf( s32 row )
{
    return row >= ROW_PORTS ? PortWord( portRows[row - ROW_PORTS].text ) : Words_Name( controllerTexts[CTRLTEXT_ACTIONS + row] );
}

/* ===== The line at the bottom: what the buttons do here, or what the place waits for ===== */

#define LETTER_STEP     7
#define ENTRIES         3
#define ENTRY_GAP       10

static const struct {
    s32         row;                            // the action whose button it is
    char        *place, *below;                 // the word on a place for a button, and on "Reset" and "Exit"; NULL: nothing there
} lineEntries[ENTRIES] = {
    { CTRLROW_ACCEPT, PORT_WORD( "Change" ), PORT_WORD( "Choose" ) }, { CTRLROW_TOOLS, PORT_WORD( "Clear" ), NULL }, { CTRLROW_CANCEL, PORT_WORD( "Back" ), PORT_WORD( "Back" ) }
};

static s32 LengthOf( const char *text )
{
    s32 length;

    for ( length = 0; text[length]; length++ ) {
    }
    return length;
}

static void PrintInMiddle( const char *format, const char *name )
{
    s32 length = LengthOf( format ) + ( name ? LengthOf( name ) - 2 : 0 );      // without the "%s"

    Words_Print( ( PANEL_W - length * LETTER_STEP ) / 2, LINE_Y, textColour, format, name );
}

static const char *WordOf( s32 entry, s32 isPlace )
{
    const char *word = isPlace ? lineEntries[entry].place : lineEntries[entry].below;

    return word ? PortWord( word ) : NULL;
}

// The words, or the pictures: they are in another sheet, and the game changes that once.
static void DrawLine( s32 isPictures )
{
    s32     x, w, i, n, isPlace = controllerRow < ROW_RESET, gap = 0;
    const char *word;

    if ( waiting || refusedFor ) {
        if ( isPictures ) {
            return;
        }
        if ( waiting && !refusedFor ) {
            PrintInMiddle( PortWord( "Press the button for %s" ), NameOf( controllerRow ) );
        } else if ( refused == NOT_FOR_GAME ) {
            PrintInMiddle( PortWord( "Not for the game's actions" ), NULL );
        } else {
            PrintInMiddle( PortWord( "%s has no other button" ), NameOf( refused ) );
        }
        return;
    }
    // first how wide it all is, and then from the left, in the middle of the window
    for ( i = 0, w = 0; i < ENTRIES; i++ ) {
        word = WordOf( i, isPlace );
        n = buttons[lineEntries[i].row][0] ? buttons[lineEntries[i].row][0] : buttons[lineEntries[i].row][1];
        w += word && n ? buttonGlyphs[n - 1].w + 2 + LengthOf( word ) * LETTER_STEP : 0;
    }
    gap = ( PANEL_W - 12 - w ) / ( ENTRIES - 1 );
    gap = gap > ENTRY_GAP ? ENTRY_GAP : gap;
    x = ( PANEL_W - w - gap * ( isPlace ? ENTRIES - 1 : ENTRIES - 2 ) ) / 2;
    for ( i = 0; i < ENTRIES; i++ ) {
        word = WordOf( i, isPlace );
        n = buttons[lineEntries[i].row][0] ? buttons[lineEntries[i].row][0] : buttons[lineEntries[i].row][1];
        if ( !word || !n ) {
            continue;
        }
        if ( isPictures ) {
            Menu_DrawSprt( x, LINE_Y, buttonGlyphs[n - 1].w, buttonGlyphs[n - 1].h, buttonGlyphs[n - 1].x, buttonGlyphs[n - 1].y, 0x3D0, 0x10C );
        }
        x += buttonGlyphs[n - 1].w + 2;
        if ( !isPictures ) {
            Words_Print( x, LINE_Y, textColour, word, NULL );
        }
        x += LengthOf( word ) * LETTER_STEP + gap;
    }
}

/* ===== The picture of it all ===== */

static s32 IsWaiting( s32 row, s32 col )
{
    return waiting && row == controllerRow && col == controllerCol;
}

static s32 IsBelow( void )
{
    return ( lowerTakes & TAKES_MENU ) != 0;
}

void __wrap_Menu_DrawController( u_long *ot, s32 buf )
{
    s32     n, i, j, x, colour;

    if ( IsBelow() ) {
        return;
    }
    Menu_SetDrawTarget( ot, &screenPanel );
    textSpacing.advance = -7;
    Menu_Printf( 8, 6, textColour, 0, controllerTexts[CTRLTEXT_TITLE] );
    for ( i = 0; i < ROW_COUNT; i++ ) {
        if ( i >= ROW_RESET ) {
            Menu_Printf( COLUMN_X, ROW_Y( i ), textColour, 0, controllerTexts[CTRLTEXT_RESET + i - ROW_RESET] );
            continue;
        }
        colour = i >= ROW_PORTS && IsOff( i - ROW_PORTS ) ? COLOUR_DIM : textColour;
        if ( i >= ROW_PORTS ) {
            n = LengthOf( NameOf( i ) ) - NAME_LETTERS;
            Words_Print( 16 - ( n > 0 ? n * 3 : 0 ), ROW_Y( i ), colour, NameOf( i ), NULL );
        } else {
            Menu_Printf( 16, ROW_Y( i ), colour, 0, controllerTexts[CTRLTEXT_ACTIONS + i] );
        }
        for ( j = 0; j < 2; j++ ) {
            x = j * COLUMN_W + COLUMN_X;
            Menu_Printf( x, ROW_Y( i ), colour, 0, controllerTexts[CTRLTEXT_OPEN] );
            Menu_Printf( x + 56, ROW_Y( i ), colour, 0, controllerTexts[CTRLTEXT_CLOSE] );
            if ( IsWaiting( i, j ) && waiting % 32 >= 8 ) {
                Words_Print( x + 8, ROW_Y( i ), colour, PortWord( "Press.." ), NULL );
            }
        }
    }
    for ( j = 0; j < 2; j++ ) {
        Menu_Printf( j * COLUMN_W + COLUMN_X + 2, 18, textColour, 0, controllerTexts[CTRLTEXT_OPTIONS + j] );
    }
    DrawLine( 0 );
    Menu_SetTPage( 0x3C0, 0x100 );
    tileCount = 0;
    DrawLine( 1 );
    for ( i = 0; i < ROW_RESET; i++ ) {
        for ( j = 0; j < 2; j++ ) {
            x = j * COLUMN_W + COLUMN_X + 8;
            n = buttons[i][j] - 1;
            if ( n < 0 || IsWaiting( i, j ) ) {
                continue;
            }
            if ( NUMBER_IS_GAMES( n + 1 ) ) {
                Menu_DrawSprt( x + ( 48 - buttonGlyphs[n].w ) / 2, ROW_Y( i ), buttonGlyphs[n].w, buttonGlyphs[n].h,
                               buttonGlyphs[n].x, buttonGlyphs[n].y, 0x3D0, 0x10C );
            } else {
                DrawExtra( ot, buf, n + 1, x, ROW_Y( i ) );
            }
        }
    }
    SetTile( &lastTile[buf] );
    AddPrim( ot, &lastTile[buf] );
    Menu_SetTPage( 0x380, 0x100 );
    if ( controllerRow < ROW_COUNT ) {
        Menu_DrawCursor( COLUMN_X + controllerCol * COLUMN_W, ROW_Y( controllerRow ), controllerRow >= ROW_RESET ? 36 : 64, 12, 2 );
    }
    Menu_DrawPanel( &screenPanel, ot, buf, 0 );
}

/* ===== The rows ===== */

// Whether two rows may have the same button.
static s32 MayShare( s32 row, s32 other )
{
    return ( row == CTRLROW_DASH && other < CTRLROW_DASH ) || ( other == CTRLROW_DASH && row < CTRLROW_DASH )
           || ( row == ROW_SAVE && other == ROW_LOAD ) || ( row == ROW_LOAD && other == ROW_SAVE );
}

// Whether one of the rows from the first to before the last has the button of a place in another row, and may not.
static s32 IsDouble( rows_t in, s32 row, s32 col, s32 first, s32 last )
{
    s32     i, j;

    for ( i = first; i < last; i++ ) {
        for ( j = 0; j < 2; j++ ) {
            if ( in[row][col] && i != row && !MayShare( row, i ) && in[i][j] == in[row][col] ) {
                return 1;
            }
        }
    }
    return 0;
}

static void ClearDouble( rows_t in, s32 row, s32 first, s32 last )
{
    s32     j;

    for ( j = 0; j < 2; j++ ) {
        if ( IsDouble( in, row, j, first, last ) ) {
            in[row][j] = 0;
        }
    }
}

int Controller_Read( actionButtons_t to )
{
    s32     i, j;

    for ( i = 0; i < ACTIONS; i++ ) {
        for ( j = 0; j < 2; j++ ) {
            to[i][j] = Menu_GetButtonNumber( padActionMasks[controllerActions[i]][j] );
        }
    }
    return 1;
}

// What is in force: a save state, or the settings menu over this screen, may have changed it.
static void ReadRows( void )
{
    s32     i, j;

    Controller_Read( buttons );
    for ( i = 0; i < PORT_ROWS; i++ ) {
        for ( j = 0; j < 2; j++ ) {
            buttons[ROW_PORTS + i][j] = portRows[i].buttons[j];
        }
    }
    // An older settings.txt may give the map a button that the speed has by itself now, or both of them one of the later rows'. It stays theirs.
    ClearDouble( buttons, ROW_ENCOUNTERS, ROW_SPEED, ROW_RESET );
    ClearDouble( buttons, ROW_SPEED, ROW_MAP, ROW_MAP + 1 );
    ClearDouble( buttons, ROW_SAVE, ROW_SPEED, ROW_SAVE );
    ClearDouble( buttons, ROW_LOAD, ROW_SPEED, ROW_SAVE );
}

static void PutActions( actionButtons_t from )
{
    s32     i, j;

    for ( i = 0; i < ACTIONS; i++ ) {
        for ( j = 0; j < 2; j++ ) {
            padActionMasks[controllerActions[i]][j] = from[i][j] != 0 ? 1 << ( from[i][j] - 1 ) : 0;
        }
    }
}

// The rows as they are to be from now on. isChoice: the game's are the player's own even if nothing changes in them.
static void PutRows( rows_t now, s32 isChoice )
{
    s32     i, j;

    for ( i = 0; i < ROW_PORTS; i++ ) {
        for ( j = 0; j < 2; j++ ) {
            isChoice |= now[i][j] != buttons[i][j];
        }
    }
    if ( isChoice ) {
        PutActions( now );
        Actions_Choose( now );
    }
    for ( i = 0; i < PORT_ROWS; i++ ) {
        for ( j = 0; j < 2; j++ ) {
            portRows[i].buttons[j] = now[ROW_PORTS + i][j];
        }
    }
    ReadRows();
}

/* ===== Giving and taking ===== */

// A button of "Dash" that was shared with an action becomes the one that the action has in that place now, or if that is empty its other one.
static void TakeDashAlong( rows_t now )
{
    s32     was, i, j, k, n;

    for ( j = 0; j < 2; j++ ) {
        was = buttons[CTRLROW_DASH][j];
        for ( i = 0; i < CTRLROW_DASH && was && now[CTRLROW_DASH][j] == was; i++ ) {
            for ( k = 0; k < 2; k++ ) {
                if ( buttons[i][k] == was && now[i][0] != was && now[i][1] != was ) {
                    n = now[i][k] ? now[i][k] : now[i][!k];
                    now[CTRLROW_DASH][j] = n == now[CTRLROW_DASH][!j] ? 0 : n;      // it has that one already
                }
            }
        }
    }
}

static void Refuse( s32 why )
{
    Snd_Play( 3 );
    refused = why;
    refusedFor = READING;
}

// After a change of one place: the rest that comes with it, and then it counts, unless an action would have no button.
static s32 Finish( rows_t now )
{
    s32     i, j;

    if ( controllerRow < CTRLROW_DASH ) {
        TakeDashAlong( now );
    }
    for ( i = ROW_PORTS; i < ROW_RESET; i++ ) {
        for ( j = 0; j < 2; j++ ) {
            // the old one is still that of "Dash", or of the action it shares with, or of the other one of the two that share here
            if ( ( i != controllerRow || j != controllerCol ) && IsDouble( now, i, j, 0, ROW_RESET ) ) {
                now[i][j] = 0;
            }
        }
    }
    for ( i = 0; i < ROW_PORTS; i++ ) {
        if ( now[i][0] == 0 && now[i][1] == 0 ) {
            Refuse( i );
            return 0;
        }
    }
    Snd_Play( 1 );
    refusedFor = 0;
    PutRows( now, 0 );
    return 1;
}

static void Copy( rows_t to )
{
    s32     i;

    for ( i = 0; i < ROW_RESET; i++ ) {
        to[i][0] = buttons[i][0];
        to[i][1] = buttons[i][1];
    }
}

// The place under the cursor gets a button. 0: it cannot have that one.
static s32 Give( s32 button )
{
    rows_t  now;
    s32     i, j, old;

    if ( controllerRow < ROW_PORTS && !NUMBER_IS_GAMES( button ) ) {
        Refuse( NOT_FOR_GAME );
        return 0;
    }
    old = buttons[controllerRow][controllerCol];
    if ( old == button ) {
        Snd_Play( 1 );
        return 1;
    }
    Copy( now );
    for ( i = 0; i < ROW_RESET; i++ ) {
        for ( j = 0; j < 2; j++ ) {
            if ( now[i][j] == button && !MayShare( controllerRow, i ) ) {
                now[i][j] = i >= ROW_PORTS || NUMBER_IS_GAMES( old ) ? old : 0;
            }
        }
    }
    now[controllerRow][controllerCol] = button;
    return Finish( now );
}

static void Clear( void )
{
    rows_t  now;

    if ( buttons[controllerRow][controllerCol] == 0 ) {
        Snd_Play( 3 );
        return;
    }
    Copy( now );
    now[controllerRow][controllerCol] = 0;
    Finish( now );
}

static void Reset( void )
{
    rows_t  now;
    s32     i, j;

    for ( i = 0; i < ROW_RESET; i++ ) {
        for ( j = 0; j < 2; j++ ) {
            now[i][j] = i >= ROW_PORTS ? Settings_Default( &portRows[i - ROW_PORTS].buttons[j] )
                                       : Menu_GetButtonNumber( controllerDefaults[i][j] );
        }
    }
    PutRows( now, 1 );
}

/* ===== The screen ===== */

void __wrap_Menu_OpenController( void )
{
    screenPanelRect.x = PANEL_X;
    screenPanelRect.y = PANEL_Y;
    screenPanelRect.w = PANEL_W;
    screenPanelRect.h = PANEL_H;
    Menu_OpenPanel( &screenPanel, &screenPanelRect, PANELF_INSTANT );
    controllerCol = 0;
    controllerRow = ROW_COUNT;                  // until the first input
    controllerOpen = 1;
    LowerPort_Open();
    waiting = refusedFor = 0;
    ReadRows();
}

static void Move( s16 *at, s32 by, s32 last )
{
    if ( *at + by >= 0 && *at + by <= last ) {
        *at += by;
        refusedFor = 0;
        Snd_Play( 0 );
    }
}

static void Leave( void )
{
    controllerOpen = 0;
    Menu_LeaveScreen();
}

static void StopWaiting( void )
{
    waiting = 0;
    refusedFor = 0;
    Snd_Play( 2 );
}

// The place waits for its button. Directions are none, so they are the way to leave it as it is.
static void Wait( s32 pressed, s32 found )
{
    waiting -= frameStep;
    if ( pressed & 0xFFF ) {
        found = Menu_GetButtonNumber( pressed & 0xFFF );
    }
    if ( found ) {
        waiting = Give( found ) ? 0 : PATIENCE;
    } else if ( pressed & 0xF000 || waiting <= 0 ) {
        StopWaiting();
    }
}

// What a finger wanted on the page below.
static void DoWish( viewWish_t *wish )
{
    if ( wish->does == WISH_BACK && waiting ) {
        StopWaiting();
    } else if ( wish->does == WISH_BACK ) {
        Snd_Play( 2 );
        Leave();
    } else {
        View_Do( Controller_View(), wish );
    }
}

void __wrap_Menu_ControllerInput( s32 pad )
{
    s32         found, pressed;
    viewWish_t  wish;

    found = Forward_FoundButton();
    pressed = padHeld & ~heldBefore;            // not padPressed: L2 and R2 repeat there
    heldBefore = padHeld;
    refusedFor = refusedFor > frameStep ? refusedFor - frameStep : 0;
    if ( controllerRow == ROW_COUNT ) {
        controllerRow = IsBelow() ? 0 : ROW_EXIT;
        return;
    }
    ReadRows();
    if ( LowerPort_TakeWish( Controller_View(), &wish ) ) {
        DoWish( &wish );
        return;
    }
    if ( waiting ) {
        Wait( pressed, found );
        return;
    }
    if ( pad & 0x4000 ) {
        Move( &controllerRow, -1, ROW_EXIT );
    }
    if ( pad & 0x8000 ) {
        Move( &controllerRow, 1, ROW_EXIT );
        if ( controllerRow >= ROW_RESET ) {
            controllerCol = 0;
        }
    }
    if ( pad & 0x10000 ) {
        Move( &controllerCol, -1, 1 );
    }
    if ( ( pad & 0x20000 ) && controllerRow < ROW_RESET ) {
        Move( &controllerCol, 1, 1 );
    }
    if ( pad & 0x80000 || ( pad & 0x200000 && controllerRow == ROW_EXIT ) ) {
        Snd_Play( pad & 0x80000 ? 2 : 1 );
        Leave();
    } else if ( pad & 0x200000 ) {
        Snd_Play( 1 );
        refusedFor = 0;
        if ( controllerRow == ROW_RESET ) {
            Reset();
        } else {
            waiting = PATIENCE;
        }
    } else if ( pad & 0x100000 && controllerRow < ROW_RESET ) {
        Clear();
    }
}

/* ===== The same screen below (port/sys/lowerport.c) ===== */

enum { DEED_CLEAR };

static void ReadPage( viewPage_t *to )
{
    s32 isPlace = controllerRow < ROW_RESET;

    to->which = 2000;
    snprintf( to->title, sizeof( to->title ), "%s", Words_Shown( controllerTexts[CTRLTEXT_TITLE] ) );
    to->symbols = 1;
    to->count = ROW_EXIT;                       // "Exit" is the button that goes back
    to->row = controllerRow < ROW_EXIT ? controllerRow : -1;
    to->back = waiting ? PortWord( "Cancel" ) : NULL;
    to->isOnBack = controllerRow == ROW_EXIT;
    to->helpLines = 2;
    to->deedCount = 1;
    to->deeds[DEED_CLEAR].name = PortWord( "Clear" );
    to->deeds[DEED_CLEAR].isDark = waiting || !isPlace || !buttons[isPlace ? controllerRow : 0][controllerCol];
    if ( refusedFor && refused == NOT_FOR_GAME ) {
        snprintf( to->help, sizeof( to->help ), PortWord( "Not for the game's actions" ) );
    } else if ( refusedFor ) {
        snprintf( to->help, sizeof( to->help ), PortWord( "%s has no other button" ), NameOf( refused ) );
    } else if ( waiting ) {
        snprintf( to->help, sizeof( to->help ), PortWord( "Press the button for %s on the controller now." ), NameOf( controllerRow ) );
    } else if ( isPlace ) {
        snprintf( to->help, sizeof( to->help ), PortWord( "Tap a place, then press the button for it. \"Clear\" makes it empty." ) );
    } else {
        snprintf( to->help, sizeof( to->help ), controllerRow == ROW_RESET ? PortWord( "All buttons as they were at first." ) : PortWord( "Tap the place that is to have another button." ) );
    }
}

static void ReadItem( int row, viewItem_t *to )
{
    to->kind = row < ROW_RESET ? VIEW_BUTTONS : VIEW_PRESS;
    snprintf( to->name, sizeof( to->name ), "%s", row < ROW_RESET ? NameOf( row ) : Words_Shown( controllerTexts[CTRLTEXT_RESET] ) );
    if ( row < ROW_RESET ) {
        to->isDark = row >= ROW_PORTS && IsOff( row - ROW_PORTS );
        to->isArmed = waiting && row == controllerRow;
        to->value = controllerCol;
        to->buttons[0] = buttons[row][0];
        to->buttons[1] = buttons[row][1];
    }
}

static int ChooseItem( int row )
{
    waiting = 0;
    refusedFor = 0;
    controllerRow = row;
    controllerCol = row < ROW_RESET ? controllerCol : 0;
    Snd_Play( 0 );
    return VIEW_STAYS;
}

static int PressItem( int row )
{
    ChooseItem( row );
    if ( row == ROW_RESET ) {
        Snd_Play( 1 );
        Reset();
    }
    return VIEW_STAYS;
}

static int SetPlace( int row, int col )
{
    ChooseItem( row );
    controllerCol = col;
    waiting = PATIENCE;
    return VIEW_STAYS;
}

static int DoDeed( int deed )
{
    if ( deed == DEED_CLEAR && !waiting && controllerRow < ROW_RESET ) {
        Clear();
    }
    return VIEW_STAYS;
}

const menuView_t *Controller_View( void )
{
    static const menuView_t view = { ReadPage, ReadItem, NULL, ChooseItem, PressItem, SetPlace, DoDeed };

    return controllerOpen && IsBelow() ? &view : NULL;
}

/* ===== The player's buttons, in every save ===== */

// The game looks at the controller. What a save or a state has brought is put right first. A demonstration has its own way of playing.
s32 __real_Sys_ReadPads( void );

s32 __wrap_Sys_ReadPads( void )
{
    actionButtons_t chosen;

    if ( Actions_Chosen( chosen ) && !attractMode ) {
        PutActions( chosen );
    }
    return __real_Sys_ReadPads();
}

/* ===== For the port's rows ===== */

// The bytes of the controller's sixteen bits, which the game has the other way round.
static u32 Turned( u32 bits )
{
    return ( bits & 0xFF ) << 8 | ( bits >> 8 & 0xFF );
}

u32 Controller_Needs( u32 wanted )
{
    u32     needed, bits;
    s32     i;

    needed = 0;
    for ( i = 0; i < ROW_PORTS; i++ ) {
        bits = Turned( padActionMasks[controllerActions[i]][0] | padActionMasks[controllerActions[i]][1] );
        if ( ( bits & ~wanted ) == 0 ) {
            needed |= bits;
        }
    }
    return needed;
}

/* ===== Save states (state.h) ===== */

void Controller_RowsWere( s32 count )
{
    if ( controllerRow >= count ) {
        controllerRow += ROW_RESET - count;             // "Reset", "Exit", or none yet
    } else if ( controllerRow > ROW_SPEED && count == ROW_RESET - 1 ) {
        controllerRow++;                                // only "Encounters" was not there
    }
}


STATE_PART( 1, controllerOpen );
STATE_PART( 1, waiting, heldBefore, refused, refusedFor );
STATE_PART( 5, buttons );                       // 1 had two rows for fast forward, 2 one more for the speed of battles, 3 no quick save, 4 no encounters
STATE_OUT( "primitives: made for each picture", tiles, lastTile, tileCount );
