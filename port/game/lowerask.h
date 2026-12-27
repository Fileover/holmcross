// lowerask.h -- the game's questions outside its menus (lowerask.c), and what its lists share with those of the menus (lowerlist.c)
#ifndef GAME_LOWERASK_H
#define GAME_LOWERASK_H

#include "../include/lower.h"

// for lowerlist.c
lowerListKind_t LowerAsk_List( void );          // the list of a shop that asks now
void LowerAsk_PutList( lowerList_t *to );
void LowerAsk_PutOption( s32 number, lowerOption_t *to );
void LowerAsk_PutWearers( lowerNotes_t *to );

// for before.S, and before.c of the 64-bit program
typedef struct {
    menuWindow_t    *win;
    s32             count, rows, cols;
} moveArgs_t;                                   // of Menu_MoveCursor, as they lie on the stack

extern const char   *lowerSaid;
extern int          lowerHasLine;
void LowerAsk_BeforeCursor( const moveArgs_t *of );
void LowerAsk_BeforeText( void );
s32  LowerAsk_BeforeInput( void );
s32  LowerAsk_ScreenInput( s32 pad );
s32  LowerAsk_BeforeScript( void );
s32  LowerAsk_RunScript( s32 pad );

s32  LowerAsk_Takes( const menuPanel_t *panel );        // for lower.c: this window is on the second screen, and not to be above

void LowerAsk_CopyText( char *to, s32 size, const char *text, s32 most );       // a text of the game as plain letters: the last `most` lines of it

// lowersaves.c: the screen for the saves, for lowerask.c. All but the first only while it is open
s32  Saves_IsOpen( void );
lowerAskKind_t Saves_Kind( void );
s32  Saves_IsAsking( void );
s32  Saves_WaitsForButton( void );
s32  Saves_CanGoBack( void );
s32  Saves_Step( void );                        // another number for each question
s16  *Saves_Cursor( void );                     // of the answers,
s32  Saves_Answers( void );                     // and how many there are
s32  Saves_Pick( s32 number, s32 isTaken );     // the buttons for one of the saves, or for the other card
s32  Saves_Takes( const menuPanel_t *panel );
void Saves_Put( lowerAsk_t *to );

// lowerlist.c
lowerSprite_t LowerList_Icon( s32 number, s32 palette );         // of an item and the like
lowerSprite_t LowerList_Word( s32 u, s32 v, s32 w );             // one of the short words that are pictures
void LowerList_Name( lowerOption_t *to, const char *name );
void LowerList_PutItem( lowerOption_t *to, s32 id );
void LowerList_PutArm( s32 slot, lowerOption_t *to );
void LowerList_PutMagic( s32 id, lowerOption_t *to );

#endif
