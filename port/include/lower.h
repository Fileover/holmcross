// lower.h -- what a second screen tells of the game (port/game/lower.c reads it, port/sys/lower.c draws it). Plain numbers only: port/sys/
// does not see the game's headers.
#ifndef PORT_LOWER_H
#define PORT_LOWER_H

#include "enemies.h"

#define LOWER_NAME     24
#define LOWER_MONSTERS ( FIGHTERS_MOST - PARTY_MOST )

typedef enum {
    LOWER_FIELD,                               // the party is on a map: it walks about, talks, or a scene runs
    LOWER_MENU,                                // a menu, a shop or another of the game's screens lies over it
    LOWER_BATTLE
} lowerScene_t;

typedef struct {
    char    name[LOWER_NAME];
    int     who;                                // 0 Rudy, 1 Jack, 2 Cecilia; in a battle the number of the figure as well
    int     look;                               // of the save screen's faces
    int     hp, maxHp, mp, maxMp;
    int     states;                             // the nine of the game's small symbols, from bit 8 down; the last only in a battle
    int     force, forceLevel;                  // 0 to 100, and 0 to 4; only in a battle
    int     isChoosing;                         // the menu of a battle asks for this one's command
    int     isPointedAt;
    int     place;                              // in the game's list, which the cursor goes through; on a map the first one leads
    int     level;
    char    plan[LOWER_NAME];                   // of Auto Battle; none while there are states, as the game has it
} lowerMember_t;

typedef struct {
    char    name[LOWER_NAME];
    int     figure;                             // its number for Enemies_Read
    int     isPointedAt;
    int     place;                              // the same
    int     group;                              // those of one group stand beside each other
} lowerMonster_t;

typedef enum {
    AIM_NONE,
    AIM_ONE, AIM_GROUP, AIM_ENEMIES,            // of the monsters
    AIM_ALLY, AIM_PARTY
} lowerAim_t;

lowerScene_t Lower_Scene( void );
void Lower_PutMember( lowerMember_t *to, int who );            // what the party's records have of one
int  Lower_ReadParty( lowerMember_t to[PARTY_MOST] );         // from left to right as they stand in a battle, or would by the formation; how many
int  Lower_ReadRow( int to[PARTY_MOST] );                      // the same, only their places
int  Lower_Row( const int who[PARTY_MOST], int count, int to[PARTY_MOST] );         // the same of any of the three: which of them is where
int  Lower_Beside( int place, int by );                        // who stands to the left (-1) or to the right (1) of the one with that place; -1: nobody
int  Lower_IsRowTurned( void );                                // the next one of the game's list stands to the left
int  Lower_ReadMonsters( lowerMonster_t to[LOWER_MONSTERS] );        // those that are left, as they stand from left to right while the player chooses; how many
lowerAim_t Lower_ReadAim( char text[LOWER_NAME * 2] );         // whom what has been chosen is for, while the game asks: isPointedAt of each of them; and in words
// The rectangle around the ring of commands and the windows that open from it, as they are when they have opened, in the console's dots from the corner
// of its picture; 0 when none is there. The windows of the monsters, the party and whoever chooses are not among them: the second screen has its own.
// help: the line that explains, x1 = 0 when there is none.
int  Lower_ReadMenu( cover_t *around, cover_t *help );
int  Lower_IsMenus( const unsigned long *word );       // whether a primitive of the game's list belongs to those
int  Lower_IsBattles( const unsigned long *word );     // the same with the three others and the party's names and HP
int  Lower_IsTaken( const unsigned long *word );       // whether it is not to be above (lowerTakes)

/* ===== A finger in the menu of a battle and in the main menu (port/game/lowermenu.c) ===== */

typedef enum { MENU_OF_NONE, MENU_OF_BATTLE, MENU_OF_FIELD, MENU_OF_PARTY } lowerMenu_t;      // the last is the game's party menu: who leads, and everybody's tools

lowerMenu_t LowerMenu_Now( void );              // which one is open, if it is there alone (lowerTakes)
int  LowerMenu_Begin( lowerMenu_t of, int pad );                        // before that one's turn in a frame of the game: the buttons for it
int  LowerMenu_End( int pad );                                          // and after it

typedef enum {
    ASKS_NOTHING,
    ASKS_ICON,                                  // of the ring, or of the main menu
    ASKS_LINE,                                  // of a window; it may have none to choose, only something to read
    ASKS_MONSTER,                               // a target
    ASKS_MEMBER,                                // a target too, or whose equipment it is to be
    ASKS_TOOL                                   // of somebody: the game's party menu, which also makes one of them the leader
} lowerAsks_t;

typedef struct {
    lowerAsks_t what;
    int         which;                          // another number for each ring, window and member whose turn it is: a finger that has begun with one means no other
    int         canGoBack;
    int         isAll;                          // the targets are chosen together
    int         canTrade, isTrading;            // two of the list can change places (2: but not in the order in which it is shown); and the next one that is tapped is to
    int         canSwitch;                      // the same window for the next member; 2: but not while one is held to change places
} lowerAsked_t;

typedef enum {
    DEED_POINT,                                 // the icon, as when its direction is held; for this frame of the game
    DEED_EXPLAIN,                               // the same, and the button for its help
    DEED_CHOOSE,                                // the cursor goes to that line
    DEED_CONFIRM,                               // ring: that icon. Else what the cursor is on
    DEED_TAKE,                                  // choose, and confirm in the next frame; only choose, when that would be a command at once (isLast) and the cursor
                                                // has not been put there before
    DEED_BACK,
    DEED_PREVIOUS,                              // member
    DEED_NEXT,
    DEED_TRADE,                                 // the next two lines that are taken change places; or not after all
    DEED_ORDER,                                 // the list goes to its next order (listorder.c)
    DEED_LAST,                                  // take what this member has used last; number 1: only the cursor goes there
    DEED_TOOL,                                  // number: the member * LOWER_TOOLS and the tool, or behind the tools: the one they have. That one is to lead
    DEED_TRY,                                   // the same, but nobody is to lead: one reads what the tool is for
    DEED_ADD,                                   // to how many it is to be: number 0 to 3, ten less, one less, one more, ten more. In a name: the last letter away, one place back, one on
    DEED_TYPE,                                  // a letter of a name; from LOWER_KEYS on: the next one goes to that place of it
    DEED_MENU,                                  // on a map: the main menu, whichever button opens it,
    DEED_PARTY                                  // and the party menu with the tools
} lowerDeed_t;

void LowerMenu_Read( lowerAsked_t *to );
int  LowerMenu_Ring( void );                                            // in a battle: which ring of icons asks, and whose; 0: none does
int  LowerMenu_IsBetween( void );                                         // it goes from one question to the next, and nobody can read yet what that is
int  LowerMenu_At( int x, int y );                                      // the icon there, in the console's dots from the corner of its picture; -1: none
void LowerMenu_Do( lowerDeed_t deed, int number, int which );           // in the game's next frame, if it still asks which

/* ===== What a window of it has to choose from (port/game/lowerlist.c) ===== */

typedef enum {
    LIST_NONE, LIST_ITEMS, LIST_SKILLS, LIST_FORCES, LIST_EQUIP, LIST_GEAR, LIST_PLANS, LIST_ORDER,
    LIST_WAYS,                                  // the field's two ways with the items: use and trade, or arrange
    LIST_OPTIONS,                               // the game's Options, with the port's lines in it
    LIST_CHOICES,                               // one of its pages
    LIST_PLACES,                                // the places for the spell Teleport
    LIST_BUY, LIST_SELL,                        // of a shop,
    LIST_UPGRADE,                               // the smith: which ARM,
    LIST_KNOWN                                  // and the Magic Guild: which spell
} lowerListKind_t;

// One of the game's small pictures: a piece of a sheet of 16 colours. page: where that begins in video memory, across. w 0: none
typedef struct {
    short       page, u, v, w, h;
    short       coloursX, coloursY;
} lowerSprite_t;

#define LOWER_PARTS     3
#define LOWER_HELP      48

typedef struct {
    int             isThere;                    // else the place is empty, and the cursor goes over it all the same
    int             isGrey;                     // the game would refuse it
    int             isLast;                     // with it the command is given, and nothing is asked any more
    lowerSprite_t   label, icon;
    int             look;                       // a face; -1: none
    char            name[LOWER_HELP];
    struct {
        lowerSprite_t   label;
        char            text[12];
    } parts[LOWER_PARTS];                       // beside the name: how many, what it costs
} lowerOption_t;

typedef struct {
    lowerListKind_t kind;
    int             which;                      // another number for each window and each member it is about
    int             count, cols;                // the places, and how many beside each other
    int             used;                       // until the last one that is not empty
    int             chosen, held;               // where the cursor is, and what has been chosen before in the same window; -1: nothing
    int             top;                        // the first that the game's own window shows
    int             isLast;                     // of the one with the cursor
    lowerMember_t   who;                        // whose turn it is, or whom it is about
    char            title[LOWER_HELP];          // instead of that, when it is about all of them
    char            beside[LOWER_NAME];         // that title: the money, where something is bought or sold
    char            help[LOWER_HELP];           // of the one with the cursor
    char            order[16];                  // in which it is; empty: this list has only one
    int             hasLast, lastRow, isOnLast; // it has a place for what was used last; the row of that, -1: nothing yet; and the cursor has come to it there
    lowerOption_t   last;
} lowerList_t;

#define LOWER_NOTES     10

// Beside the list: what the slot has now and the values with it and with the one under the cursor; or the new order so far.
typedef struct {
    int             count;
    struct {
        lowerSprite_t   label;
        char            text[LOWER_NAME], next[8];      // next: with the one under the cursor, when that is another value
        int             isBetter, look;
        char            more[LOWER_NAME];       // LIST_BUY: whether that one can wear it
        int             isGrey;
    } notes[LOWER_NOTES];
} lowerNotes_t;

lowerListKind_t LowerList_Kind( void );
void LowerList_Read( lowerList_t *to );
void LowerList_ReadOption( int number, lowerOption_t *to );
void LowerList_ReadNotes( lowerNotes_t *to );
void LowerList_CopyHelp( char to[LOWER_HELP], const char *text );       // a line of the game's help as plain letters
void LowerList_PutEquipped( int who, int slot, lowerOption_t *to );
void LowerList_PutStats( lowerNotes_t *to, int from );          // from that note on: the nine values that the game's window has just counted
int  LowerList_IsLast( int slot );              // these two: a place in the game's own list
int  LowerList_IsToTake( int slot );            // else it is only there to be read about
int  LowerMenu_IsOnLast( void );                // the cursor is on what was used last, and came there by the button for that

int  Option_ReadLine( int line, lowerSprite_t *icon, const char **name, const char **help, int *isGrey );    // of the game's Options with the port's in it (option.c)

/* ===== The rest of the main menu (port/game/lowermain.c) ===== */

typedef enum {
    MAIN_NONE,                                  // it is not open, or is above
    MAIN_WAITS,                                 // between two windows: what was there stays
    MAIN_ICONS,
    MAIN_MEMBER,                                // whose skills, equipment, ...
    MAIN_TARGET,                                // who gets the item or the spell
    MAIN_STATUS,
    MAIN_TOOLS,                                 // the party menu
    MAIN_LIST,                                  // a window of lowerlist.c's
    MAIN_ABOVE                                  // one that needs the picture above, and stays there
} lowerMainKind_t;

#define LOWER_ICONS     9                       // three below each other, then the next three
#define LOWER_PIECES    5
#define LOWER_TOOLS     5                       // four, and the one that they have

typedef struct {
    int             side;                       // of the picture: 16, or 12
    struct {
        lowerSprite_t   sprite;
        int             x, y;
    } pieces[LOWER_PIECES];                     // from the back to the front
    char            name[LOWER_NAME];
} lowerIcon_t;

typedef struct {
    lowerMainKind_t kind;
    int             isAll;                      // for all of them
    int             count;
    lowerMember_t   party[PARTY_MOST];          // isChoosing: whose item or spell it is
    lowerIcon_t     icons[LOWER_ICONS];
    int             chosen;                     // the icon
    char            title[LOWER_HELP];          // what is to be chosen for whom
    char            help[LOWER_HELP];
    lowerSprite_t   gift;                       // of the item or the spell, and what it does
    char            about[LOWER_HELP];
    char            place[LOWER_NAME], time[8], gella[12];
    lowerSprite_t   tool;                       // the leader's
    lowerNotes_t    notes;                      // of a target: what the item can raise
} lowerMain_t;

typedef struct {
    lowerMember_t   who;
    char            job[LOWER_NAME];
    lowerOption_t   equip[5];
    lowerNotes_t    stats;
    char            exp[12], next[12];
    lowerSprite_t   tool;
    char            toolName[LOWER_NAME];
} lowerStatus_t;

typedef struct {
    int             count, chosen;
    char            help[LOWER_HELP];
    struct {
        int             member;                 // of the game's windows, for Lower_Do
        lowerMember_t   who;
        int             isThere;                // in the party, else elsewhere: then where
        int             isRefused;              // to lead
        int             isLeader;
        int             tools, chosen;
        lowerSprite_t   sprites[LOWER_TOOLS - 1];
        char            text[LOWER_NAME];       // the tool's name, or the place
    } rows[PARTY_MOST];
} lowerTools_t;

int  LowerMain_ToolsBeside( int member, int by );       // whose window is above (-1) or below (1) that one's; -1: nobody's
int  LowerMain_IsAbove( int window );           // of mainMenuWindows: it needs the picture
lowerMainKind_t LowerMain_Kind( void );
const char *MainMenu_ReadOwn( int place, lowerIcon_t *to );      // one of the port's own icons, and its help; NULL: it is one of the game's (port/game/mainmenu.c)
// The name of a place on the map of the world, which stays above: where it is on the game's picture, 0: there is none. Its letters are in video memory, 4 bits for a dot.
#define PLACE_NAME_X    320
#define PLACE_NAME_Y    500
#define PLACE_NAME_H    12
int  LowerMain_ReadPlaceName( int *x, int *y, int *w );
void LowerMain_Read( lowerMain_t *to );
void LowerMain_ReadStatus( lowerStatus_t *to );
void LowerMain_ReadTools( lowerTools_t *to );

/* ===== What else the game asks (port/game/lowerask.c): in the shops, and in the middle of a talk ===== */

typedef enum {
    ASK_NONE,                                   // nothing, or it is above
    ASK_LIST,                                   // a list, which lowerlist.c's page shows
    ASK_COUNT,                                  // how many of something
    ASK_CHOICES,                                // one of up to four answers
    ASK_CRESTS,                                 // the Magic Guild: which two crests make the spell
    ASK_NAME,                                   // the letters of a name
    ASK_SAVES                                   // which save
} lowerAskKind_t;

#define LOWER_TEXT      200
#define LOWER_ANSWERS   4
#define LOWER_CRESTS    4
#define LOWER_STATS     8
#define LOWER_SAVES     15                      // on a card
#define LOWER_KEYS      90                      // of ASK_NAME: the letters,
#define LOWER_KEY_COLS  15                      // so many in a row,
#define LOWER_KEY_LEFT  3                       // and the columns of the buttons below them, in the row after the last one

typedef struct {
    char            name[LOWER_NAME];
    int             look;
    int             canWear, wears;
    short           now[LOWER_STATS], next[LOWER_STATS];        // its values without and with the thing
} lowerWearer_t;

typedef struct {
    int             state;                      // 1: a save; 0: free; less: something else, or it cannot be read
    int             isGrey;                     // the game would refuse it
    char            name[LOWER_NAME], place[LOWER_HELP];        // place, when it is no save: how a European disc calls that
    int             hours, minutes;
    int             looks[PARTY_MOST], levels[PARTY_MOST];      // -1: nobody
} lowerSave_t;

typedef struct {
    lowerAskKind_t  kind;
    int             which;                      // another number for each question
    int             isReady;                    // else it is not asked yet, or not any more: the game is still talking
    int             canGoBack, canGoOn;         // on: the game waits for a button before it goes on talking
    char            title[LOWER_HELP];
    char            text[LOWER_TEXT];           // what the game says
    char            beside[LOWER_NAME];         // the title: the money, when the game shows it there
    int             count, chosen;              // the answers
    int             isAcross;                   // they stand beside each other
    lowerOption_t   answers[LOWER_ANSWERS];
    lowerOption_t   thing;                      // what it is about
    // ASK_COUNT
    int             amount, sum, have;
    int             isSelling, isGear, members;
    lowerSprite_t   slot, stats[LOWER_STATS];
    lowerWearer_t   wearers[PARTY_MOST];
    // ASK_CRESTS
    int             row, col;
    lowerSprite_t   crests[LOWER_CRESTS];
    char            crestNames[LOWER_CRESTS][8];
    int             isKnown[LOWER_CRESTS][LOWER_CRESTS];
    // ASK_NAME, with row and col for the cursor; `answers` has nothing
    char            keys[LOWER_KEYS + 1], typed[LOWER_NAME];
    int             most, at, look;             // how long the name can be, where the next letter goes, and whose it is; -1: nobody's
    // ASK_SAVES, and with hasSave the questions about the one that is chosen
    int             hasSave, number;
    lowerSave_t     save;
    int             card, hasCard[2];           // DEED_TAKE from LOWER_SAVES on: the other card
    lowerSave_t     saves[LOWER_SAVES];
} lowerAsk_t;

lowerAskKind_t LowerAsk_Kind( void );
int  LowerAsk_IsBlack( void );                  // above is nothing of the field: a name or the saves
int  LowerAsk_IsBetween( void );                // it asks nothing, but somebody is still talking: perhaps the next question comes at once
void LowerAsk_Read( lowerAsk_t *to );

// Whoever asks, one of the menus (LowerMenu_Read, LowerMenu_Do) or the game elsewhere: for the pages and a finger.
void Lower_ReadAsked( lowerAsked_t *to );
void Lower_Do( lowerDeed_t deed, int number, int which );

// port/sys/lower.c, for port/psyq/ and port/game/
enum { TAKES_BATTLE = 1, TAKES_MENU = 2 };       // the menu of a battle, with the party's names and HP; the main menu
extern int  lowerTakes;                         // which of them are on the second screen alone, for now
void Lower_TakeList( void );                    // the game's list has just been drawn, and it is still known what belongs to which window
int  Lower_WantsList( void );                   // whether that is to be known of the next one

#endif
