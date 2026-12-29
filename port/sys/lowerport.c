// lowerport.c -- the second screen while a page of the port's own is open: the settings, the save states, the achievements, the mods, the player's buttons
//
// The user's wish (2026-12-26): with the second screen in use these pages are below as the main menu is, made for a finger, and the game's picture stays above. What
// is on them comes from the page itself (port/include/menuview.h), so nothing is written here of any of them: only what each kind of thing looks like, where it
// stands, and what a finger on it means. Without a second screen, or while the main menu is in-game, the pages draw themselves above as they always did, and this file has
// nothing to do.
//
// At the top is the name of the page, below it a list that a finger draws up and down, and at the bottom "Back" where the main menu has it, what there is to read about the thing with
// the cursor, and what can be done with it. The things:
//   a group             a tile, three beside each other
//   on or off           a switch; a finger anywhere on it changes it
//   one of several      each value is a button of its own, and one tap takes it. When they need more than three lines there is one button that opens a list of them
//   a number            smaller, larger
//   a save state, an achievement     a card; a tap puts the cursor there, and what can be done is at the bottom
//   a button            two places for one of the controller's: a tap, and the place waits for it
// Whoever stays on a thing only puts the cursor there and reads.
//
// A finger only leaves a wish here (Tap). The page takes it when its turn comes (LowerPort_TakeWish), outside of the making of this picture, and does what a button
// of the controller would do.
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port.h"
#include "../include/controller.h"
#include "../include/menuview.h"
#include "../include/portwords.h"
#include "lowertouch.h"
#include "setmenu.h"

// All sizes are the console's dots; one is a quarter of a millimetre on the AYN Thor
#define GAP             2
#define HEAD_H          18
#define FOOT_H          32                      // "Back", as in lowerlist.c and lowermain.c
#define BACK_W          50
#define DEED_MOST       110
#define BAR_W           5
#define THING_H           36                      // 9 mm
#define VALUE_H         30
#define VALUE_LEAST     40                      // wide
#define VALUE_LINES     3
#define NAME_H          17                      // of a name that stands above its values
#define SWITCH_W        70
#define KNOB_W          34
#define KNOB_H          16
#define STEP_W          40                      // "-" and "+"
#define NUMBER_W        96                      // what is between them
#define PLACE_W         78                      // for a button
#define HEADING_H       16
#define LINE_H          13
#define STATE_H         50
#define PICTURE_W       56
#define PICTURE_H       42
#define TYPED_H         46
#define TILE_LEAST      33
#define TILE_MOST       52
#define EDGE            7                       // from the side of a thing to its letters

#define CHOSEN          0xFFE070                // as on the other pages
#define HELD            0x60B8F8
#define PRESSED         0xF8F8F8
#define ARMED           0xFF8030                // as on the bar
#define APART           0x9C7828                // around the quick save
#define GOLD            3                       // colours of letters, as above
#define DARK            6
#define STEP_AT_MOST    1500                    // microseconds: then the next thing waits for the next frame

#define MOST_THINGS     400
#define MOST_AT_ONCE    96                      // that any screen shows
#define OF_VALUE( number, value )   ( ( number ) << 8 | ( value ) )
#define MOST_VALUES_SHOWN 32
#define AS_LIST         255                     // instead of a value: the button that opens the list of them

typedef struct {
    int             x, y, w, h;
} place_t;

typedef struct {
    int             which;                      // of the page
    int             picking;                    // the values of this thing are the list; -1: no
    int             count, offset, all;         // offset: how far the list has been moved up, in the screen's dots; all: how high the whole of it is
    place_t         list;                       // the part of the page that has it
    place_t         things[MOST_THINGS];        // y from the top of the whole list
    place_t         help;
    place_t         buttons[1 + VIEW_DEEDS];    // "Back" and the deeds
    int             buttonCount;
} layout_t;

static viewPage_t       page;                   // now
static layout_t         making, layout;         // of the picture that is made, and of the one that is shown: a finger is on that
static lowerRun_t       run;
static int              lastWhich, lastRow;     // when it was last looked at
static int              picking = -1, pickedFor;            // the page on which that list was opened
static struct { int which, offset; } kept[16];  // where the pages were left, since the menu was opened
static unsigned         keptCount;

static viewWish_t       wish;
static int              wishWhich;              // of which page; 0: there is none

/* ===== Which page ===== */

const menuView_t *LowerPort_View( void )
{
    return setMenuOpen ? SetMenu_View() : Controller_View();
}

// The menu has been opened: each of its pages begins at its top again.
void LowerPort_Open( void )
{
    keptCount = lastWhich = wishWhich = 0;
    picking = -1;
}

int LowerPort_TakeWish( const menuView_t *view, viewWish_t *to )
{
    viewPage_t now = { 0 };
    int        of = wishWhich;

    wishWhich = 0;
    if ( !of || !view ) {
        return 0;
    }
    view->Read( &now );
    *to = wish;
    return now.which == of;
}

int View_Do( const menuView_t *view, const viewWish_t *what )
{
    switch ( what->does ) {
    case WISH_CHOOSE:
        return view->Choose( what->number );
    case WISH_PRESS:
        return view->Press( what->number );
    case WISH_SET:
        return view->Set( what->number, what->value );
    case WISH_DEED:
        return view->Do( what->number );
    default:
        return VIEW_STAYS;
    }
}

int LowerPort_CloseList( void )
{
    int was = picking >= 0;

    picking = -1;
    return was;
}

/* ===== Text ===== */

static int WidthOf( const char *text )
{
    return (int)strlen( text ) * MENU_LETTER_STEP;
}

// The length of the next line, broken between words; *at goes on behind it.
static int NextLine( const char **at, int letters )
{
    const char  *from = *at;
    int         length = strcspn( from, "\n" ), cut;

    if ( length > letters ) {
        cut = PortWords_LineOf( from, letters );
        cut = from[cut] == ' ' ? cut : 0;
        for ( length = cut; !length && cut < letters; ) {       // one long word: before a capital ("Retro", "Achievements")
            cut++;
            length = isupper( (unsigned char)from[cut] ) ? cut : 0;
        }
        length = length ? length : letters;
    }
    *at = from + length + ( from[length] == ' ' || from[length] == '\n' );
    return length;
}

static int CountLines( const char *text, int letters )
{
    int lines;

    for ( lines = 0; *text; lines++ ) {
        NextLine( &text, letters );
    }
    return lines;
}

// x and y are the sheet's dots, w is the console's. How many lines it took, "most" at most.
static int WriteText( const lowerSheet_t *to, int x, int y, int w, int most, int colour, const char *text )
{
    char    line[120];
    int     letters = w / MENU_LETTER_STEP, lines;

    letters = letters < (int)sizeof( line ) ? letters : (int)sizeof( line ) - 1;
    for ( lines = 0; *text && lines < most; lines++ ) {
        const char  *from = text;
        int         length = NextLine( &text, letters );

        if ( *text && lines == most - 1 ) {     // there is more than fits
            length = length > letters - 2 ? letters - 2 : length;
            while ( length > 0 && !isalnum( (unsigned char)from[length - 1] ) ) {
                length--;
            }
            snprintf( line, sizeof( line ), "%.*s..", length, from );
        } else {
            snprintf( line, sizeof( line ), "%.*s", length, from );
        }
        Lower_Write( to, x, y + lines * LINE_H * to->by, colour, line );
    }
    return lines;
}

// Each line in the middle, and all of them in the middle of a place.
static void WriteMiddle( const lowerSheet_t *to, const place_t *in, int colour, const char *text )
{
    char    line[64];
    int     by = to->by, letters = ( in->w - 6 ) / MENU_LETTER_STEP, lines, y;

    letters = letters < 1 ? 1 : letters < (int)sizeof( line ) ? letters : (int)sizeof( line ) - 1;
    lines = CountLines( text, letters );
    y = in->y * by + ( in->h - lines * LINE_H + 1 ) * by / 2;
    for ( ; *text; y += LINE_H * by ) {
        const char  *from = text;
        int         length = NextLine( &text, letters );

        snprintf( line, sizeof( line ), "%.*s", length, from );
        Lower_Write( to, in->x * by + ( in->w * by - WidthOf( line ) * by ) / 2, y, colour, line );
    }
}

/* ===== The things ===== */

typedef struct {
    int             count;
    int             h;                          // of the whole thing
    int             isAbove;                    // the name stands above them
    int             isShort;                    // one button for all of them
    place_t         at[MOST_VALUES_SHOWN];      // from the corner of the thing
} values_t;

// The list of the values of one thing takes the place of the page's own.
static void ReadThing( const menuView_t *view, int number, viewItem_t *to )
{
    viewItem_t of = { 0 };

    memset( to, 0, sizeof( *to ) );
    if ( picking < 0 ) {
        view->ReadItem( number, to );
        return;
    }
    view->ReadItem( picking, &of );
    to->kind = VIEW_PRESS;
    to->value = number == of.value;
    view->WriteValue( picking, number, to->name, sizeof( to->name ) );
}

static void WriteWord( const menuView_t *view, int number, const viewItem_t *of, int value, char *to, int size )
{
    snprintf( to, size, "%s", value ? "+" : "-" );
    if ( of->kind == VIEW_CHOICE ) {
        view->WriteValue( number, value == AS_LIST ? of->value : value, to, size );
    }
}

static int ChoiceW( const menuView_t *view, int number, const viewItem_t *of, int value )
{
    char    word[64];
    int     w;

    WriteWord( view, number, of, value, word, sizeof( word ) );
    w = WidthOf( word ) + 2 * EDGE;
    return w < VALUE_LEAST ? VALUE_LEAST : w;
}

// Where the values of a choice stand: beside its name when all of them have room there, else below it.
static void LayChoice( const menuView_t *view, int number, const viewItem_t *of, int w, values_t *to )
{
    int all = 0, x = EDGE - 1, y, line = 1, i;

    to->count = of->most + 1 < MOST_VALUES_SHOWN ? of->most + 1 : MOST_VALUES_SHOWN;
    for ( i = 0; i < to->count; i++ ) {
        to->at[i].w = ChoiceW( view, number, of, i );
        to->at[i].h = VALUE_H;
        all += to->at[i].w + GAP;
    }
    to->isAbove = EDGE + WidthOf( of->name ) + EDGE + all + 1 > w;
    y = to->isAbove ? NAME_H : ( THING_H - GAP - VALUE_H ) / 2;
    x = to->isAbove ? x : w - all - 1;
    for ( i = 0; i < to->count; i++ ) {
        if ( to->isAbove && x + to->at[i].w > w - 3 ) {
            x = EDGE - 1;
            y += VALUE_H + GAP;
            line++;
        }
        to->at[i].x = x;
        to->at[i].y = y;
        x += to->at[i].w + GAP;
    }
    to->h = to->isAbove ? y + VALUE_H + 4 : THING_H - GAP;
    if ( line > VALUE_LINES ) {
        to->isShort = to->count = 1;
        to->isAbove = 0;
        to->at[0].w = ChoiceW( view, number, of, AS_LIST ) + 12;
        to->at[0].w = to->at[0].w > w - 2 * EDGE ? w - 2 * EDGE : to->at[0].w;
        to->isAbove = EDGE + WidthOf( of->name ) + EDGE + to->at[0].w + 3 > w;
        to->at[0].x = w - to->at[0].w - 3;
        to->at[0].y = to->isAbove ? NAME_H : ( THING_H - GAP - VALUE_H ) / 2;
        to->h = to->isAbove ? NAME_H + VALUE_H + 4 : THING_H - GAP;
    }
}

static void LayValues( const menuView_t *view, int number, const viewItem_t *of, int w, values_t *to )
{
    int y = ( THING_H - GAP - VALUE_H ) / 2;

    memset( to, 0, sizeof( *to ) );
    to->h = THING_H - GAP;
    if ( of->kind == VIEW_CHOICE ) {
        LayChoice( view, number, of, w, to );
    } else if ( of->kind == VIEW_SWITCH ) {
        to->count = 1;
        to->at[0] = (place_t){ w - SWITCH_W - 3, 0, SWITCH_W + 3, to->h };
    } else if ( of->kind == VIEW_NUMBER ) {
        to->count = 2;
        to->at[1] = (place_t){ w - STEP_W - 3, y, STEP_W, VALUE_H };
        to->at[0] = (place_t){ to->at[1].x - NUMBER_W - STEP_W, y, STEP_W, VALUE_H };
        to->isAbove = EDGE + WidthOf( of->name ) > to->at[0].x;
    } else if ( of->kind == VIEW_BUTTONS ) {
        to->count = 2;
        to->at[1] = (place_t){ w - PLACE_W - 3, y, PLACE_W, VALUE_H };
        to->at[0] = (place_t){ to->at[1].x - PLACE_W - GAP, y, PLACE_W, VALUE_H };
    }
}

static int HeightOf( const menuView_t *view, int number, const viewItem_t *of, int w )
{
    values_t values;

    switch ( of->kind ) {
    case VIEW_HEADING:
        return HEADING_H;
    case VIEW_TEXT:
        return *of->text ? CountLines( of->text, ( w - 2 * EDGE ) / MENU_LETTER_STEP ) * LINE_H + 4 : 0;
    case VIEW_STATE:
        return STATE_H;
    case VIEW_LINE:
        return TYPED_H;
    default:
        LayValues( view, number, of, w, &values );
        return values.h;
    }
}

/* ===== Drawing one ===== */

static void WriteName( const lowerSheet_t *to, const viewItem_t *of, int h, int colour )
{
    Lower_Write( to, EDGE * to->by, ( h - MENU_LETTER_H ) * to->by / 2, colour, of->name );
}

static void DrawHeading( const lowerSheet_t *to, const viewItem_t *of, int w )
{
    int by = to->by, y = ( HEADING_H - MENU_LETTER_H - 2 ) * by, right = w - 4, from = 4 + WidthOf( of->name ) + 5;

    Lower_Write( to, 4 * by, y, GOLD, of->name );
    if ( of->buttons[0] ) {
        right -= SetMenu_WriteButton( NULL, 0, 0, 0, 0, by, of->buttons[0] ) / by;
        SetMenu_WriteButton( to->dots, to->w, to->h, right * by, y, by, of->buttons[0] );
        right -= 5;
    } else if ( of->word[0] ) {
        right -= WidthOf( of->word );
        Lower_Write( to, right * by, y, LETTERS_WHITE, of->word );
        right -= 5;
    }
    if ( right > from ) {
        Lower_Fill( to, from * by, y + 6 * by, ( right - from ) * by, by, 0x101018 );
        Lower_Fill( to, from * by, y + 7 * by, ( right - from ) * by, by, 0x606058 );
    }
}

static void DrawSwitch( const lowerSheet_t *to, const place_t *at, int isOn )
{
    int by = to->by, x = ( at->x + at->w - KNOB_W - 8 ) * by, y = ( at->y + ( at->h - KNOB_H ) / 2 ) * by, side = ( KNOB_H - 4 ) * by;
    const char *word = PortWord( isOn ? PORT_WORD( "On" ) : PORT_WORD( "Off" ) );

    Lower_Fill( to, x, y, KNOB_W * by, KNOB_H * by, 0x000000 );
    Lower_Fill( to, x + by, y + by, ( KNOB_W - 2 ) * by, ( KNOB_H - 2 ) * by, isOn ? 0x3C9048 : 0x404048 );
    Lower_Fill( to, x + ( isOn ? KNOB_W * by - side - 2 * by : 2 * by ), y + 2 * by, side, side, isOn ? 0xF8F8F8 : 0xA0A0A8 );
    Lower_Write( to, x - ( WidthOf( word ) + 4 ) * by, y + 2 * by, LETTERS_WHITE, word );
}

static void DrawChoice( const menuView_t *view, const lowerSheet_t *to, const viewItem_t *of, int number, const values_t *values )
{
    int     by = to->by, i;
    char    word[64];

    for ( i = 0; i < values->count; i++ ) {
        place_t     at = values->at[i];
        int         isNow = !values->isShort && i == of->value;

        SetMenu_WriteWindow( to->dots, to->w, to->h, at.x * by, at.y * by, by, at.w, at.h );
        WriteWord( view, number, of, values->isShort ? AS_LIST : i, word, sizeof( word ) );
        if ( values->isShort ) {
            Lower_Arrow( to, ( at.x + at.w - 12 ) * by, ( at.y + at.h / 2 ) * by, 5 * by, ARROW_RIGHT );
            at.w -= 12;
        } else if ( !isNow ) {
            Lower_Shade( to, at.x * by, at.y * by, at.w * by, at.h * by );
        }
        WriteMiddle( to, &at, LETTERS_WHITE, word );
        if ( isNow ) {
            Lower_Edge( to, at.x * by, at.y * by, at.w * by, at.h * by, 2 * by, HELD );
        }
    }
}

static void DrawNumber( const lowerSheet_t *to, const viewItem_t *of, const values_t *values )
{
    int     by = to->by, x = ( values->at[0].x + STEP_W + 5 ) * by, y = ( values->at[0].y + VALUE_H / 2 ) * by, w = ( NUMBER_W - 10 ) * by, step = w / ( of->most > 0 ? of->most : 1 ), i;
    char    text[12];

    for ( i = 0; i < 2; i++ ) {
        const place_t *at = &values->at[i];

        SetMenu_WriteWindow( to->dots, to->w, to->h, at->x * by, at->y * by, by, at->w, at->h );
        Lower_Fill( to, ( at->x + at->w / 2 - 5 ) * by, y - by, 10 * by, 2 * by, 0xF8F8F8 );
        if ( i ) {
            Lower_Fill( to, ( at->x + at->w / 2 - 1 ) * by, y - 5 * by, 2 * by, 10 * by, 0xF8F8F8 );
        }
        if ( of->value == ( i ? of->most : 0 ) ) {
            Lower_Dim( to, at->x * by, at->y * by, at->w * by, at->h * by );
        }
    }
    for ( i = 0; i < of->most; i++ ) {
        int isFull = of->middle && of->value < of->middle ? i >= of->value && i < of->middle : i >= of->middle && i < of->value;

        Lower_Fill( to, x + i * step, y + 2 * by, step - by, 8 * by, isFull ? 0xF8F8F8 : 0x404048 );
    }
    if ( of->middle ) {
        Lower_Fill( to, x + of->middle * step - by, y + by, by, 10 * by, 0xF8F8F8 );
    }
    snprintf( text, sizeof( text ), of->value > of->middle && of->middle ? "%+d" : "%d", of->value - of->middle );
    Lower_Write( to, x + ( w - WidthOf( text ) * by ) / 2, y - 12 * by, LETTERS_WHITE, text );
}

static void DrawPlaces( const lowerSheet_t *to, const viewItem_t *of, const values_t *values )
{
    int by = to->by, i;

    for ( i = 0; i < 2; i++ ) {
        const place_t   *at = &values->at[i];
        int             w;

        SetMenu_WriteWindow( to->dots, to->w, to->h, at->x * by, at->y * by, by, at->w, at->h );
        if ( of->isArmed && of->value == i ) {
            WriteMiddle( to, at, LETTERS_DONE, PortWord( "Press.." ) );
            Lower_Edge( to, at->x * by, at->y * by, at->w * by, at->h * by, 2 * by, ARMED );
        } else if ( of->buttons[i] ) {
            w = SetMenu_WriteButton( NULL, 0, 0, 0, 0, by, of->buttons[i] );
            SetMenu_WriteButton( to->dots, to->w, to->h, at->x * by + ( at->w * by - w ) / 2, ( at->y + ( at->h - 12 ) / 2 ) * by, by, of->buttons[i] );
        }
    }
}

static void DrawPicture( const lowerSheet_t *to, int x, int y, const viewItem_t *of )
{
    int w = PICTURE_W * to->by, h = PICTURE_H * to->by, i, j;

    for ( j = 0; j < h; j++ ) {
        for ( i = 0; i < w; i++ ) {
            const unsigned char *dot = of->picture ? of->picture + ( j * of->pictureH / h * of->pictureW + i * of->pictureW / w ) * 3 : NULL;

            to->dots[( y + j ) * to->w + x + i] = dot ? dot[0] << 16 | dot[1] << 8 | dot[2] : 0x000000;
        }
    }
}

static void DrawState( const lowerSheet_t *to, const viewItem_t *of, int w )
{
    int by = to->by, x = ( 5 + PICTURE_W + 7 ) * by;

    DrawPicture( to, 5 * by, 4 * by, of );
    Lower_Write( to, x, 5 * by, of->isSpecial ? GOLD : LETTERS_WHITE, of->name );
    WriteText( to, x, 19 * by, w - 5 - PICTURE_W - 7 - EDGE, 2, LETTERS_WHITE, of->text );
    if ( of->isSpecial ) {
        Lower_Edge( to, 0, 0, to->w, to->h, 2 * by, APART );
    }
}

// The server has a picture for each, but none of them is fetched: a coin, bright when it has been earned.
static void DrawAchievement( const lowerSheet_t *to, const viewItem_t *of, int w, int h )
{
    int     by = to->by, r = 9 * by, cx = 17 * by, cy = h * by / 2, wordW = WidthOf( of->word ), i, j;
    place_t in = { 31, 0, w - 31 - wordW - EDGE - 6, h };
    int     lines = CountLines( of->name, in.w / MENU_LETTER_STEP );

    for ( j = -r; j <= r; j++ ) {
        for ( i = -r; i <= r; i++ ) {
            int far = i * i + j * j;

            if ( far <= r * r ) {
                int isRim = far > ( r - 2 * by ) * ( r - 2 * by ), isLit = i + j < 0;

                to->dots[( cy + j ) * to->w + cx + i] = of->value ? isRim ? 0x8C6010 : isLit ? 0xF8D860 : 0xD8A830 : isRim ? 0x303038 : 0x585860;
            }
        }
    }
    lines = lines > 2 ? 2 : lines;
    WriteText( to, in.x * by, ( h - lines * LINE_H + 1 ) * by / 2, in.w, 2, of->value ? GOLD : of->isDark ? DARK : LETTERS_WHITE, of->name );
    Lower_Write( to, ( w - EDGE - wordW ) * by, ( h - MENU_LETTER_H ) * by / 2, LETTERS_WHITE, of->word );
}

static void DrawTyped( const lowerSheet_t *to, const viewItem_t *of, int w )
{
    int         by = to->by, room = ( w - 2 * EDGE - 8 ) / MENU_LETTER_STEP - 1, length = strlen( of->text );
    char        text[80];

    room = room < (int)sizeof( text ) - 2 ? room : (int)sizeof( text ) - 2;
    snprintf( text, sizeof( text ), "%.*s_", room, length > room ? &of->text[length - room] : of->text );         // the end of a long one
    Lower_Write( to, EDGE * by, 5 * by, GOLD, of->name );
    Lower_Fill( to, EDGE * by, 20 * by, ( w - 2 * EDGE ) * by, 19 * by, 0x000000 );
    Lower_Write( to, ( EDGE + 4 ) * by, 23 * by, LETTERS_WHITE, text );
}

static void DrawThing( const menuView_t *view, const lowerSheet_t *to, const viewItem_t *of, int number, int w, int h )
{
    int         by = to->by;
    place_t     tile = { 2, 0, w - 4, h };
    values_t    values;

    Lower_Fill( to, 0, 0, to->w, to->h, LOWER_BACK );
    if ( of->kind == VIEW_HEADING ) {
        DrawHeading( to, of, w );
        return;
    }
    if ( of->kind == VIEW_TEXT ) {
        WriteText( to, EDGE * by, 2 * by, w - 2 * EDGE, MOST_AT_ONCE, of->isSpecial ? GOLD : LETTERS_WHITE, of->text );
        return;
    }
    SetMenu_WriteWindow( to->dots, to->w, to->h, 0, 0, by, w, h );
    LayValues( view, number, of, w, &values );
    switch ( of->kind ) {
    case VIEW_TILE:
        WriteMiddle( to, &tile, of->isArmed ? LETTERS_DONE : LETTERS_WHITE, of->isArmed ? PortWord( "Again" ) : of->name );
        break;
    case VIEW_STATE:
        DrawState( to, of, w );
        break;
    case VIEW_ACHIEVEMENT:
        DrawAchievement( to, of, w, h );
        break;
    case VIEW_LINE:
        DrawTyped( to, of, w );
        break;
    default:
        WriteName( to, of, values.isAbove ? NAME_H + 2 : h, LETTERS_WHITE );
        if ( of->kind == VIEW_SWITCH ) {
            DrawSwitch( to, &values.at[0], of->value );
        } else if ( of->kind == VIEW_CHOICE ) {
            DrawChoice( view, to, of, number, &values );
        } else if ( of->kind == VIEW_NUMBER ) {
            DrawNumber( to, of, &values );
        } else if ( of->kind == VIEW_BUTTONS ) {
            DrawPlaces( to, of, &values );
        } else {
            Lower_Write( to, ( w - EDGE - WidthOf( of->word ) ) * by, ( h - MENU_LETTER_H ) * by / 2, of->isArmed ? LETTERS_DONE : LETTERS_WHITE, of->word );
            if ( of->value ) {                  // of a list of values: the one in force
                Lower_Edge( to, 0, 0, to->w, to->h, 2 * by, HELD );
            }
        }
    }
    if ( of->isDark && of->kind != VIEW_ACHIEVEMENT ) {
        Lower_Dim( to, 0, 0, to->w, to->h );
    }
    if ( of->isArmed && of->kind != VIEW_BUTTONS ) {
        Lower_Edge( to, 0, 0, to->w, to->h, 3 * by, ARMED );
    }
}

/* ===== Where all of it is ===== */

static void LayThings( const menuView_t *view, layout_t *how, int w )
{
    static viewItem_t   of;
    int                 x = 0, y = 0, rowH = how->list.h / ( ( how->count + VIEW_COLS - 1 ) / VIEW_COLS + ( how->count == 0 ) ), i;

    rowH = ( rowH < TILE_LEAST ? TILE_LEAST : rowH > TILE_MOST ? TILE_MOST : rowH ) - GAP;       // of tiles: a page has them alone
    for ( i = 0; i < how->count; i++ ) {
        ReadThing( view, i, &of );
        if ( of.kind == VIEW_TILE ) {
            how->things[i] = (place_t){ how->list.x + x * ( ( w + GAP ) / VIEW_COLS ), y, ( w + GAP ) / VIEW_COLS - GAP, rowH };
            x = ( x + 1 ) % VIEW_COLS;
            y += x == 0 || i == how->count - 1 ? rowH + GAP : 0;
            continue;
        }
        how->things[i] = (place_t){ how->list.x, y, w, HeightOf( view, i, &of, w ) };
        y += how->things[i].h ? how->things[i].h + GAP : 0;
    }
    how->all = y - GAP;
}

static void LayFoot( const lowerSheet_t *to, layout_t *how )
{
    int w = to->w / to->by, h = to->h / to->by, helpH = page.helpLines * LINE_H + 7, foot = h - FOOT_H - 1, room, i;

    helpH = picking >= 0 || helpH < FOOT_H ? FOOT_H : helpH;
    how->buttons[0] = (place_t){ GAP, foot, BACK_W, FOOT_H };
    how->buttonCount = 1;
    if ( picking < 0 && page.deedCount ) {
        room = ( w - BACK_W - 3 * GAP + GAP ) / page.deedCount;
        room = room > DEED_MOST ? DEED_MOST : room;
        for ( i = 0; i < page.deedCount; i++ ) {
            how->buttons[how->buttonCount++] = (place_t){ w - ( page.deedCount - i ) * room, foot, room - GAP, FOOT_H };
        }
        helpH = page.helpLines * LINE_H + 5;
        how->help = (place_t){ GAP, foot - GAP - helpH, w - 2 * GAP, helpH };
    } else {
        how->help = (place_t){ BACK_W + 2 * GAP, h - 1 - helpH, w - BACK_W - 3 * GAP, helpH };
    }
    how->list = (place_t){ GAP, 1 + HEAD_H + GAP, w - 2 * GAP, how->help.y - GAP - 1 - HEAD_H - GAP };
}

static void LayOut( const menuView_t *view, const lowerSheet_t *to, layout_t *how )
{
    int             w;
    viewItem_t      of = { 0 };

    how->which = page.which;
    how->picking = picking;
    how->count = page.count;
    if ( picking >= 0 ) {
        view->ReadItem( picking, &of );
        how->count = of.most + 1;
    }
    how->count = how->count < MOST_THINGS ? how->count : MOST_THINGS;
    LayFoot( to, how );
    w = how->list.w;
    LayThings( view, how, w );
    if ( how->all > how->list.h ) {
        LayThings( view, how, w - BAR_W - 1 );
    }
}

/* ===== How far the list has been moved ===== */

void LowerPort_Drag( int by )
{
    run.offset -= by;
}

void LowerPort_LetGo( float with )
{
    LowerRun_LetGo( &run, with );
}

int LowerPort_Stop( void )
{
    return LowerRun_Stop( &run );
}

static void KeepPlace( int which, int offset )
{
    unsigned i;

    for ( i = 0; i < keptCount && kept[i].which != which; i++ ) {
    }
    i = i < sizeof( kept ) / sizeof( *kept ) ? i : 0;
    keptCount += i == keptCount;
    kept[i].which = which;
    kept[i].offset = offset;
}

static int PlaceOf( int which )
{
    unsigned i;

    for ( i = 0; i < keptCount; i++ ) {
        if ( kept[i].which == which ) {
            return kept[i].offset;
        }
    }
    return 0;
}

// So that all of one thing can be seen, and the heading right above it.
static void MoveTo( const lowerSheet_t *to, const layout_t *how, int number, int isHeadingAbove )
{
    const place_t   *at = &how->things[number];
    int             by = to->by, top = at->y * by, end = ( at->y + at->h ) * by;

    top = isHeadingAbove && end - how->things[number - 1].y * by <= how->list.h * by ? how->things[number - 1].y * by : top;
    run.offset = run.offset < end - how->list.h * by ? end - how->list.h * by : run.offset;
    run.offset = run.offset > top ? top : run.offset;
}

static void Follow( const menuView_t *view, const lowerSheet_t *to, layout_t *how )
{
    int             whole = page.which << 6 | ( picking + 1 ), isNew = whole != lastWhich, most = how->all * to->by - how->list.h * to->by, at = picking < 0 ? page.row : -1;
    viewItem_t      before = { 0 };

    if ( isNew ) {
        if ( lastWhich ) {
            KeepPlace( lastWhich, run.offset );
        }
        run.offset = PlaceOf( whole );
        run.speed = 0;
        lastRow = -1;
    }
    if ( at >= 0 && at < how->count && at != lastRow ) {
        if ( at > 0 ) {
            view->ReadItem( at - 1, &before );
        }
        run.speed = 0;
        MoveTo( to, how, at, at > 0 && before.kind == VIEW_HEADING );
    }
    lastWhich = whole;
    lastRow = at;
    how->offset = run.offset > most ? most : run.offset;
    how->offset = how->offset < 0 ? 0 : how->offset;
    run.speed = how->offset != run.offset ? 0 : run.speed;          // the end of it
    run.offset = how->offset;
}

/* ===== What is drawn once ===== */

typedef struct {
    unsigned    key;                            // of what is on it; 0: nothing
    unsigned    *dots;
    int         room;
} cell_t;

static cell_t           cells[MOST_AT_ONCE];    // the thing n is on number n % MOST_AT_ONCE
static unsigned         keys[MOST_AT_ONCE];     // what is to be on them now
static int              first, end;             // the things that can be seen
static unsigned         *board;                 // what is around the list
static int              boardSpace;
static unsigned         boardKey, wantedBoard;

static void FindSeen( const lowerSheet_t *to, const layout_t *how )
{
    int by = to->by;

    for ( first = 0; first < how->count && ( how->things[first].y + how->things[first].h ) * by <= how->offset; first++ ) {
    }
    for ( end = first; end < how->count && end < first + MOST_AT_ONCE && how->things[end].y * by < how->offset + how->list.h * by; end++ ) {
    }
}

static int MakeCell( const menuView_t *view, const lowerSheet_t *to, int number )
{
    static viewItem_t   of;
    cell_t              *cell = &cells[number % MOST_AT_ONCE];
    const place_t       *at = &making.things[number];
    lowerSheet_t        on = { cell->dots, at->w * to->by, at->h * to->by, to->by };

    if ( cell->key == keys[number % MOST_AT_ONCE] ) {
        return 0;
    }
    cell->key = 0;
    if ( cell->room < on.w * on.h ) {
        free( cell->dots );
        cell->dots = malloc( on.w * on.h * sizeof( *cell->dots ) );
        cell->room = cell->dots ? on.w * on.h : 0;
    }
    if ( !cell->dots ) {
        return 0;
    }
    on.dots = cell->dots;
    ReadThing( view, number, &of );
    DrawThing( view, &on, &of, number, at->w, at->h );
    cell->key = keys[number % MOST_AT_ONCE];
    return 1;
}

static void DrawHead( const lowerSheet_t *to )
{
    int by = to->by, w = to->w / by, x, i;

    SetMenu_WriteWindow( to->dots, to->w, to->h, GAP * by, by, by, w - 2 * GAP, HEAD_H );
    Lower_Write( to, 9 * by, 4 * by, LETTERS_WHITE, page.title );
    if ( page.symbols ) {
        for ( i = 4, x = w - 11; i >= 0; i-- ) {            // the four and START
            int number = i == 4 ? NUMBER_START : SYMBOL_FACES + i + 1;

            x -= SetMenu_WriteButton( NULL, 0, 0, 0, 0, by, number ) / by;
            SetMenu_WriteButton( to->dots, to->w, to->h, x * by, 4 * by, by, number );
            x -= 4;
        }
        return;
    }
    Lower_Write( to, ( w - 9 - WidthOf( page.right ) ) * by, 4 * by, LETTERS_WHITE, page.right );
}

static void DrawHelp( const menuView_t *view, const lowerSheet_t *to, const layout_t *how )
{
    const place_t   *at = &how->help;
    int             by = to->by, w = at->w - 14, lines, room = ( at->h - 5 ) / LINE_H;
    viewItem_t      of = { 0 };
    char            text[sizeof( of.name ) + 40];
    const char      *help = page.help;

    if ( picking >= 0 ) {
        view->ReadItem( picking, &of );
        snprintf( text, sizeof( text ), PortWord( "%s: which one is it to be?" ), of.name );
        help = text;
    }
    SetMenu_WriteWindow( to->dots, to->w, to->h, at->x * by, at->y * by, by, at->w, at->h );
    lines = CountLines( help, w / MENU_LETTER_STEP );
    lines = lines > room ? room : lines;
    WriteText( to, ( at->x + 7 ) * by, at->y * by + ( at->h - lines * LINE_H + 1 ) * by / 2, w, room, LETTERS_WHITE, help );
}

static int MakeBoard( const menuView_t *view, const lowerSheet_t *to )
{
    lowerSheet_t on = *to;

    if ( boardSpace < to->w * to->h ) {
        free( board );
        board = malloc( to->w * to->h * sizeof( *board ) );
        boardSpace = board ? to->w * to->h : 0;
        boardKey = 0;
    }
    if ( !board ) {
        return -1;
    }
    if ( boardKey == wantedBoard ) {
        return 0;
    }
    on.dots = board;
    Lower_Fill( &on, 0, 0, on.w, on.h, LOWER_BACK );
    DrawHead( &on );
    DrawHelp( view, &on, &making );
    boardKey = wantedBoard;
    return 1;
}

/* ===== The page ===== */

static unsigned Key( const lowerSheet_t *to )
{
    static viewItem_t   of;
    const menuView_t        *view = LowerPort_View();
    unsigned            sums[6];
    int                 size[3], i;

    if ( !view ) {
        return 0;
    }
    memset( &page, 0, sizeof( page ) );
    page.row = -1;
    page.helpLines = 3;
    view->Read( &page );
    if ( picking >= 0 && ( pickedFor != page.which || picking != page.row ) ) {         // the cursor has gone on with the controller
        picking = -1;
    }
    LowerRun_On( &run );
    LayOut( view, to, &making );
    Follow( view, to, &making );
    FindSeen( to, &making );
    for ( i = first, sums[0] = LOWER_SUM; i < end; i++ ) {
        ReadThing( view, i, &of );
        size[0] = making.things[i].w;
        size[1] = making.things[i].h;
        size[2] = to->by;
        keys[i % MOST_AT_ONCE] = Lower_Sum( Lower_Sum( LOWER_SUM, size, sizeof( size ) ), &of, sizeof( of ) ) | 1;
        if ( of.kind == VIEW_CHOICE ) {         // its words are not in it
            values_t    values;

            LayValues( view, i, &of, size[0], &values );
            keys[i % MOST_AT_ONCE] = Lower_Sum( keys[i % MOST_AT_ONCE], &values, sizeof( values ) ) | 1;
        }
        sums[0] = Lower_Sum( sums[0], &keys[i % MOST_AT_ONCE], sizeof( *keys ) );
    }
    sums[1] = making.offset;
    sums[2] = LowerTouch_Key();
    sums[3] = picking;
    sums[4] = Buttons_Set();
    sums[5] = to->w << 16 | to->h;
    wantedBoard = Lower_Sum( Lower_Sum( LOWER_SUM, &page, sizeof( page ) ), &sums[3], 3 * sizeof( *sums ) ) | 1;
    return Lower_Sum( Lower_Sum( LOWER_SUM, sums, sizeof( sums ) ), &wantedBoard, sizeof( wantedBoard ) );
}

static void Begin( const lowerSheet_t *to )
{
    (void)to;
}

static void JoinShare( const void *on, int who, int row, int stop )
{
    const lowerSheet_t  *to = on;
    int                 by = to->by, i;

    (void)who;
    for ( ; row < stop; row++ ) {
        unsigned    *line = &to->dots[row * to->w];
        int         y = row - layout.list.y * by + layout.offset;

        memcpy( line, &board[row * to->w], to->w * sizeof( *line ) );
        if ( row < layout.list.y * by || row >= ( layout.list.y + layout.list.h ) * by ) {
            continue;
        }
        for ( i = first; i < end; i++ ) {
            const place_t *at = &layout.things[i];

            if ( y >= at->y * by && y < ( at->y + at->h ) * by && cells[i % MOST_AT_ONCE].key ) {
                memcpy( &line[at->x * by], &cells[i % MOST_AT_ONCE].dots[( y - at->y * by ) * at->w * by], at->w * by * sizeof( *line ) );
            }
        }
    }
}

// Around a thing, or one of its values; only within the place of the list.
static void Mark( const lowerSheet_t *to, int number, const place_t *of, int line, unsigned colour )
{
    lowerSheet_t    on = *to;
    place_t         at = layout.things[number];
    int             by = to->by;

    if ( of ) {
        at = (place_t){ at.x + of->x, at.y + of->y, of->w, of->h };
    }
    on.dots += layout.list.y * by * to->w;
    on.h = layout.list.h * by;
    Lower_Edge( &on, at.x * by, at.y * by - layout.offset, at.w * by, at.h * by, line * by, colour );
}

static void MarkAll( const menuView_t *view, const lowerSheet_t *to )
{
    static viewItem_t   of;
    lowerSpot_t         on = LowerTouch_Pressed();
    int                 number = on.what == ON_VALUE ? on.number >> 8 : on.number, value = on.number & 255;
    values_t            values;

    if ( picking < 0 && page.row >= first && page.row < end ) {
        ReadThing( view, page.row, &of );
        LayValues( view, page.row, &of, layout.things[page.row].w, &values );
        if ( of.kind != VIEW_BUTTONS ) {
            Mark( to, page.row, NULL, 2, CHOSEN );
        } else if ( !of.isArmed ) {
            Mark( to, page.row, &values.at[of.value], 2, CHOSEN );
        }
    }
    if ( ( on.what == ON_ROW || on.what == ON_VALUE ) && number >= first && number < end ) {
        ReadThing( view, number, &of );
        LayValues( view, number, &of, layout.things[number].w, &values );
        if ( on.what == ON_VALUE && of.kind != VIEW_SWITCH ) {
            Mark( to, number, &values.at[value == AS_LIST ? 0 : value], 2, PRESSED );
        } else if ( of.kind != VIEW_HEADING && of.kind != VIEW_TEXT ) {
            Mark( to, number, NULL, 1, PRESSED );
        }
    }
}

static void DrawBar( const lowerSheet_t *to )
{
    int by = to->by, high = layout.list.h * by, all = layout.all * by, x = ( layout.list.x + layout.list.w - BAR_W ) * by, h, y;

    if ( all <= high ) {
        return;
    }
    h = high * high / all;
    h = h < 8 * by ? 8 * by : h;
    y = layout.list.y * by + ( high - h ) * layout.offset / ( all - high );
    Lower_Fill( to, x, layout.list.y * by, BAR_W * by, high, 0x000000 );
    Lower_Fill( to, x + by, y + by, ( BAR_W - 2 ) * by, h - 2 * by, 0xB0A070 );
}

static void DrawButtons( const lowerSheet_t *to )
{
    int by = to->by, i;

    for ( i = 0; i < layout.buttonCount; i++ ) {
        const place_t   *at = &layout.buttons[i];
        lowerSpot_t     on = LowerTouch_Pressed();
        int             x = at->x * by, y = at->y * by, w = at->w * by, h = at->h * by;
        char            text[40];

        SetMenu_WriteWindow( to->dots, to->w, to->h, x, y, by, at->w, at->h );
        if ( i == 0 ) {
            WriteMiddle( to, at, LETTERS_WHITE, page.back && picking < 0 ? page.back : PortWord( "Back" ) );
            if ( page.isOnBack ) {
                Lower_Edge( to, x, y, w, h, 2 * by, CHOSEN );
            }
        } else {
            int isArmed = page.deeds[i - 1].isArmed;

            snprintf( text, sizeof( text ), "%s%s%s", isArmed ? PortWord( "Again" ) : "", isArmed ? "\n" : "", isArmed ? page.deeds[i - 1].again : page.deeds[i - 1].name );
            WriteMiddle( to, at, isArmed ? LETTERS_DONE : LETTERS_WHITE, text );
            if ( page.deeds[i - 1].isDark ) {
                Lower_Dim( to, x, y, w, h );
                Lower_Dim( to, x, y, w, h );
            }
            if ( page.deeds[i - 1].isChosen ) {
                Lower_Edge( to, x, y, w, h, ( isArmed ? 4 : 2 ) * by, CHOSEN );
            }
            if ( isArmed ) {
                Lower_Edge( to, x, y, w, h, 3 * by, ARMED );
            }
        }
        if ( i ? on.what == ON_DEED && on.number == i - 1 : on.what == ON_LEAVE ) {
            Lower_Edge( to, x, y, w, h, 2 * by, PRESSED );
        }
    }
}

static lowerStep_t Step( const lowerSheet_t *to )
{
    const menuView_t    *view = LowerPort_View();
    unsigned        began = Clock_Microseconds();
    int             made, i;

    if ( !view || ( made = MakeBoard( view, to ) ) < 0 ) {
        return STEP_GIVEN_UP;
    }
    for ( i = first; i < end; i++ ) {
        if ( made && Clock_Microseconds() - began > STEP_AT_MOST ) {
            return STEP_MORE;
        }
        made |= MakeCell( view, to, i );
    }
    if ( made && Clock_Microseconds() - began > STEP_AT_MOST ) {
        return STEP_MORE;
    }
    layout = making;
    Rows_Do( JoinShare, to, to->h, 64 );
    MarkAll( view, to );
    DrawBar( to );
    DrawButtons( to );
    return STEP_DONE;
}

/* ===== A finger ===== */

static int IsIn( const place_t *at, int x, int y )
{
    return x >= at->x && x < at->x + at->w && y >= at->y && y < at->y + at->h;
}

static lowerSpot_t At( const lowerSheet_t *to, int x, int y )
{
    static viewItem_t   of;
    const menuView_t        *view = LowerPort_View();
    lowerSpot_t         on = { ON_NOTHING, 0 };
    int                 by = to->by, i, k;
    values_t            values;

    if ( !view || !layout.count ) {
        return on;
    }
    for ( i = 0; i < layout.buttonCount; i++ ) {
        if ( IsIn( &layout.buttons[i], x / by, y / by ) ) {
            on.what = i ? ON_DEED : ON_LEAVE;
            on.number = i ? i - 1 : 0;
            return on;
        }
    }
    if ( !IsIn( &layout.list, x / by, y / by ) ) {
        return on;
    }
    y = ( y - layout.list.y * by + layout.offset ) / by;
    x /= by;
    for ( i = 0; i < layout.count && !IsIn( &layout.things[i], x, y ); i++ ) {
    }
    if ( i == layout.count ) {
        return on;
    }
    on.what = ON_ROW;
    on.number = i;
    ReadThing( view, i, &of );
    LayValues( view, i, &of, layout.things[i].w, &values );
    for ( k = 0; k < values.count; k++ ) {
        if ( IsIn( &values.at[k], x - layout.things[i].x, y - layout.things[i].y ) ) {
            on.what = ON_VALUE;
            on.number = OF_VALUE( i, values.isShort ? AS_LIST : k );
        }
    }
    return on;
}

const lowerPage_t lowerPortPage = { Key, NULL, Begin, Step, 15000, NULL, NULL, At };

// Another number when something else stands there; what its value is does not count.
unsigned LowerPort_Sum( lowerSpot_t on )
{
    const menuView_t        *view = LowerPort_View();
    static viewItem_t   of;
    unsigned            sum = Lower_Sum( LOWER_SUM, &layout.which, 2 * sizeof( int ) );

    if ( !view || ( on.what != ON_ROW && on.what != ON_VALUE ) ) {
        return sum;
    }
    ReadThing( view, on.what == ON_VALUE ? on.number >> 8 : on.number, &of );
    return Lower_Sum( Lower_Sum( sum, &of.kind, sizeof( of.kind ) ), of.name, sizeof( of.name ) );
}

static void Wish( viewDoes_t does, int number, int value )
{
    wish = (viewWish_t){ does, number, value };
    wishWhich = layout.which;
}

static void TapThing( const menuView_t *view, int number )
{
    static viewItem_t of;

    if ( picking >= 0 ) {
        Wish( WISH_SET, picking, number );
        picking = -1;
        return;
    }
    ReadThing( view, number, &of );
    switch ( of.kind ) {
    case VIEW_HEADING:
    case VIEW_TEXT:
        break;
    case VIEW_TILE:
    case VIEW_PRESS:
        Wish( WISH_PRESS, number, 0 );
        break;
    case VIEW_SWITCH:
        Wish( of.opens ? WISH_PRESS : WISH_SET, number, !of.value );
        break;
    default:
        Wish( WISH_CHOOSE, number, 0 );
        break;
    }
}

static void TapValue( const menuView_t *view, int number, int value )
{
    static viewItem_t of;

    ReadThing( view, number, &of );
    if ( value == AS_LIST ) {
        Wish( WISH_CHOOSE, number, 0 );
        picking = number;
        pickedFor = layout.which;
    } else if ( of.kind == VIEW_SWITCH ) {
        Wish( WISH_SET, number, !of.value );
    } else if ( of.kind == VIEW_NUMBER ) {
        Wish( WISH_SET, number, of.value + ( value ? 1 : -1 ) );
    } else {
        Wish( WISH_SET, number, value );
    }
}

void LowerPort_Tap( lowerSpot_t on )
{
    const menuView_t *view = LowerPort_View();

    if ( !view ) {
        return;
    }
    if ( on.what == ON_ROW ) {
        TapThing( view, on.number );
    } else if ( on.what == ON_VALUE ) {
        TapValue( view, on.number >> 8, on.number & 255 );
    } else if ( on.what == ON_DEED ) {
        Wish( WISH_DEED, on.number, 0 );
    } else if ( on.what == ON_LEAVE && !LowerPort_CloseList() ) {
        Wish( WISH_BACK, 0, 0 );
    }
}

void LowerPort_Hold( lowerSpot_t on )
{
    if ( picking < 0 && ( on.what == ON_ROW || on.what == ON_VALUE ) ) {
        Wish( WISH_CHOOSE, on.what == ON_VALUE ? on.number >> 8 : on.number, 0 );
    }
}

int LowerPort_Chosen( void )
{
    return picking >= 0 ? 0 : page.row;
}

const char *LowerPort_ChosenName( void )
{
    const menuView_t    *view = LowerPort_View();
    static viewPage_t   now;
    static viewItem_t   of;

    if ( !view ) {
        return NULL;
    }
    memset( &now, 0, sizeof( now ) );
    memset( &of, 0, sizeof( of ) );
    view->Read( &now );
    if ( now.row >= 0 ) {
        view->ReadItem( now.row, &of );
    }
    return of.name;
}

void LowerPort_Forget( void )
{
    int i;

    for ( i = 0; i < MOST_AT_ONCE; i++ ) {
        free( cells[i].dots );
    }
    free( board );
    board = NULL;
    boardSpace = boardKey = 0;
    memset( cells, 0, sizeof( cells ) );
    memset( &layout, 0, sizeof( layout ) );
    lastWhich = 0;
}
