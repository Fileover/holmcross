// lowertouch.c -- a finger on the second screen: the menu of a battle, the main menu, and a few buttons
//
// A finger does what the game's own menus can do, through the game's own cursor (port/game/lowermenu.c):
//   an icon of the ring     a tap is the direction and the button that says yes. Whoever stays on it reads what it is for, and then letting go does nothing
//   a line of a list        they are buttons of their own, 8 to 10 mm high on the AYN Thor (lowerlist.c). A tap takes one. When the game would ask nothing more after that,
//                           not whom it is for either, the first tap only puts the cursor there, and a second one on it, or on "OK", says yes. Whoever stays on
//                           it puts the cursor there and reads what it is for. Up and down goes through a longer list, which runs on a little when it is let go
//   a card                  while the game asks for a target: a tap takes it. "All enemies" and "The whole party" when it is for all of them
//   "Back"                  the button that says no
//   "Trade"                 the next two lines that are tapped change places
//   "Order"                 the list goes to its next order
//   "Last used"             the same as a tap on that line in the list
//   the arrows              the same window for the next member
//   a tool                  whoever has it takes it into their hand and leads. Whoever stays on it reads what it is for, and then nobody leads who did not before
//   the card beside them    that one leads, with the tool they have
//   an answer               to a question of the game (lowerask.c): a tap takes it. Whoever stays on it puts the cursor there. Of two crests the first tap tells what they do
//   "-10" to "+10"          how many. Whoever stays on it goes on
//   a letter                of a name: it is typed when the finger is lifted, however long it was there
//   the pad                 while a page is open above that has no other below (lowerpad.c): each of its buttons is that of the controller for as long as a finger is on it
//   a page of the port's own    a tap on a thing does what a press does there; on a value, takes that; on a save state, puts the cursor there (lowerport.c)
//   "Menu", "Tools"         on the map: they open the main menu and the game's menu with the tools
// The bar at the top, with the speed and the save states, has its own rules (lowerbar.c). Where the mode of the speed is "Hold", a finger on "Speed" is a hand on a
// button: it counts from the moment it comes down until it is lifted, wherever it slides, and another one can use the rest of the screen meanwhile.
//
// What must not press anything: a finger that lies at the rim, where the hand holds the device (but no hand is above the bar); one that stays longer than a tap; one that has slid away; a second one;
// one that was there before the window it is on; and one that wakes the screen from black. Everything counts when the finger is lifted.
//
// The fingers come from the window's thread (window.c), on Android from the app's (Second.java), and go through a short list to the game's.
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "port.h"
#include "../include/controller.h"
#include "../include/option.h"
#include "../include/portwords.h"
#include "lowerbar.h"
#include "lowertouch.h"
#include "setmenu.h"
#ifdef __wasm__
#include "../wasm/inside/host.h"
#endif

#define TAP_AT_MOST     30                      // vertical blanks
#define RIM             20                      // of the screen's 1240 dots: 1 mm and a half
#define SLIP            7                       // of the console's dots, that a finger may move in a tap
#define RESTED          6                       // vertical blanks without a move: then a list does not run on
#define AGAIN           6                       // vertical blanks from one to the next, then
#define OLD             ( 400 * 1000u )         // microseconds: the game stood still meanwhile
#define CHOSEN          0xFFE070

/* ===== The list ===== */

#define EVENTS          64

typedef struct {
    lowerFinger_t   what;
    int             id, x, y;
    unsigned        at;
} event_t;

static pthread_mutex_t  lock = PTHREAD_MUTEX_INITIALIZER;
static event_t          events[EVENTS];
static unsigned         given, taken;

void Lower_Finger( lowerFinger_t what, int id, int x, int y )
{
    const event_t e = { what, id, x, y, Clock_Microseconds() };

    Record_Finger( what == LOWER_DOWN || what == LOWER_MOVE, x, y );
    pthread_mutex_lock( &lock );
    if ( given - taken < EVENTS ) {
        events[given++ % EVENTS] = e;
    } else if ( what != LOWER_MOVE ) {
        events[( given - 1 ) % EVENTS] = e;     // nobody has looked for long
    }
    pthread_mutex_unlock( &lock );
}

static int Next( event_t *to )
{
    int is;

    pthread_mutex_lock( &lock );
    is = given != taken;
    if ( is ) {
        *to = events[taken++ % EVENTS];
    }
    pthread_mutex_unlock( &lock );
    return is;
}

/* ===== The finger ===== */

static struct {
    int             isDown, id;
    int             isDead;                     // it does nothing any more
    int             isScrolling;
    int             hasStopped;                 // a list that was still running: it does only that
    int             hasExplained;
    int             addedAt;                    // vertical blank: whoever stays on "+1" goes on adding
    float           speed;                      // of the list under it, in dots of the screen in a vertical blank
    int             movedAt;
    int             x, y, beganX, beganY;
    int             beganAt;                    // vertical blank
    lowerSpot_t     on;                         // what it went down on
    int             which;                      // of the menu's question then
    unsigned        line;                       // what stood in the line then
} finger;

static struct {
    int             isDown, id;
} speedFinger;                                  // the one that holds "Speed"

static unsigned pressedKeys;                     // of the pad, since somebody last asked: a short tap is not lost

static int IsMenus( lowerOn_t what )
{
    return ( what >= ON_ICON && what <= ON_YES ) || ( what >= ON_PREVIOUS && what <= ON_LETTER );
}

static int IsPorts( lowerOn_t what )
{
    return what >= ON_ROW && what <= ON_LEAVE;
}

// Of a list, which a finger moves.
static int IsLine( lowerOn_t what )
{
    return what == ON_LINE || what == ON_ROW || what == ON_VALUE;
}

// A finger that is on "Speed" when a battle begins or ends goes on in the way of the other mode if that is "Hold". Otherwise it never becomes a tap again.
static void HoldSpeed( void )
{
    if ( finger.isDown && !finger.isDead && finger.on.what == ON_SPEED && Speed_IsHold() ) {
        speedFinger.isDown = 1;
        speedFinger.id = finger.id;
        finger.isDown = 0;
    }
}

unsigned Lower_SpeedKey( void )
{
    return speedFinger.isDown && Speed_IsHold() ? BUTTON_SPEED : 0;
}

static void Down( const lowerSheet_t *to, const lowerPage_t *page, const event_t *e, int isBlack )
{
    lowerAsked_t    asked;
    int             rim = RIM * to->w / 1240, isBar;

    speedFinger.isDown &= speedFinger.id != e->id;
    if ( finger.isDown ) {
        return;                                 // one at a time
    }
    memset( &finger, 0, sizeof( finger ) );
    finger.isDown = 1;
    finger.id = e->id;
    finger.x = finger.beganX = e->x;
    finger.y = finger.beganY = e->y;
    finger.beganAt = Clock_HostVBlanks();
    finger.on = Lower_At( page, e->x, e->y );
    isBar = LowerBar_Has( finger.on.what );
    LowerBar_Down( finger.on.what );
    Lower_ReadAsked( &asked );
    finger.which = asked.which;
    finger.line = finger.on.what == ON_LINE ? LowerList_Sum( finger.on.number ) : IsPorts( finger.on.what ) ? LowerPort_Sum( finger.on ) : 0;
    finger.hasStopped = ( page == &lowerPortPage ? LowerPort_Stop() : LowerList_Stop() ) && IsLine( finger.on.what );
    finger.isDead = isBlack || finger.on.what == ON_NOTHING || Clock_Microseconds() - e->at > OLD || e->x < rim || ( e->y < rim && !isBar ) || e->x >= to->w - rim || e->y >= to->h - rim;
    if ( finger.on.what == ON_KEY && !finger.isDead ) {
        pressedKeys |= finger.on.number;
    }
    HoldSpeed();
}

// The list follows the finger. Its speed is a mean of the last few moves, for a finger that rests before it is lifted leaves the list where it is.
static void Scroll( int by )
{
    int now = Clock_HostVBlanks(), took = now - finger.movedAt;

    if ( by && finger.on.what == ON_LINE ) {
        LowerList_Drag( by );
    } else if ( by ) {
        LowerPort_Drag( by );
    }
    if ( by ) {
        finger.speed = ( finger.speed + (float)by / ( took > 0 ? took : 1 ) ) / 2;
        finger.movedAt = now;
    }
}

static void Move( const lowerSheet_t *to, const lowerPage_t *page, int fromY )
{
    int         dx = finger.x - finger.beganX, dy = finger.y - finger.beganY, slip = SLIP * to->by;
    lowerSpot_t now;

    if ( finger.isScrolling ) {
        Scroll( finger.y - fromY );
        return;
    }
    if ( finger.on.what == ON_KEY ) {           // a finger may go from one direction to the next
        now = Lower_At( page, finger.x, finger.y );
        if ( now.what == ON_KEY && now.number != finger.on.number ) {
            finger.on = now;
            pressedKeys |= now.number;
        }
        return;
    }
    if ( dx * dx + dy * dy <= slip * slip ) {
        return;
    }
    if ( IsLine( finger.on.what ) && dy * dy > dx * dx ) {
        finger.isScrolling = 1;
        finger.movedAt = Clock_HostVBlanks();
        return;
    }
    now = Lower_At( page, finger.x, finger.y );
    finger.isDead = now.what != finger.on.what || now.number != finger.on.number;
}

static void LetGo( int held )
{
    int n = finger.on.number, which = finger.which;

    if ( finger.isScrolling ) {
        ( finger.on.what == ON_LINE ? LowerList_LetGo : LowerPort_LetGo )( Clock_HostVBlanks() - finger.movedAt < RESTED ? finger.speed : 0 );
    }
    if ( finger.on.what == ON_LETTER ) {        // as on any keyboard, however long it was there
        Lower_Do( DEED_TYPE, n, which );
        return;
    }
    if ( held >= TAP_AT_MOST || finger.isScrolling || finger.hasStopped ) {
        return;
    }
    switch ( finger.on.what ) {
    case ON_ICON:
        Lower_Do( DEED_CONFIRM, n, which );
        break;
    case ON_LINE:
        if ( LowerList_Sum( n ) == finger.line ) {          // else the list has changed under it
            Lower_Do( DEED_TAKE, n, which );
        }
        break;
    case ON_CARD:
        Lower_Do( DEED_TAKE, n, which );
        break;
    case ON_YES:
        Lower_Do( DEED_CONFIRM, 0, which );
        break;
    case ON_BACK:
        Lower_Do( DEED_BACK, 0, which );
        break;
    case ON_PREVIOUS:
        Lower_Do( DEED_PREVIOUS, 0, which );
        break;
    case ON_NEXT:
        Lower_Do( DEED_NEXT, 0, which );
        break;
    case ON_TRADE:
        LowerList_TapTrade();
        Lower_Do( DEED_TRADE, 0, which );
        break;
    case ON_ORDER:
        Lower_Do( DEED_ORDER, 0, which );
        break;
    case ON_LAST:
        Lower_Do( DEED_LAST, 0, which );
        break;
    case ON_TOOL:
        Lower_Do( DEED_TOOL, n, which );
        break;
    case ON_ANSWER:
        Lower_Do( DEED_TAKE, n, which );
        break;
    case ON_ADD:
        Lower_Do( DEED_ADD, n, which );
        break;
    case ON_MENU:
        Lower_Do( DEED_MENU, 0, 0 );
        break;
    case ON_PARTY:
        Lower_Do( DEED_PARTY, 0, 0 );
        break;
    case ON_SPEED:
    case ON_ENCOUNTERS:
    case ON_STATES:
    case ON_SAVE:
    case ON_LOAD:
        LowerBar_Tap( finger.on.what );
        break;
    case ON_ROW:
    case ON_VALUE:
    case ON_DEED:
    case ON_LEAVE:
        if ( LowerPort_Sum( finger.on ) == finger.line ) {
            LowerPort_Tap( finger.on );
        }
        break;
    default:
        break;
    }
}

// While it lies there.
static void Hold( int held )
{
    if ( finger.on.what == ON_ICON ) {
        Lower_Do( held < TAP_AT_MOST ? DEED_POINT : DEED_EXPLAIN, finger.on.number, finger.which );
    } else if ( finger.on.what == ON_LINE && held >= TAP_AT_MOST && !finger.isScrolling && !finger.hasExplained ) {
        finger.hasExplained = 1;
        Lower_Do( DEED_CHOOSE, finger.on.number, finger.which );
    } else if ( finger.on.what == ON_ANSWER && held >= TAP_AT_MOST && !finger.hasExplained ) {
        finger.hasExplained = 1;
        Lower_Do( DEED_CHOOSE, finger.on.number, finger.which );
    } else if ( finger.on.what == ON_ADD && held >= TAP_AT_MOST && Clock_HostVBlanks() - finger.addedAt >= AGAIN ) {
        finger.addedAt = Clock_HostVBlanks();
        Lower_Do( DEED_ADD, finger.on.number, finger.which );
    } else if ( finger.on.what == ON_LAST && held >= TAP_AT_MOST && !finger.hasExplained ) {
        finger.hasExplained = 1;
        Lower_Do( DEED_LAST, 1, finger.which );
    } else if ( finger.on.what == ON_TOOL && held >= TAP_AT_MOST && !finger.hasExplained ) {
        finger.hasExplained = 1;
        Lower_Do( DEED_TRY, finger.on.number, finger.which );
    } else if ( IsPorts( finger.on.what ) && held >= TAP_AT_MOST && !finger.isScrolling && !finger.hasExplained ) {
        finger.hasExplained = 1;
        LowerPort_Hold( finger.on );
    }
}

int LowerTouch_Frame( const lowerSheet_t *whole, const lowerPage_t *page, int isBlack )
{
    int             isThere = finger.isDown || speedFinger.isDown, held;
    event_t         e;
    lowerAsked_t    asked;
#ifdef __wasm__
    int             what, id, x, y;

    while ( Port_OnAndroid() && Host_SecondTouch( &what, &id, &x, &y ) ) {
        Lower_Finger( what, id, x, y );
    }
#endif
    HoldSpeed();
    while ( Next( &e ) ) {
        isThere = 1;
        if ( e.what == LOWER_DOWN ) {
            Down( whole, page, &e, isBlack );
        } else if ( speedFinger.isDown && e.id == speedFinger.id ) {
            speedFinger.isDown = e.what == LOWER_MOVE;
        } else if ( finger.isDown && e.id == finger.id ) {
            int fromY = finger.y;

            finger.x = e.x;
            finger.y = e.y;
            Lower_ReadAsked( &asked );
            finger.isDead |= LowerBar_IsDark( finger.on.what ) || ( IsMenus( finger.on.what ) && asked.which != finger.which )
                             || ( IsPorts( finger.on.what ) ? page != &lowerPortPage || !LowerPort_View()
                                  : finger.on.what != ON_KEY && ( ( !Program_IsPlayed() && !LowerBar_Has( finger.on.what ) ) || setMenuOpen || controllerOpen ) );
            if ( !finger.isDead ) {
                Move( whole, page, fromY );
            }
            if ( e.what != LOWER_MOVE ) {
                finger.isDown = 0;
                if ( !finger.isDead && e.what == LOWER_UP ) {
                    LetGo( Clock_HostVBlanks() - finger.beganAt );
                    return 1;                   // what comes next is for the next frame
                }
            }
        }
    }
    finger.isDead |= ( finger.on.what == ON_KEY && page != &lowerPadPage && page != &lowerTitlePage && page != &lowerAskPage ) || ( IsPorts( finger.on.what ) && page != &lowerPortPage );       // it has gone
    held = Clock_HostVBlanks() - finger.beganAt;
    if ( finger.isDown && !finger.isDead ) {
        Hold( held );
    }
    return isThere;
}

void LowerTouch_Forget( void )
{
    memset( &finger, 0, sizeof( finger ) );
    speedFinger.isDown = 0;
    pressedKeys = 0;
}

unsigned Lower_Keys( void )
{
    unsigned keys = pressedKeys | ( finger.isDown && !finger.isDead && finger.on.what == ON_KEY ? finger.on.number : 0 );

    pressedKeys = 0;
    return keys;
}

/* ===== The buttons ===== */

int LowerTouch_IsPressed( lowerOn_t what )
{
    if ( what == ON_SPEED && Lower_SpeedKey() ) {
        return !LowerBar_IsDark( what );
    }
    return finger.isDown && !finger.isDead && finger.on.what == what && Clock_HostVBlanks() - finger.beganAt < TAP_AT_MOST;
}

lowerSpot_t LowerTouch_Pressed( void )
{
    static const lowerSpot_t    nothing;

    return finger.isDown && !finger.isDead && ( finger.on.what == ON_KEY || LowerTouch_IsPressed( finger.on.what ) ) ? finger.on : nothing;
}

int LowerTouch_PressedLine( void )
{
    return finger.isDown && !finger.isDead && !finger.isScrolling && finger.on.what == ON_LINE && Clock_HostVBlanks() - finger.beganAt < TAP_AT_MOST ? finger.on.number : -1;
}

static const char *NameOf( lowerOn_t what )
{
    switch ( what ) {
    case ON_BACK:
        return PORT_WORD( "Back" );
    case ON_YES:
        return "OK";
    case ON_TRADE:
        return PORT_WORD( "Trade" );
    case ON_MENU:
        return PORT_WORD( "Menu" );
    case ON_PARTY:
        return PORT_WORD( "Tools" );
    default:                                    // an arrow
        return "";
    }
}

unsigned LowerTouch_Key( void )
{
    lowerSpot_t on = LowerTouch_Pressed();
    int         all[] = { on.what, on.number };

    return LowerBar_Has( on.what ) ? LOWER_SUM : Lower_Sum( LOWER_SUM, all, sizeof( all ) );
}

void LowerTouch_DrawButton( const lowerSheet_t *to, const lowerButton_t *button )
{
    const char  *name = PortWord( button->name ? button->name : NameOf( button->what ) );
    int         by = to->by, y = button->y + ( button->h - MENU_LETTER_H * by ) / 2;

    SetMenu_WriteWindow( to->dots, to->w, to->h, button->x, button->y, by, button->w / by, button->h / by );
    if ( LowerTouch_IsPressed( button->what ) ) {
        Lower_Edge( to, button->x, button->y, button->w, button->h, 2 * by, CHOSEN );
    }
    if ( button->what == ON_PREVIOUS || button->what == ON_NEXT ) {
        Lower_Arrow( to, button->x + button->w / 2, button->y + button->h / 2, 6 * by, button->what == ON_NEXT ? ARROW_RIGHT : ARROW_LEFT );
        return;
    }
    Lower_Write( to, button->x + ( button->w - (int)strlen( name ) * MENU_LETTER_STEP * by ) / 2, y, LETTERS_WHITE, name );
}
