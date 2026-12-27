// lowerparts.c -- a page of the second screen that is a list of parts: that of the main menu (lowermain.c) and that of what the game asks (lowerask.c)
//
// The parts are drawn on a board that is kept, and only those that have changed, a few in each frame. What the cursor points at, the pressed one and the buttons come on it when it
// is copied to the picture. Only one page is ever there, so there is one board; whose parts are on it is told by a number (base).
#include <stdlib.h>
#include <string.h>
#include "port.h"
#include "lowerparts.h"
#include "setmenu.h"

#define PARTS           120                     // a name has ninety letters
#define BUTTONS         4
#define PRESSED         0xF8F8F8
#define STEP_AT_MOST    1500                    // microseconds: then the next part waits for the next frame

typedef struct {
    unsigned        base;
    int             count, buttonCount;
    pagePart_t      parts[PARTS];
    lowerButton_t   buttons[BUTTONS];
    unsigned        places;                     // a number for where they are
} layout_t;

static layout_t         making, layout;         // of the picture that is made, and of the one that is shown

static unsigned         *board;                 // w x h of the screen
static int              boardW, boardH;
static unsigned         boardPlaces, drawn[PARTS];      // the numbers of what is on it

/* ===== What it is made of ===== */

void Parts_Clear( unsigned base )
{
    making.base = base;
    making.count = making.buttonCount = 0;
    making.places = LOWER_SUM;
}

pagePart_t *Parts_Add( partDraw_t *draw, int number, int x, int y, int w, int h, const void *of, int size )
{
    const pagePart_t    none = { 0 };
    int                 place[] = { x, y, w, h };
    pagePart_t          *part = &making.parts[making.count < PARTS ? making.count++ : PARTS - 1];

    *part = none;
    part->draw = draw;
    part->number = number;
    part->x = x;
    part->y = y;
    part->w = w;
    part->h = h;
    part->key = Lower_Sum( Lower_Sum( LOWER_SUM, &making.base, sizeof( making.base ) ), of, size );
    making.places = Lower_Sum( making.places, place, sizeof( place ) );
    return part;
}

pagePart_t *Parts_Mean( pagePart_t *part, lowerOn_t what, int number )
{
    part->on.what = what;
    part->on.number = number;
    return part;
}

void Parts_AddButton( const lowerSheet_t *to, lowerOn_t what, int x, int y, int w, int h, const char *name )
{
    int             by = to->by;
    lowerButton_t   button = { what, x * by, y * by, w * by, h * by, name, 0 };

    if ( making.buttonCount < BUTTONS ) {
        making.buttons[making.buttonCount++] = button;
    }
}

unsigned Parts_Key( void )
{
    unsigned    sum = LowerTouch_Key();
    int         i;

    for ( i = 0; i < making.count; i++ ) {
        sum = Lower_Sum( Lower_Sum( sum, &making.parts[i].key, sizeof( unsigned ) ), &making.parts[i].edge, 2 * sizeof( unsigned ) );
    }
    return Lower_Sum( Lower_Sum( sum, &making.places, sizeof( unsigned ) ), &making.buttonCount, sizeof( int ) );
}

/* ===== What is drawn ===== */

void Parts_WriteRight( const lowerSheet_t *to, int right, int y, int letters, const char *text )
{
    int length = strlen( text );

    while ( length > 0 && text[length - 1] == ' ' ) {
        length--;
    }
    Lower_Write( to, right - length * MENU_LETTER_STEP * to->by, y, letters, text );
}

void Parts_Window( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    SetMenu_WriteWindow( to->dots, to->w, to->h, x, y, to->by, part->w, part->h );
}

/* ===== The page ===== */

void Parts_Begin( const lowerSheet_t *to )
{
    if ( boardW != to->w || boardH != to->h || !board ) {
        free( board );
        board = malloc( to->w * to->h * sizeof( *board ) );
        boardW = to->w;
        boardH = to->h;
        boardPlaces = 0;
    }
}

static void CopyShare( const void *on, int who, int row, int end )
{
    const lowerSheet_t *to = on;

    (void)who;
    memcpy( &to->dots[row * to->w], &board[row * to->w], ( end - row ) * to->w * sizeof( *board ) );
}

static void Join( const lowerSheet_t *to )
{
    lowerSpot_t pressed = LowerTouch_Pressed();
    int         by = to->by, i;

    layout = making;
    Rows_Do( CopyShare, to, to->h, 64 );
    for ( i = 0; i < layout.count; i++ ) {
        const pagePart_t *part = &layout.parts[i];

        if ( part->edge ) {
            Lower_Edge( to, part->x * by, part->y * by, part->w * by, part->h * by, 2 * by, part->edge );
        }
        if ( part->inner ) {
            Lower_Edge( to, ( part->x + 2 ) * by, ( part->y + 2 ) * by, ( part->w - 4 ) * by, ( part->h - 4 ) * by, 2 * by, part->inner );
        }
        if ( part->on.what && part->on.what == pressed.what && part->on.number == pressed.number ) {
            Lower_Edge( to, part->x * by, part->y * by, part->w * by, part->h * by, by, PRESSED );
        }
    }
    for ( i = 0; i < layout.buttonCount; i++ ) {
        LowerTouch_DrawButton( to, &layout.buttons[i] );
    }
}

lowerStep_t Parts_Step( const lowerSheet_t *to )
{
    lowerSheet_t    on = { board, to->w, to->h, to->by };
    unsigned        began = Clock_Microseconds();
    int             by = to->by, i;

    if ( !board ) {
        return STEP_GIVEN_UP;
    }
    if ( boardPlaces != making.places ) {
        Lower_Fill( &on, 0, 0, to->w, to->h, LOWER_BACK );
        memset( drawn, 0, sizeof( drawn ) );
        boardPlaces = making.places;
        return STEP_MORE;
    }
    for ( i = 0; i < making.count; i++ ) {
        const pagePart_t *part = &making.parts[i];

        if ( drawn[i] == part->key ) {
            continue;
        }
        if ( Clock_Microseconds() - began > STEP_AT_MOST ) {
            return STEP_MORE;
        }
        part->draw( &on, part, part->x * by, part->y * by );
        if ( part->isDim ) {
            Lower_Dim( &on, part->x * by, part->y * by, part->w * by, part->h * by );
        }
        drawn[i] = part->key;
    }
    Join( to );
    return STEP_DONE;
}

lowerSpot_t Parts_At( const lowerSheet_t *to, int x, int y )
{
    lowerSpot_t on = { ON_NOTHING, 0 };
    int         by = to->by, i;

    for ( i = 0; i < layout.buttonCount; i++ ) {
        const lowerButton_t *b = &layout.buttons[i];

        if ( x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h ) {
            on.what = b->what;
            return on;
        }
    }
    for ( i = 0; i < layout.count; i++ ) {
        const pagePart_t *p = &layout.parts[i];

        if ( p->on.what && x >= p->x * by && x < ( p->x + p->w ) * by && y >= p->y * by && y < ( p->y + p->h ) * by ) {
            return p->on;
        }
    }
    return on;
}

unsigned Parts_Shown( void )
{
    return layout.base;
}

void Parts_Forget( void )
{
    free( board );
    board = NULL;
    memset( &layout, 0, sizeof( layout ) );
}
