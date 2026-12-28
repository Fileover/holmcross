// lowerask.c -- the second screen while the game asks something outside its menus: how many of a thing in a shop, what the smith is to do and at what price, a spell of the
// Magic Guild, new ammunition, and the questions with two answers in a talk
//
// What it asks, its words and where its cursor is come from the game each time (port/game/lowerask.c). The lists of the shops are on the page for lists (lowerlist.c). What
// somebody says stands here too, so nobody has to look up and down; it is typed above as ever, and as long as the game is not listening yet the answers are dark.
#include <stdio.h>
#include <string.h>
#include "port.h"
#include "lowerparts.h"
#include "setmenu.h"
#include "../include/portwords.h"

// All sizes are the console's dots
#define GAP             2
#define HEAD_H          17
#define FOOT_H          32
#define BACK_W          50
#define GO_W            60                      // "Buy", "Next"
#define SETTINGS_W      80
#define LINES           8
#define THING_H         30
#define TEXT_LEAST      40
#define TEXT_MOST       180
#define ANSWER_MOST     52
#define ACROSS_MOST     76                      // of those beside each other
#define ADD_W           46
#define ADD_H           36
#define ADD_LARGE       52                      // where nothing else is
#define WEARER_HEAD     37                      // the face, and beside it the name
#define STAT_MOST       12
#define CREST_MOST      38
#define SAVE_H          38                      // what is in the chosen save
#define SAVE_CELL       34
#define SAVE_COLS       3
#define SLOT_W          84                      // the two cards
#define NAME_H          36
#define PLACE_W         17                      // of a letter of the name
#define KEY_MOST        40
#define GROUP           5                       // columns, and then a small gap, as the game has them
#define GROUP_GAP       4
#define DELETE_W        64
#define MOVE_W          44
#define CHOSEN          PART_CHOSEN
#define SPACE           0xC8C0B0
#define UNDER           0x6A5A48                // the line under a letter of a name
#define BETTER          3                       // colours of letters, as in the game's own windows
#define WORSE           7
#define ASK_OF_IT       0x200                   // and the kind: the pages here, for lowerparts.c

static lowerAsk_t   ask;                        // now

/* ===== What is drawn ===== */

static void WriteMiddle( const lowerSheet_t *to, const pagePart_t *part, int x, int y, const char *text )
{
    Lower_Write( to, x + ( part->w - (int)strlen( text ) * MENU_LETTER_STEP ) * to->by / 2, y, LETTERS_WHITE, text );
}

// In as many lines as it takes, as far as they fit, in the middle of the part's height.
static void WriteText( const lowerSheet_t *to, const pagePart_t *part, int x, int y, const char *text )
{
    char    lines[LINES][64];
    int     room = ( part->w - 14 ) / MENU_LETTER_STEP, most = ( part->h - 6 ) / MENU_LETTER_H, count = 0, i;

    room = room > (int)sizeof( lines[0] ) - 1 ? (int)sizeof( lines[0] ) - 1 : room;
    for ( most = most > LINES ? LINES : most; *text && count < most; count++ ) {
        int cut = PortWords_LineOf( text, room );

        memcpy( lines[count], text, cut );
        lines[count][cut] = 0;
        text += cut + ( text[cut] == ' ' );
    }
    for ( i = 0; i < count; i++ ) {
        Lower_Write( to, x + 8 * to->by, y + ( ( part->h - count * MENU_LETTER_H ) / 2 + i * MENU_LETTER_H ) * to->by, LETTERS_WHITE, lines[i] );
    }
}

static void DrawHead( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    Parts_Window( to, part, x, y );
    Lower_Write( to, x + 7 * to->by, y + 3 * to->by, LETTERS_WHITE, ask.title );
    Parts_WriteRight( to, x + ( part->w - 7 ) * to->by, y + 3 * to->by, LETTERS_WHITE, ask.beside );
}

static void DrawText( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    Parts_Window( to, part, x, y );
    WriteText( to, part, x, y, ask.text );
}

static void DrawButton( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    Parts_Window( to, part, x, y );
    WriteMiddle( to, part, x, y + ( part->h - MENU_LETTER_H ) * to->by / 2, PortWord( part->name ) );
}

// The thing it is about, with its numbers.
static void DrawThing( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const lowerOption_t *of = &ask.thing;
    int                 by = to->by, right = x + ( part->w - 8 ) * by, top = y + ( part->h - MENU_LETTER_H ) * by / 2, i;
    char                text[24];

    Parts_Window( to, part, x, y );
    if ( of->icon.w ) {
        Lower_Sprite( to, x + 7 * by, y + ( part->h - 2 * of->icon.h ) * by / 2, 2 * by, &of->icon );
    }
    Lower_Write( to, x + 36 * by, top, LETTERS_WHITE, of->name );
    if ( ask.kind == ASK_COUNT ) {
        snprintf( text, sizeof( text ), PortWord( "You have %d" ), ask.have );
        Parts_WriteRight( to, right, y + 3 * by, LETTERS_WHITE, text );
        Parts_WriteRight( to, right, y + ( 3 + MENU_LETTER_H ) * by, LETTERS_WHITE, ask.beside );
        return;
    }
    for ( i = LOWER_PARTS; i-- > 0; ) {
        int w = (int)strlen( of->parts[i].text ) * MENU_LETTER_STEP;

        if ( !w ) {
            continue;
        }
        Lower_Write( to, right - w * by, top, LETTERS_WHITE, of->parts[i].text );
        Lower_Sprite( to, right - ( w + 2 + of->parts[i].label.w ) * by, top + 2 * by, by, &of->parts[i].label );
        right -= ( w + of->parts[i].label.w + 10 ) * by;
    }
}

static void DrawAnswer( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const lowerOption_t *of = &ask.answers[part->number];
    int                 by = to->by, w = (int)strlen( of->name ) * MENU_LETTER_STEP + ( of->icon.w ? 2 * of->icon.w + 6 : 0 );
    int                 left = x + ( part->w - w ) * by / 2, top = y + ( part->h - MENU_LETTER_H ) * by / 2;

    Parts_Window( to, part, x, y );
    if ( of->look >= 0 ) {
        SetMenu_WriteFace( to->dots, to->w, to->h, x + 12 * by, y + ( part->h - 32 ) * by / 2, by, of->look );
        if ( ( part->w - w ) / 2 < 44 ) {       // too long for the middle: beside the face
            pagePart_t beside = *part;

            beside.w -= 36;
            WriteText( to, &beside, x + 36 * by, y, of->name );
            return;
        }
    }
    if ( of->label.w ) {                        // one of the game's words over its value
        Lower_Sprite( to, x + ( part->w - 2 * of->label.w ) * by / 2, top - 14 * by, 2 * by, &of->label );
        top += 10 * by;
    }
    if ( of->icon.w ) {
        Lower_Sprite( to, left, y + ( part->h - 2 * of->icon.h ) * by / 2, 2 * by, &of->icon );
        left += ( 2 * of->icon.w + 6 ) * by;
    }
    Lower_Write( to, left, top, LETTERS_WHITE, of->name );
}

// What the game tells of the chosen one: whose it is, where and how long, and the party with their levels.
static void DrawSave( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const lowerSave_t   *of = &ask.save;
    int                 by = to->by, left = x + ( part->w - 6 - PARTY_MOST * 44 ) * by, i;
    char                text[LOWER_HELP + 16];

    Parts_Window( to, part, x, y );
    if ( of->state != 1 ) {
        snprintf( text, sizeof( text ), "%d  %s", ask.number, of->place[0] ? of->place : of->state ? PortWord( "Other data" ) : PortWord( "No data" ) );
        Lower_Write( to, x + 8 * by, y + ( part->h - MENU_LETTER_H ) * by / 2, LETTERS_WHITE, text );
        return;
    }
    snprintf( text, sizeof( text ), "%d  %s  %02d:%02d", ask.number, of->name, of->hours, of->minutes );
    Lower_Write( to, x + 8 * by, y + 6 * by, LETTERS_WHITE, text );
    Lower_Write( to, x + 8 * by, y + 20 * by, LETTERS_WHITE, of->place );
    for ( i = 0; i < PARTY_MOST; i++, left += 44 * by ) {
        if ( of->looks[i] >= 0 ) {
            SetMenu_WriteFace( to->dots, to->w, to->h, left, y + ( part->h - 32 ) * by / 2, by, of->looks[i] );
            Lower_Write( to, left + 25 * by, y + 6 * by, LETTERS_WHITE, "Lv" );
            snprintf( text, sizeof( text ), "%d", of->levels[i] );
            Lower_Write( to, left + 25 * by, y + 20 * by, LETTERS_WHITE, text );
        }
    }
}

static void DrawSlot( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const lowerSave_t   *of = &ask.saves[part->number];
    int                 by = to->by, top = y + ( part->h - 2 * MENU_LETTER_H ) * by / 2;
    char                text[LOWER_NAME + 8];

    Parts_Window( to, part, x, y );
    snprintf( text, sizeof( text ), "%2d %s", part->number + 1, of->state == 1 ? of->name : of->state ? PortWord( "Other" ) : PortWord( "No data" ) );
    Lower_Write( to, x + 6 * by, top, LETTERS_WHITE, text );
    if ( of->state == 1 ) {
        snprintf( text, sizeof( text ), "%02d:%02d", of->hours, of->minutes );
        Parts_WriteRight( to, x + ( part->w - 6 ) * by, top + MENU_LETTER_H * by, LETTERS_WHITE, text );
    }
}

static void DrawAmount( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    char text[32];

    Parts_Window( to, part, x, y );
    snprintf( text, sizeof( text ), "%d", ask.amount );
    WriteMiddle( to, part, x, y + ( part->h / 2 - MENU_LETTER_H ) * to->by, text );
    snprintf( text, sizeof( text ), "%d Gella", ask.sum );
    WriteMiddle( to, part, x, y + ( part->h / 2 + 1 ) * to->by, text );
}

// Whether it is better: each value as it is, and what it would be when that is another one.
static void DrawWearer( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const lowerWearer_t *of = &ask.wearers[part->number];
    int                 by = to->by, step = ( part->h - WEARER_HEAD - 2 ) / LOWER_STATS, i;
    char                text[8];

    Parts_Window( to, part, x, y );
    SetMenu_WriteFace( to->dots, to->w, to->h, x + 6 * by, y + 4 * by, by, of->look );
    Lower_Write( to, x + 34 * by, y + 7 * by, LETTERS_WHITE, of->name );
    Lower_Write( to, x + 34 * by, y + 20 * by, of->canWear ? LETTERS_WHITE : WORSE, PortWord( of->wears ? PORT_WORD( "Wears it" ) : of->canWear ? PORT_WORD( "Can wear" ) : PORT_WORD( "Cannot" ) ) );
    if ( !of->canWear ) {
        return;
    }
    step = step > STAT_MOST ? STAT_MOST : step;
    for ( i = 0; i < LOWER_STATS; i++ ) {
        int         top = y + ( WEARER_HEAD + i * step ) * by;
        const char  *form = i == LOWER_STATS - 1 ? "%d%%" : "%d";

        Lower_Sprite( to, x + 7 * by, top + 2 * by, by, &ask.stats[i] );
        snprintf( text, sizeof( text ), form, of->now[i] );
        Parts_WriteRight( to, x + ( part->w - 35 ) * by, top, LETTERS_WHITE, text );
        if ( of->next[i] != of->now[i] ) {
            snprintf( text, sizeof( text ), form, of->next[i] );
            Parts_WriteRight( to, x + ( part->w - 6 ) * by, top, of->next[i] > of->now[i] ? BETTER : WORSE, text );
        }
    }
}

// Both crests, and the mark of the magic when somebody knows that spell already.
static void DrawCrests( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    int row = part->number / LOWER_CRESTS, col = part->number % LOWER_CRESTS, by = to->by, w = 2 * ask.crests[0].w + 2, left = x + ( part->w - w ) * by / 2;
    int top = y + ( part->h - ask.crests[0].h ) * by / 2;

    Parts_Window( to, part, x, y );
    Lower_Sprite( to, left, top, by, &ask.crests[row] );
    Lower_Sprite( to, left + ( ask.crests[0].w + 2 ) * by, top, by, &ask.crests[col] );
    if ( ask.isKnown[row][col] ) {
        Lower_Sprite( to, left + ( 2 * ask.crests[0].w + 4 ) * by, top + by, by, &ask.thing.icon );
    }
}

static void DrawPicked( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    int     by = to->by, top = y + ( part->h - MENU_LETTER_H ) * by / 2;
    char    text[LOWER_HELP + 24];

    Parts_Window( to, part, x, y );
    Lower_Sprite( to, x + 8 * by, top, by, &ask.thing.icon );
    snprintf( text, sizeof( text ), "%s: %s, %s", ask.thing.name, ask.crestNames[ask.row], ask.crestNames[ask.col] );
    Lower_Write( to, x + 24 * by, top, LETTERS_WHITE, text );
}

// A letter by so much larger than the others, in halves.
static void WriteLarge( const lowerSheet_t *to, int x, int y, int halves, char letter )
{
    lowerSheet_t    large = *to;
    char            text[] = { letter, 0 };

    large.by = to->by * halves / 2;
    Lower_Write( &large, x, y, LETTERS_WHITE, text );
}

static void DrawLetter( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    int     by = to->by, letterBy = by * 3 / 2;
    char    letter = ask.keys[part->number];

    Parts_Window( to, part, x, y );
    if ( letter == ' ' ) {                      // as on other keyboards
        Lower_Fill( to, x + part->w * by / 2 - 4 * by, y + ( part->h - 10 ) * by, 8 * by, by, SPACE );
        return;
    }
    WriteLarge( to, x + ( part->w * by - MENU_LETTER_STEP * letterBy ) / 2, y + ( part->h * by - MENU_LETTER_H * letterBy ) / 2, 3, letter );
}

static void DrawFace( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    SetMenu_WriteFace( to->dots, to->w, to->h, x + ( part->w - 24 ) * to->by / 2, y + ( part->h - 32 ) * to->by / 2, to->by, ask.look );
}

// A place of the name, with a line under it; the light one is where the next letter goes.
static void DrawPlace( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    int by = to->by, isNext = part->number == ask.at;

    Lower_Fill( to, x, y, part->w * by, part->h * by, LOWER_BACK );
    if ( part->number < ask.most ) {
        WriteLarge( to, x + ( part->w - 2 * MENU_LETTER_STEP ) * by / 2, y + ( part->h - 2 * MENU_LETTER_H ) * by / 2, 4, ask.typed[part->number] );
        Lower_Fill( to, x + by, y + ( part->h - 4 ) * by, ( part->w - 2 ) * by, 2 * by, isNext ? CHOSEN : UNDER );
    }
}

/* ===== Where it is ===== */

static pagePart_t *PutKey( lowerOn_t what, int number, int x, int y, int w, int h, const char *name )
{
    pagePart_t *part = Parts_Mean( Parts_Add( DrawButton, 0, x, y, w, h, name, strlen( name ) ), what, number );

    part->name = name;
    part->isDim = !ask.isReady;
    part->key += part->isDim;
    return part;
}

static void PutText( int x, int y, int w, int h )
{
    Parts_Add( DrawText, 0, x, y, w, h, ask.text, sizeof( ask.text ) );
}

static void PutCount( int w, int y, int foot )
{
    static const char *const    names[] = { "-10", "-1", "+1", "+10" };
    int                         addH = ask.isGear ? ADD_H : ADD_LARGE, cardW = ( w - 2 * GAP - ( PARTY_MOST - 1 ) * GAP ) / PARTY_MOST, amountW = w - 4 * ADD_W - 6 * GAP, i;
    int                         numbers[] = { ask.amount, ask.sum };

    Parts_Add( DrawThing, 0, GAP, y, w - 2 * GAP, THING_H, &ask.thing, sizeof( ask.thing ) )->key += ask.have + Lower_Sum( LOWER_SUM, ask.beside, sizeof( ask.beside ) );
    y += THING_H + GAP;
    if ( ask.isGear ) {
        for ( i = 0; i < ask.members; i++ ) {
            Parts_Add( DrawWearer, i, GAP + i * ( cardW + GAP ), y, cardW, foot - addH - 2 * GAP - y, &ask.wearers[i], sizeof( ask.wearers[i] ) );
        }
        y = foot - addH - GAP;
    } else {
        y += ( foot - GAP - y - addH ) / 2;
    }
    for ( i = 0; i < 4; i++ ) {
        PutKey( ON_ADD, i, GAP + i * ( ADD_W + GAP ) + ( i > 1 ? amountW + GAP : 0 ), y, ADD_W, addH, names[i] );
    }
    Parts_Add( DrawAmount, 0, 3 * GAP + 2 * ADD_W, y, amountW, addH, numbers, sizeof( numbers ) );
    PutText( BACK_W + 2 * GAP, foot, w - BACK_W - GO_W - 4 * GAP, FOOT_H );
    PutKey( ON_YES, 0, w - GO_W - GAP, foot, GO_W, FOOT_H, ask.isSelling ? PORT_WORD( "Sell" ) : PORT_WORD( "Buy" ) );
}

static void PutChoices( int w, int y, int foot )
{
    int rows = ask.isAcross ? 1 : ask.count, most = ask.isAcross ? ACROSS_MOST : ANSWER_MOST, textH, answerH, answerW, i;

    if ( ask.hasSave ) {
        Parts_Add( DrawSave, 0, GAP, y, w - 2 * GAP, SAVE_H, &ask.save, sizeof( ask.save ) );
        y += SAVE_H + GAP;
    }
    if ( ask.thing.isThere ) {
        Parts_Add( DrawThing, 0, GAP, y, w - 2 * GAP, THING_H, &ask.thing, sizeof( ask.thing ) );
        y += THING_H + GAP;
    }
    answerH = rows ? ( foot - y - TEXT_LEAST - GAP ) / rows - GAP : 0;
    answerH = answerH > most ? most : answerH;
    textH = foot - y - GAP - rows * ( answerH + GAP );
    if ( !ask.text[0] ) {
        textH = 0;
        y = foot - GAP - rows * ( answerH + GAP ) - GAP;
    }
    y += textH > TEXT_MOST ? textH - TEXT_MOST : 0;     // on a high screen all of it is at the foot, near the thumbs
    textH = textH > TEXT_MOST ? TEXT_MOST : textH;
    if ( textH ) {
        PutText( GAP, y, w - 2 * GAP, textH );
    }
    y += textH + GAP;
    answerW = ask.isAcross ? ( w - GAP ) / ask.count - GAP : w - 2 * GAP;
    for ( i = 0; i < ask.count; i++ ) {
        pagePart_t *part = Parts_Add( DrawAnswer, i, GAP + ( ask.isAcross ? i * ( answerW + GAP ) : 0 ), y + ( ask.isAcross ? 0 : i * ( answerH + GAP ) ), answerW, answerH, &ask.answers[i], sizeof( ask.answers[i] ) );

        Parts_Mean( part, ON_ANSWER, i );
        part->edge = i == ask.chosen && ask.isReady ? CHOSEN : 0;
        part->isDim = !ask.isReady;
        part->key += part->isDim;
    }
}

static void PutCrests( int w, int y, int foot )
{
    int cellW = ( w - GAP ) / LOWER_CRESTS, cellH = ( foot - y - TEXT_LEAST - 2 * GAP ) / LOWER_CRESTS, i;
    int picked[] = { ask.row, ask.col };

    cellH = cellH > CREST_MOST ? CREST_MOST : cellH;
    for ( i = 0; i < LOWER_CRESTS * LOWER_CRESTS; i++ ) {
        int         row = i / LOWER_CRESTS, col = i % LOWER_CRESTS;
        pagePart_t  *part = Parts_Add( DrawCrests, i, GAP + col * cellW, y + row * cellH, cellW - GAP, cellH - GAP, &ask.isKnown[row][col], sizeof( int ) );

        Parts_Mean( part, ON_ANSWER, i );
        part->key += Lower_Sum( LOWER_SUM, &ask.thing, sizeof( ask.thing ) );
        part->edge = row == ask.row && col == ask.col ? CHOSEN : 0;
    }
    y += LOWER_CRESTS * cellH;
    PutText( GAP, y, w - 2 * GAP, foot - y - GAP );
    Parts_Add( DrawPicked, 0, BACK_W + 2 * GAP, foot, w - BACK_W - GO_W - 4 * GAP, FOOT_H, picked, sizeof( picked ) )->key += Lower_Sum( LOWER_SUM, &ask.thing, sizeof( ask.thing ) );
    PutKey( ON_YES, 0, w - GO_W - GAP, foot, GO_W, FOOT_H, "OK" );
}

// The name at the top, below it the game's letters, and its buttons at the foot. It takes a finger anywhere on the name too: that is where the next letter goes.
static void PutName( int w, int y, int foot )
{
    int         keyW = ( w - GAP - 2 * GROUP_GAP ) / LOWER_KEY_COLS, rows = LOWER_KEYS / LOWER_KEY_COLS;
    int         keyH = ( foot - y - NAME_H - GAP ) / rows, left = ( w - ( ask.look >= 0 ? 32 : 0 ) - ask.most * PLACE_W ) / 2, i;
    pagePart_t  *part;

    keyH = keyH > KEY_MOST ? KEY_MOST : keyH;
    y = foot - rows * keyH - NAME_H - GAP;
    if ( ask.look >= 0 ) {
        Parts_Add( DrawFace, 0, left, y, 30, NAME_H, &ask.look, sizeof( ask.look ) );
        left += 32;
    }
    for ( i = 0; i <= ask.most; i++ ) {
        int seen[] = { ask.typed[i], i == ask.at };

        if ( i < ask.most || ask.at == ask.most ) {
            Parts_Mean( Parts_Add( DrawPlace, i, left + i * PLACE_W, y, PLACE_W, NAME_H, seen, sizeof( seen ) ), ON_LETTER, LOWER_KEYS + i );
        }
    }
    y += NAME_H + GAP;
    for ( i = 0; i < LOWER_KEYS; i++ ) {
        int row = i / LOWER_KEY_COLS, col = i % LOWER_KEY_COLS;

        part = Parts_Mean( Parts_Add( DrawLetter, i, GAP + col * keyW + col / GROUP * GROUP_GAP, y + row * keyH, keyW - 1, keyH - 1, &ask.keys[i], 1 ), ON_LETTER, i );
        part->edge = ask.isReady && row == ask.row && col == ask.col ? CHOSEN : 0;
    }
    PutKey( ON_ADD, 0, GAP, foot, DELETE_W, FOOT_H, PORT_WORD( "Delete" ) );
    for ( i = 0; i < 2; i++ ) {
        part = PutKey( ON_ADD, i + 1, 2 * GAP + DELETE_W + GAP + i * ( MOVE_W + GAP ), foot, MOVE_W, FOOT_H, i ? ">" : "<" );
        part->edge = ask.row == rows && ask.col == LOWER_KEY_LEFT + i ? CHOSEN : 0;
    }
    PutKey( ON_YES, 0, w - GO_W - GAP, foot, GO_W, FOOT_H, "OK" )->edge = ask.row == rows && ask.col == LOWER_KEY_LEFT + 2 ? CHOSEN : 0;
}

// Fifteen saves, the chosen one below them, and at the foot the two cards.
static void PutSaves( int w, int y, int foot )
{
    int rows = LOWER_SAVES / SAVE_COLS, cellW = ( w - GAP ) / SAVE_COLS, cellH = ( foot - y - SAVE_H - 2 * GAP ) / rows, i;

    cellH = cellH > SAVE_CELL ? SAVE_CELL : cellH;
    y = foot - GAP - SAVE_H - GAP - rows * cellH;
    for ( i = 0; i < LOWER_SAVES; i++ ) {
        pagePart_t *part = Parts_Add( DrawSlot, i, GAP + i % SAVE_COLS * cellW, y + i / SAVE_COLS * cellH, cellW - GAP, cellH - GAP, &ask.saves[i], sizeof( ask.saves[i] ) );

        Parts_Mean( part, ON_ANSWER, i );
        part->edge = i == ask.chosen ? CHOSEN : 0;
        part->isDim = ask.saves[i].isGrey;
    }
    Parts_Add( DrawSave, 0, GAP, foot - GAP - SAVE_H, w - 2 * GAP, SAVE_H, &ask.save, sizeof( ask.save ) )->key += ask.number;
    for ( i = 0; i < 2; i++ ) {
        pagePart_t *part = PutKey( ON_ANSWER, LOWER_SAVES + i, BACK_W + 2 * GAP + i * ( SLOT_W + GAP ), foot, SLOT_W, FOOT_H, i ? PORT_WORD( "Slot 2" ) : PORT_WORD( "Slot 1" ) );

        part->edge = i == ask.card ? PART_HELD : 0;
        part->isDim = !ask.hasCard[i];
        part->key += 2 * part->isDim;
    }
}

/* ===== The page ===== */

static unsigned Key( const lowerSheet_t *to )
{
    int w = to->w / to->by, foot = to->h / to->by - FOOT_H - 1, y = 1;

    LowerAsk_Read( &ask );
    if ( ask.kind == ASK_NONE || ask.kind == ASK_LIST ) {
        ask.kind = ASK_NONE;                    // what is there stays
        return 0;
    }
    Parts_Clear( ASK_OF_IT + ask.kind );
    if ( ask.kind != ASK_COUNT && ask.kind != ASK_SAVES && ( ask.title[0] || ask.beside[0] ) ) {          // there every row counts
        Parts_Add( DrawHead, 0, GAP, y, w - 2 * GAP, HEAD_H, ask.title, sizeof( ask.title ) )->key += Lower_Sum( LOWER_SUM, ask.beside, sizeof( ask.beside ) );
        y += HEAD_H + GAP;
    }
    switch ( ask.kind ) {
    case ASK_COUNT:
        PutCount( w, y, foot );
        break;
    case ASK_CRESTS:
        PutCrests( w, y, foot );
        break;
    case ASK_SAVES:
        PutSaves( w, y, foot );
        break;
    case ASK_NAME:
        PutName( w, y, foot );
        return Parts_Key();
    default:
        PutChoices( w, y, foot );
        break;
    }
    if ( ask.canGoOn ) {                        // the game has told all of it, and waits
        Parts_AddButton( to, ON_YES, w - GO_W - GAP, foot, GO_W, FOOT_H, PORT_WORD( "Next" ) );
    }
    if ( ask.canGoBack || !ask.isReady ) {      // on the first screen of all there is nothing behind it
        PutKey( ON_BACK, 0, GAP, foot, BACK_W, FOOT_H, PORT_WORD( "Back" ) );
    } else if ( StartLine_SettingsButton() ) {
        int wide = (int)strlen( PortWord( "Settings" ) ) * MENU_LETTER_STEP + 10;

        wide = wide > SETTINGS_W ? wide : SETTINGS_W;
        PutKey( ON_KEY, StartLine_SettingsButton(), w - wide - GAP, foot, wide, FOOT_H, PORT_WORD( "Settings" ) );
    }
    return Parts_Key();
}

static lowerStep_t Step( const lowerSheet_t *to )
{
    return ask.kind == ASK_NONE ? STEP_GIVEN_UP : Parts_Step( to );
}

// While the picture is still that of the question before, a finger on it means nothing.
static lowerSpot_t At( const lowerSheet_t *to, int x, int y )
{
    static const lowerSpot_t    nothing;

    return Parts_Shown() == ASK_OF_IT + (unsigned)LowerAsk_Kind() ? Parts_At( to, x, y ) : nothing;
}

const lowerPage_t lowerAskPage = { Key, NULL, Parts_Begin, Step, 30000, NULL, NULL, At };
