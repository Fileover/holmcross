// lowermain.c -- the second screen while the main menu is open: its icons with the party, who gets an item or a spell, somebody's status, and the tools
//
// What there is comes from the game each time (port/game/lowermain.c), and the cursor is the game's: the icons stand in three columns, and the directions on the
// controller do what one sees. A window with something to choose from has a page of its own (lowerlist.c). Everything is large enough for a finger, 10 mm high and more on
// the AYN Thor; the game's own icons are 4 mm.
//
// A page is a list of parts (lowerparts.c).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port.h"
#include "lowerparts.h"
#include "setmenu.h"
#include "../include/portwords.h"

// All sizes are the console's dots
#define GAP             2
#define HEAD_H          17
#define STATUS_HEAD_H   36
#define FOOT_H          32
#define BACK_W          50
#define SWITCH_W        44
#define CARD_H          68
#define ALL_W           122                     // "The whole party"
#define ALL_H           40
#define TILE_MOST       90
#define ROW_MOST        92
#define WHO_W           92                      // of a row with tools
#define TOOL_MOST       110
#define COLS            3
#define CHOSEN          PART_CHOSEN
#define HELD            PART_HELD
#define BETTER          3                       // a colour of letters, as in the game's own windows
#define MAIN_OF_IT      0x100                   // and the kind: the pages here, for lowerparts.c

static lowerMain_t      menu;                   // now
static lowerStatus_t    status;
static lowerTools_t     tools;
static lowerAsked_t     asked;

/* ===== What is drawn ===== */

// The place, how long the game has been played, and the money; or what the page is about.
static void DrawHead( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    int     by = to->by, right = x + ( part->w - 7 ) * by;
    char    text[24];

    Parts_Window( to, part, x, y );
    if ( menu.kind == MAIN_TOOLS ) {
        Lower_Write( to, x + 7 * by, y + 3 * by, LETTERS_WHITE, PortWord( "Who leads, and with which tool?" ) );
        return;
    }
    Lower_Write( to, x + 7 * by, y + 3 * by, LETTERS_WHITE, menu.place );
    snprintf( text, sizeof( text ), "%s Gella", menu.gella );
    Parts_WriteRight( to, right, y + 3 * by, LETTERS_WHITE, text );
    Parts_WriteRight( to, right - ( (int)strlen( text ) + 2 ) * MENU_LETTER_STEP * by, y + 3 * by, LETTERS_WHITE, menu.time );
}

static void DrawMember( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const lowerMember_t *of = &menu.party[part->number];
    int                 by = to->by, right = x + ( part->w - 6 ) * by, left = x + 32 * by;
    char                text[16];

    Parts_Window( to, part, x, y );
    SetMenu_WriteFace( to->dots, to->w, to->h, x + 6 * by, y + 5 * by, by, of->look );
    if ( of->hp <= 0 ) {
        Lower_Dim( to, x + 6 * by, y + 5 * by, FACE_W * by, FACE_H * by );
    }
    if ( of->place == 0 && menu.tool.w ) {          // who leads
        Lower_Sprite( to, x + 10 * by, y + 37 * by, by, &menu.tool );
    }
    Lower_Write( to, left, y + 4 * by, LETTERS_WHITE, of->name );
    Lower_WriteHp( to, right, y + 15 * by, of->hp, of->maxHp );
    Lower_Bar( to, left, y + 27 * by, ( part->w - 38 ) * by, 5 * by, of->maxHp > 0 ? (float)of->hp / of->maxHp : 0 );
    Lower_Write( to, left - 3 * by, y + 31 * by, LETTERS_WHITE, "MP" );      // three figures and three of them fit behind it
    Lower_WriteHp( to, right, y + 31 * by, of->mp, of->maxMp );
    snprintf( text, sizeof( text ), "Lv %d", of->level );
    Lower_Write( to, left, y + 42 * by, LETTERS_WHITE, text );
    Lower_Write( to, x + 7 * by, y + 52 * by, LETTERS_WHITE, of->plan );
    Lower_States( to, x + 7 * by, y + 54 * by, of->states, 8 );
}

static void DrawIcon( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const lowerIcon_t   *icon = &menu.icons[part->number];
    int                 by = to->by, large = ( part->h - MENU_LETTER_H - 2 ) * by / 16, i;
    int                 left, top;

    large = large > 3 * by ? 3 * by : large < by ? by : large;
    left = x + ( part->w * by - icon->side * large ) / 2;
    top = y + ( ( part->h - MENU_LETTER_H - 1 ) * by - 16 * large ) / 2 + by + ( 16 - icon->side ) * large / 2;
    Parts_Window( to, part, x, y );
    for ( i = 0; i < LOWER_PIECES && icon->pieces[i].sprite.w; i++ ) {
        Lower_Sprite( to, left + icon->pieces[i].x * large, top + icon->pieces[i].y * large, large, &icon->pieces[i].sprite );
    }
    Lower_Write( to, x + ( part->w - (int)strlen( icon->name ) * MENU_LETTER_STEP ) * by / 2, y + ( part->h - MENU_LETTER_H - 2 ) * by, LETTERS_WHITE, icon->name );
}

static void DrawHelp( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const char *text = menu.kind == MAIN_TOOLS ? tools.help : menu.kind == MAIN_MEMBER ? menu.title : menu.help;

    Parts_Window( to, part, x, y );
    if ( menu.kind == MAIN_STATUS ) {
        Lower_Write( to, x + 8 * to->by, y + 4 * to->by, LETTERS_WHITE, PortWord( "Auto Battle" ) );
        Lower_Write( to, x + 8 * to->by, y + ( 4 + MENU_LETTER_H ) * to->by, LETTERS_WHITE, status.who.plan[0] ? status.who.plan : "-" );
        return;
    }
    Lower_WriteLines( to, x + 8 * to->by, y, part->w - 14, part->h, text );
}

// What is given, and what it can raise.
static void DrawGift( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    int by = to->by, i;

    Parts_Window( to, part, x, y );
    if ( menu.gift.w ) {
        Lower_Sprite( to, x + 9 * by, y + 8 * by, 3 * by, &menu.gift );
    }
    Lower_Write( to, x + 54 * by, y + 10 * by, LETTERS_WHITE, menu.title );
    Lower_WriteLines( to, x + 54 * by, y + 24 * by, part->w - 62, 2 * MENU_LETTER_H, menu.about );
    for ( i = 0; i < menu.notes.count; i++ ) {
        int left = x + ( 12 + i % 2 * ( part->w / 2 ) ) * by, top = y + ( 58 + i / 2 * 18 ) * by;

        Lower_Sprite( to, left, top + 2 * by, by, &menu.notes.notes[i].label );
        Lower_Write( to, left + 30 * by, top, menu.notes.notes[i].isBetter ? BETTER : LETTERS_WHITE, menu.notes.notes[i].text );
    }
}

static void DrawWho( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const lowerMember_t *of = &status.who;
    int                 by = to->by, left = x + 38 * by;
    char                text[16];

    Parts_Window( to, part, x, y );
    SetMenu_WriteFace( to->dots, to->w, to->h, x + 8 * by, y + 2 * by, by, of->look );
    Lower_Write( to, left, y + 6 * by, LETTERS_WHITE, of->name );
    snprintf( text, sizeof( text ), "Lv %d", of->level );
    Lower_Write( to, left + 70 * by, y + 6 * by, LETTERS_WHITE, text );
    Lower_Write( to, left, y + 19 * by, LETTERS_WHITE, status.job );
    Lower_States( to, x + ( part->w - 78 ) * by, y + 21 * by, of->states, 8 );
}

// What they wear, and the tool they have in their hand.
static void DrawWorn( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    int by = to->by, step = ( part->h - 8 ) / 6, i;

    Parts_Window( to, part, x, y );
    for ( i = 0; i < 6; i++ ) {
        int                 top = y + ( 5 + i * step + ( step - 22 ) / 2 ) * by;
        const lowerOption_t *worn = &status.equip[i];

        if ( i == 5 ) {
            Lower_Write( to, x + 8 * by, top - 2 * by, LETTERS_WHITE, PortWord( "Tool" ) );
            Lower_Sprite( to, x + 9 * by, top + 8 * by, by, &status.tool );
            Lower_Write( to, x + 27 * by, top + 10 * by, LETTERS_WHITE, status.toolName );
            break;
        }
        Lower_Sprite( to, x + 8 * by, top, by, &worn->label );
        if ( worn->isThere ) {
            Lower_Sprite( to, x + 12 * by, top + 10 * by, by, &worn->icon );
            Lower_Write( to, x + 27 * by, top + 10 * by, LETTERS_WHITE, worn->name );
        }
    }
}

static void DrawValues( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    static const char *const    words[] = { "HP", "MP", PORT_WORD( "Exp." ), "Next" };
    int                         by = to->by, rows = status.stats.count + 4, step = ( part->h - 10 ) / rows, right = x + ( part->w - 8 ) * by, i;

    Parts_Window( to, part, x, y );
    step = step > 24 ? 24 : step;
    for ( i = 0; i < rows; i++ ) {
        int top = y + ( 5 + i * step + ( step - MENU_LETTER_H ) / 2 ) * by, word = i < 2 ? i : i - status.stats.count;

        if ( i >= 2 && word < 2 ) {
            Lower_Sprite( to, x + 8 * by, top + 2 * by, by, &status.stats.notes[i - 2].label );
            Parts_WriteRight( to, right, top, LETTERS_WHITE, status.stats.notes[i - 2].text );
            continue;
        }
        Lower_Write( to, x + 8 * by, top, LETTERS_WHITE, word == 3 ? PortWord_As( "Next", PORT_WORD( "Next (level)" ) ) : PortWord( words[word] ) );
        if ( word < 2 ) {
            Lower_WriteHp( to, right, top, word ? status.who.mp : status.who.hp, word ? status.who.maxMp : status.who.maxHp );
        } else {
            Parts_WriteRight( to, right, top, LETTERS_WHITE, word == 2 ? status.exp : status.next );
        }
    }
}

static void DrawOwner( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    int by = to->by, i = part->number, top = ( part->h - FACE_H - 4 - MENU_LETTER_H ) / 2;

    Parts_Window( to, part, x, y );
    top = top < 4 ? 4 : top;
    SetMenu_WriteFace( to->dots, to->w, to->h, x + 7 * by, y + top * by, by, tools.rows[i].who.look );
    Lower_Write( to, x + 35 * by, y + ( top + ( tools.rows[i].isLeader ? 2 : 9 ) ) * by, LETTERS_WHITE, tools.rows[i].who.name );
    if ( tools.rows[i].isLeader ) {
        Lower_Write( to, x + 35 * by, y + ( top + 16 ) * by, BETTER, PortWord( "Leader" ) );
    }
    Lower_Write( to, x + 7 * by, y + ( top + FACE_H + 3 ) * by, LETTERS_WHITE, tools.rows[i].text );
}

static void DrawTool( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const lowerSprite_t *tool = &tools.rows[part->number / LOWER_TOOLS].sprites[part->number % LOWER_TOOLS];
    int                 by = to->by, room = ( part->w < part->h ? part->w : part->h ) - 10, large = room * by / 16;

    large = large > 3 * by ? 3 * by : large;
    Parts_Window( to, part, x, y );
    Lower_Sprite( to, x + ( part->w * by - 16 * large ) / 2, y + ( part->h * by - 16 * large ) / 2, large, tool );
}

/* ===== Where it is ===== */

static void PutCards( int w, int y )
{
    int cardW = ( w - 2 * GAP - ( COLS - 1 ) * GAP ) / COLS, i;

    for ( i = 0; i < menu.count; i++ ) {
        lowerMember_t   *of = &menu.party[i];
        unsigned        edge = of->isPointedAt ? CHOSEN : of->isChoosing ? HELD : 0;
        pagePart_t          *part;

        of->isPointedAt = of->isChoosing = 0;       // that is not on the board
        part = Parts_Add( DrawMember, i, GAP + i * ( cardW + GAP ), y, cardW, CARD_H, of, sizeof( *of ) );
        part->edge = edge;
        part->key += of->place == 0 ? Lower_Sum( LOWER_SUM, &menu.tool, sizeof( menu.tool ) ) : 0;
        if ( menu.kind == MAIN_MEMBER || menu.kind == MAIN_TARGET ) {
            Parts_Mean( part, ON_CARD, of->place );
        }
    }
}

static void PutIcons( int w, int y, int end )
{
    int rows = LOWER_ICONS / COLS, tileW = ( w - 2 * GAP - ( COLS - 1 ) * GAP ) / COLS, tileH = ( end - y + GAP ) / rows, i;

    tileH = tileH > TILE_MOST ? TILE_MOST : tileH;
    y += ( end - y + GAP - rows * tileH ) / 2;
    for ( i = 0; i < LOWER_ICONS; i++ ) {
        pagePart_t *part = Parts_Add( DrawIcon, i, GAP + i / rows * ( tileW + GAP ), y + i % rows * tileH, tileW, tileH - GAP, &menu.icons[i], sizeof( menu.icons[i] ) );

        part->edge = i == menu.chosen ? CHOSEN : 0;
        if ( menu.kind == MAIN_ICONS ) {
            Parts_Mean( part, ON_ICON, i );
        } else {
            part->isDim = 1;
            part->key++;
        }
    }
}

static void PutStatus( const lowerSheet_t *to, int w, int end )
{
    int left = asked.canSwitch ? SWITCH_W + 2 * GAP : GAP, y = 1 + STATUS_HEAD_H + GAP, half = ( w - 3 * GAP ) / 2;

    Parts_Add( DrawWho, 0, left, 1, w - 2 * left, STATUS_HEAD_H, &status, sizeof( status ) );
    Parts_Add( DrawWorn, 0, GAP, y, half, end - y, &status, sizeof( status ) );
    Parts_Add( DrawValues, 0, 2 * GAP + half, y, w - 3 * GAP - half, end - y, &status, sizeof( status ) );
    if ( asked.canSwitch ) {
        Parts_AddButton( to, ON_PREVIOUS, GAP, 1, SWITCH_W, STATUS_HEAD_H, NULL );
        Parts_AddButton( to, ON_NEXT, w - GAP - SWITCH_W, 1, SWITCH_W, STATUS_HEAD_H, NULL );
    }
}

// A tool gives it to its owner and makes that one the leader; the card of its owner makes them the leader with the tool they have.
static void PutTools( int w, int y, int end )
{
    int rowH = ( end - y + GAP ) / ( tools.count ? tools.count : 1 ), most = 2, toolW, i, k;

    for ( i = 0; i < tools.count; i++ ) {
        most = tools.rows[i].tools > most ? tools.rows[i].tools : most;
    }
    toolW = ( w - WHO_W - 3 * GAP ) / most;
    rowH = rowH > ROW_MOST ? ROW_MOST : rowH;
    toolW = toolW > TOOL_MOST ? TOOL_MOST : toolW;
    for ( i = 0; i < tools.count; i++, y += rowH ) {
        int     isCard = tools.rows[i].tools > 0;       // else nothing stands beside it: somebody who is elsewhere, or has no tool
        pagePart_t  *part = Parts_Add( DrawOwner, i, GAP, y, isCard ? WHO_W : w - 2 * GAP, rowH - GAP, &tools.rows[i], sizeof( tools.rows[i] ) );

        part->isDim = tools.rows[i].isRefused;
        part->edge = i == tools.chosen ? CHOSEN : tools.rows[i].isLeader ? HELD : 0;
        part->inner = i == tools.chosen && tools.rows[i].isLeader ? HELD : 0;
        if ( !tools.rows[i].isRefused ) {
            Parts_Mean( part, ON_TOOL, tools.rows[i].member * LOWER_TOOLS + LOWER_TOOLS - 1 );
        }
        for ( k = 0; k < tools.rows[i].tools; k++ ) {
            part = Parts_Add( DrawTool, i * LOWER_TOOLS + k, WHO_W + 2 * GAP + k * toolW, y, toolW - GAP, rowH - GAP, &tools.rows[i].sprites[k], sizeof( lowerSprite_t ) );
            part->edge = k == tools.rows[i].chosen ? i == tools.chosen ? CHOSEN : HELD : 0;
            Parts_Mean( part, ON_TOOL, tools.rows[i].member * LOWER_TOOLS + k );
        }
    }
}

static void LayOut( const lowerSheet_t *to )
{
    int         w = to->w / to->by, h = to->h / to->by, foot = h - FOOT_H - 1, y = 1 + HEAD_H + GAP, below = y + CARD_H + GAP;
    unsigned    key;

    if ( menu.kind == MAIN_STATUS ) {
        PutStatus( to, w, foot - GAP );
    } else {
        Parts_Add( DrawHead, 0, GAP, 1, w - 2 * GAP, HEAD_H, menu.place, sizeof( menu.place ) + sizeof( menu.time ) + sizeof( menu.gella ) );
        if ( menu.kind == MAIN_TOOLS ) {
            PutTools( w, y, foot - GAP );
        } else {
            PutCards( w, y );
            if ( menu.kind == MAIN_TARGET ) {
                key = Lower_Sum( Lower_Sum( LOWER_SUM, menu.title, sizeof( menu.title ) ), &menu.notes, sizeof( menu.notes ) );
                key = Lower_Sum( Lower_Sum( key, menu.about, sizeof( menu.about ) ), &menu.gift, sizeof( menu.gift ) );
                Parts_Add( DrawGift, 0, GAP, below, w - 2 * GAP, foot - GAP - below, &key, sizeof( key ) );
            } else {
                PutIcons( w, below, foot - GAP );
            }
        }
    }
    Parts_AddButton( to, ON_BACK, GAP, foot, BACK_W, FOOT_H, NULL );
    if ( menu.kind == MAIN_TARGET && menu.isAll ) {
        Parts_AddButton( to, ON_YES, ( w - ALL_W ) / 2, below + ( foot - below ) * 2 / 3 - ALL_H / 2, ALL_W, ALL_H, PORT_WORD( "The whole party" ) );
    }
    key = Lower_Sum( Lower_Sum( Lower_Sum( LOWER_SUM, menu.title, sizeof( menu.title ) ), menu.help, sizeof( menu.help ) ), tools.help, sizeof( tools.help ) );
    key = Lower_Sum( key, status.who.plan, sizeof( status.who.plan ) );
    Parts_Add( DrawHelp, 0, BACK_W + 2 * GAP, foot, w - BACK_W - 3 * GAP, FOOT_H, &key, sizeof( key ) );
}

/* ===== The page ===== */

static unsigned Key( const lowerSheet_t *to )
{
    memset( &tools, 0, sizeof( tools ) );
    memset( &status, 0, sizeof( status ) );
    LowerMain_Read( &menu );
    if ( menu.kind == MAIN_WAITS || menu.kind == MAIN_NONE || menu.kind == MAIN_LIST || menu.kind == MAIN_ABOVE ) {
        menu.kind = MAIN_NONE;                  // what is there stays
        return 0;
    }
    Lower_ReadAsked( &asked );
    if ( menu.kind == MAIN_TOOLS ) {
        LowerMain_ReadTools( &tools );
    } else if ( menu.kind == MAIN_STATUS ) {
        LowerMain_ReadStatus( &status );
    }
    Parts_Clear( MAIN_OF_IT + menu.kind );
    LayOut( to );
    return Parts_Key();
}

static lowerStep_t Step( const lowerSheet_t *to )
{
    return menu.kind == MAIN_NONE ? STEP_GIVEN_UP : Parts_Step( to );
}

const lowerPage_t lowerMainPage = { Key, NULL, Parts_Begin, Step, 30000, NULL, NULL, Parts_At };
