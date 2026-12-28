// listorder.c -- the lists of items, equipment, ARMs, Fast Draws and spells in another order, in a battle and in the main menu
//
// It is a view and no more. The game's list stays as it is, and with that the save: what is on a place of it is found by that place, by the commands that have been given
// too. So the cursor stays the game's, a place in its own list (a slot), and only what goes up and down sees rows:
// - Menu_MoveCursor, which moves the cursor by the buttons, is given the row, and the slot of the row that comes out of it is put back (ListOrder_Enter, ListOrder_Leave;
//   lowermenu.c is around it already);
// - while a window draws, the list of the menu (menuListIds, menuListCounts: a copy, which the game fills when the window opens) is in the order of the rows, and the cursor is a row;
// - win->top, the first one that is shown, counts rows, and nobody but those two and the few lines below reads it.
// In the game's own order nothing of this happens, and the windows are to the dot what they were.
//
// The orders are what the game's tables and the save really tell, but for "Newest": the game puts what is new on the first empty place, and does not remember when. So the port
// notes what it sees for the first time (ListOrder_Note), and keeps that beside the save (port/sys/seen.c). What was there when it first looked comes
// last, in the game's order. In every order those that are equal, and all else that it does not tell apart, stay as the game has them.
//
// "Trade", two things that change places, has a meaning only in the game's order. In another one the first press on an item holds it as ever, as the second press on it is
// what uses it; but whoever then moves the cursor lets go of it.
//
// The button is "Tools" (square), which these windows do not know. "Menu" (triangle) shows the game's help here as long as it is held; on the second screen that is always in sight,
// so there that one does it as well.
#include "common.h"
#include <memory.h>
#include <strings.h>
#include "main/main.h"
#include "main/btl_armhit.h"
#include "main/btl_local.h"
#include "main/btl_main.h"
#include "main/btl_memberwin.h"
#include "main/btl_menu.h"
#include "main/btl_unit.h"
#include "main/menu_equip.h"
#include "main/menu_item.h"
#include "main/menu_main.h"
#include "main/menu_skill.h"
#include "../include/controller.h"
#include "../include/lower.h"
#include "../include/portwords.h"
#include "../include/state.h"
#include "listorder.h"
#include "scene.h"
#include "words.h"

#define WANTS_HELP          0x10                // the game's bits for the buttons (Sys_ReadPads)
#define WANTS_MENU          0x40000
#define WANTS_TOOLS         0x100000
#define FOR_BULLETS         0x8000              // a flag of the window of the skills: which ARM a Bullet Clip loads, or in the field which Fast Draw a Secret Sign is for
#define ITEM_IS_CHOSEN      100                 // the windows' modes (btl_memberwin.c, menu_item.c, menu_skill.c)
#define ITEM_IS_HELD        101
#define SKILL_IS_CHOSEN     200
#define SKILL_IS_HELD       201
#define SKILL_IS_ASKED      203
#define NOTHING             0xFF                // an empty place of the skills
#define MOST                256
#define SKILLS              64

enum { AS_THE_GAME, BY_NAME, NEWEST, BY_AMOUNT, BY_KIND, BY_COST, BY_BULLETS, BY_POWER };

static const char *const    names[] = { PORT_WORD( "Game order" ), PORT_WORD( "A to Z" ), PORT_WORD( "Newest" ), PORT_WORD( "Amount" ), PORT_WORD( "By kind" ), PORT_WORD( "MP cost" ), PORT_WORD( "Bullets" ), PORT_WORD( "Power" ) };

#define ORDERS          5

static const struct {
    u8  count, cols, orders[ORDERS];
} lists[ORDERS_LISTS] = {
    [ORDERS_ITEMS] = { 5, 2, { AS_THE_GAME, BY_NAME, NEWEST, BY_AMOUNT, BY_KIND } },
    [ORDERS_SPELLS] = { 5, 2, { AS_THE_GAME, BY_NAME, NEWEST, BY_COST, BY_KIND } },
    [ORDERS_DRAWS] = { 4, 2, { AS_THE_GAME, BY_NAME, NEWEST, BY_COST } },
    [ORDERS_ARMS] = { 4, 1, { AS_THE_GAME, BY_NAME, BY_BULLETS, BY_POWER } },
    [ORDERS_GEAR] = { 3, 1, { AS_THE_GAME, BY_NAME, NEWEST } }
};

/* ===== Which list ===== */

static s32 IsOfBattle( const menuWindow_t *win )
{
    return win == &battleMenuWindows[MENU_ITEM] || win == &battleMenuWindows[MENU_SKILL];
}

// -1: none of them.
static s32 ListOf( const menuWindow_t *win )
{
    static const s32    ofMember[] = { [CHAR_RUDY] = ORDERS_ARMS, [CHAR_JACK] = ORDERS_DRAWS, [CHAR_CECILIA] = ORDERS_SPELLS };
    s32                 slot, id;

    if ( win == &battleMenuWindows[MENU_ITEM] || win == &mainMenuWindows[MENU_ITEM] ) {
        return ORDERS_ITEMS;
    }
    if ( win == &mainMenuWindows[MAINWIN_EQUIP_LIST] ) {
        return ORDERS_GEAR;
    }
    if ( win != &battleMenuWindows[MENU_SKILL] && win != &mainMenuWindows[MENU_SKILL] ) {
        return -1;
    }
    if ( IsOfBattle( win ) && ( win->flags & FOR_BULLETS ) ) {
        return ORDERS_ARMS;
    }
    slot = IsOfBattle( win ) ? battleMenuState.slot : mainMenuState.slot;
    id = slot < 0 || slot >= partySize ? -1 : ( IsOfBattle( win ) ? &partyList : &gameState.party )->ids[slot];
    return id < 0 || id > CHAR_CECILIA ? -1 : ofMember[id];
}

static s32 IsBelow( const menuWindow_t *win )
{
    return ( lowerTakes & ( IsOfBattle( win ) ? TAKES_BATTLE : TAKES_MENU ) ) != 0;
}

// The list of this window, when it can be in another order now; else -1.
static s32 Sortable( const menuWindow_t *win )
{
    return sortLists || IsBelow( win ) ? ListOf( win ) : -1;
}

static s32 OrderOf( s32 list )
{
    return list < 0 ? AS_THE_GAME : lists[list].orders[listOrders[list] < lists[list].count ? listOrders[list] : 0];
}

/* ===== The rows ===== */

typedef struct {
    s32     list, order;
    s32     total;                              // slots that have a row
    s32     used, count;                        // rows with something on them, and those the cursor may be on
    u8      slots[MOST], rows[MOST];
} sorted_t;

static sorted_t       made;                       // of the list as it was with this sum
static u32          madeOf, madeAt;
static const sorted_t *moving, *drawing;          // the cursor is a row meanwhile
static char         sortNames[MOST][24];
static s32          sortKeys[MOST];
STATE_OUT( "of the game's list, and made anew when that is another one", made, madeOf, madeAt, moving, drawing, sortNames, sortKeys );

static u32 Sum( u32 sum, const u8 *data, s32 size )
{
    while ( size-- > 0 ) {
        sum = ( sum ^ *data++ ) * 16777619u;
    }
    return sum;
}

static s32 IsEmpty( s32 list, s32 slot )
{
    return list == ORDERS_ITEMS || list == ORDERS_GEAR ? menuListCounts[slot] == 0 : menuListIds[slot] == NOTHING;
}

// When the list of a member opens, the game asks for its cursor before it has filled it: menuListIds is still that of the member before, and has numbers this kind does not.
static s32 IsForeign( s32 list, s32 id )
{
    return ( list == ORDERS_ARMS && id >= 8 ) || ( list == ORDERS_DRAWS && id >= 32 ) || ( list == ORDERS_SPELLS && id >= SKILLS );
}

static const char *NameIn( s32 list, s32 slot )
{
    s32 id = menuListIds[slot];

    switch ( list ) {
    case ORDERS_ITEMS:
        return itemNames[id]->name;
    case ORDERS_GEAR:
        return itemNames[gameState.items[id]]->name;
    default:
        return skillNameTables[list == ORDERS_ARMS ? CHAR_RUDY : list == ORDERS_DRAWS ? CHAR_JACK : CHAR_CECILIA][id] + 1;
    }
}

// The smaller, the further to the front.
static s32 KeyOf( const sorted_t *of, s32 slot )
{
    s32 id = menuListIds[slot];

    switch ( of->order ) {
    case NEWEST:
        return -Seen_WhenHad( of->list == ORDERS_SPELLS ? HAD_SPELLS : of->list == ORDERS_DRAWS ? HAD_DRAWS : HAD_ITEMS,
                              of->list == ORDERS_GEAR ? gameState.items[id] : of->list == ORDERS_DRAWS ? id & 0xF : id );
    case BY_KIND:                               // the items as "Arrange" has them; the spells for one's own before those against enemies, as the game's two pictures of them tell
        return of->list == ORDERS_ITEMS ? itemDefs[id].sortKey : id >> 4 & 1;
    case BY_COST:
        return menuListCounts[slot];
    case BY_AMOUNT:
    case BY_BULLETS:
        return -menuListCounts[slot];
    case BY_POWER:
        return -( armDefs[id].attack + armAttackUps[id][gameState.arms[slot].levels[0]] );      // as Game_GetArmAttack has it
    default:
        return 0;
    }
}

static s32 IsBefore( const sorted_t *of, s32 a, s32 b )
{
    s32 by = of->order == BY_NAME ? strcasecmp( sortNames[a], sortNames[b] ) : sortKeys[a] - sortKeys[b];

    return by < 0 || ( by == 0 && a < b );
}

static void Sort( sorted_t *to )
{
    s32 slot, i, end = 0;

    to->used = 0;
    for ( slot = 0; slot < to->total; slot++ ) {
        if ( IsEmpty( to->list, slot ) ) {
            continue;
        }
        if ( IsForeign( to->list, menuListIds[slot] ) ) {
            sortNames[slot][0] = 0;
            sortKeys[slot] = 0;
        } else if ( to->order == BY_NAME ) {
            const char *name = NameIn( to->list, slot );

            while ( *name == ' ' ) {
                name++;                         // the game sets some of them to the right
            }
            strncpy( sortNames[slot], Words_Shown( name ), sizeof( sortNames[slot] ) - 1 );
        } else {
            sortKeys[slot] = KeyOf( to, slot );
        }
        for ( i = to->used++; i > 0 && IsBefore( to, slot, to->slots[i - 1] ); i-- ) {
            to->slots[i] = to->slots[i - 1];
        }
        to->slots[i] = slot;
    }
    for ( slot = 0, end = to->used; slot < MOST; slot++ ) {
        if ( slot >= to->total || IsEmpty( to->list, slot ) ) {
            to->slots[end++] = slot;
        }
    }
    for ( i = 0; i < MOST; i++ ) {
        to->rows[to->slots[i]] = i;
    }
}

// NULL: this window has the game's order, or no list at all.
static const sorted_t *View( const menuWindow_t *win )
{
    s32 list = Sortable( win ), order = OrderOf( list );
    s32 about[] = { list, order, menuListLen };
    u32 sum;

    if ( order == AS_THE_GAME ) {
        return NULL;
    }
    sum = Sum( Sum( Sum( 2166136261u, (u8 *)about, sizeof( about ) ), menuListIds, MOST ), menuListCounts, MOST );
    if ( sum == madeOf && frameTimer.vsyncs - madeAt < 60 ) {       // a mod's words for a name may have come or gone meanwhile
        return &made;
    }
    memset( &made, 0, sizeof( made ) );
    made.list = list;
    made.order = order;
    made.total = list == ORDERS_ITEMS ? MOST : list == ORDERS_GEAR ? menuListLen : SKILLS;
    Sort( &made );
    // as many as there are: the empty places between them are behind now. But two rows at least, for the mark beside the list divides by one less
    made.count = list == ORDERS_GEAR ? menuListLen : ( made.used + lists[list].cols - 1 ) / lists[list].cols * lists[list].cols;
    made.count = made.count < 2 ? 2 : made.count;
    madeOf = sum;
    madeAt = frameTimer.vsyncs;
    return &made;
}

static s32 In( s32 value, s32 end )
{
    return value < 0 ? 0 : value >= end ? end - 1 : value;
}

static s32 RowIn( const sorted_t *of, s32 slot )
{
    return of ? of->rows[In( slot, MOST )] : slot;
}

static s32 SlotIn( const sorted_t *of, s32 row )
{
    return of ? of->slots[In( row, MOST )] : row;
}

s32 ListOrder_Row( const menuWindow_t *win, s32 slot )
{
    return RowIn( View( win ), slot );
}

s32 ListOrder_Slot( const menuWindow_t *win, s32 row )
{
    return SlotIn( View( win ), row );
}

s32 ListOrder_Count( const menuWindow_t *win, s32 count )
{
    const sorted_t *of = View( win );

    return of ? of->count : count;
}

const char *ListOrder_Name( const menuWindow_t *win )
{
    s32 list = Sortable( win );

    return list < 0 ? NULL : PortWord( names[OrderOf( list )] );
}

int ListOrder_IsOther( const menuWindow_t *win )
{
    return View( win ) != NULL;
}

int ListOrder_Key( const menuWindow_t *win )
{
    return OrderOf( Sortable( win ) );
}

/* ===== The cursor, and what is shown ===== */

static s32  rowsBefore[2][ORDERS_LISTS];        // where the cursor was: when the last of something has been used, it goes on what is there then
static u8   wasOther[2][ORDERS_LISTS];          // win->top (and what the game keeps of it for the next time) counts rows of another order than the game's
STATE_PART( 1, rowsBefore, wasOther );

static s32 IsHeld( const menuWindow_t *win )
{
    s32 list = ListOf( win );

    return list == ORDERS_ITEMS ? win->mode == ITEM_IS_HELD : win == &mainMenuWindows[MENU_SKILL] && win->mode == SKILL_IS_HELD && !( win->flags & FOR_BULLETS );
}

// Which of its two cursors moves.
static s32 Moves( const menuWindow_t *win )
{
    return win->mode == ITEM_IS_HELD || win->mode == SKILL_IS_HELD || win->mode == SKILL_IS_ASKED;
}

void ListOrder_LetGo( menuWindow_t *win )
{
    if ( IsHeld( win ) ) {
        win->mode--;
        win->cursor[0] = win->cursor[1];
    }
}

// The rows that are shown: with the cursor's among them, and none behind the last one if that can be.
static void PutTop( menuWindow_t *win, s32 list, const sorted_t *of, s32 top )
{
    s32 cols = lists[list].cols, row = RowIn( of, win->cursor[Moves( win )] ) / cols * cols, shown = menuListShown / cols * cols;
    s32 most = ( of ? of->count : menuListLen ) - shown;

    top = top / cols * cols;
    top = top > most ? most : top;
    top = top < row - shown + cols ? row - shown + cols : top;
    top = top > row ? row : top;
    win->top = top < 0 ? 0 : top;
}

// Before the window is asked or drawn.
static void Settle( menuWindow_t *win )
{
    s32             list = ListOf( win ), battle, i;
    const sorted_t    *of;

    if ( list < 0 || menuListShown <= 0 ) {
        return;
    }
    battle = IsOfBattle( win );
    of = View( win );
    if ( of == NULL ) {
        if ( wasOther[battle][list] ) {
            PutTop( win, list, NULL, win->top );
        }
        wasOther[battle][list] = 0;
        return;
    }
    for ( i = 0; i < 2; i++ ) {
        if ( win->cursor[i] < 0 || win->cursor[i] >= of->total || of->rows[win->cursor[i]] >= of->count ) {
            win->cursor[i] = of->slots[In( rowsBefore[battle][list], of->used > 0 ? of->used : 1 )];
        }
    }
    rowsBefore[battle][list] = of->rows[win->cursor[Moves( win )]];
    wasOther[battle][list] = 1;
    PutTop( win, list, of, win->top );
}

void ListOrder_Next( menuWindow_t *win )
{
    s32 list = Sortable( win ), row;

    if ( list < 0 ) {
        return;
    }
    ListOrder_LetGo( win );
    row = ListOrder_Row( win, win->cursor[Moves( win )] ) - win->top;
    listOrders[list] = ( listOrders[list] + 1 ) % lists[list].count;
    PutTop( win, list, View( win ), ListOrder_Row( win, win->cursor[Moves( win )] ) - row );
    wasOther[IsOfBattle( win )][list] = View( win ) != NULL;
    Snd_Play( 0 );
}

static s32 topThen, resultThen;                 // when the cursor had moved
STATE_OUT( "used within one call", topThen, resultThen );

void ListOrder_Enter( menuWindow_t *win, s32 idx )
{
    moving = View( win );
    if ( moving ) {
        win->cursor[idx] = moving->rows[win->cursor[idx] & ( MOST - 1 )];
    }
}

void ListOrder_Leave( menuWindow_t *win, s32 idx, s32 result )
{
    s32 slot;

    if ( moving ) {
        slot = SlotIn( moving, win->cursor[idx] );
        win->cursor[idx] = slot;
        topThen = win->top;
        resultThen = result;
        if ( idx == 1 && slot != win->cursor[0] ) {
            ListOrder_LetGo( win );
        }
    }
    moving = NULL;
}

/* ===== The windows ===== */

// The 64-bit program can call a function that is led here, but not take its address: so there is one of ours around each (port/tools/wasmtool.c).
#define UPDATE( name ) \
    extern s32 __real_##name( menuWindow_t *win ); \
    static s32 Real##name( menuWindow_t *win ) { return __real_##name( win ); } \
    s32 __wrap_##name( menuWindow_t *win ) { return Update( win, Real##name ); }

typedef s32     update_t( menuWindow_t *win );
typedef void    draw_t( menuWindow_t *win, u_long *ot );

static s32 Update( menuWindow_t *win, update_t *real )
{
    s32             list = Sortable( win ), pad = padActions, result, row;
    const sorted_t    *of;

    Settle( win );
    if ( list < 0 ) {
        return real( win );
    }
    if ( ( pad & ( IsBelow( win ) ? WANTS_TOOLS | WANTS_MENU : WANTS_TOOLS ) ) && ( list == ORDERS_GEAR || Moves( win ) || win->mode == ITEM_IS_CHOSEN || win->mode == SKILL_IS_CHOSEN ) ) {
        ListOrder_Next( win );
    }
    if ( IsBelow( win ) ) {
        padActions &= ~( WANTS_HELP | WANTS_MENU );
    }
    resultThen = CURSOR_NONE;
    result = real( win );
    padActions = pad;
    of = View( win );
    if ( of && resultThen == CURSOR_HELP ) {
        // the line of help is over the last rows: what the window has done about that, it has done with a slot
        row = of->rows[win->cursor[Moves( win )]];
        win->top = topThen;
        if ( ( list == ORDERS_ITEMS || list == ORDERS_GEAR ) && row - win->top >= menuListShown ) {
            win->top += lists[list].cols;
        }
    }
    return result;
}

#define LABEL_COLOUR    3
#define LETTER_STEP     7
#define TOOLS_SYMBOL    7                       // as port/sys/port.h numbers them

// Which order it is, on the free line above the first row, with the button for the next one.
static void DrawLabel( menuWindow_t *win, u_long *ot )
{
    const char  *name = ListOrder_Name( win );
    s32         spacing = textSpacing.advance, x, number = Actions_Number( TOOLS_SYMBOL );
    int         u, v;

    if ( name == NULL || IsBelow( win ) || win->panel.state != PANEL_OPEN ) {
        return;
    }
    Menu_SetDrawTarget( ot, &win->panel );
    x = win->panel.rect.w - 12 - strlen( name ) * LETTER_STEP;
    textSpacing.advance = -LETTER_STEP;
    Words_Print( x, 2, LABEL_COLOUR, "%s", name );
    Menu_SetTPage( 960, 256 );
    textSpacing.advance = spacing;
    if ( NUMBER_IS_GAMES( number ) ) {
        number = number == 12 ? 9 : number - 1;
        Buttons_Place( number, &u, &v );
        Menu_DrawSprt( x - ButtonArt_Width( number ) - 2, 2, ButtonArt_Width( number ), 12, u, v, 976, 268 );
        Menu_SetTPage( 896, 256 );
    }
}

static u8 idsKept[MOST], countsKept[MOST];
STATE_OUT( "used within one call", idsKept, countsKept );

static void Draw( menuWindow_t *win, u_long *ot, draw_t *real )
{
    s16 cursors[2] = { win->cursor[0], win->cursor[1] };
    s32 length = menuListLen, i;

    Settle( win );
    cursors[0] = win->cursor[0];
    cursors[1] = win->cursor[1];
    drawing = View( win );
    if ( drawing == NULL ) {
        real( win, ot );
        DrawLabel( win, ot );
        return;
    }
    memcpy( idsKept, menuListIds, MOST );
    memcpy( countsKept, menuListCounts, MOST );
    for ( i = 0; i < drawing->total; i++ ) {
        menuListIds[i] = idsKept[drawing->slots[i]];
        menuListCounts[i] = countsKept[drawing->slots[i]];
    }
    menuListLen = drawing->count;
    win->cursor[0] = drawing->rows[cursors[0]];
    win->cursor[1] = drawing->rows[cursors[1]];
    real( win, ot );
    win->cursor[0] = cursors[0];
    win->cursor[1] = cursors[1];
    menuListLen = length;
    memcpy( menuListIds, idsKept, MOST );
    memcpy( menuListCounts, countsKept, MOST );
    drawing = NULL;
    DrawLabel( win, ot );
}

UPDATE( Menu_ItemWinUpdate )
UPDATE( Btl_ItemWinUpdate )
UPDATE( Menu_SkillWinUpdate )
UPDATE( Btl_SkillWinUpdate )
UPDATE( Menu_EquipListWinUpdate )

extern s32  __real_Menu_ItemWinDraw( menuWindow_t *win, u_long *ot );
extern void __real_Menu_SkillWinDraw( menuWindow_t *win, u_long *ot );
extern void __real_Menu_EquipListWinDraw( menuWindow_t *win, u_long *ot );

static void DrawItems( menuWindow_t *win, u_long *ot )
{
    __real_Menu_ItemWinDraw( win, ot );
}

static void DrawSkills( menuWindow_t *win, u_long *ot )
{
    __real_Menu_SkillWinDraw( win, ot );
}

static void DrawGear( menuWindow_t *win, u_long *ot )
{
    __real_Menu_EquipListWinDraw( win, ot );
}

s32 __wrap_Menu_ItemWinDraw( menuWindow_t *win, u_long *ot )
{
    Draw( win, ot, DrawItems );
    return 0;
}

void __wrap_Menu_SkillWinDraw( menuWindow_t *win, u_long *ot )
{
    Draw( win, ot, DrawSkills );
}

void __wrap_Menu_EquipListWinDraw( menuWindow_t *win, u_long *ot )
{
    Draw( win, ot, DrawGear );
}

// In a battle this one also moves what is shown to the cursor.
extern s32 __real_Menu_GetSkillWinChar( menuWindow_t *win );

s32 __wrap_Menu_GetSkillWinChar( menuWindow_t *win )
{
    const sorted_t    *of = View( win );
    s16             cursors[2] = { win->cursor[0], win->cursor[1] };
    s32             who;

    if ( of == NULL ) {
        return __real_Menu_GetSkillWinChar( win );
    }
    win->cursor[0] = RowIn( of, cursors[0] );
    win->cursor[1] = RowIn( of, cursors[1] );
    who = __real_Menu_GetSkillWinChar( win );
    win->cursor[0] = cursors[0];
    win->cursor[1] = cursors[1];
    return who;
}

// The window that draws asks these about a place in the game's list.
extern s32 __real_Btl_CanAffordSkill( s32 index, s32 id, s32 member );
extern s16 __real_Game_GetArmAttack( s32 i );
extern s16 __real_Game_GetArmHit( s32 i );
extern s16 __real_Game_GetArmBullets( s32 i );

s32 __wrap_Btl_CanAffordSkill( s32 index, s32 id, s32 member )
{
    return __real_Btl_CanAffordSkill( SlotIn( drawing, index ), id, member );
}

s16 __wrap_Game_GetArmAttack( s32 i )
{
    return __real_Game_GetArmAttack( SlotIn( drawing, i ) );
}

s16 __wrap_Game_GetArmHit( s32 i )
{
    return __real_Game_GetArmHit( SlotIn( drawing, i ) );
}

s16 __wrap_Game_GetArmBullets( s32 i )
{
    return __real_Game_GetArmBullets( SlotIn( drawing, i ) );
}

/* ===== What is there, and what has been used ===== */

static u8 isThere[HAD_KINDS][HAD_MOST];
STATE_OUT( "used within one call", isThere );

static void NoteUsed( void )
{
    const btlGroup_t    *party = &btlCtx->groups.group[GROUP_PARTY];
    s32                 i;

    for ( i = 0; i < party->count; i++ ) {
        const btlUnit_t *unit = &party->unit[party->ids[i]];

        // its own command, and not one that strikes back; and the player's, not Auto Battle's or that of somebody confused (Btl_AutoCmd)
        if ( unit->handler == UNITH_RUN_SKILL && ( unit->cmd->kind & 0xF ) == CMD_SKILL && !( unit->flags & 0x440 ) && unit->slot >= 0 && unit->slot < SEEN_USERS
             && unit->chr->autoBattle == 0 && !Btl_TestBit( unit->stateBits, UST_CONFUSION ) && !Btl_TestBit( unit->stateBits, UST_RAGE ) ) {
            Seen_NoteUsed( unit->slot, unit->slot == CHAR_JACK ? unit->cmd->action & 0xF : unit->cmd->action );
        }
    }
}

void ListOrder_Note( void )
{
    s32 i, j;

    if ( startState != 0 || attractMode != 0 ) {
        return;
    }
    memset( isThere, 0, sizeof( isThere ) );
    for ( i = 0; i < MOST; i++ ) {
        isThere[HAD_ITEMS][gameState.items[i]] |= gameState.itemCounts[i] != 0;
    }
    for ( i = 0; i <= CHAR_CECILIA; i++ ) {
        for ( j = 0; j < EQUIP_SLOTS; j++ ) {
            if ( gameState.chars[i].equip[j] >= 0 ) {
                isThere[HAD_ITEMS][gameState.chars[i].equip[j] & 0xFF] = 1;
            }
        }
    }
    for ( i = 0; i < SKILLS; i++ ) {
        isThere[HAD_SPELLS][gameState.spells[i]] = gameState.spells[i] != NOTHING;
    }
    for ( i = 0; i < 16; i++ ) {
        isThere[HAD_DRAWS][gameState.fastDraws[i].id & 0xF] |= gameState.fastDraws[i].id != NOTHING;
    }
    for ( i = 0; i < HAD_KINDS; i++ ) {
        Seen_NoteHad( i, isThere[i] );
    }
    if ( Scene_IsFighting() ) {
        NoteUsed();
    }
}

int ListOrder_HasLastUsed( const menuWindow_t *win )
{
    return win == &battleMenuWindows[MENU_SKILL] && !( win->flags & FOR_BULLETS );
}

s32 ListOrder_LastUsed( const menuWindow_t *win )
{
    s32 list = ListOf( win ), who = list == ORDERS_ARMS ? CHAR_RUDY : list == ORDERS_DRAWS ? CHAR_JACK : CHAR_CECILIA, id, slot;

    id = !ListOrder_HasLastUsed( win ) || list < 0 ? -1 : Seen_LastUsed( who );
    for ( slot = 0; id >= 0 && slot < SKILLS; slot++ ) {
        if ( menuListIds[slot] != NOTHING && ( list == ORDERS_DRAWS ? menuListIds[slot] & 0xF : menuListIds[slot] ) == id ) {
            return ListOrder_Row( win, slot );
        }
    }
    return -1;
}
