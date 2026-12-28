// lowersaves.c -- the screen for the saves (UT0.OVR) for a page on the second screen: which of them, whether to save or load it, and who begins a new game
//
// lowerask.c asks here as for any other question of the game, and a finger is carried out in the same way: the cursor goes to where a finger points, and the game hears the
// button. So reading, writing and every refusal are the game's own work. Whatever stands in a save comes from the list that the game itself has read from the cards.
//
// The part of the program that has this screen (UT0.OVR) is only there while it is open. Its variables are therefore looked at only after Saves_IsOpen has said so
// (cardplaces.h).
#include "common.h"
#include "main/main.h"
#include "main/menu_screen.h"
#include "../include/lower.h"
#include "../include/portwords.h"
#include "cardplaces.h"
#include "lowerask.h"
#include "owntext.h"
#include "words.h"

extern int snprintf( char *text, unsigned size, const char *format, ... );

#define WANTS_UP        0x4000                  // the game's bits, as in lowerask.c
#define WANTS_DOWN      0x8000
#define WANTS_LEFT      0x10000
#define WANTS_RIGHT     0x20000
#define WANTS_YES       0x200000

#define FAILS_FROM      CARD_STEP_ERROR         // of cardStep: it did not work, and the game says so until a button is pressed

s32 Saves_IsOpen( void )
{
    return ( runFlags & RUNF_SCREEN ) && !( runFlags & RUNF_BATTLE ) && screenDepth > 0 && screenStack[screenDepth] == MSCREEN_CARD_SAVE;
}

static s32 IsFormat( void )
{
    return cardScreenState == CARDSTATE_READ && cardMode == CARDMODE_FORMAT;
}

lowerAskKind_t Saves_Kind( void )
{
    return cardScreenState == CARDSTATE_PICK ? ASK_SAVES : ASK_CHOICES;
}

s32 Saves_IsAsking( void )
{
    return IsFormat() || cardScreenState == CARDSTATE_MENU || cardScreenState == CARDSTATE_PICK || cardScreenState == CARDSTATE_ASK || cardScreenState == CARDSTATE_START_CHAR;
}

s32 Saves_WaitsForButton( void )
{
    return cardScreenState == CARDSTATE_RUN && cardStep > FAILS_FROM;
}

s32 Saves_CanGoBack( void )
{
    return Saves_IsAsking() && !( cardScreenState == CARDSTATE_MENU && saveScreenMode == SAVEMODE_START ) && !( cardScreenState == CARDSTATE_START_CHAR && ( demoMode & 2 ) );
}

s32 Saves_Step( void )
{
    return ( cardScreenState & 0x7F ) << 1 | IsFormat();
}

s16 *Saves_Cursor( void )
{
    return cardScreenState == CARDSTATE_MENU ? &cardCursor : cardScreenState == CARDSTATE_START_CHAR ? &startChar : &cardPick;
}

s32 Saves_Answers( void )
{
    return cardScreenState == CARDSTATE_START_CHAR || ( cardScreenState == CARDSTATE_MENU && saveScreenMode == SAVEMODE_START ) ? 3 : 2;
}

// Behind the fifteen saves are the two cards. The game itself moves the cursor on the last step, for it loads that save's picture and frame with it.
s32 Saves_Pick( s32 number, s32 isTaken )
{
    s32 wants = 0;

    if ( number < 0 || number >= CARD_FILES + 2 ) {
        return 0;
    }
    if ( number >= CARD_FILES ) {
        return number == CARD_FILES ? WANTS_UP : WANTS_DOWN;
    }
    if ( number != saveSlot ) {
        saveSlot = number > 0 ? number - 1 : 1;
        wants = number > 0 ? WANTS_RIGHT : WANTS_LEFT;
    }
    return wants | ( isTaken ? WANTS_YES : 0 );
}

/* ===== What is above no longer ===== */

// What the chosen save has in it stays there, and whoever is to begin: the game has nothing else on this screen.
s32 Saves_Takes( const menuPanel_t *panel )
{
    s32 i;

    for ( i = 0; i < 3; i++ ) {
        if ( panel == &startCharPanels[i] ) {
            return i != startChar;
        }
    }
    return panel == &saveSlotsPanel || panel == &saveAskPanel;
}

/* ===== What the game says ===== */

static void PutSave( lowerSave_t *to, const cardSave_t *from )
{
    s32 i;

    to->state = from->state;
    if ( from->state != 1 ) {
        LowerAsk_CopyText( to->place, sizeof( to->place ), OwnText_More( from->state ? MORE_OTHER_DATA : MORE_NO_DATA ), 1 );
        return;
    }
    LowerAsk_CopyText( to->name, LOWER_NAME, from->name, 1 );
    LowerAsk_CopyText( to->place, sizeof( to->place ), placeNames[from->place & 0x7F], 1 );
    to->hours = from->hours;
    to->minutes = from->minutes;
    for ( i = 0; i < PARTY_MOST; i++ ) {        // the faces as Card_DrawSaveScreen has them
        to->looks[i] = from->party[i] == 2 && from->ceciliaLook == 0 ? 3 : from->party[i] < 0 || from->party[i] > 2 ? -1 : from->party[i];
        to->levels[i] = from->levels[i] + 1;
    }
}

static void PutWords( lowerAsk_t *to, const char *name, s32 look )
{
    lowerOption_t *answer = &to->answers[to->count++];

    answer->isThere = 1;
    answer->look = look;
    strncpy( answer->name, name, sizeof( answer->name ) - 1 );
}

// In the game these are pictures with other words: "OK" and "Cancel". A European disc has a "Yes" and a "No" of its language in its shops.
static void PutYesNo( lowerAsk_t *to )
{
    const char  *yes = OwnText_More( MORE_YES ), *no = OwnText_More( MORE_NO );
    char        name[LOWER_HELP];

    LowerAsk_CopyText( name, sizeof( name ), yes && no ? yes : NULL, 1 );
    PutWords( to, name[0] ? name : PortWord( "Yes" ), -1 );
    LowerAsk_CopyText( name, sizeof( name ), yes && no ? no : NULL, 1 );
    PutWords( to, name[0] ? name : PortWord( "No" ), -1 );
}

static void PutCharacters( lowerAsk_t *to )
{
    char    name[LOWER_HELP];
    s32     i;

    LowerAsk_CopyText( to->text, LOWER_TEXT, cardTexts[CARDTEXT_PICK_CHAR], 1 );
    for ( i = 0; i < 3; i++ ) {
        LowerAsk_CopyText( name, sizeof( name ), cardTexts[CARDTEXT_YOUTH + i], 1 );
        PutWords( to, name, Game_GetCharLook( i ) );
    }
}

// The game's two questions are in one text, as it draws them. A European disc has them apart.
static void PutQuestion( lowerAsk_t *to )
{
    const char  *own = OwnText_More( saveScreenMode == SAVEMODE_SAVE ? MORE_ASK_SAVE : MORE_ASK_LOAD );
    char        both[LOWER_HELP];
    s32         i;

    if ( own ) {
        LowerAsk_CopyText( to->text, LOWER_TEXT, own, 1 );
        PutYesNo( to );
        return;
    }
    LowerAsk_CopyText( both, sizeof( both ), cardTexts[CARDTEXT_CONFIRM], 1 );
    i = both[0] ? 11 : 0;
    while ( both[i] == ' ' ) {
        i++;
    }
    if ( saveScreenMode == SAVEMODE_SAVE ) {
        both[both[0] ? 11 : 0] = 0;
        i = 0;
    }
    strncpy( to->text, &both[i], LOWER_TEXT - 1 );
    PutYesNo( to );
}

// That the card is not formatted, and whether it is to be.
static void PutFormat( lowerAsk_t *to )
{
    char text[LOWER_TEXT / 2];

    if ( OwnText_More( MORE_NOT_FORMATTED ) && OwnText_More( MORE_ASK_FORMAT ) ) {
        OwnText_Fill( text, sizeof( text ), OwnText_More( MORE_NOT_FORMATTED ), curCard + 1 );
        snprintf( to->text, LOWER_TEXT, "%s ", text );
        OwnText_Fill( text, sizeof( text ), OwnText_More( MORE_ASK_FORMAT ), curCard + 1 );
        strcat( to->text, text );
    } else {
        LowerAsk_CopyText( to->text, LOWER_TEXT - 16, cardTexts[CARDTEXT_NOT_FORMATTED], 1 );
        strcat( to->text, " Format it?" );
    }
    PutYesNo( to );
}

static void PutSlots( lowerAsk_t *to )
{
    s32 i;

    for ( i = 0; i < CARD_FILES; i++ ) {
        PutSave( &to->saves[i], &cardSaves[saveCard][i] );
        to->saves[i].isGrey = to->saves[i].state < 0 || ( to->saves[i].state == 0 && saveScreenMode != SAVEMODE_SAVE );         // Card_SaveScreenFrame refuses it
    }
    to->chosen = saveSlot;
    to->card = saveCard;
    to->hasCard[0] = cardStatus[0] == CARD_READY;
    to->hasCard[1] = cardStatus[1] == CARD_READY;
}

void Saves_Put( lowerAsk_t *to )
{
    s32 isSave = saveScreenMode == SAVEMODE_SAVE;

    strncpy( to->title, isSave ? PortWord( "Save" ) : PortWord( "Load" ), LOWER_HELP - 1 );
    switch ( cardScreenState ) {
    case CARDSTATE_READ:
        if ( IsFormat() ) {
            PutFormat( to );
        } else {
            LowerAsk_CopyText( to->text, LOWER_TEXT, cardTexts[cardMode == CARDMODE_FORMATTING ? CARDTEXT_FORMATTING : CARDTEXT_CHECKING], 1 );
        }
        break;
    case CARDSTATE_MENU:
        to->title[0] = 0;
        PutWords( to, isSave ? PortWord( "Save" ) : PortWord( "Load" ), -1 );
        if ( saveScreenMode == SAVEMODE_START ) {
            PutWords( to, PortWord( "New game" ), -1 );
        }
        PutWords( to, PortWord( "Memory card" ), -1 );
        break;
    case CARDSTATE_PICK:
        PutSlots( to );
        break;
    case CARDSTATE_ASK:
        PutQuestion( to );
        break;
    case CARDSTATE_START_CHAR:
        to->title[0] = 0;
        PutCharacters( to );
        break;
    default:
        LowerAsk_CopyText( to->text, LOWER_TEXT, cardTexts[( cardStep >= FAILS_FROM ? CARDTEXT_SAVE_FAILED : CARDTEXT_SAVING ) + !isSave], 1 );
        break;
    }
    if ( cardScreenState >= CARDSTATE_PICK && cardScreenState <= CARDSTATE_RUN ) {
        to->hasSave = 1;
        to->number = saveSlot + 1;
        PutSave( &to->save, &cardSaves[saveCard][saveSlot] );
    }
    if ( to->count > 0 ) {
        to->chosen = *Saves_Cursor();
    }
}
