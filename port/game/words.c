// words.c -- other texts than the game's own, where it draws one: a mod's words (port/sys/modwords.c has them, port/MODDING.md what a maker can do), and the texts of
// a European disc (port/sys/translation.c)
//
// The linker leads the game's calls of a few functions here while there is something of the two (before.S). Each gives the function a changed copy of the text and
// leaves the game's own memory as it was, so nothing of it gets into a save or a save state:
//
// - Menu_TypeText types the text boxes, a letter a frame, and remembers how far it is as a place in the text of the script. For the time of the call that is a place in
//   our copy, and after it the place in the script again. The copy is made anew each frame; it is the same as long as the words are;
// - Menu_DrawText and Menu_LoadText draw a line at once, and the queue for the video memory keeps the game's own address of it;
// - Menu_Printf puts names and numbers together: here behind its Sys_VSprintf, in a buffer that every call fills anew.
//
// A text of the other disc is known by the address that the game gives. It has another alphabet: a byte is always one letter, and the picture of it comes from that
// disc too. So Menu_ReadChar and Menu_GetGlyph, by which the game gets at the letters, come here as well, and look at which text it is. Menu_Printf takes its letters
// from a picture in the video memory; those from 0x80 on get in there when the first one is printed. Where the other text is too long for its place the game's own is
// shown. A mod's words go into the other text; when they are not in there, the game's own is shown with them, for the player has asked for them.
//
// The names that the player has given stay as they are, also when one of them is such a word: those of the characters, and of an ARM, a Fast Draw or a spell
// that is no longer called as on the disc.
#include "common.h"
#include <memory.h>
#include <strings.h>
#include "main/main.h"
#include "../include/portwords.h"
#include "../sys/modwords.h"
#include "../sys/translation.h"
#include "mapview.h"
#include "owntext.h"
#include "state.h"
#include "words.h"

#define BOXES           4                       // of the list of text boxes; the game never has more than two
#define ARGUMENTS       10                      // of a text, by one digit
#define NAME_ARGS       8                       // of one Menu_Printf
#define PRINT_ROOM      0x140                   // printfText
#define SPRITES_LEFT    8                       // letters of one picture that stay free in textSprtPool
#define PROGRAM         "\\EXE\\WILDARMS.EXE;1"
#define TABLES          0x80011420              // the game's names and tables: from the program's first byte in memory,
#define TABLES_BYTES    0xD100
#define TABLES_AT       0x800                   // and in the file
#define FIRST_OF_MENU   0x801B0000              // UT0.OVR: what it prints with %s are the names in saves and of files

extern __typeof__( Menu_TypeText )      __real_Menu_TypeText;
extern __typeof__( Menu_DrawText )      __real_Menu_DrawText;
extern __typeof__( Menu_LoadText )      __real_Menu_LoadText;
extern __typeof__( Menu_DrawTextLines ) __real_Menu_DrawTextLines;
extern __typeof__( Sys_VSprintf )       __real_Sys_VSprintf;
extern __typeof__( Menu_ReadChar )      __real_Menu_ReadChar;
extern __typeof__( Menu_GetGlyph )      __real_Menu_GetGlyph;

static wordsText_t  copies[BOXES], line;
static char         arguments[ARGUMENTS][100];  // changed strings that code 1 puts into a text
static u8           answers[2][200];            // the two to a question
static u8           isOtherArgument[ARGUMENTS], isOtherAnswer[2];
STATE_OUT( "used within one call", copies, line, arguments, answers, isOtherArgument, isOtherAnswer );

// The text that is drawn or typed now is of the other disc. What is put into it from elsewhere, such as a name that the player has given, gets that disc's letters
// too, as far as both have them: they stand a dot lower in its lines.
static int  isInOther;
STATE_OUT( "used within one call", isInOther );

static const char *const    party[] = { charNames[0], charNames[1], charNames[2], charNames[3], NULL };

// Whether a name in the game's tables is another than the disc has there: the player has given it, or it comes from the save.
static int IsRenamed( const char *at )
{
    static char tables[TABLES_BYTES + 1];
    static int  isRead;
    STATE_OUT( "of the disc", tables, isRead );
    u32         place = (u32)at - TABLES;

    if ( place >= TABLES_BYTES ) {
        return 0;
    }
    if ( !isRead ) {
        isRead = Disc_ReadPart( PROGRAM, TABLES_AT, tables, TABLES_BYTES ) ? 1 : -1;
    }
    return isRead > 0 && memcmp( at, tables + place, strlen( at ) + 1 ) != 0;
}

static int IsPlayers( const void *text )
{
    const char *at = text;

    return IsRenamed( at ) || ( at >= charNames[0] && at < charNames[4] ) || ( at >= nameText && at < nameText + sizeof( nameText ) );
}

static int IsOurs( const void *text )
{
    const char *at = text;

    return ( at >= (char *)&line && at < (char *)( &line + 1 ) ) || ( at >= arguments[0] && at < arguments[ARGUMENTS] )
           || ( at >= (char *)answers[0] && at < (char *)answers[2] );
}

/* ===== The other disc's texts ===== */

#define ELEMENTS        9                       // in the one text that has their names (elementNames)
#define ELEMENT_NAME    8                       // each of the game's
#define ELEMENTS_AT     21                      // of LANGUAGE_BATTLE_MESSAGES
#define FIRST_SPELLS    64                      // spells that the player can call something else

static u32 Sum( void )                          // another number for other words and for another disc
{
    return translationOn ? wordsSum + language * 0x9E3779B9u : wordsSum;
}

// What the player gives names to, as long as it is called as on the disc.
static const languageText_t *NameOf( const char *at )
{
    const languageText_t    *one;
    s32                     i;

    if ( at >= charNames[0] && at < charNames[4] ) {
        i = ( at - charNames[0] ) / sizeof( charNames[0] );
        if ( at != charNames[i] ) {
            return NULL;
        }
        one = Translation_Name( LANGUAGE_CHARS, i, at );
        return one ? one : Translation_Name( LANGUAGE_FIRST_CHARS, i, at );
    }
    for ( i = 0; i < FIRST_SPELLS; i++ ) {
        if ( at == spellNames[i] + 1 ) {
            return Translation_Name( LANGUAGE_FIRST_SPELLS, i, at );
        }
    }
    return NULL;
}

// The one that begins here, or right behind its lead. to: the other's letters. NULL: there is none.
static const languageText_t *OneOf( const void *text, const u8 **to )
{
    const languageText_t *one = translationOn == 1 ? Translation_At( (u32)text, gameState.map ) : NULL;

    if ( one != NULL ) {
        s32 from = (u32)text - one->at;

        *to = one->text + from;
        return from == 0 || from == one->lead ? one : NULL;
    }
    one = translationOn == 1 ? NameOf( text ) : NULL;
    if ( one != NULL ) {
        *to = one->text + one->lead;
    }
    return one;
}

// The screens for the memory card and the two editors keep the game's texts for now, and so do those that are drawn once and shown in pieces from fixed places.
static int StaysOurs( const languageText_t *one, const u8 *text )
{
    return one->table == LANGUAGE_CARD_MESSAGES || one->table == LANGUAGE_CARD_TEXTS || one->table == LANGUAGE_ICON_EDITOR || one->table == LANGUAGE_WINDOW_EDITOR
           || ( screenDepth > 0 && screenStack[screenDepth] == MSCREEN_MAGIC_GUILD
                && ( text == scriptBlock.texts[GUILDTEXT_MENU] || text == scriptBlock.texts[GUILDTEXT_BIND] || text == scriptBlock.texts[GUILDTEXT_PICKED] ) );
}

// Whether as many of the mods' words are in the other text as in the game's own.
static int KeepsWords( const u8 *ours, const u8 *other, s32 size )
{
    s32 count;

    if ( !wordsOn || !Words_Change( ours, 0, 1, NULL, NULL, &line ) ) {
        return 1;
    }
    count = line.found;
    return Words_ChangeOther( other, NULL, size, 0, 1, NULL, NULL, &line ) && line.found >= count;
}

// How many letters a string gets that a code puts into a text.
static s32 LengthOf( const char *text )
{
    const u8                *other;
    const languageText_t    *one;

    if ( (u32)text < 0x80010000 || (u32)text >= 0x80200000 ) {
        return 0;
    }
    one = OneOf( text, &other );
    return one != NULL && !StaysOurs( one, (u8 *)text ) ? one->text + one->textSize - other : strlen( text );
}

static int Begins( const char *text, const char *with, s32 size )
{
    while ( size > 0 && *text && *text == *with ) {
        text++;
        with++;
        size--;
    }
    return size == 0;
}

static int IsSame( const char *one, const char *other )
{
    return Begins( one, other, strlen( other ) ) && !one[strlen( other )];
}

static int IsEnd( const char *text, const char *end )
{
    s32 length = strlen( text ), size = strlen( end );

    return size > 0 && length > size && IsSame( text + length - size, end );
}

static void Add( char to[], s32 room, const char *text, s32 size )
{
    s32 length = strlen( to );

    size = size > room - 1 - length ? room - 1 - length : size;
    memcpy( to + length, text, size );
    to[length + size] = 0;
}

static void AddOther( char to[], s32 room, const languageText_t *one, const char *else_ )
{
    if ( one != NULL ) {
        Add( to, room, (const char *)one->text + one->lead, one->textSize - one->lead );
    } else {
        Add( to, room, else_, strlen( else_ ) );
    }
}

// An element's name, without the spaces behind it. 0: the text does not begin with that.
static s32 AddElement( char to[], s32 room, const char *text )
{
    const languageText_t    *one = Translation_OfTable( LANGUAGE_BATTLE_MESSAGES, ELEMENTS_AT );
    s32                     size = one ? one->textSize / ELEMENTS : 0, i, n, k;

    for ( i = 0; size > 0 && i < ELEMENTS; i++ ) {
        const char *is = elementNames[0][i], *other = (const char *)one->text + i * size;

        for ( n = ELEMENT_NAME; n > 0 && is[n - 1] == ' '; n-- ) {
        }
        if ( n > 0 && Begins( text, is, n ) ) {
            for ( k = size; k > 0 && other[k - 1] == ' '; k-- ) {
            }
            Add( to, room, other, k );
            return n;
        }
    }
    return 0;
}

// Btl_ShowMessage puts a message together in btlMessageText: whose name, what happens, an element. The same from the other disc's pieces. 0: what is there is
// nothing of that kind, or the disc lacks it.
static s32 BattleMessage( char to[], s32 room )
{
    static const u8         names[] = { LANGUAGE_CHARS, LANGUAGE_FIRST_CHARS, LANGUAGE_MONSTERS, LANGUAGE_ARMS, LANGUAGE_FAST_DRAWS, LANGUAGE_SPELLS, LANGUAGE_FIRST_SPELLS };
    const char              *text = (const char *)btlMessageText;
    const languageText_t    *one, *name = NULL;
    char                    who[64];
    s32                     best = -1, id, i, length;

    to[0] = 0;
    for ( id = 0; id < languageTables[LANGUAGE_BATTLE_MESSAGES].count; id++ ) {
        if ( id == ELEMENTS_AT ) {
            continue;
        }
        if ( IsSame( text, btlMessages[id] ) ) {
            one = Translation_OfTable( LANGUAGE_BATTLE_MESSAGES, id );
            AddOther( to, room, one, "" );
            return one != NULL;
        }
        if ( btlMessageKinds[id] == 8 || btlMessageKinds[id] == 16 ) {          // "... <element>", and what comes behind it
            length = strlen( btlMessages[id] );
            one = Translation_OfTable( LANGUAGE_BATTLE_MESSAGES, id );
            if ( one != NULL && length > 0 && Begins( text, btlMessages[id], length ) ) {
                AddOther( to, room, one, "" );
                i = AddElement( to, room, text + length );
                one = Translation_OfTable( LANGUAGE_BATTLE_MESSAGES, id + 1 );
                if ( i > 0 && btlMessageKinds[id] == 8 && one != NULL && IsSame( text + length + i, btlMessages[id + 1] ) ) {
                    AddOther( to, room, one, "" );
                    return 1;
                }
                if ( i > 0 && btlMessageKinds[id] == 16 && text[length + i + strspn( text + length + i, " " )] == 0 ) {
                    return 1;
                }
                to[0] = 0;
            }
        } else if ( IsEnd( text, btlMessages[id] ) && ( best < 0 || strlen( btlMessages[id] ) > strlen( btlMessages[best] ) ) ) {
            best = id;
        }
    }
    one = Translation_Find( LANGUAGE_ENEMY_SKILLS, text );
    one = one ? one : Translation_Find( LANGUAGE_GUARDIANS, text );
    if ( one != NULL ) {
        AddOther( to, room, one, "" );
        return 1;
    }
    one = best < 0 ? NULL : Translation_OfTable( LANGUAGE_BATTLE_MESSAGES, best );
    if ( one == NULL ) {
        return 0;
    }
    who[0] = 0;
    Add( who, sizeof( who ), text, strlen( text ) - strlen( btlMessages[best] ) );
    for ( i = 0; name == NULL && i < sizeof( names ); i++ ) {
        name = Translation_Find( names[i], who );
    }
    AddOther( to, room, name, who );            // the player's own names stay
    AddOther( to, room, one, "" );
    return 1;
}

/* ===== The text boxes ===== */

// How far a box was. A place in the script says it but for one thing: several letters of ours may stand for one of the game's.
static struct {
    u8          *text;                          // where the text begins that the box shows
    u8          *at;                            // the game's place after the last call
    s32         ours;                           // and ours, in the copy of this text with these words:
    u8          *of;
    u32         sum;
} boxes[BOXES];
STATE_CONSOLE( 1, boxes );

// The same for the places on textReturns, which the text goes on from behind a name that was put in: several of ours may be one of the game's there too, so the way
// back could lead in front of the name again. Without it, right after a state was taken up, the place in the game's text says it well enough.
static struct {
    u8          *at;
    s32         ours;
    u8          *of;
    u32         sum;
} returned[20];
STATE_OUT( "said better by it, but not needed", returned );

typedef struct {
    menuTextLine_t  *line;                      // NULL: the box has the game's own text
    u8              *text;                      // of the game, that the copy is of
    char            *had;                       // line->text
} swap_t;

// How many letters a code puts in.
static int Inserted( int code, int digit )
{
    char *text;

    if ( digit < 0 || digit > 9 ) {
        return 0;
    }
    switch ( code ) {
    case 5:
        return LengthOf( charNames[digit >= 4 ? gameState.party.ids[0] : digit] );
    case 6:
        text = itemNames[scriptBlock.vars[digit].n & 0xFF]->name;
        break;
    case 7:
        text = spellNames[scriptBlock.vars[digit].n & 0x7F] + 1;
        break;
    case 10:
        text = toolNames[scriptBlock.vars[digit].n % 12u];
        break;
    case 1:
        text = scriptBlock.vars[digit].str;
        break;
    default:
        return strlen( Sys_IntToStr( scriptBlock.vars[digit].n, code == 4 ? 16 : 10 ) );
    }
    return LengthOf( text );
}

// The line that is being typed, or NULL.
static menuTextLine_t *TypedLine( menuTextBox_t *box )
{
    s32 lines = box->lastLine + 1 < box->lineCount ? box->lastLine + 1 : box->lineCount, n;

    for ( n = 0; n < lines; n++ ) {
        menuTextLine_t *of = &box->lines[( n + box->scrolled + box->dropped ) % box->lineCount];

        if ( of->endW == 0 ) {
            return (u32)of->text < 0x10000 ? NULL : of;
        }
    }
    return NULL;
}

// The other disc's text in the place of the one that is being typed. 0: there is none.
static int PutOther( s32 number, menuTextLine_t *of, s32 room, swap_t *to )
{
    wordsText_t             *copy = &copies[number];
    const languageText_t    *one = NULL;
    const translation_t     *is;
    u8                      *at = (u8 *)of->text + of->pos, *base = NULL, *was = NULL;
    s32                     lines = textBoxList[number]->lineCount, ours = -1;

    if ( boxes[number].at == at && boxes[number].sum == Sum() ) {
        was = boxes[number].of;
        ours = boxes[number].ours;
    } else if ( textReturnDepth < 20 && returned[textReturnDepth].at == at && returned[textReturnDepth].sum == Sum() ) {
        was = returned[textReturnDepth].of;
        ours = returned[textReturnDepth].ours;
    }
    // a text can lie within another one, and then it goes on in the one that it was in
    if ( was != NULL ) {
        one = Translation_At( (u32)was, gameState.map );
        one = one && at <= (u8 *)one->at + one->size && at >= (u8 *)one->at + one->lead ? one : NULL;
    }
    one = one ? one : Translation_At( (u32)at, gameState.map );
    if ( one != NULL ) {
        base = (u8 *)one->at + one->lead;
    } else {
        one = NameOf( of->text );
        base = (u8 *)of->text;
    }
    is = one != NULL && at >= base ? Translation_Of( one ) : NULL;
    if ( is == NULL || !KeepsWords( base, is->text, is->oldSize ) ) {
        return 0;
    }
    // the game's own text may be wider than the box, or longer: then so may this one be
    room = is->widest > room ? is->widest : room;
    room = room > WORDS_ROOM ? WORDS_ROOM : room;
    lines = is->lines > lines ? is->lines : lines;
    if ( !Words_ChangeOther( is->text, is->back, is->oldSize, room, lines, Inserted, NULL, copy ) ) {
        return 0;
    }
    to->text = base;
    to->line = of;
    to->had = of->text;
    of->text = (char *)copy->text;
    of->pos = was == base && ours <= copy->length ? ours : Words_Place( copy, at - base );
    return 1;
}

static void PutIn( s32 number, swap_t *to )
{
    menuTextBox_t   *box = textBoxList[number];
    menuTextLine_t  *of = box->open && box->lineCount > 0 ? TypedLine( box ) : NULL;
    wordsText_t     *copy = &copies[number];
    s32             room = ( box->panel.rect.w - 16 ) / 8, changed = 0;
    u8              *at;

    to->line = NULL;
    copy->isOther = 0;
    room = room < 8 || room > WORDS_ROOM ? WORDS_ROOM : room;
    if ( of == NULL || ( translationOn == 1 && PutOther( number, of, room, to ) ) || IsPlayers( of->text ) || !wordsOn ) {
        return;
    }
    at = (u8 *)of->text + of->pos;
    if ( of->pos == 0 && of->glyphs == 0 && box->lastLine == 0 && textReturnDepth == 0 ) {
        boxes[number].text = (u8 *)of->text;
    }
    // it goes on in the text that the box began with, or it is a name that a code has put in
    to->text = boxes[number].text;
    if ( to->text != NULL && at >= to->text ) {
        changed = Words_Change( to->text, room, box->lineCount, Inserted, NULL, copy );
        if ( at > to->text + copy->oldLength ) {
            to->text = NULL;
        }
    } else {
        to->text = NULL;
    }
    if ( to->text == NULL ) {
        to->text = (u8 *)of->text;
        changed = Words_Change( to->text, room, box->lineCount, Inserted, NULL, copy );
    }
    if ( !changed ) {
        return;
    }
    to->line = of;
    to->had = of->text;
    of->text = (char *)copy->text;
    of->pos = boxes[number].at == at && boxes[number].of == to->text && boxes[number].sum == Sum() ? boxes[number].ours : Words_Place( copy, at - to->text );
}

// The game's address for one in our copy.
static u8 *Home( const swap_t *of, const wordsText_t *copy, const char *at )
{
    return of->text + copy->back[(u8 *)at - copy->text];
}

static void Remember( s32 number, const swap_t *of, const wordsText_t *copy, const char *at )
{
    boxes[number].at = Home( of, copy, at );
    boxes[number].ours = (u8 *)at - copy->text;
    boxes[number].of = of->text;
    boxes[number].sum = Sum();
}

static int IsIn( const wordsText_t *copy, const char *at )
{
    return (u8 *)at >= copy->text && (u8 *)at <= copy->text + copy->length;
}

static void TakeOut( s32 number, const swap_t *of )
{
    menuTextBox_t       *box = textBoxList[number];
    const wordsText_t   *copy = &copies[number];
    s32                 i;

    for ( i = 0; i < 5; i++ ) {
        menuTextLine_t *is = &box->lines[i];

        if ( IsIn( copy, is->text ) ) {
            char *begins = is == of->line && is->text == (char *)copy->text ? of->had : (char *)Home( of, copy, is->text );
            char *at = is->text + is->pos;

            if ( is == TypedLine( box ) ) {        // a line that was cleared can have no end either
                Remember( number, of, copy, at );
            }
            is->pos = (char *)Home( of, copy, at ) - begins;
            is->text = begins;
        }
    }
    for ( i = 0; i < 20; i++ ) {
        if ( IsIn( copy, textReturns[i] ) ) {
            Remember( number, of, copy, textReturns[i] );
            textReturns[i] = (char *)boxes[number].at;
            returned[i].at = boxes[number].at;
            returned[i].ours = boxes[number].ours;
            returned[i].of = boxes[number].of;
            returned[i].sum = boxes[number].sum;
        }
    }
}

void Words_TypeText( void )
{
    swap_t  swaps[BOXES];
    s32     count = textBoxCount < BOXES ? textBoxCount : BOXES, i;

    if ( !( runFlags & RUNF_TEXTBOX ) ) {
        return;
    }
    for ( i = 0; i < count; i++ ) {
        PutIn( i, &swaps[i] );
    }
    for ( i = 0; i < count; i++ ) {
        isInOther |= swaps[i].line != NULL && copies[i].isOther;
    }
    __real_Menu_TypeText();
    isInOther = 0;
    for ( i = 0; i < count; i++ ) {
        if ( swaps[i].line != NULL ) {
            TakeOut( i, &swaps[i] );
        }
    }
}

/* ===== Lines drawn at once ===== */

// The other disc's text into line, or 0.
static int ChangeToOther( const u8 *str )
{
    static char             message[200];
    STATE_OUT( "used within one call", message );
    const languageText_t    *one;
    const u8                *other;
    s32                     size;

    if ( str == (u8 *)btlMessageText ) {
        other = (const u8 *)message;
        size = strlen( btlMessageText );
        if ( !BattleMessage( message, sizeof( message ) ) || !KeepsWords( str, other, size ) ) {
            return 0;
        }
        return Words_ChangeOther( other, NULL, size, 0, 1, NULL, party, &line );
    }
    one = OneOf( str, &other );
    size = one ? one->at + one->size - (u32)str : 0;
    if ( one == NULL || StaysOurs( one, str ) || !KeepsWords( str, other, size ) ) {
        return 0;
    }
    return Words_ChangeOther( other, NULL, size, 0, 1, NULL, NULL, &line );
}

// The port's own lines of help lie where the console's BIOS was (option.c, mainmenu.c), in English, so that a save state has nothing of another language.
static int IsPortsHelp( const u8 *str )
{
    return (u32)str >= 0x8000F000 && (u32)str < 0x8000F400;
}

static int ChangeToPorts( const u8 *str )
{
    const char *is = PortWord( (const char *)str );

    if ( is == (const char *)str ) {
        return 0;
    }
    line.length = strlen( is );
    memcpy( line.text, is, line.length + 1 );
    line.isOther = 1;
    return 1;
}

// The changed text, or NULL. withOther: it may be the other disc's.
static u8 *Changed( const u8 *str, int withOther )
{
    if ( (u32)str < 0x10000 || IsOurs( str ) ) {
        return NULL;
    }
    if ( IsPortsHelp( str ) ) {
        return withOther && ChangeToPorts( str ) ? line.text : NULL;
    }
    if ( translationOn == 1 && withOther && ChangeToOther( str ) ) {
        return line.text;
    }
    line.isOther = 0;
    if ( !wordsOn || IsPlayers( str ) ) {
        return NULL;
    }
    return Words_Change( str, 0, 1, NULL, str == (u8 *)btlMessageText ? party : NULL, &line ) ? line.text : NULL;
}

const char *Words_Shown( const char *text )
{
    u8 *changed = Changed( (const u8 *)text, 1 );

    return changed ? (char *)changed : text;
}

const char *Words_Name( const char *text )
{
    static char names[8][200];
    static u8   next;
    STATE_OUT( "copies for the next few calls", names, next );
    const char  *shown = Words_Shown( text );

    if ( shown == text ) {
        return text;
    }
    next = ( next + 1 ) % 8;
    strncpy( names[next], shown, sizeof( names[0] ) - 1 );
    return names[next];
}

// Code 1 of a text puts a string in, such as a monster's name in a message of a battle. For the time of a call those are changed ones as well.
static void PutArguments( const u8 *str, int withOther, char *had[ARGUMENTS] )
{
    static u8   codes[ARGUMENTS * 4];           // of the text: that may lie in line, which the strings need
    STATE_OUT( "used within one call", codes );
    s32         count = 0, i;

    for ( i = 0; i < ARGUMENTS; i++ ) {
        had[i] = NULL;
    }
    if ( (u32)str < 0x10000 ) {
        return;
    }
    for ( ; *str && *str < 0xFD && count < sizeof( codes ); str++ ) {
        s32 n = str[1] - '0';

        if ( *str == 1 && n >= 0 && n < ARGUMENTS ) {
            codes[count++] = n;
        }
    }
    for ( i = 0; i < count; i++ ) {
        s32 n = codes[i];

        if ( had[n] != NULL || !Changed( (u8 *)scriptBlock.vars[n].str, withOther ) || line.length >= sizeof( arguments[0] ) ) {
            continue;
        }
        memcpy( arguments[n], line.text, line.length + 1 );
        isOtherArgument[n] = line.isOther;
        had[n] = scriptBlock.vars[n].str;
        scriptBlock.vars[n].str = arguments[n];
    }
}

static void TakeArguments( char *const had[ARGUMENTS] )
{
    s32 i;

    for ( i = 0; i < ARGUMENTS; i++ ) {
        if ( had[i] != NULL ) {
            scriptBlock.vars[i].str = had[i];
        }
    }
}

// Code 5 has the game itself look for a character's name. In line they are written out, when the disc has other ones.
static void WriteNames( void )
{
    static u8   from[WORDS_TEXT + 4];
    STATE_OUT( "used within one call", from );
    s32         length = 0, i;

    memcpy( from, line.text, line.length + 1 );
    for ( i = 0; i < line.length && length < WORDS_TEXT; i++ ) {
        const char  *name = from[i] == 5 && from[i + 1] >= '0' && from[i + 1] < '4' ? charNames[from[i + 1] - '0'] : NULL;
        const u8    *other;
        const languageText_t *one = name ? OneOf( name, &other ) : NULL;

        if ( one != NULL && length + one->textSize < WORDS_TEXT ) {
            memcpy( line.text + length, other, one->textSize - one->lead );
            length += one->textSize - one->lead;
            i++;
        } else {
            line.text[length++] = from[i];
        }
    }
    line.text[length] = 0;
    line.length = length;
}

// How many letters the game draws of a text, with what its codes put in.
static s32 Letters( const u8 *text )
{
    s32 count = 0;

    for ( ; *text; text++ ) {
        if ( *text >= ' ' ) {
            count++;
        } else if ( *text == 17 && text[1] ) {
            text++;
        } else if ( *text >= 1 && *text <= 5 && text[1] ) {
            count += *text == 1 && text[1] >= '0' && text[1] <= '9' && IsOurs( scriptBlock.vars[text[1] - '0'].str ) ? strlen( scriptBlock.vars[text[1] - '0'].str )
                                                                                                             : Inserted( *text, text[1] - '0' );
            text++;
        }
    }
    return count;
}

// What the game is to draw instead of a text, in line, or NULL; and the strings that go into it. TakeArguments afterwards. most: letters there is room for.
static u8 *Instead( const u8 *str, s32 most, char *had[ARGUMENTS] )
{
    u8 *changed = Changed( str, 1 );

    if ( changed && line.isOther ) {
        static u8   other[WORDS_TEXT + 4];      // the strings are made in line too
        STATE_OUT( "used within one call", other );
        s32         length;

        WriteNames();
        length = line.length;
        memcpy( other, line.text, length + 1 );
        PutArguments( other, 1, had );
        memcpy( line.text, other, length + 1 );
        line.length = length;
        line.isOther = 1;
        if ( Letters( line.text ) <= most ) {
            return line.text;
        }
        TakeArguments( had );                   // too long: the game's own
    }
    PutArguments( str, 0, had );
    return Changed( str, 0 );
}

s32 Words_DrawText( u8 *str, s32 x, s32 y, s32 max, s32 stop, s32 flags )
{
    char    *had[ARGUMENTS];
    s32     before = vramQueueCount, width;
    u8      *changed = Instead( str, max, had ), *returns[4];

    memcpy( returns, loadReturns, sizeof( returns ) );
    isInOther = changed != NULL && line.isOther;
    if ( ( flags & 0x40 ) && ( width = OwnText_DrawAhead( changed ? changed : str, str, x, y, max, flags, 1 ) ) > 0 ) {
        TakeArguments( had );
        return width;
    }
    width = __real_Menu_DrawText( changed ? changed : str, x, y, max, stop, flags );
    isInOther = 0;
    if ( vramQueueCount > before ) {
        s32 own = OwnText_DrawAhead( changed ? changed : str, str, x, y, max, flags, 0 );

        width = own > 0 ? own : width;
        vramQueueData[before] = changed ? str : vramQueueData[before];          // it is changed again when the queue is run
    }
    TakeArguments( had );
    memcpy( loadReturns, returns, sizeof( returns ) );
    return width;
}

s32 Words_LoadText( u8 *str, s32 x, s32 y, s32 max, s32 stop, s32 flags )
{
    char    *had[ARGUMENTS];
    s32     width;
    u8      *changed = Instead( str, max, had ), *returns[4];

    memcpy( returns, loadReturns, sizeof( returns ) );
    isInOther = changed != NULL && line.isOther;
    width = OwnText_DrawAhead( changed ? changed : str, str, x, y, max, flags, 1 );
    if ( width == 0 ) {
        width = __real_Menu_LoadText( changed ? changed : str, x, y, max, stop, flags );
    }
    isInOther = 0;
    TakeArguments( had );
    memcpy( loadReturns, returns, sizeof( returns ) );      // nothing reads them, but no address of ours is to stay in the game's memory
    return width;
}

// The two answers to a question.
s32 Words_DrawTextLines( s32 flags )
{
    u8      *had[2], *changed, *returns[4];
    char    *hadThere[2][ARGUMENTS];
    s32     width, i;

    memcpy( returns, loadReturns, sizeof( returns ) );
    for ( i = 0; i < 2; i++ ) {
        had[i] = scriptBlock.vars[10 + i].text;
        isOtherAnswer[i] = 0;
        changed = Instead( had[i], WORDS_ROOM, hadThere[i] );
        if ( changed && line.length < sizeof( answers[0] ) ) {
            memcpy( answers[i], changed, line.length + 1 );
            isOtherAnswer[i] = line.isOther;
            scriptBlock.vars[10 + i].text = answers[i];
        }
    }
    isInOther = isOtherAnswer[0] || isOtherAnswer[1];
    width = __real_Menu_DrawTextLines( flags );
    isInOther = 0;
    for ( i = 0; i < 2; i++ ) {
        scriptBlock.vars[10 + i].text = had[i];
        TakeArguments( hadThere[1 - i] );      // the last one that has changed them comes first
    }
    memcpy( loadReturns, returns, sizeof( returns ) );
    return width;
}

/* ===== The letters ===== */

static int IsOther( const u8 *at )
{
    s32 i;

    if ( isInOther && *at < 0x80 ) {
        return 1;
    }
    if ( at >= line.text && at < line.text + sizeof( line.text ) && line.isOther ) {
        return 1;
    }
    if ( translationOn == TRANSLATION_OWN ) {
        return (u32)at >= 0x80010000 && (u32)at < 0x80200000;           // not the few that the program has of its own
    }
    if ( at >= line.text && at < line.text + sizeof( line.text ) ) {
        return line.isOther;
    }
    for ( i = 0; i < BOXES; i++ ) {
        if ( at >= copies[i].text && at < copies[i].text + sizeof( copies[i].text ) ) {
            return copies[i].isOther;
        }
    }
    if ( (char *)at >= arguments[0] && (char *)at < arguments[ARGUMENTS] ) {
        return isOtherArgument[( (char *)at - arguments[0] ) / sizeof( arguments[0] )];
    }
    return at >= answers[0] && at < answers[2] && isOtherAnswer[( at - answers[0] ) / sizeof( answers[0] )];
}

#define OTHER_LETTER    0x100                   // a code that the game has none of

s32 Words_ReadChar( u8 *str, s32 *len, u16 *code )
{
    if ( (u32)str >= 0x10000 && *str >= ' ' && glyphW == 8 && IsOther( str ) ) {
        *len = 1;
        *code = OTHER_LETTER | *str;
        return 1;
    }
    return __real_Menu_ReadChar( str, len, code );
}

u8 *Words_GetGlyph( u16 c )
{
    if ( c < OTHER_LETTER + ' ' || c >= OTHER_LETTER * 2 || glyphH == 16 ) {
        return __real_Menu_GetGlyph( c );
    }
    return translationOn == TRANSLATION_OWN ? __real_Menu_GetGlyph( c & 0xFF ) : (u8 *)Translation_Letter( c & 0xFF );
}

/* ===== Menu_Printf ===== */

// The arguments that are names of the player's. How many.
static s32 NamesIn( const char *fmt, va_list args, const char **to )
{
    s32 count = 0;

    for ( ; *fmt; fmt++ ) {
        if ( *fmt != '%' ) {
            continue;
        }
        for ( fmt++; ( *fmt >= '0' && *fmt <= '9' ) || *fmt == 'l'; fmt++ ) {
        }
        if ( *fmt == 's' ) {
            const char *text = va_arg( args, char * );

            if ( ( IsPlayers( text ) || (u32)text >= FIRST_OF_MENU ) && count < NAME_ARGS ) {
                to[count++] = text;
            }
        } else if ( *fmt == 'd' || *fmt == 'u' || *fmt == 'x' || *fmt == 'X' || *fmt == 'c' ) {
            va_arg( args, s32 );
        } else if ( !*fmt ) {
            break;
        }
    }
    return count;
}

// The game has 500 letters for each picture (textSprtPool) and does not look whether they last: its own texts never need so many. Longer ones may take what
// those leave, and how many that will be the picture before tells.
static s32      ownLetters, ownBefore;          // of the game's own texts in this picture, up to and with this one, and in the last one
STATE_OUT( "counted anew with each picture", ownLetters, ownBefore );

static void CountLetters( s32 letters )
{
    if ( nextTextSprt == textSprtPool[0] || nextTextSprt == textSprtPool[1] ) {
        ownBefore = ownLetters;
        ownLetters = 0;
    }
    ownLetters += letters;
}

static s32 Free( void )
{
    return ( nextTextSprt < textSprtPool[1] ? textSprtPool[1] : textSprtPool[2] ) - nextTextSprt;
}

static int HasRoom( s32 letters )
{
    return letters < PRINT_ROOM && Free() - letters > ( ownBefore > ownLetters ? ownBefore - ownLetters : 0 ) + SPRITES_LEFT;
}

#define SLOTS           24                      // arguments of one Menu_Printf, 4 bytes each

static int      isPorts;                        // it prints a text of the port's own
STATE_OUT( "used within one call", isPorts );
static char     printed[PRINT_ROOM];            // what the game itself would have there
static char     *printedAt;                     // NULL: that is what it has
static s16      spacing;                        // the game's own textSpacing.advance while the other way round is there, or 0
STATE_OUT( "of the last Menu_Printf", printed, printedAt, spacing );

// Menu_Printf reads two bytes as one letter when the spacing is below 0. The other disc's letters are one byte, so for a text that has some the spacing is
// the same one above 0. The call is not over when we are, so it goes back at the next one.
static void TurnSpacing( const char *text )
{
    for ( ; textSpacing.advance < 0 && *text; text++ ) {
        if ( (u8)*text >= 0x80 ) {
            spacing = textSpacing.advance;
            textSpacing.advance = -spacing;
        }
    }
}

static void TurnSpacingBack( s16 *advance )
{
    if ( spacing != 0 && *advance == -spacing ) {
        *advance = spacing;
    }
}

static int HasHighLetters( const char *text )
{
    for ( ; *text && (u8)*text < 0x80; text++ ) {
    }
    return *text != 0;
}

// Whether the picture that Menu_Printf takes its letters from has the other disc's.
static int PutLetters( void )
{
    RECT            rect;
    int             x, y, w, h;
    unsigned short  *from;
    s32             whose = Translation_WhoseLetters();

    if ( whose == 0 ) {
        from = Translation_Letters( &x, &y, &w, &h );
        setRECT( &rect, x, y, w, h );
        LoadImage( &rect, (u_long *)from );
    }
    return whose >= 0;
}

// The other disc's text for one that is printed, if it is not too long. A name can be as long as the longest one of its kind, as every place for one has room for it.
// Anything else as long as the game's own.
static const languageText_t *ForPrint( const char *text, const u8 **to )
{
    const languageText_t    *one = OneOf( text, to );
    s32                     most;

    if ( one == NULL || StaysOurs( one, (const u8 *)text ) ) {
        return NULL;
    }
    switch ( one->table ) {
    case LANGUAGE_CHARS: case LANGUAGE_FIRST_CHARS: case LANGUAGE_ITEMS: case LANGUAGE_ARMS: case LANGUAGE_FAST_DRAWS: case LANGUAGE_SPELLS: case LANGUAGE_FIRST_SPELLS:
    case LANGUAGE_AUTO_BATTLES: case LANGUAGE_TOOLS: case LANGUAGE_PLACES: case LANGUAGE_MONSTERS: case LANGUAGE_ENEMY_SKILLS: case LANGUAGE_FORCES:
    case LANGUAGE_GUARDIANS: case LANGUAGE_CLASSES: case LANGUAGE_CONDITIONS:
        most = Translation_Widest( one->table );
        break;
    default:
        most = one->size - one->lead;
    }
    return one->textSize - one->lead <= most && KeepsWords( (const u8 *)text, *to, one->at + one->size - (u32)text ) ? one : NULL;
}

// The same print with the other disc's texts into dst. 0: it has none, or they cannot be shown, and dst is to be made anew.
static int PrintOther( char *dst, char *fmt, va_list args, const char **names )
{
    static char     texts[NAME_ARGS][100];
    static u32      slots[SLOTS];
    STATE_OUT( "used within one call", texts, slots );
    const u8        *other;
    const char      *p;
    va_list         ours;
    s32             count = 0, taken = 0, isPair = 0;

    if ( ForPrint( fmt, &other ) && !strchr( fmt, '%' ) && !strchr( (const char *)other, '%' ) ) {
        fmt = (char *)other;
        taken = 1;
    } else {
        isPair = HasHighLetters( fmt );
    }
    for ( p = fmt; *p && count < SLOTS; p++ ) {
        if ( *p != '%' ) {
            continue;
        }
        for ( p++; ( *p >= '0' && *p <= '9' ) || *p == 'l'; p++ ) {
        }
        if ( *p == 's' ) {
            char                    *text = va_arg( args, char * );
            const languageText_t    *one = taken < NAME_ARGS ? ForPrint( text, &other ) : NULL;

            if ( one != NULL && one->text + one->textSize - other < sizeof( texts[0] ) ) {
                memcpy( texts[taken], other, one->text + one->textSize - other );
                texts[taken][one->text + one->textSize - other] = 0;
                text = texts[taken++];
            } else {
                isPair |= HasHighLetters( text );
            }
            slots[count++] = (u32)text;
        } else if ( *p == 'd' || *p == 'u' || *p == 'x' || *p == 'X' || *p == 'c' ) {
            slots[count++] = va_arg( args, u32 );
        } else if ( !*p ) {
            break;
        }
    }
    if ( !taken || isPair ) {
        return 0;
    }
    *(void **)&ours = slots;                    // on both machines that the game's code is compiled for a list of arguments is the place of the next one
    __real_Sys_VSprintf( dst, fmt, ours );
    if ( wordsOn && Words_ChangeOther( (u8 *)dst, NULL, strlen( dst ), 0, 1, NULL, names, &line ) && line.found && line.length < PRINT_ROOM ) {
        memcpy( dst, line.text, line.length + 1 );
    }
    return ( strlen( dst ) <= strlen( printed ) || HasRoom( strlen( dst ) ) ) && ( !HasHighLetters( dst ) || PutLetters() );
}

// In a copy of the console's memory: what the game itself would have there.
void Words_Clean( unsigned char *memory )
{
    if ( printedAt != NULL ) {
        memcpy( memory + ( (u32)printedAt & 0x1FFFFF ), printed, strlen( printed ) + 1 );
    }
    TurnSpacingBack( (s16 *)( memory + ( (u32)&textSpacing.advance & 0x1FFFFF ) ) );
}

void Words_Forget( void )
{
    printedAt = NULL;
    spacing = 0;
}

char *Words_VSprintf( char *dst, char *fmt, va_list args )
{
    const char  *names[NAME_ARGS + 1];
    va_list     again;
    char        *done;

    TurnSpacingBack( &textSpacing.advance );
    Words_Forget();
    __builtin_va_copy( again, args );
    done = __real_Sys_VSprintf( dst, fmt, args );
    if ( dst == (char *)printfText ) {
        CountLetters( strlen( dst ) );
    }
    if ( translationOn == TRANSLATION_OWN && dst == (char *)printfText && HasHighLetters( dst ) ) {
        PutLetters();
        TurnSpacing( dst );
    } else if ( isPorts && translationOn == 1 && dst == (char *)printfText ) {
        if ( HasHighLetters( dst ) && PutLetters() ) {
            printed[0] = 0;
            printedAt = dst;
            TurnSpacing( dst );
        }
    } else if ( translationOn == 1 && dst == (char *)printfText && strlen( dst ) < PRINT_ROOM ) {
        va_list third;

        __builtin_va_copy( third, again );
        names[NamesIn( fmt, third, names )] = NULL;
        va_end( third );
        __builtin_va_copy( third, again );
        strcpy( printed, dst );
        if ( PrintOther( dst, fmt, third, names ) ) {
            printedAt = dst;
            TurnSpacing( dst );
        } else {
            strcpy( dst, printed );
        }
        va_end( third );
    }
    if ( wordsOn && !printedAt && Words_Change( (u8 *)dst, 0, 1, NULL, NULL, &line ) ) {
        names[NamesIn( fmt, again, names )] = NULL;
        if ( Words_Change( (u8 *)dst, 0, 1, NULL, names, &line ) && HasRoom( line.length ) ) {
            memcpy( dst, line.text, line.length + 1 );
        }
    }
    if ( dst == (char *)printfText && ( translationOn || wordsOn ) && strlen( dst ) > Free() ) {
        dst[Free() > 0 ? Free() : 0] = 0;       // a window that was not there in the picture before, after longer texts
    }
    va_end( again );
    return done;
}

void Words_Print( s32 x, s32 y, s32 colour, const char *format, const char *name )
{
    isPorts = 1;
    Menu_Printf( x, y, colour, 0, (char *)format, name );
    isPorts = 0;
}
