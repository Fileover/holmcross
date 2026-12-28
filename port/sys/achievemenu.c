// achievemenu.c -- two pages about achievements (achieve.c): "Achievements", the list and nothing else, which the main menu's icon opens too,
//                  and "RetroAchievements" in the settings: on and off, and who is logged in
//
// Nothing here waits for the server: a question goes on its way, and the page shows what has come of it.
//
// On the second screen (menuview.h) a name and a password are typed on a real keyboard, or on Android's own, which comes by itself. For whoever has neither there is still the
// drawn one of typing.c, above.
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "port.h"
#include "../include/controller.h"
#include "setmenu.h"
#include "portwords.h"
#include "achieve.h"
#include "net.h"
#include "typing.h"

#define VISIBLE         8                       // of the first window, as on the other pages
#define HELP_Y          ( LIST_Y + VISIBLE * ROW_H + 16 + 4 )
#define TEXT_LETTERS    37                      // of a line
#define VALUE_X         152

typedef enum { ROW_SWITCH, ROW_LOG_IN, ROW_LOG_OUT, ROW_BACK, ROWS } rowKind_t;

static enum { MAIN, NAME, PASSWORD, LIST } view;
static rowKind_t    rows[ROWS];
static int          rowCount, row;
static int          sure;                       // "Log out" has been picked once

static char         name[40], password[130];
static int          usesDrawn;                  // the drawn keyboard, for typing below
enum { DEED_DRAWN, DEED_NEXT, TYPING_DEEDS };   // below: the buttons then,
static int          typingDeed;                 // and which of them the cursor is on

static const achieveOne_t   *list;
static int                  listCount, listRow, listTop;

/* ===== "RetroAchievements" ===== */

static void MakeRows( void )
{
    rowKind_t       at = rowCount ? rows[row] : ROW_SWITCH;
    achieveLook_t   look;
    int             i;

    Achieve_Look( &look );
    rowCount = 0;
    rows[rowCount++] = ROW_SWITCH;
    if ( achievements && look.state == ACHIEVE_OUT ) {
        rows[rowCount++] = ROW_LOG_IN;
    }
    if ( achievements && *look.name ) {
        rows[rowCount++] = ROW_LOG_OUT;
    }
    rows[rowCount++] = ROW_BACK;
    for ( i = row = 0; i < rowCount; i++ ) {
        row = rows[i] == at ? i : row;
    }
}

static int SettingNumber( void )
{
    int i;

    for ( i = 0; Settings_Get( i )->value != &achievements; i++ ) {
    }
    return i;
}

void AchieveMenu_Open( int isList )
{
    view = isList ? LIST : MAIN;
    rowCount = sure = 0;
    listCount = listRow = listTop = 0;
    if ( isList ) {
        listCount = Achieve_List( &list );
    } else {
        MakeRows();
    }
}

static int PressMain( unsigned pressed )
{
    int by = pressed & BUTTON_UP ? -1 : pressed & BUTTON_DOWN ? 1 : 0;

    MakeRows();
    if ( pressed & BUTTON_CIRCLE || ( pressed & BUTTON_CROSS && rows[row] == ROW_BACK ) ) {
        return STATES_BACK;
    }
    if ( by ) {
        int all = rowCount - SetMenu_IsBelow();             // there "Back" is not in the list

        row = ( row + by + all ) % all;
        sure = 0;
        Sound_Blip( TONE_MOVE );
        return STATES_STAY;
    }
    if ( rows[row] == ROW_SWITCH && pressed & ( BUTTON_LEFT | BUTTON_RIGHT | BUTTON_CROSS ) ) {
        Settings_Set( SettingNumber(), !achievements );
        Sound_Blip( TONE_CHANGE );
        return STATES_STAY;
    }
    if ( !( pressed & BUTTON_CROSS ) ) {
        return STATES_STAY;
    }
    Sound_Blip( TONE_CHANGE );
    if ( rows[row] == ROW_LOG_IN ) {
        view = NAME;
        usesDrawn = 0;
        typingDeed = DEED_NEXT;
        Typing_Open( PortWord( "Your name at RetroAchievements" ), name, sizeof( name ), 0, PortWord( "Next" ) );
    } else if ( rows[row] == ROW_LOG_OUT ) {
        if ( sure ) {
            Achieve_LogOut();
        }
        sure = !sure;
    }
    return STATES_STAY;
}

static void EndTyping( int does );

// Without the drawn keys: only the letters of a keyboard, and the buttons at the bottom.
static void PressTypingBelow( unsigned pressed )
{
    if ( Typing_Letters() ) {
        typingDeed = DEED_NEXT;
    }
    if ( pressed & ( BUTTON_LEFT | BUTTON_RIGHT ) ) {
        typingDeed = !typingDeed;
        Sound_Blip( TONE_MOVE );
    } else if ( pressed & BUTTON_CROSS && typingDeed == DEED_DRAWN ) {
        usesDrawn = 1;
        Sound_Blip( TONE_CHANGE );
    } else if ( pressed & BUTTON_CIRCLE ) {
        EndTyping( TYPING_BACK );
    } else if ( pressed & ( BUTTON_CROSS | BUTTON_START ) ) {
        EndTyping( Typing_GoOn() );
    }
}

static void PressTyping( unsigned pressed )
{
    if ( SetMenu_IsBelow() && !usesDrawn ) {
        PressTypingBelow( pressed );
    } else {
        EndTyping( Typing_Press( pressed ) );
    }
}

static void EndTyping( int does )
{
    if ( does == TYPING_GOES_ON ) {
        return;
    }
    Typing_Close();
    if ( view == NAME && does == TYPING_DONE ) {
        view = PASSWORD;
        Typing_Open( PortWord( "The password. It is not kept." ), password, sizeof( password ), 1, PortWord_As( "Log in", PORT_WORD( "Log in (key)" ) ) );
        return;
    }
    if ( view == PASSWORD && does == TYPING_DONE ) {
        Achieve_LogIn( name, password );
    }
    if ( view == PASSWORD && does == TYPING_BACK ) {
        view = NAME;
        Typing_Open( PortWord( "Your name at RetroAchievements" ), name, sizeof( name ), 0, PortWord( "Next" ) );
    } else {
        view = MAIN;
    }
    Net_Wipe( password, sizeof( password ) );
}

/* ===== "Achievements" ===== */

#define LIST_ROWS       6
#define DETAILS_Y       ( LIST_Y + LIST_ROWS * ROW_H + 16 + 4 )
#define DETAIL_LINES    4

static int PressList( unsigned pressed )
{
    int to = listRow;

    if ( pressed & BUTTON_CIRCLE ) {
        return STATES_BACK;
    }
    if ( !listCount ) {                         // the server may have answered since
        listCount = Achieve_List( &list );
        return STATES_STAY;
    }
    if ( pressed & ( BUTTON_UP | BUTTON_DOWN ) ) {
        to = ( to + ( pressed & BUTTON_UP ? -1 : 1 ) + listCount ) % listCount;
    } else if ( pressed & ( BUTTON_LEFT | BUTTON_RIGHT | BUTTON_L1 | BUTTON_R1 ) ) {
        to = SetMenu_PageJump( to, pressed & ( BUTTON_LEFT | BUTTON_L1 ) ? -1 : 1, listCount, LIST_ROWS );
    } else {
        return STATES_STAY;
    }
    listRow = to;
    listTop = listRow < listTop ? listRow : listRow >= listTop + LIST_ROWS ? listRow - LIST_ROWS + 1 : listTop;
    Sound_Blip( TONE_MOVE );
    return STATES_STAY;
}

// STATES_STAY or STATES_BACK, as the page of the save states.
int AchieveMenu_Press( unsigned pressed )
{
    if ( view == MAIN ) {
        return PressMain( pressed );
    }
    if ( view == LIST ) {
        return PressList( pressed );
    }
    PressTyping( pressed );
    return STATES_STAY;
}

// The menu closes, maybe in the middle of a line.
void AchieveMenu_Close( void )
{
    if ( view == NAME || view == PASSWORD ) {
        Typing_Close();
    }
    Net_Wipe( password, sizeof( password ) );
    view = MAIN;
}

/* ===== What there is to read ===== */

static const char *NameOf( rowKind_t kind )
{
    static const char *const names[ROWS] = { "RetroAchievements", PORT_WORD( "Log in" ), PORT_WORD( "Log out" ), PORT_WORD( "Back" ) };

    return PortWord( names[kind] );
}

// Two lines about the row under the cursor.
static const char *const *HelpOf( rowKind_t kind )
{
    static const char *const help[ROWS][2] = {
        { "What you achieve counts for your", "account at retroachievements.org." },
        { "With the name and the password that", "you have there." },
        { "This computer forgets your name. What", "has not been sent is lost." },
        { "Back to where you came from.", "" }
    };
    static const char *const given[2] = { "The command line sets this. A change", "here lasts until the next start." };

    return kind == ROW_SWITCH && Settings_IsGiven( SettingNumber() ) ? given : help[kind];
}

static void WriteState( const achieveLook_t *look, char *text, int size )
{
    switch ( look->state ) {
    case ACHIEVE_OUT:
        snprintf( text, size, "%s", look->problem ? PortWords_Of( look->problem ) : PortWord( "Nobody is logged in." ) );
        break;
    case ACHIEVE_ASKS:
        snprintf( text, size, "%s", PortWord( "The server is asked." ) );
        break;
    case ACHIEVE_AWAY:
        snprintf( text, size, "%s", PortWord( "The server cannot be reached now. It is asked again by itself." ) );
        break;
    case ACHIEVE_UNKNOWN:
        snprintf( text, size, "%s", PortWord( "The server does not know this disc." ) );
        break;
    case ACHIEVE_IN:
        snprintf( text, size, PortWord( "%d of %d earned, %d of %d points" ), look->earned, look->count, look->pointsEarned, look->points );
        break;
    }
}

// Why there is no list.
static void WriteNoList( char *text, int size )
{
    achieveLook_t look;

    Achieve_Look( &look );
    *text = 0;
    if ( !achievements ) {
        snprintf( text, size, "%s", PortWord( "RetroAchievements are switched off." ) );
    } else {
        WriteState( &look, text, size );
    }
}

// And where to go for one, or NULL.
static const char *WayToList( void )
{
    achieveLook_t look;

    Achieve_Look( &look );
    return !achievements || look.state == ACHIEVE_OUT
           ? PortWord( "You switch them on and log in at \"RetroAchievements\", in the settings (Options, Settings)." ) : NULL;
}

static void WriteCount( char *text, int size )
{
    int earned = 0, i;

    for ( i = 0; i < listCount; i++ ) {
        earned += list[i].isEarned != 0;
    }
    snprintf( text, size, PortWord( "%d of %d earned" ), earned, listCount );
}

// The line above the text of one: its points, and how far it is.
static void WriteDetails( const achieveOne_t *one, char *text, int size )
{
    int     i = snprintf( text, size, "(%d)", one->points );

    if ( one->isEarned && one->earnedAt ) {
        i += snprintf( text + i, size - i, " %s ", PortWord( "Earned" ) );
        PortWords_Date( text + i, size - i, one->earnedAt, DATE_AND_YEAR );
    } else if ( one->isEarned || one->isUnsupported || *one->progress ) {
        snprintf( text + i, size - i, " %s", one->isEarned ? PortWord( "Earned" ) : one->isUnsupported ? PortWord( "Not possible here" ) : one->progress );
    }
}

/* ===== The same pages below (port/sys/lowerport.c) ===== */

static void ReadMain( viewPage_t *to )
{
    char lines[2][64];

    MakeRows();
    PortWords_Help( HelpOf( rows[row] ), lines );
    to->which = 1100;
    snprintf( to->title, sizeof( to->title ), "RetroAchievements" );
    to->count = rowCount;                       // instead of "Back", which has its place, there is how it stands
    to->row = row;
    snprintf( to->help, sizeof( to->help ), "%s %s", lines[0], lines[1] );
}

static void ReadMainItem( int i, viewItem_t *to )
{
    achieveLook_t   look;
    int             n = 0;

    snprintf( to->name, sizeof( to->name ), "%s", NameOf( rows[i] ) );
    if ( rows[i] == ROW_SWITCH ) {
        to->kind = VIEW_SWITCH;
        to->value = achievements;
    } else if ( rows[i] != ROW_BACK ) {
        to->kind = VIEW_PRESS;
        to->isArmed = i == row && sure;
        snprintf( to->word, sizeof( to->word ), "%s", to->isArmed ? PortWord( "Press again" ) : "" );
    } else {
        to->kind = VIEW_TEXT;
        Achieve_Look( &look );
        if ( achievements && *look.name ) {
            n = snprintf( to->text, sizeof( to->text ), PortWord( "Logged in as %.20s" ), look.name );
            n += snprintf( to->text + n, sizeof( to->text ) - n, "\n" );
        }
        if ( achievements ) {
            WriteState( &look, to->text + n, sizeof( to->text ) - n );
            n = strlen( to->text );
            snprintf( to->text + n, sizeof( to->text ) - n, "%s%s", look.waits ? "\n" : "", look.waits ? PortWord( "Not everything has been sent yet." ) : "" );
        }
    }
}

static int ChooseMain( int i )
{
    row = i;
    sure = 0;
    Sound_Blip( TONE_MOVE );
    return STATES_STAY;
}

static int PressMainItem( int i )
{
    sure = sure && i == row;
    row = i;
    return PressMain( BUTTON_CROSS );
}

static int SetMain( int i, int value )
{
    return value == achievements ? STATES_STAY : PressMainItem( i );
}

static void ReadTyping( viewPage_t *to )
{
    static const char *const names[TYPING_DEEDS] = { PORT_WORD( "Other keys" ), PORT_WORD( "Next" ) };
    int                      i;

    to->which = view == NAME ? 1101 : 1102;
    snprintf( to->title, sizeof( to->title ), "%s", PortWord( "Log in" ) );
    to->count = 1;
    to->row = -1;
    snprintf( to->help, sizeof( to->help ), "%s", PortWord( "Type it on the keyboard. Without one: \"Other keys\", above." ) );
    to->helpLines = 2;
    to->deedCount = TYPING_DEEDS;
    for ( i = 0; i < TYPING_DEEDS; i++ ) {
        to->deeds[i].name = i == DEED_NEXT && view == PASSWORD ? PortWord_As( "Log in", PORT_WORD( "Log in (key)" ) ) : PortWord( names[i] );
        to->deeds[i].isChosen = typingDeed == i;
    }
    to->deeds[DEED_NEXT].isDark = !*( view == NAME ? name : password );
}

// The password is never more than stars, here as on the drawn keyboard.
static void ReadTypingItem( int i, viewItem_t *to )
{
    (void)i;
    to->kind = VIEW_LINE;
    snprintf( to->name, sizeof( to->name ), "%s", Typing_Label() );
    Typing_WriteLine( to->text, sizeof( to->text ) );
}

static int ChooseTyping( int i )
{
    (void)i;
    Window_TakeText( 1 );                       // a finger on the line: Android's keyboard may have been sent away
    return STATES_STAY;
}

static int DoTyping( int deed )
{
    typingDeed = deed;
    PressTypingBelow( BUTTON_CROSS );
    return STATES_STAY;
}

static void ReadList( viewPage_t *to )
{
    const achieveOne_t *one = listCount ? &list[listRow] : NULL;
    char               details[80];
    const char         *rest;

    to->which = 1103;
    snprintf( to->title, sizeof( to->title ), "%s", PortWord( "Achievements" ) );
    to->count = one ? listCount : 1;
    to->row = one ? listRow : -1;
    if ( one ) {
        WriteCount( to->right, sizeof( to->right ) );
        WriteDetails( one, details, sizeof( details ) );
        rest = strchr( details, ' ' );          // without the points, which stand in the list
        snprintf( to->help, sizeof( to->help ), "%s%s%s", rest ? rest + 1 : "", rest ? "\n" : "", one->text );
        to->helpLines = 4;
    } else if ( WayToList() ) {
        snprintf( to->help, sizeof( to->help ), "%s", WayToList() );
        to->helpLines = 4;
    }
}

static void ReadListItem( int i, viewItem_t *to )
{
    if ( !listCount ) {
        to->kind = VIEW_TEXT;
        WriteNoList( to->text, sizeof( to->text ) );
        return;
    }
    to->kind = VIEW_ACHIEVEMENT;
    snprintf( to->name, sizeof( to->name ), "%s", list[i].title );
    snprintf( to->word, sizeof( to->word ), "%d", list[i].points );
    to->value = list[i].isEarned != 0;
    to->isDark = list[i].isUnsupported;
}

static int ChooseOne( int i )
{
    listRow = i;
    listTop = listRow < listTop ? listRow : listRow >= listTop + LIST_ROWS ? listRow - LIST_ROWS + 1 : listTop;
    Sound_Blip( TONE_MOVE );
    return STATES_STAY;
}

const menuView_t *AchieveMenu_View( void )
{
    static const menuView_t main = { ReadMain, ReadMainItem, NULL, ChooseMain, PressMainItem, SetMain, NULL };
    static const menuView_t typing = { ReadTyping, ReadTypingItem, NULL, ChooseTyping, ChooseTyping, NULL, DoTyping };
    static const menuView_t ones = { ReadList, ReadListItem, NULL, ChooseOne, ChooseOne, NULL, NULL };

    return view == LIST ? &ones : view == MAIN ? &main : usesDrawn ? NULL : &typing;
}

/* ===== Drawing ===== */

static void DrawState( const achieveLook_t *look )
{
    char    text[100] = "", more[40];
    int     y = LIST_Y + 11 + 5 * ROW_H - 4;

    if ( !achievements ) {
        return;
    }
    WriteState( look, text, sizeof( text ) );
    if ( *look->name ) {
        snprintf( more, sizeof( more ), PortWord( "Logged in as %.20s" ), look->name );
        SetMenu_DrawText( LIST_X + 14, y, WHITE, more );
        y += 13;
    }
    SetMenu_DrawLines( LIST_X + 14, y, 2, TEXT_LETTERS, text );
    if ( look->waits ) {
        SetMenu_DrawText( LIST_X + 14, y + 13, WHITE, PortWord( "Not everything has been sent yet." ) );
    }
}

static void DrawMain( int frame )
{
    char                lines[2][64];
    achieveLook_t       look;
    int                 i;

    MakeRows();
    Achieve_Look( &look );
    SetMenu_DrawWindow( LIST_X, LIST_Y, LIST_W, VISIBLE * ROW_H + 16 );
    SetMenu_DrawCursor( LIST_X + 8, LIST_Y + 10 + row * ROW_H, LIST_W - 16, frame );
    for ( i = 0; i < rowCount; i++ ) {
        int y = LIST_Y + 11 + i * ROW_H;

        SetMenu_DrawText( LIST_X + 14, y, WHITE, NameOf( rows[i] ) );
        if ( rows[i] == ROW_SWITCH ) {
            const char *value = achievements ? PortWord( "On" ) : PortWord( "Off" );

            SetMenu_DrawText( LIST_X + VALUE_X, y, WHITE, value );
            if ( i == row ) {
                SetMenu_DrawText( LIST_X + VALUE_X - 10, y, WHITE, "<" );
                SetMenu_DrawText( LIST_X + VALUE_X + strlen( value ) * MENU_LETTER_STEP + 3, y, WHITE, ">" );
            }
        } else if ( i == row && sure ) {
            SetMenu_DrawText( LIST_X + VALUE_X, y, WHITE, PortWord( "Press again" ) );
        }
    }
    DrawState( &look );
    PortWords_Help( HelpOf( rows[row] ), lines );
    SetMenu_DrawWindow( LIST_X, HELP_Y, LIST_W, 40 );
    SetMenu_DrawText( LIST_X + 10, HELP_Y + 8, WHITE, lines[0] );
    SetMenu_DrawText( LIST_X + 10, HELP_Y + 21, WHITE, lines[1] );
}

static void DrawTyping( int frame )
{
    static const char *const    withStart[2] = { "Pick the letters, or type them on a", "keyboard. START goes on." };
    static const char *const    without[2] = { "Pick the letters, or type them on a", "keyboard." };
    char                        lines[2][64];

    Typing_Draw( frame );
    SetMenu_DrawWindow( LIST_X, HELP_Y, LIST_W, 40 );
    PortWords_Help( Actions_Number( SYMBOL_START ) ? withStart : without, lines );
    SetMenu_DrawText( LIST_X + 10, HELP_Y + 8, WHITE, lines[0] );
    SetMenu_DrawText( LIST_X + 10, HELP_Y + 21, WHITE, lines[1] );
}

// Why there is no list, and where to go for one.
static void DrawNoList( void )
{
    char text[100];

    WriteNoList( text, sizeof( text ) );
    SetMenu_DrawWindow( LIST_X, LIST_Y, LIST_W, LIST_ROWS * ROW_H + 16 );
    SetMenu_DrawLines( LIST_X + 14, LIST_Y + 11, 3, TEXT_LETTERS, text );
    if ( WayToList() ) {
        SetMenu_DrawLines( LIST_X + 14, LIST_Y + 11 + 3 * 13, 3, TEXT_LETTERS, WayToList() );
    }
}

static void DrawList( int frame )
{
    const achieveOne_t  *one = &list[listRow];
    char                text[60];
    int                 i;

    if ( !listCount ) {
        DrawNoList();
        return;
    }
    WriteCount( text, sizeof( text ) );
    SetMenu_DrawText( LIST_X + LIST_W - 14 - strlen( text ) * MENU_LETTER_STEP, 12, WHITE, text );
    SetMenu_DrawWindow( LIST_X, LIST_Y, LIST_W, LIST_ROWS * ROW_H + 16 );
    SetMenu_DrawCursor( LIST_X + 8, LIST_Y + 10 + ( listRow - listTop ) * ROW_H, LIST_W - 16, frame );
    for ( i = listTop; i < listCount && i < listTop + LIST_ROWS; i++ ) {
        int y = LIST_Y + 11 + ( i - listTop ) * ROW_H;

        snprintf( text, sizeof( text ), strlen( list[i].title ) > 33 ? "%.31s.." : "%s", list[i].title );
        SetMenu_DrawText( LIST_X + 14, y, list[i].isEarned ? HEADING_COLOUR : list[i].isUnsupported ? GREY : WHITE, text );
        snprintf( text, sizeof( text ), "%d", list[i].points );
        SetMenu_DrawText( LIST_X + LIST_W - 14 - strlen( text ) * MENU_LETTER_STEP, y, WHITE, text );
    }
    if ( listTop > 0 ) {
        SetMenu_DrawArrow( LIST_X + LIST_W / 2, LIST_Y + 3, 1 );
    }
    if ( listTop + LIST_ROWS < listCount ) {
        SetMenu_DrawArrow( LIST_X + LIST_W / 2, LIST_Y + LIST_ROWS * ROW_H + 9, 0 );
    }
    SetMenu_DrawWindow( LIST_X, DETAILS_Y, LIST_W, DETAIL_LINES * 13 + 18 );
    WriteDetails( one, text, sizeof( text ) );
    SetMenu_DrawText( LIST_X + 10, DETAILS_Y + 8, HEADING_COLOUR, text );
    SetMenu_DrawLines( LIST_X + 10, DETAILS_Y + 21, DETAIL_LINES - 1, TEXT_LETTERS, one->text );
}

void AchieveMenu_Draw( int frame )
{
    if ( view == LIST ) {
        DrawList( frame );
    } else if ( view == MAIN ) {
        DrawMain( frame );
    } else {
        DrawTyping( frame );
    }
}
