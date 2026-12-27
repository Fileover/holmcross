// listorder.h -- another order for the lists of items, equipment, ARMs, Fast Draws and spells (port/game/listorder.c), for the windows of the game and for the pages of the
// second screen. A place in the game's list is a slot here, one in what is shown a row.
#ifndef PORT_LISTORDER_H
#define PORT_LISTORDER_H

enum { ORDERS_ITEMS, ORDERS_SPELLS, ORDERS_DRAWS, ORDERS_ARMS, ORDERS_GEAR, ORDERS_LISTS };

extern int sortLists;                           // the setting: in the game's own windows too
extern int listOrders[ORDERS_LISTS];            // settings without a line: what was chosen last for each kind of list; 0 is the game's own order

void ListOrder_Note( void );                    // in each frame of the game: what is there now, and what somebody has just used

// what there is of a kind of list, in the order in which it came (port/sys/seen.c keeps it, beside the save)
enum { HAD_ITEMS, HAD_SPELLS, HAD_DRAWS, HAD_KINDS };
#define HAD_MOST        256
#define SEEN_USERS      3
void Seen_NoteHad( int kind, const unsigned char isThere[HAD_MOST] );   // by their numbers, those there are now
int  Seen_WhenHad( int kind, int id );                  // the higher, the later it came; 0: it was there when somebody first looked, or never has been
void Seen_NoteUsed( int who, int id );                  // by the player's own command
int  Seen_LastUsed( int who );                          // -1: nothing yet

#endif
