// lowerpage.h -- the pages of the second screen (lowermap.c, lowerbattle.c) and what they share (lower.c)
#ifndef LOWERPAGE_H
#define LOWERPAGE_H

#include "mapdraw.h"
#include "seen.h"
#include "../include/lower.h"

#define LOWER_BACK      0x101018                // where there is nothing

// The picture that a page draws on: w x h dots of the screen, all of it that is below the bar, by of them for one of the console's.
typedef struct {
    unsigned    *dots;                          // 0xRRGGBB
    int         w, h, by;
} lowerSheet_t;

// A part of a picture, the last dots not included.
typedef struct {
    int x0, y0, x1, y1;
} lowerPart_t;

#define LOWER_MOVERS    40

// What one of the pictures that go to the screen has, so that only what is other has to be drawn on it.
typedef struct {
    unsigned    number;                         // of what the page has made; 0: it is to be drawn anew
    int         left, top;                      // which part of the page's map
    int         down;                           // the row where that begins
    int         count;
    lowerPart_t spots[LOWER_MOVERS];            // of the map's place: where somebody stands on it
} lowerHas_t;

// What a finger can be on (lowertouch.c); number: of the icon, the line, the place of a target, the tool as Lower_Do has it, or the button of the pad.
typedef enum {
    ON_NOTHING, ON_ICON, ON_LINE, ON_CARD, ON_BACK, ON_YES,
    ON_SPEED, ON_ENCOUNTERS, ON_STATES, ON_SAVE, ON_LOAD,      // of the bar (lowerbar.c)
    ON_PREVIOUS, ON_NEXT, ON_TRADE, ON_ORDER, ON_LAST, ON_TOOL,
    ON_ANSWER, ON_ADD, ON_LETTER,                          // to what the game asks elsewhere (lowerask.c): an answer, and to how many, as DEED_ADD has it
    ON_MENU, ON_PARTY,                          // on the map: they open the main menu, and the tools
    ON_KEY,                                     // of the pad (lowerpad.c)
    ON_ROW, ON_VALUE, ON_DEED, ON_LEAVE         // of a page of the port's own (lowerport.c): one of its things, a value of it (thing << 8 | value), what can be done with it, "Back"
} lowerOn_t;

typedef struct {
    lowerOn_t   what;
    int         number;
} lowerSpot_t;

typedef enum { STEP_MORE, STEP_DONE, STEP_GIVEN_UP } lowerStep_t;

// What a page shows is made in small steps, one in each frame of the game, so that none of them is long. Key tells whether there is something new:
// a number for all that it shows now. Stir is one for what the player does or has to see: the screen stays light as long as that changes. Begin takes
// up what Key has seen, and Step is called until it is done; it may give up when the game has gone on.
//
// Most pages draw on the picture that goes to the screen. One on which somebody moves in every frame keeps what it has made to itself: then Place finds out
// where they are now, a number for that, and Put makes the picture of it.
typedef struct {
    unsigned    (*Key)( const lowerSheet_t *to );
    unsigned    (*Stir)( void );                // after Key; NULL: the same as that
    void        (*Begin)( const lowerSheet_t *to );
    lowerStep_t (*Step)( const lowerSheet_t *to );
    unsigned    pause;                          // microseconds from one page to the next, at least
    unsigned    (*Place)( const lowerSheet_t *to );         // NULL for most
    void        (*Put)( const lowerSheet_t *to, lowerHas_t *has );
    lowerSpot_t (*At)( const lowerSheet_t *to, int x, int y );          // of what is shown now; NULL: a finger does nothing there
} lowerPage_t;

extern const lowerPage_t lowerTitlePage, lowerFieldPage, lowerBattlePage, lowerListPage, lowerMainPage, lowerAskPage, lowerPadPage, lowerPortPage;

// lower.c
lowerSpot_t Lower_At( const lowerPage_t *of, int x, int y );         // in the dots of the whole screen, of which a page has only a part
unsigned Lower_Sum( unsigned sum, const void *of, int size );       // goes on with a key
#define LOWER_SUM       2166136261u             // and begins one
void Lower_Fill( const lowerSheet_t *to, int x, int y, int w, int h, unsigned colour );
void Lower_Edge( const lowerSheet_t *to, int x, int y, int w, int h, int line, unsigned colour );    // line dots wide, inside the rectangle
void Lower_Write( const lowerSheet_t *to, int x, int y, int letters, const char *text );
void Lower_WriteHp( const lowerSheet_t *to, int right, int y, int hp, int most );       // "123/456", its end at right
void Lower_Bar( const lowerSheet_t *to, int x, int y, int w, int h, float part );      // of somebody's HP, in the colours of those above
void Lower_Sprite( const lowerSheet_t *to, int x, int y, int by, const lowerSprite_t *sprite );      // by: dots of the screen for one of it
void Lower_Dim( const lowerSheet_t *to, int x, int y, int w, int h );
void Lower_Shade( const lowerSheet_t *to, int x, int y, int w, int h );         // less than that: 5/8 of the light
void Lower_States( const lowerSheet_t *to, int x, int y, int states, int most );         // the game's symbols for poison and the like

void Lower_WriteLines( const lowerSheet_t *to, int x, int y, int w, int h, const char *text );       // in one or two lines, in the middle of a height; w and h the console's dots
typedef enum { ARROW_UP, ARROW_DOWN, ARROW_LEFT, ARROW_RIGHT } lowerArrow_t;
void Lower_Arrow( const lowerSheet_t *to, int x, int y, int size, lowerArrow_t way );       // around that place

// lowerparts.c
void Parts_Forget( void );
// lowermap.c
void LowerMap_EndFrame( void );                 // of the game: what it had for the map is not to be read any more
void LowerMap_Forget( void );
// lowerbattle.c
void LowerBattle_Forget( void );
int  LowerBattle_IsBetween( void );             // it asks with a ring of icons, and that is not there yet
int  LowerBattle_HasMenu( void );                // the menu of a battle is there
void LowerBattle_Take( void );                  // of the list that has just been drawn
// lowerparty.c. The sizes are the console's dots, all others the screen's
#define CARD_W          101
#define CARD_GAP        2
#define MEMBER_H        61
int  LowerParty_Left( const lowerSheet_t *to, int i, int count );   // of card i of so many beside each other
int  LowerParty_Top( const lowerSheet_t *to );
void LowerParty_Draw( const lowerSheet_t *to, const lowerMember_t *of, const hpTold_t *told, int x, int y );     // told: in a battle; else NULL
void LowerParty_DrawForce( const lowerSheet_t *to, const lowerMember_t *who, int x, int y );
// lowerlist.c
int  LowerList_IsShown( void );                 // a window of the battle's menu asks that has a page of its own
void LowerList_Forget( void );
void LowerList_Return( void );                  // it is the page again, after another one
void LowerList_Drag( int by );                  // a finger draws the list so many dots down
void LowerList_LetGo( float speed );            // and has let go: so many dots in a vertical blank
int  LowerList_Stop( void );                    // 1: it was still going on by itself
unsigned LowerList_Sum( int number );           // another one when something else stands in that place
void LowerList_TapTrade( void );                // "Trade" has been tapped; the line of help says why when it is dark

// A list that a finger moves, and that runs on a little when it is let go (lowerlist.c)
typedef struct {
    int     offset;                             // how far it has been moved up, in the screen's dots
    float   speed, rest;                        // of one that runs on, and what is left of a dot
    int     ranAt;                              // vertical blank
} lowerRun_t;

void LowerRun_LetGo( lowerRun_t *run, float with );
int  LowerRun_Stop( lowerRun_t *run );          // 1: it was still going
void LowerRun_On( lowerRun_t *run );            // until now

// lowerport.c. Which page that is: port/include/menuview.h
const struct menuView_s *LowerPort_View( void );    // NULL: none is to be here
void LowerPort_Forget( void );
int LowerPort_Chosen( void );                   // the chosen thing's number, for tests
void LowerPort_Drag( int by );
void LowerPort_LetGo( float speed );
int  LowerPort_Stop( void );
unsigned LowerPort_Sum( lowerSpot_t on );
void LowerPort_Tap( lowerSpot_t on );
void LowerPort_Hold( lowerSpot_t on );          // whoever stays on it

#endif
