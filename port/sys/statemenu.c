// statemenu.c -- the page "Save states" of the settings menu: saving the game as it is, and loading that
//
// The quick save (quicksave.c) stands apart, at the top, in a window of its own with the button that writes it: it can be loaded and deleted here, and nothing else,
// for only that button writes it. Below it are the player's own: the first line saves a new one, and then come those that are there, the newest first. Each has
// a picture and what a player wants to know of it.
// One that is picked can be loaded, overwritten or deleted; the last two ask once more. A state is made here while the menu is
// open: the game stands still at the very moment that it was opened. Loading one closes the menu, and the game's loop takes it up
// (state.c), from the title as well.
//
// The memory cards have no part in this: their saves are as they were, whatever is kept or taken up here.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "port.h"
#include "../include/controller.h"
#include "portwords.h"
#include "setmenu.h"
#include "statefile.h"

#define VISIBLE         4                       // of the player's own, below their heading
#define NAMES_W         146                     // of the window with the names
#define LOOK_X          ( LIST_X + NAMES_W + 2 )
#define LOOK_W          ( LIST_W - NAMES_W - 2 )
#define PICTURE_W       98                      // as it is drawn; the file has it twice as fine
#define PICTURE_H       73
#define LOOK_H          188                     // down to where the help ends
#define QUICK_H         28                      // the quick save's window
#define OWN_Y           ( LIST_Y + QUICK_H + 2 )
#define OWN_H           ( ( VISIBLE + 1 ) * ROW_H + 16 )
#define HELP_Y          ( OWN_Y + OWN_H + 2 )
#define ROW_Y( i )      ( ( i ) == QUICK ? LIST_Y + 8 : OWN_Y + 11 + ( ( i ) - top + 1 ) * ROW_H )       // of its letters
#define HELP_LINES      4
#define HELP_LETTERS    18                      // of a line
#define MEMBER_H        18                      // of the party: as much of their picture as that
#define LINE_H          13

static stateFile_t  quick;                      // number 0: there is none
static stateFile_t  files[STATE_FILES];         // the newest first
static int          count;

enum { QUICK, NEW, OWN };                       // the rows: the quick save, "Save new state", and from OWN on the files

static int          row, top;                   // top: the first one below the heading, never the quick save
static int          isPicked;                   // the file under the cursor is, and "choice" is in the list for it
static enum { LOAD, OVERWRITE, DELETE, BACK, CHOICES } choices[4];
static int          choiceCount, choice;
static int          sure;                       // it has been asked once
static const char   *cannot;                    // why there can be no state of now
static stateFile_t  ofNow;                      // what the file of one would show
static unsigned char pictureNow[PICTURE_W * 2 * PICTURE_H * 2 * 3];
static char         said[100];                  // instead of the help, until the next press

static struct {
    int             of;                         // the row; -1: none
    int             isKnown;
    momentMember_t  members[3];
} party;                                        // of the state under the cursor

static stateBody_t  body;                       // the one that is taken up

static int IsNewer( const void *a, const void *b )
{
    const stateFile_t *one = a, *other = b;

    if ( one->number && other->number && one->keptAt != other->keptAt ) {
        return one->keptAt < other->keptAt ? 1 : -1;
    }
    return !one->number - !other->number ? !one->number - !other->number : other->number - one->number;
}

static void LookAtFiles( void )
{
    int i;

    for ( i = count = 0; i < STATE_FILES; i++ ) {
        StateFile_Look( i + 1, &files[i] );
        count += files[i].number != 0;
    }
    qsort( files, STATE_FILES, sizeof( *files ), IsNewer );
    StateFile_Look( STATE_QUICK, &quick );
    party.of = -1;
}

static int RowCount( void )
{
    return OWN + count;
}

// The file on a row, or NULL.
static const stateFile_t *FileOn( int i )
{
    return i >= OWN ? &files[i - OWN] : i == QUICK && quick.number ? &quick : NULL;
}

// It is in the state itself, which takes some milliseconds to unpack: only for the one that is looked at.
static void ReadParty( void )
{
    const stateFile_t *file = FileOn( row );

    if ( party.of == row ) {
        return;
    }
    party.of = row;
    party.isKnown = 0;
    if ( file ) {
        party.isKnown = !file->wrong && StateFile_ReadParty( file->number, party.members );
    } else if ( row == NEW && !cannot ) {
        Moment_ReadParty( (const unsigned char *)0x80000000, party.members );
        party.isKnown = 1;
    }
}

static void GoTo( int to )
{
    row = to;
    top = row < top ? row : row >= top + VISIBLE ? row - VISIBLE + 1 : top;
    top = top > RowCount() - VISIBLE ? RowCount() - VISIBLE : top;
    top = top < NEW ? NEW : top;
}

void StateMenu_Open( void )
{
    QuickSave_Finish();
    LookAtFiles();
    cannot = !*StateFiles_Folder() ? PORT_WORD( "There is no folder for them." ) : State_CannotKeep();
    top = row = NEW;
    isPicked = sure = 0;
    if ( cannot && ( count || quick.number ) ) {            // on the title a player wants to load the last one
        row = !count || ( quick.number && quick.keptAt >= files[0].keptAt ) ? QUICK : OWN;
    }
    *said = 0;
    memset( &ofNow, 0, sizeof( ofNow ) );
    if ( !cannot ) {
        ofNow.keptAt = time( NULL );
        Moment_Read( &ofNow.moment );
        SetMenu_ReadPicture( pictureNow, PICTURE_W * 2, PICTURE_H * 2 );
        ofNow.picture = pictureNow;
        ofNow.pictureW = PICTURE_W * 2;
        ofNow.pictureH = PICTURE_H * 2;
    }
}

static void SayWrong( const char *what, const char *why )
{
    snprintf( said, sizeof( said ), "%s %s", PortWord( what ), PortWords_Of( why ) );
    Log_Always( "states: %s %s", what, why );
}

static void Write( int number )
{
    const char  *wrong;
    int         i;

    State_KeepIn( &body );
    wrong = StateFile_Write( number, &body, pictureNow, PICTURE_W * 2, PICTURE_H * 2 );
    LookAtFiles();
    isPicked = 0;
    if ( wrong ) {
        SayWrong( PORT_WORD( "It cannot be saved:" ), wrong );
        GoTo( row );
        return;
    }
    for ( i = 0; i < count && files[i].number != number; i++ ) {
    }
    GoTo( i < count ? OWN + i : NEW );
    snprintf( said, sizeof( said ), "%s", PortWord( "Saved. The memory card is as it was." ) );
}

static void Done( const char *wrong )
{
    if ( wrong ) {
        Log_Always( "states: not taken up: %s", wrong );
    }
}

/* ===== What a press does ===== */

static int CanDo( int what )
{
    const char *wrong = FileOn( row )->wrong;

    return what == LOAD ? !wrong : what == OVERWRITE ? !cannot : 1;
}

// The quick save has no "Overwrite": it is only ever what its button has made. "Back" is there above only: below it has a place of its own.
static void Pick( void )
{
    const stateFile_t *file = FileOn( row );

    choiceCount = 0;
    choices[choiceCount++] = LOAD;
    if ( file->number != STATE_QUICK ) {
        choices[choiceCount++] = OVERWRITE;
    }
    choices[choiceCount++] = DELETE;
    choice = file->wrong ? choiceCount - 1 : 0;
    if ( !SetMenu_IsBelow() ) {
        choices[choiceCount++] = BACK;
    }
    isPicked = 1;
    sure = 0;
}

// asks: loading wants a second press too, as from a finger, which is less sure than a button.
static int PressChoice( int asks )
{
    const stateFile_t   *file = FileOn( row );
    int                 what = choices[choice];
    const char          *wrong;

    if ( !CanDo( what ) ) {
        Sound_Blip( TONE_NO );
        return STATES_STAY;
    }
    Sound_Blip( TONE_CHANGE );
    if ( what == BACK ) {
        isPicked = 0;
        return STATES_STAY;
    }
    if ( what == LOAD && ( sure || !( file->otherMods || asks ) ) ) {
        wrong = StateFile_Read( file->number, &body );
        if ( wrong ) {
            SayWrong( PORT_WORD( "It cannot be loaded:" ), wrong );
            return STATES_STAY;
        }
        Log_Always( "states: state %d is taken up", file->number );
        State_AskTake( &body, Done );
        return STATES_DONE;
    }
    sure = !sure;
    if ( sure ) {                               // the question comes, or it has been answered
        return STATES_STAY;
    }
    if ( what == OVERWRITE ) {
        Write( file->number );
        return STATES_STAY;
    }
    wrong = StateFile_Remove( file->number );
    LookAtFiles();
    isPicked = 0;
    GoTo( row >= RowCount() ? RowCount() - 1 : row );
    if ( wrong ) {
        SayWrong( PORT_WORD( "It cannot be deleted:" ), wrong );
    }
    return STATES_STAY;
}

static void SaveNew( void )
{
    int number = cannot ? 0 : StateFiles_Free();

    Sound_Blip( number ? TONE_CHANGE : TONE_NO );
    if ( number ) {
        Write( number );
    }
}

void StateMenu_PutDown( void )
{
    isPicked = sure = 0;
}

int StateMenu_Press( unsigned pressed )
{
    int by = pressed & BUTTON_UP ? -1 : pressed & BUTTON_DOWN ? 1 : 0;

    if ( SetMenu_IsBelow() && isPicked && !by ) {           // there they stand beside each other
        by = pressed & BUTTON_LEFT ? -1 : pressed & BUTTON_RIGHT ? 1 : 0;
    }

    if ( pressed ) {
        *said = 0;
    }
    if ( pressed & BUTTON_CIRCLE ) {
        if ( !isPicked ) {
            return STATES_BACK;
        }
        isPicked = sure = 0;
        Sound_Blip( TONE_CHANGE );
    } else if ( by && isPicked ) {
        choice = ( choice + by + choiceCount ) % choiceCount;
        sure = 0;
        Sound_Blip( TONE_MOVE );
    } else if ( by ) {
        GoTo( ( row + by + RowCount() ) % RowCount() );
        Sound_Blip( TONE_MOVE );
    } else if ( pressed & ( BUTTON_LEFT | BUTTON_RIGHT | BUTTON_L1 | BUTTON_R1 ) && !isPicked ) {
        GoTo( SetMenu_PageJump( row, pressed & ( BUTTON_LEFT | BUTTON_L1 ) ? -1 : 1, RowCount(), VISIBLE ) );
        Sound_Blip( TONE_MOVE );
    } else if ( pressed & BUTTON_CROSS && isPicked ) {
        return PressChoice( 0 );
    } else if ( pressed & BUTTON_CROSS && FileOn( row ) ) {
        Pick();
        Sound_Blip( TONE_CHANGE );
    } else if ( pressed & BUTTON_CROSS && row == QUICK ) {
        Sound_Blip( TONE_NO );
    } else if ( pressed & BUTTON_CROSS ) {
        SaveNew();
    }
    return STATES_STAY;
}

/* ===== What there is to read ===== */

static const char *NameOf( const stateFile_t *file )
{
    static char name[32];

    if ( file->number == STATE_QUICK ) {
        return PortWord( "Quick save" );
    }
    if ( file->moment.place[0] ) {
        return file->moment.place;
    }
    snprintf( name, sizeof( name ), PortWord( "State %d" ), file->number );
    return name;
}

// What there is to read about the row, or the choice, under the cursor.
static void WriteHelp( char *text, int size )
{
    static const char *const    help[CHOICES] = {
        [LOAD] = PORT_WORD( "The game goes on from there. What you have not saved is lost." ),
        [OVERWRITE] = PORT_WORD( "The game as it is now takes the place of this state." ),
        [DELETE] = PORT_WORD( "This state is gone then." ),
        [BACK] = PORT_WORD( "Back to the list." )
    };
    const stateFile_t           *file = FileOn( row );
    const char                  *wrong = file ? file->wrong : NULL;
    int                         what = isPicked ? choices[choice] : BACK;

    if ( *said ) {
        snprintf( text, size, "%s", said );
    } else if ( isPicked && !CanDo( what ) ) {
        snprintf( text, size, "%s %s", PortWord( what == LOAD ? "It cannot be loaded:" : PORT_WORD( "There can be no state now:" ) ), PortWords_Of( what == LOAD ? wrong : cannot ) );
    } else if ( isPicked && what == LOAD && file->otherMods ) {
        snprintf( text, size, "%s", PortWord( "Other mods were on then. Some of the game stays as it was with those." ) );
    } else if ( isPicked ) {
        snprintf( text, size, "%s", PortWord( help[what] ) );
    } else if ( wrong ) {
        snprintf( text, size, "%s%s %s", PortWords_Of( wrong ), wrong[strlen( wrong ) - 1] == '.' ? "" : ".", PortWord( "You can delete it." ) );
    } else if ( row == QUICK ) {
        snprintf( text, size, "%s", !file ? PortWord( "None yet. Its button makes one while you play." )
                                          : PortWord( "Only its button makes a new one, in its place." ) );
    } else if ( file ) {
        snprintf( text, size, "%s", PortWord( "Load it, overwrite it or delete it." ) );
    } else if ( cannot ) {
        snprintf( text, size, "%s %s", PortWord( "There can be no state now:" ), PortWords_Of( cannot ) );
    } else if ( count == STATE_FILES ) {
        snprintf( text, size, "%s", PortWord( "There is no room for another. Overwrite one, or delete one." ) );
    } else {
        snprintf( text, size, "%s", PortWord( "Saves the game as it is now. You can load it at any time." ) );
    }
}

/* ===== The same page below (port/sys/lowerport.c) ===== */

// The two headings are things there: above the quick save, and above the player's own.
#define ITEM_OF( row )  ( ( row ) == QUICK ? 1 : ( row ) + 2 )
#define ROW_OF( item )  ( ( item ) == 1 ? QUICK : ( item ) - 2 )

static void ReadPage( viewPage_t *to )
{
    static const char *const    names[CHOICES] = { PORT_WORD( "Load" ), PORT_WORD( "Overwrite" ), PORT_WORD( "Delete" ), PORT_WORD( "Back" ) };
    static const char *const    again[CHOICES] = { PORT_WORD( "to load" ), PORT_WORD( "to save" ), PORT_WORD( "to delete" ) };
    const stateFile_t           *file = FileOn( row );
    int                         i;

    to->which = 1000;
    snprintf( to->title, sizeof( to->title ), "%s", PortWord( "Save states" ) );
    to->count = ITEM_OF( RowCount() );
    to->row = ITEM_OF( row );
    to->helpLines = 2;
    WriteHelp( to->help, sizeof( to->help ) );
    if ( row == NEW ) {
        to->deedCount = 1;
        to->deeds[0].name = PortWord( "Save" );
        to->deeds[0].isDark = cannot || count == STATE_FILES;
    }
    for ( i = LOAD; file && i <= DELETE; i++ ) {
        if ( i != OVERWRITE || row != QUICK ) {
            int isIt = isPicked && choices[choice] == i;

            to->deeds[to->deedCount].name = PortWord( names[i] );
            to->deeds[to->deedCount].again = PortWord( again[i] );
            to->deeds[to->deedCount].isDark = !CanDo( i );
            to->deeds[to->deedCount].isChosen = isIt;
            to->deeds[to->deedCount++].isArmed = isIt && sure;
        }
    }
}

static void WriteMoment( const stateFile_t *file, char *to, int size )
{
    const moment_t  *moment = &file->moment;
    time_t          keptAt = file->keptAt;
    char            levels[24] = "", at[24];
    int             i, n = 0;

    for ( i = 0; i < 3; i++ ) {
        if ( moment->levels[i] ) {
            n += snprintf( &levels[n], sizeof( levels ) - n, "%s %d", n ? "," : PortWord( "LV" ), moment->levels[i] );
        }
    }
    PortWords_Date( at, sizeof( at ), keptAt, DATE_AND_TIME );
    n = snprintf( to, size, "%s%s", levels, *levels ? ", " : "" );
    n += moment->inBattle ? snprintf( to + n, size - n, "%s", PortWord( "in a battle" ) ) : snprintf( to + n, size - n, PortWord( "%d Gella" ), moment->gella );
    n += snprintf( to + n, size - n, "\n" );
    snprintf( to + n, size - n, PortWord( "Played %d:%02d, %s" ), moment->seconds / 3600, moment->seconds / 60 % 60, at );
}

static void ReadItem( int item, viewItem_t *to )
{
    int                 at = ROW_OF( item ), number = quickSaveButtons[0] ? quickSaveButtons[0] : quickSaveButtons[1];
    const stateFile_t   *file = FileOn( at );

    if ( item == 0 || item == 2 ) {
        to->kind = VIEW_HEADING;
        snprintf( to->name, sizeof( to->name ), "%s", item ? PortWord( "Saved by you" ) : PortWord( "Quick save" ) );
        to->buttons[0] = item ? 0 : number;
        if ( item ) {
            snprintf( to->word, sizeof( to->word ), PortWord( "%d of %d" ), count, STATE_FILES );
        }
        return;
    }
    to->kind = VIEW_STATE;
    to->isSpecial = at == QUICK;
    if ( at == NEW ) {
        snprintf( to->name, sizeof( to->name ), "%s", PortWord( "Save new state" ) );
        to->isDark = cannot || count == STATE_FILES;
        file = cannot ? NULL : &ofNow;
    } else if ( !file ) {
        snprintf( to->name, sizeof( to->name ), "%s", PortWord( "No quick save" ) );
        to->isDark = 1;
    } else {
        snprintf( to->name, sizeof( to->name ), "%s", at == QUICK && file->moment.place[0] ? file->moment.place : NameOf( file ) );
        to->isDark = file->wrong != NULL;
    }
    if ( file && file->wrong ) {
        snprintf( to->text, sizeof( to->text ), "%s", PortWords_Of( file->wrong ) );
    } else if ( file ) {
        WriteMoment( file, to->text, sizeof( to->text ) );
        to->picture = file->pictureW && file->pictureH ? file->picture : NULL;
        to->pictureW = file->pictureW;
        to->pictureH = file->pictureH;
        to->stamp = file->keptAt ^ file->number << 24;
    } else {
        snprintf( to->text, sizeof( to->text ), "%s", at == QUICK ? PortWord( "Its button makes one while you play." ) : PortWords_Of( cannot ) );
    }
}

static int Choose( int item )
{
    GoTo( ROW_OF( item ) );
    *said = 0;
    isPicked = sure = 0;
    Sound_Blip( TONE_MOVE );
    return STATES_STAY;
}

static int PressItem( int item )
{
    Choose( item );
    return StateMenu_Press( BUTTON_CROSS );
}

static int Do( int deed )
{
    int isSame = isPicked && choice == deed;

    if ( row == NEW ) {
        *said = 0;
        SaveNew();
        return STATES_STAY;
    }
    if ( !FileOn( row ) ) {
        return STATES_STAY;
    }
    *said = 0;
    if ( !isPicked ) {
        Pick();
    }
    if ( !isSame ) {
        choice = deed;
        sure = 0;
    }
    return PressChoice( 1 );
}

const menuView_t stateMenuView = { ReadPage, ReadItem, NULL, Choose, PressItem, NULL, Do };

/* ===== Drawing ===== */

// The party as on the game's save screen: each with a picture, the name the player gave and the level. How far down it went.
static int DrawParty( const moment_t *moment, int x, int y )
{
    char    text[16];
    int     i;

    ReadParty();
    for ( i = 0; i < 3; i++ ) {
        int level = party.isKnown ? party.members[i].level : moment->levels[i];

        if ( !level ) {
            continue;
        }
        if ( party.isKnown ) {
            SetMenu_DrawFace( x, y, party.members[i].look, MEMBER_H - 1 );
            SetMenu_DrawText( x + FACE_W + 4, y + 4, WHITE, party.members[i].name );
        }
        snprintf( text, sizeof( text ), PortWord( "LV%2d" ), level );
        SetMenu_DrawText( LOOK_X + LOOK_W - 8 - strlen( text ) * MENU_LETTER_STEP, y + 4, WHITE, text );
        y += MEMBER_H;
    }
    return y;
}

static void DrawFile( const stateFile_t *file )
{
    const moment_t  *moment = &file->moment;
    int             x = LOOK_X + 8, y = LIST_Y + 8;
    time_t          keptAt = file->keptAt;
    char            text[40];

    if ( !file->picture || !file->pictureW || !file->pictureH ) {
        return;
    }
    SetMenu_DrawPicture( LOOK_X + ( LOOK_W - PICTURE_W ) / 2, y, PICTURE_W, PICTURE_H, file->picture, file->pictureW, file->pictureH );
    y = DrawParty( moment, x, y + PICTURE_H + 3 ) + 2;
    snprintf( text, sizeof( text ), PortWord( "Played %d:%02d" ), moment->seconds / 3600, moment->seconds / 60 % 60 );
    SetMenu_DrawText( x, y, WHITE, text );
    snprintf( text, sizeof( text ), PortWord( "%d Gella" ), moment->gella );
    SetMenu_DrawText( x, y + LINE_H, WHITE, moment->inBattle ? PortWord( "In a battle" ) : text );
    PortWords_Date( text, sizeof( text ), keptAt, DATE_AND_TIME );
    SetMenu_DrawText( x, y + 2 * LINE_H, WHITE, text );
}

static void DrawHelp( void )
{
    char    text[100];
    int     x;

    SetMenu_DrawWindow( LIST_X, HELP_Y, NAMES_W, LIST_Y + LOOK_H - HELP_Y );
    if ( !*said && !isPicked && row >= OWN && !FileOn( row )->wrong ) {         // the two symbols stand in a line of their own
        x = LIST_X + 12 + SetMenu_DrawSymbol( LIST_X + 10, HELP_Y + 6, SYMBOL_CROSS );
        SetMenu_DrawText( x, HELP_Y + 6, WHITE, x > LIST_X + 28 ? PortWord( "Load it," ) : PortWord( "Load this one," ) );       // a wide one leaves less room
        x = LIST_X + 28;
        SetMenu_DrawText( x, HELP_Y + 6 + LINE_H, WHITE, PortWord( "overwrite it" ) );
        SetMenu_DrawText( x, HELP_Y + 6 + 2 * LINE_H, WHITE, PortWord( "or delete it." ) );
        return;
    }
    WriteHelp( text, sizeof( text ) );
    SetMenu_DrawLines( LIST_X + 10, HELP_Y + 6, HELP_LINES, HELP_LETTERS, text );
}

// The quick save's own window: what it is, and the button that makes it. Grey: there is none.
static void DrawQuick( int frame )
{
    int number = quickSaveButtons[0] ? quickSaveButtons[0] : quickSaveButtons[1];

    SetMenu_DrawWindow( LIST_X, LIST_Y, NAMES_W, QUICK_H );
    if ( row == QUICK ) {
        SetMenu_DrawCursor( LIST_X + 8, ROW_Y( QUICK ) - 1, NAMES_W - 16, frame );
    }
    SetMenu_DrawText( LIST_X + 14, ROW_Y( QUICK ), !quick.number || quick.wrong ? GREY : HEADING_COLOUR, quick.number ? PortWord( "Quick save" ) : PortWord_As( "No quick save", PORT_WORD( "No quick save (list)" ) ) );
    if ( number ) {
        SetMenu_DrawButton( LIST_X + NAMES_W - 10, ROW_Y( QUICK ), number );
    }
}

static void DrawPicked( int frame )
{
    static const char *const    names[CHOICES] = { PORT_WORD( "Load" ), PORT_WORD( "Overwrite" ), PORT_WORD( "Delete" ), PORT_WORD( "Back" ) };
    int                         y = LIST_Y + 11 + 2 * ROW_H, i;

    SetMenu_DrawWindow( LIST_X, LIST_Y, NAMES_W, HELP_Y - 2 - LIST_Y );
    SetMenu_DrawText( LIST_X + 14, LIST_Y + 11, HEADING_COLOUR, NameOf( FileOn( row ) ) );
    SetMenu_DrawCursor( LIST_X + 8, y - 1 + choice * ROW_H, NAMES_W - 16, frame );
    for ( i = 0; i < choiceCount; i++ ) {
        SetMenu_DrawText( LIST_X + 14, y + i * ROW_H, CanDo( choices[i] ) ? WHITE : GREY, i == choice && sure ? PortWord( "Press again" ) : PortWord( names[choices[i]] ) );
    }
}

static void DrawOwn( int frame )
{
    int i;

    SetMenu_DrawWindow( LIST_X, OWN_Y, NAMES_W, OWN_H );
    SetMenu_DrawText( LIST_X + 14, OWN_Y + 8, HEADING_COLOUR, PortWord( "Saved by you" ) );
    for ( i = 8; i < NAMES_W - 8; i++ ) {
        SetMenu_Dot( LIST_X + i, OWN_Y + 21, 0x101010, MIX );
        SetMenu_Dot( LIST_X + i, OWN_Y + 22, 0x808080, MIX );
    }
    if ( row != QUICK ) {
        SetMenu_DrawCursor( LIST_X + 8, ROW_Y( row ) - 1, NAMES_W - 16, frame );
    }
    for ( i = top; i < RowCount() && i < top + VISIBLE; i++ ) {
        int isGood = i >= OWN ? !files[i - OWN].wrong : !cannot && count < STATE_FILES;

        SetMenu_DrawText( LIST_X + 14, ROW_Y( i ), isGood ? WHITE : GREY, i >= OWN ? NameOf( &files[i - OWN] ) : PortWord( "Save new state" ) );
    }
    if ( top > NEW ) {
        SetMenu_DrawArrow( LIST_X + NAMES_W - 16, OWN_Y + 13, 1 );
    }
    if ( top + VISIBLE < RowCount() ) {
        SetMenu_DrawArrow( LIST_X + NAMES_W / 2, OWN_Y + OWN_H - 7, 0 );
    }
}

void StateMenu_Draw( int frame )
{
    char    text[32];

    snprintf( text, sizeof( text ), PortWord( "%d of %d" ), count, STATE_FILES );
    SetMenu_DrawText( LIST_X + LIST_W - 14 - strlen( text ) * MENU_LETTER_STEP, 12, WHITE, text );
    SetMenu_DrawWindow( LOOK_X, LIST_Y, LOOK_W, LOOK_H );
    if ( isPicked ) {
        DrawPicked( frame );
    } else {
        DrawQuick( frame );
        DrawOwn( frame );
    }
    if ( FileOn( row ) ) {
        DrawFile( FileOn( row ) );
    } else if ( row == NEW ) {
        DrawFile( &ofNow );
    }
    DrawHelp();
}
