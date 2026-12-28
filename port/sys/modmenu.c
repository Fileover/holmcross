// modmenu.c -- the page "Mods" of the settings menu: which mods there are, which are on, and in which order
//
// The list has everything that lies in the folder (mods.c). Left and right switch one on or off, L1 and R1 go a page up or down; a press opens it,
// with what it says of itself, why it cannot be used, and its place in the order. One that has something to choose has a page of its own (modpage.c). The game has read much of the disc long ago, so other mods work when it begins anew: with a
// line of this page, or at the next start. The page says so as long as the ones that are on are not those the game runs with.
//
// A large mod takes a moment to be looked at. That is done one by one while the page is open, so the list is there at once.
#include <stdio.h>
#include <string.h>
#include "port.h"
#include "achieve.h"
#include "../include/lower.h"
#include "../include/portwords.h"
#include "modpage.h"
#include "mods.h"
#include "setmenu.h"

#define ROWS_BELOW      6                       // of the page on the second screen: as many can be seen at once
#define VISIBLE         8
#define LETTERS         38                      // in a line
#define NAME_LETTERS    32                      // in the list, before "Off"
#define VALUE_X         ( LIST_X + LIST_W - 14 - 3 * MENU_LETTER_STEP )
#define HELP_Y          ( LIST_Y + VISIBLE * ROW_H + 16 + 4 )
#define WINDOW_H        ( HELP_Y + 40 - LIST_Y )            // of the opened one, down to where the help ends
#define LINE_H          13
#define BEGIN_ANEW      PORT_WORD( "Begin anew with this choice" )

static int          count;                      // of mods
static int          row, top;                   // the mods, "Begin anew" when it is there, and "Back"
static int          isOpen;                     // the mod under the cursor is, with these:
static int          isOnPage;                   // or on a page of its own, from which "isOpen" only shows the text
static enum { SWITCH, MOVE_UP, MOVE_DOWN, CLOSE, CHOICES } choices[CHOICES];
static int          choiceCount, choice;
static int          sure;                       // "Begin anew" has been asked once
static int          overlaps;                   // of the opened one, with this one; -1: with none
static char         said[200];                  // instead of the help, until the next press

static int HasAnew( void )
{
    return Mods_AreOthers();
}

static int RowCount( void )
{
    return count + HasAnew() + !SetMenu_IsBelow();          // below, "Back" has a place of its own
}

static int IsWrong( int number )
{
    const content_t *of = Mods_Get( number )->content;

    return of && *of->wrong;
}

static void GoTo( int to )
{
    int all = RowCount();

    row = to < all ? to : all > 0 ? all - 1 : 0;
    top = row < top ? row : row >= top + VISIBLE ? row - VISIBLE + 1 : top;
    top = top > all - VISIBLE ? all - VISIBLE : top;
    top = top < 0 ? 0 : top;
}

// Reads what the next mod is; its name comes from that.
static void LookAtOne( void )
{
    int i;

    for ( i = 0; i < count; i++ ) {
        if ( !Mods_Get( i )->content ) {
            Mods_Look( i );
            return;
        }
    }
}

void ModMenu_Open( void )
{
    int i;

    Mods_MakeFolder();
    count = Mods_Scan();
    row = top = isOpen = isOnPage = sure = 0;
    *said = 0;
    for ( i = 0; i < ROWS_BELOW && lowerTakes & TAKES_MENU; i++ ) {     // there no name changes in sight; else one in each frame does
        LookAtOne();
    }
}

static void MakeChoices( void )
{
    const mod_t *of = Mods_Get( row );

    choiceCount = 0;
    overlaps = Mods_OverlapsWith( row );
    if ( isOnPage ) {
        choices[0] = CLOSE;
        choiceCount = !SetMenu_IsBelow();
        return;
    }
    if ( of->isOn || !IsWrong( row ) ) {
        choices[choiceCount++] = SWITCH;
    }
    if ( !IsWrong( row ) && row > 0 ) {
        choices[choiceCount++] = MOVE_UP;
    }
    if ( !IsWrong( row ) && row < count - 1 ) {
        choices[choiceCount++] = MOVE_DOWN;
    }
    if ( !SetMenu_IsBelow() ) {
        choices[choiceCount++] = CLOSE;
    }
}

static void Keep( void )
{
    const char *wrong = Mods_Save();

    if ( wrong ) {
        snprintf( said, sizeof( said ), PORT_WORD( "This cannot be kept for the next time: %s" ), wrong );
    }
}

static void Switch( void )
{
    mod_t       *of = Mods_Get( row );
    const char  *wrong = Mods_SetOn( row, !of->isOn );

    if ( wrong ) {
        snprintf( said, sizeof( said ), "%s", wrong );
        Sound_Blip( TONE_NO );
        return;
    }
    Log_Always( "mods: %s is switched %s", of->name, of->isOn ? "on" : "off" );
    Sound_Blip( TONE_CHANGE );
    Keep();
}

static int PressChoice( void )
{
    int by = choices[choice] == MOVE_UP ? -1 : 1, was = choices[choice], i;

    if ( was == CLOSE ) {
        isOpen = 0;
        Sound_Blip( TONE_CHANGE );
    } else if ( was == SWITCH ) {
        Switch();
        MakeChoices();
    } else {
        Mods_Move( row, by );
        Log_Always( "mods: %s is number %d now", Mods_Get( row + by )->name, row + by + 1 );
        GoTo( row + by );
        Sound_Blip( TONE_CHANGE );
        Keep();
        MakeChoices();
        for ( i = choice = 0; i < choiceCount; i++ ) {          // the cursor stays on it as long as it can go on that way
            choice = choices[i] == was ? i : choice;
        }
    }
    return STATES_STAY;
}

// A mod with options that can be used, or could with another choice.
static int HasPage( int number )
{
    const modText_t *text = Mods_Get( number )->text;

    return text && text->optionCount && !ModText_FirstFault( text, 1 );
}

static int DoOnPage( int does );

static int PressOnPage( unsigned pressed )
{
    return DoOnPage( ModPage_Press( pressed ) );
}

static int DoOnPage( int does )
{
    if ( does == MODPAGE_BACK ) {
        ModPage_Rest();
        isOnPage = 0;
        GoTo( ModPage_Number() );
        Sound_Blip( TONE_CHANGE );
    } else if ( does == MODPAGE_ABOUT ) {
        row = ModPage_Number();
        isOpen = 1;
        choice = 0;
        MakeChoices();
    } else if ( does == MODPAGE_ANEW ) {
        Mods_AskAnew();
        return STATES_DONE;
    }
    return STATES_STAY;
}

void ModMenu_Close( void )
{
    if ( isOnPage ) {
        ModPage_Rest();
        isOnPage = isOpen = 0;
    }
}

int ModMenu_Press( unsigned pressed )
{
    int by = pressed & BUTTON_UP ? -1 : pressed & BUTTON_DOWN ? 1 : 0, all = RowCount();

    if ( SetMenu_IsBelow() && isOpen && !by ) {             // there the choices stand beside each other
        by = pressed & BUTTON_LEFT ? -1 : pressed & BUTTON_RIGHT ? 1 : 0;
    }
    if ( isOnPage && !isOpen ) {
        return PressOnPage( pressed );
    }
    if ( !pressed ) {
        LookAtOne();
        return STATES_STAY;
    }
    *said = 0;
    if ( pressed & BUTTON_CIRCLE ) {
        if ( !isOpen ) {
            return STATES_BACK;
        }
        isOpen = 0;
        Sound_Blip( TONE_CHANGE );
    } else if ( isOpen && !choiceCount ) {      // below there may be nothing but the text
        Sound_Blip( TONE_NO );
    } else if ( by && isOpen ) {
        choice = ( choice + by + choiceCount ) % choiceCount;
        Sound_Blip( TONE_MOVE );
    } else if ( by && !all ) {
        Sound_Blip( TONE_NO );
    } else if ( by ) {
        GoTo( ( row + by + all ) % all );
        sure = 0;
        Sound_Blip( TONE_MOVE );
    } else if ( pressed & ( BUTTON_L1 | BUTTON_R1 ) && !isOpen ) {
        GoTo( SetMenu_PageJump( row, pressed & BUTTON_L1 ? -1 : 1, all, VISIBLE ) );
        sure = 0;
        Sound_Blip( TONE_MOVE );
    } else if ( pressed & BUTTON_CROSS && isOpen ) {
        return PressChoice();
    } else if ( pressed & BUTTON_CROSS && row < count ) {
        Mods_Look( row );
        isOnPage = HasPage( row );
        isOpen = !isOnPage;
        choice = 0;
        if ( isOnPage ) {
            ModPage_Open( row );
        } else {
            MakeChoices();
        }
        Sound_Blip( TONE_CHANGE );
    } else if ( pressed & BUTTON_CROSS && row == all - 1 && !SetMenu_IsBelow() ) {
        return STATES_BACK;
    } else if ( pressed & BUTTON_CROSS && HasAnew() ) {
        Sound_Blip( TONE_CHANGE );
        if ( sure ) {
            Mods_AskAnew();
            return STATES_DONE;
        }
        sure = 1;
    } else if ( pressed & ( BUTTON_LEFT | BUTTON_RIGHT ) && !isOpen && row < count ) {
        Switch();
    }
    return STATES_STAY;
}

/* ===== What there is to read ===== */

static void NameOf( int number, char *to, int letters )
{
    char name[200];

    Mods_NameFor( Mods_Get( number ), name, sizeof( name ) );
    Achieve_Letters( name, sizeof( name ), name );
    snprintf( to, letters + 1, "%.*s", letters, name );
    if ( strlen( name ) > (size_t)letters ) {
        strcpy( &to[letters - 2], ".." );
    }
}

// What there is to read of the opened mod, one after another.
typedef enum { ABOUT_NAME, ABOUT_MAKER, ABOUT_KIND, ABOUT_SAID, ABOUT_UNUSABLE, ABOUT_WRONG, ABOUT_OVERLAP, ABOUT_WHOLE, ABOUT_NOTE, ABOUT_MUSIC, ABOUT_ITSELF, ABOUTS } about_t;

static void WriteKind( const content_t *in, char *text, int size )
{
    int i;

    if ( !Content_ChangesDisc( in ) && in->wordCount ) {
        i = snprintf( text, size, in->wordCount == 1 ? PortWord( "%d word of the texts" ) : PortWord( "%d words of the texts" ), in->wordCount );
        if ( in->musicCount ) {
            snprintf( text + i, size - i, PortWord( ", music: %d" ), in->musicCount );
        }
    } else if ( !Content_ChangesDisc( in ) && !in->musicCount ) {
        snprintf( text, size, PortWord( "With what is chosen it changes nothing" ) );
    } else if ( !in->musicCount ) {
        snprintf( text, size, PortWord( "%s, %u bytes changed" ), PortWord( in->kind ), in->changed );
    } else if ( Content_ChangesDisc( in ) ) {
        snprintf( text, size, PortWord( "%s, %u bytes, music: %d" ), PortWord( in->kind ), in->changed, in->musicCount );
    } else {
        snprintf( text, size, in->musicCount == 1 ? PortWord( "Music for %d piece of the game" ) : PortWord( "Music for %d pieces of the game" ),
                  in->musicCount );
    }
}

// "" when there is nothing of that.
static void WriteAbout( about_t what, char *text, int size )
{
    const mod_t     *of = Mods_Get( row );
    const content_t *in = of->content;
    int             isGood = !*said && !*in->wrong;
    char            name[LETTERS + 1];

    *text = 0;
    if ( what == ABOUT_NAME ) {
        NameOf( row, text, LETTERS - 1 );
    } else if ( what == ABOUT_MAKER && of->text && ( *of->text->author || *of->text->version ) ) {
        if ( !*of->text->version ) {
            snprintf( text, size, PortWord( "by %.60s" ), of->text->author );
        } else if ( !*of->text->author ) {
            snprintf( text, size, PortWord( "version %.20s" ), of->text->version );
        } else {
            snprintf( text, size, PortWord( "by %.60s, version %.20s" ), of->text->author, of->text->version );
        }
        Achieve_Letters( text, LETTERS, text );
    } else if ( what == ABOUT_KIND && !*in->wrong ) {
        WriteKind( in, text, size );
    } else if ( what == ABOUT_SAID ) {
        snprintf( text, size, "%s", PortWords_Of( said ) );
    } else if ( what == ABOUT_UNUSABLE && !*said && *in->wrong ) {
        snprintf( text, size, PortWord( "It cannot be used." ) );
    } else if ( what == ABOUT_WRONG && !*said ) {
        snprintf( text, size, "%s", PortWords_Of( in->wrong ) );
    } else if ( what == ABOUT_OVERLAP && isGood && overlaps >= 0 ) {
        NameOf( overlaps, name, 20 );
        snprintf( text, size, PortWord( "It changes the same as \"%s\". The one further down in the list wins." ), name );
    } else if ( what == ABOUT_WHOLE && isGood && in->isWhole ) {
        snprintf( text, size, PortWord( "It brings a whole disc of its own, so it only works alone." ) );
    } else if ( what == ABOUT_NOTE && isGood ) {
        snprintf( text, size, "%s", PortWords_Of( in->note ) );
    } else if ( what == ABOUT_MUSIC && isGood ) {
        Achieve_Letters( text, size, PortWords_Of( in->musicNote ) );
    } else if ( what == ABOUT_ITSELF ) {
        snprintf( text, size, "%s", in->about );
    }
}

static const char *NameOfChoice( int i )
{
    static const char *const names[CHOICES] = { [MOVE_UP] = PORT_WORD( "Move up" ), [MOVE_DOWN] = PORT_WORD( "Move down" ), [CLOSE] = PORT_WORD( "Back to the list" ) };

    return PortWord( choices[i] == SWITCH ? Mods_Get( row )->isOn ? PORT_WORD( "Switch off" ) : PORT_WORD( "Switch on" )
                     : isOnPage ? PORT_WORD( "Back" ) : names[choices[i]] );
}

static void WriteHelp( char *text, int size )
{
    const mod_t *of = row < count ? Mods_Get( row ) : NULL;
    const char  *disc = of ? ModText_MissingDisc( of->text ) : NULL;

    if ( *said ) {
        snprintf( text, size, "%s", PortWords_Of( said ) );
    } else if ( !of && !HasAnew() && SetMenu_IsBelow() ) {
        *text = 0;                              // there is none
    } else if ( !of && row == RowCount() - 1 && !SetMenu_IsBelow() ) {
        snprintf( text, size, HasAnew() ? PortWord( "Your choice works when the game begins anew, or at the next start." ) : PortWord( "Back to the other settings." ) );
    } else if ( !of ) {
        snprintf( text, size, PortWord( "It goes to the choice of a save. What you have not saved is lost." ) );
    } else if ( !of->content ) {
        snprintf( text, size, PortWord( "It is being looked at." ) );
    } else if ( *of->content->wrong ) {
        snprintf( text, size, PortWord( "It cannot be used. Open it to read why." ) );
    } else if ( disc ) {
        snprintf( text, size, PortWord( "It needs your own disc image of %.34s in the folder \"mods\"." ), disc );
    } else if ( Mods_AreGiven() ) {
        snprintf( text, size, PortWord( "The command line sets these. A change here lasts until the next start." ) );
    } else if ( HasPage( row ) && *of->content->about ) {
        snprintf( text, size, "%s", of->content->about );
    } else {
        snprintf( text, size, "%s%s%s", PortWord( of->content->kind ),
                  *of->content->about ? ": " : HasPage( row ) ? PortWord( ". Open it for what you can choose." ) : PortWord( ". Open it for its place in the order." ),
                  of->content->about );
    }
}

// Why the list is empty.
static const char *WhyEmpty( void )
{
    return *Mods_Folder() ? PortWord( "There are none yet. A mod is a change of the game that somebody has made, such as a translation. Its file goes here:" )
                          : PortWord( "There is no folder for mods in this run." );
}

/* ===== The same page below (port/sys/lowerport.c) ===== */

#define EMPTY_ITEMS     2                       // why there is none, and the folder

static int IsPlainList( void )
{
    return !isOpen && !isOnPage;
}

static void ReadPage( viewPage_t *to )
{
    int on = 0, i;

    for ( i = 0; i < count; i++ ) {
        on += Mods_Get( i )->isOn;
    }
    snprintf( to->title, sizeof( to->title ), "%s", IsPlainList() ? PortWord( "Mods" ) : PortWord( "About this mod" ) );
    if ( isOpen ) {
        to->which = 1201;
        to->count = ABOUTS;
        to->row = -1;
        to->helpLines = 2;
        snprintf( to->help, sizeof( to->help ), "%s", isOnPage ? PortWord( "What its maker says of it, and what it changes." ) : PortWord( "Where two mods change the same, the one further down in the list wins." ) );
        for ( i = 0; i < choiceCount; i++ ) {
            to->deeds[i].name = NameOfChoice( i );
            to->deeds[i].isChosen = choice == i;
        }
        to->deedCount = choiceCount;
        return;
    }
    to->which = 1200;
    snprintf( to->right, sizeof( to->right ), PortWord( "%d of %d on" ), on, count );
    to->count = count + HasAnew() + ( count ? 0 : EMPTY_ITEMS );
    to->row = row < count + HasAnew() ? row : -1;
    WriteHelp( to->help, sizeof( to->help ) );
}

static void ReadItem( int i, viewItem_t *to )
{
    if ( isOpen ) {
        to->kind = VIEW_TEXT;
        to->isSpecial = i == ABOUT_NAME;
        WriteAbout( i, to->text, sizeof( to->text ) );
        return;
    }
    if ( i < count ) {
        to->kind = VIEW_SWITCH;
        to->opens = 1;
        to->value = Mods_Get( i )->isOn;
        to->isDark = IsWrong( i );
        NameOf( i, to->name, NAME_LETTERS );
    } else if ( i < count + HasAnew() ) {
        to->kind = VIEW_PRESS;
        to->isArmed = sure;
        snprintf( to->name, sizeof( to->name ), PortWord( sure ? PORT_WORD( "Press again" ) : BEGIN_ANEW ) );
    } else {
        to->kind = VIEW_TEXT;
        if ( i == count + HasAnew() ) {
            snprintf( to->text, sizeof( to->text ), "%s", WhyEmpty() );
        } else {
            Achieve_Letters( to->text, sizeof( to->text ), Mods_Folder() );
        }
    }
}

static int ChooseItem( int i )
{
    if ( IsPlainList() && i < RowCount() ) {
        sure = sure && i == row;
        GoTo( i );
        *said = 0;
        Sound_Blip( TONE_MOVE );
    }
    return STATES_STAY;
}

static int PressItem( int i )
{
    ChooseItem( i );
    return IsPlainList() ? ModMenu_Press( BUTTON_CROSS ) : STATES_STAY;
}

static int SetItem( int i, int value )
{
    ChooseItem( i );
    if ( IsPlainList() && i < count && value != Mods_Get( i )->isOn ) {
        Switch();
    }
    return STATES_STAY;
}

static int Do( int deed )
{
    if ( !isOpen || deed >= choiceCount ) {
        return STATES_STAY;
    }
    *said = 0;
    choice = deed;
    return PressChoice();
}

// The page of one mod says what is to come of a press in its own words.
static int ChooseOnPage( int i )
{
    return DoOnPage( modPageView.Choose( i ) );
}

static int PressOnRow( int i )
{
    return DoOnPage( modPageView.Press( i ) );
}

static int SetOnPage( int i, int value )
{
    return DoOnPage( modPageView.Set( i, value ) );
}

static int DoDeedOnPage( int deed )
{
    return DoOnPage( modPageView.Do( deed ) );
}

const menuView_t *ModMenu_View( void )
{
    static const menuView_t list = { ReadPage, ReadItem, NULL, ChooseItem, PressItem, SetItem, Do };
    static menuView_t       one;

    if ( !isOnPage || isOpen ) {
        return &list;
    }
    one = modPageView;
    one.Choose = ChooseOnPage;
    one.Press = PressOnRow;
    one.Set = SetOnPage;
    one.Do = DoDeedOnPage;
    return &one;
}

/* ===== Drawing ===== */

static void DrawOpened( int frame )
{
    int     rowsY = LIST_Y + WINDOW_H - 8 - choiceCount * ROW_H, y = LIST_Y + 11, i;
    char    text[400];

#define ROOM                    ( ( rowsY - y - 4 ) / LINE_H )

    SetMenu_DrawWindow( LIST_X, LIST_Y, LIST_W, WINDOW_H );
    for ( i = ABOUT_NAME; i <= ABOUT_KIND; i++ ) {
        WriteAbout( i, text, sizeof( text ) );
        if ( *text ) {
            SetMenu_DrawText( LIST_X + 14, y, i == ABOUT_NAME ? HEADING_COLOUR : WHITE, text );
            y += LINE_H;
        }
    }
    y += 4;
    for ( ; i < ABOUTS; i++ ) {
        WriteAbout( i, text, sizeof( text ) );
        y += i == ABOUT_ITSELF ? 4 : 0;
        y += LINE_H * SetMenu_DrawLines( LIST_X + 14, y, ROOM, LETTERS - 1, text );
    }
    SetMenu_DrawCursor( LIST_X + 8, rowsY - 1 + choice * ROW_H, LIST_W - 16, frame );
    for ( i = 0; i < choiceCount; i++ ) {
        SetMenu_DrawText( LIST_X + 14, rowsY + i * ROW_H, WHITE, NameOfChoice( i ) );
    }
}

static void DrawHelp( void )
{
    char text[400];

    WriteHelp( text, sizeof( text ) );
    SetMenu_DrawWindow( LIST_X, HELP_Y, LIST_W, 40 );
    SetMenu_DrawLines( LIST_X + 10, HELP_Y + 8, 2, LETTERS, text );
}

static void DrawEmpty( void )
{
    char    letters[PATH_MAX];
    int     y = LIST_Y + 11 + ROW_H + 6;

    y += LINE_H * SetMenu_DrawLines( LIST_X + 14, y, 4, LETTERS - 1, WhyEmpty() );
    Achieve_Letters( letters, sizeof( letters ), Mods_Folder() );
    SetMenu_DrawLines( LIST_X + 14, y + 4, 4, LETTERS - 1, letters );
}

const char *ModMenu_Title( void )
{
    static char title[LETTERS + 1];

    if ( !isOnPage ) {
        return PortWord( "Mods" );
    }
    NameOf( ModPage_Number(), title, isOpen ? LETTERS - 2 : ModPage_TitleRoom() );
    return title;
}

void ModMenu_Draw( int frame )
{
    char    text[LETTERS + 1];
    int     all = RowCount(), on = 0, i;

    for ( i = 0; i < count; i++ ) {
        on += Mods_Get( i )->isOn;
    }
    if ( isOnPage && !isOpen ) {
        ModPage_DrawRight();
    } else if ( count && !isOnPage ) {
        snprintf( text, sizeof( text ), PortWord( "%d of %d on" ), on, count );
        SetMenu_DrawText( LIST_X + LIST_W - 14 - strlen( text ) * MENU_LETTER_STEP, 12, WHITE, text );
    }
    if ( isOpen ) {
        DrawOpened( frame );
        return;
    }
    if ( isOnPage ) {
        ModPage_Draw( frame );
        return;
    }
    SetMenu_DrawWindow( LIST_X, LIST_Y, LIST_W, VISIBLE * ROW_H + 16 );
    SetMenu_DrawCursor( LIST_X + 8, LIST_Y + 10 + ( row - top ) * ROW_H, LIST_W - 16, frame );
    for ( i = top; i < all && i < top + VISIBLE; i++ ) {
        int y = LIST_Y + 11 + ( i - top ) * ROW_H;

        if ( i >= count ) {
            SetMenu_DrawText( LIST_X + 14, y, WHITE, PortWord( i == all - 1 ? PORT_WORD( "Back" ) : sure ? PORT_WORD( "Press again" ) : BEGIN_ANEW ) );
            continue;
        }
        NameOf( i, text, NAME_LETTERS );
        SetMenu_DrawText( LIST_X + 14, y, IsWrong( i ) ? GREY : WHITE, text );
        SetMenu_DrawText( VALUE_X, y, IsWrong( i ) ? GREY : WHITE, PortWord( Mods_Get( i )->isOn ? PORT_WORD( "On" ) : IsWrong( i ) ? " - " : PORT_WORD( "Off" ) ) );
    }
    if ( top > 0 ) {
        SetMenu_DrawArrow( LIST_X + LIST_W / 2, LIST_Y + 3, 1 );
    }
    if ( top + VISIBLE < all ) {
        SetMenu_DrawArrow( LIST_X + LIST_W / 2, LIST_Y + VISIBLE * ROW_H + 9, 0 );
    }
    if ( !count ) {
        DrawEmpty();
    }
    DrawHelp();
}
