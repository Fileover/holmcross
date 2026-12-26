// lowerparty.c -- the row of the party at the bottom of the second screen: in a battle and on a map the same cards, at the same place, and in the same order
//
// The order is that in which they stand in a battle, from left to right (Lower_ReadParty): so everybody is always found at the same place, also when another one leads
// on the map or the formation has been changed. Only in a battle do they have Force; on a map their level is there instead.
#include <stdio.h>
#include "port.h"
#include "lowerpage.h"
#include "setmenu.h"

#define FORCE_COLOUR    0x60B8F8
#define FORCE_FULL      0xF8F8F8

void LowerParty_DrawForce( const lowerSheet_t *to, const lowerMember_t *who, int x, int y )
{
    int by = to->by, w = 15, i;

    for ( i = 0; i < 4; i++ ) {
        int has = who->force - i * 25;

        has = has < 0 ? 0 : has > 25 ? 25 : has;
        Lower_Fill( to, x + i * ( w + 1 ) * by, y, w * by, 4 * by, 0x000000 );
        Lower_Fill( to, x + ( i * ( w + 1 ) + 1 ) * by, y + by, ( w - 2 ) * by, 2 * by, 0x383840 );
        Lower_Fill( to, x + ( i * ( w + 1 ) + 1 ) * by, y + by, ( w - 2 ) * by * has / 25, 2 * by, has == 25 ? FORCE_FULL : FORCE_COLOUR );
    }
}

int LowerParty_Left( const lowerSheet_t *to, int i, int count )
{
    int all = count * CARD_W + ( count - 1 ) * CARD_GAP;

    return ( to->w - all * to->by ) / 2 + i * ( CARD_W + CARD_GAP ) * to->by;
}

int LowerParty_Top( const lowerSheet_t *to )
{
    return to->h - ( MEMBER_H + CARD_GAP ) * to->by;
}

void LowerParty_Draw( const lowerSheet_t *to, const lowerMember_t *of, const hpTold_t *told, int x, int y )
{
    int     by = to->by, right = x + ( CARD_W - 6 ) * by, left = x + 32 * by;
    int     isTold = told && told->isThere, hp = isTold ? told->hp : of->hp;
    float   part = isTold ? told->part : of->maxHp > 0 ? (float)of->hp / of->maxHp : 0;
    char    level[16];

    SetMenu_WriteWindow( to->dots, to->w, to->h, x, y, by, CARD_W, MEMBER_H );
    SetMenu_WriteFace( to->dots, to->w, to->h, x + 6 * by, y + 6 * by, by, of->look );
    if ( told ? isTold && told->hasFallen : of->hp <= 0 ) {
        Lower_Dim( to, x + 6 * by, y + 6 * by, FACE_W * by, FACE_H * by );
    }
    Lower_Write( to, left, y + 4 * by, LETTERS_WHITE, of->name );
    Lower_WriteHp( to, right, y + 15 * by, hp, of->maxHp );
    Lower_Bar( to, left, y + 27 * by, ( CARD_W - 38 ) * by, 5 * by, part );
    Lower_Write( to, left - 3 * by, y + 31 * by, LETTERS_WHITE, "MP" );      // three figures and three of them fit behind it
    Lower_WriteHp( to, right, y + 31 * by, of->mp, of->maxMp );
    if ( told ) {
        LowerParty_DrawForce( to, of, left, y + 44 * by );
    } else {
        snprintf( level, sizeof( level ), "Lv %d", of->level );
        Lower_Write( to, left, y + 42 * by, LETTERS_WHITE, level );
    }
    Lower_States( to, x + 7 * by, y + ( told ? 49 : 52 ) * by, of->states, 8 );
}
