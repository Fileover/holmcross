// listorder.h -- the lists in another order, for lowermenu.c and lowerlist.c, which see the game's windows
#ifndef GAME_LISTORDER_H
#define GAME_LISTORDER_H

#include "../include/listorder.h"

const char *ListOrder_Name( const menuWindow_t *win );          // of the order it is in now; NULL: this window has no list that can be in another one
int  ListOrder_IsOther( const menuWindow_t *win );              // it is not in the game's
int  ListOrder_Key( const menuWindow_t *win );                  // a small number, another one for each order
s32  ListOrder_Row( const menuWindow_t *win, s32 slot );        // the same number while it is in the game's
s32  ListOrder_Slot( const menuWindow_t *win, s32 row );
s32  ListOrder_Count( const menuWindow_t *win, s32 count );     // of rows, when the game has so many slots
void ListOrder_Next( menuWindow_t *win );                       // the next order. What the cursor is on stays marked, at the same height if that can be
void ListOrder_LetGo( menuWindow_t *win );                      // the first one of two that would change places has not been chosen after all
s32  ListOrder_LastUsed( const menuWindow_t *win );             // the row of what the member has used last; -1: nothing, or it is not there. In a battle
int  ListOrder_HasLastUsed( const menuWindow_t *win );          // whether that is something for this window

// around Menu_MoveCursor, for which the cursor is a row
void ListOrder_Enter( menuWindow_t *win, s32 idx );
void ListOrder_Leave( menuWindow_t *win, s32 idx, s32 result );

#endif
