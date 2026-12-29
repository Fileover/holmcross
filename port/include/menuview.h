// menuview.h -- a page of the port's own (the settings, the save states, the achievements, the mods, the player's buttons) as a list of things
// to read, to change and to press, for whoever shows it in another way than the page itself does: the second screen (port/sys/lowerport.c).
//
// The page alone knows what there is, what it is called, what is said of it, what is dark, and what a press does; whoever shows it knows only that. So
// both are the same page at the same moment, with the same row under the cursor, and nothing is written twice.
#ifndef PORT_MENUVIEW_H
#define PORT_MENUVIEW_H

typedef enum {
    VIEW_HEADING,                               // over those after it; nobody can choose it
    VIEW_TEXT,                                  // only to be read, the same
    VIEW_TILE,                                  // a group: they stand beside each other
    VIEW_PRESS,                                 // it does something, or opens a page
    VIEW_SWITCH,                                // value: 1 on, 0 off
    VIEW_CHOICE,                                // value: one of 0 to most, each with its word
    VIEW_NUMBER,                                // value: 0 to most
    VIEW_STATE,                                 // a save state, with a picture
    VIEW_ACHIEVEMENT,                           // value: 1 when it has been earned
    VIEW_LINE,                                  // text: what has been typed
    VIEW_BUTTONS                                // two places for a button of the controller; value: the one with the cursor
} viewKind_t;

typedef struct {
    viewKind_t      kind;
    int             isDark;                     // it can do nothing now
    int             isSpecial;                  // it stands apart from the others: the quick save
    int             isArmed;                    // pressed once: a second press does it. Of a place for a button: it waits for one
    int             opens;                      // a switch that has a page as well
    int             value, most, middle;        // middle: of a number that is shown as 0 there and with a minus before it
    int             buttons[2];                 // by number (controller.h), 0 none
    char            name[64], word[32];         // word: at the right, or ""
    char            text[400];                  // below the name
    const unsigned char *picture;               // red, green, blue; or NULL
    int             pictureW, pictureH;
    unsigned        stamp;                      // another one when the picture is
} viewItem_t;

#define VIEW_COLS       3                       // tiles beside each other
#define VIEW_DEEDS      3
#define VIEW_HELP       420

typedef struct {
    int             which;                      // another number for each page: what a finger began on one means nothing on the next
    char            title[48], right[40];
    int             symbols;                    // at the right, what the player's kind of buttons looks like
    int             count, row;                 // the things, and which one the cursor is on; -1: none
    const char      *back;                      // the word on the button that goes back; NULL: the usual one
    int             isOnBack;                   // the cursor is there
    int             helpLines;                  // so much room for the help
    char            help[VIEW_HELP];            // of what the cursor is on
    int             deedCount;
    struct {
        const char  *name, *again;              // again: a second line, while it waits for the second press
        int         isDark, isArmed, isChosen;
    } deeds[VIEW_DEEDS];                        // what can be done with what the cursor is on
} viewPage_t;

enum { VIEW_STAYS, VIEW_GOES_BACK, VIEW_CLOSES };       // the page stays, the one before it comes back, or the whole menu closes

typedef struct menuView_s {
    void    (*Read)( viewPage_t *to );                                  // "to" has been cleared, as below
    void    (*ReadItem)( int number, viewItem_t *to );
    void    (*WriteValue)( int number, int value, char *to, int size );     // of a choice; NULL: the page has none
    int     (*Choose)( int number );                                    // the cursor goes there. These four say one of the three above
    int     (*Press)( int number );                                     // and does what a press does there
    int     (*Set)( int number, int value );                            // of a switch, a choice or a number; of two places, that one is chosen and pressed
    int     (*Do)( int deed );                                          // with what the cursor is on. A finger's: what cannot be taken back wants two of them
} menuView_t;

/* ===== What a finger wants (port/sys/lowerport.c) ===== */

typedef enum { WISH_CHOOSE, WISH_PRESS, WISH_SET, WISH_DEED, WISH_BACK } viewDoes_t;

typedef struct {
    viewDoes_t  does;
    int         number, value;
} viewWish_t;

int LowerPort_TakeWish( const menuView_t *view, viewWish_t *to );           // once: of this page as it is now; 0: nothing
int View_Do( const menuView_t *view, const viewWish_t *wish );              // all but WISH_BACK
void LowerPort_Open( void );                    // the player has opened such a page, from nowhere
int  LowerPort_CloseList( void );               // "no" with the controller: 1 when the list of a thing's values was open, and that was all

const menuView_t *Controller_View( void );          // the page of the player's buttons (port/game/controller.c); NULL: it is not open, or is above

#endif
