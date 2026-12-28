// owntext.c -- a European disc that is played alone: its texts where they are longer than the American program has room for
//
// The American program draws many a line ahead into the video memory, for as many letters as its own texts have, and then shows that place in one piece. A longer text
// would be cut there. Two things are done about it, and only with such a disc (TRANSLATION_OWN); with the American one no picture changes:
//
// - Any line that has more letters than its place is drawn closer together (OwnText_DrawAhead, by way of words.c): each letter as wide as it is instead of 8 dots, and
//   when that is not enough, narrower. So it stays in its place, whole, and nothing around it has to move.
// - The memory card's screens are laid out as the European program has them: wider windows, the texts in the middle of them by their length, and its own places for
//   the pictures with words. A text that is too wide for its window goes on in the next line. src/ut0 calls these functions where it would draw its own.
// - The French, German, Italian and Spanish program has some of its menus laid out differently from the English one: those places are at the end of this file.
#include "common.h"
#include "main/main.h"
#include "main/menu_screen.h"
#include "main/menu_shop.h"
#include "state.h"
#include "../sys/translation.h"
#include "cardplaces.h"
#include "owntext.h"
#include "words.h"

extern int snprintf( char *text, unsigned size, const char *format, ... );
extern int Disc_Release( void );                // ../sys/disc.h: a number in languageReleases, -1 the American disc

#define LETTER_W        8
#define LETTER_H        12
#define LINE_LETTERS    32                      // of a text box: a line has that much of the video memory
#define NEXT_LINE       13
#define IN_MEMORY( p )  ( (u32)( p ) >= 0x80010000 && (u32)( p ) < 0x80200000 )

/* ===== Lines that are drawn ahead ===== */

#define MOST_LETTERS    96
#define DEEPEST         4                       // texts within texts, as in Menu_LoadText
#define BLANK_W         4
#define GLYPH_DOTS      16                      // that Menu_RenderGlyph makes

typedef struct {
    u16 code;
    s32 flags;                                  // the colour, and the shadow
} letter_t;

static letter_t letters[MOST_LETTERS];
static u8       dots[LETTER_H][MOST_LETTERS * ( LETTER_W + 2 )];        // a line, one byte for each dot
static char     number[16];
STATE_OUT( "used within one call", letters, dots, number );

// The letters of a text, with what its codes put in; how many. The blanks at the end do not count.
static s32 Spell( const u8 *text, s32 flags )
{
    const u8    *after[DEEPEST];
    s32         depth = 0, count = 0, length, n;
    u16         code;

    while ( count < MOST_LETTERS ) {
        if ( Menu_ReadChar( (u8 *)text, &length, &code ) ) {
            text += length;
            letters[count].code = code;
            letters[count++].flags = flags;
            continue;
        }
        if ( code == 0 || code == 13 ) {
            if ( depth == 0 ) {
                break;
            }
            text = after[--depth];
            continue;
        }
        text++;
        if ( code > 5 && code != 17 ) {
            continue;
        }
        n = *text++ - '0';
        if ( code == 17 ) {
            flags = ( flags & 0xFF00 ) | n;
            continue;
        }
        if ( n < 0 || n > 9 || depth == DEEPEST ) {
            continue;
        }
        after[depth++] = text;
        if ( code == 1 ) {
            text = (u8 *)scriptBlock.vars[n].str;
        } else if ( code == 5 ) {
            text = (u8 *)charNames[n % 4];
        } else {
            snprintf( number, sizeof( number ), code == 2 ? "%d" : code == 3 ? "%u" : "%x", (int)scriptBlock.vars[n].n );
            text = (u8 *)number;
        }
    }
    while ( count > 0 && letters[count - 1].code % 0x100 == ' ' ) {
        count--;
    }
    return count;
}

// The picture of a letter to dots, from x on, without what is empty on both sides. How wide it is, with its shadow or the gap behind it.
static s32 PutGlyph( const letter_t *of, s32 x )
{
    u_long      glyph[GLYPH_DOTS * 9 / 4];
    const u8    *from = (u8 *)Menu_RenderGlyph( of->code, glyph, of->flags );
    s32         first = GLYPH_DOTS, last = -1, row, i;

#define DOT( row, i )   ( from[( row ) * GLYPH_DOTS / 2 + ( i ) / 2] >> ( i ) % 2 * 4 & 0xF )
    for ( row = 0; row < LETTER_H; row++ ) {
        for ( i = 0; i < GLYPH_DOTS; i++ ) {
            if ( DOT( row, i ) ) {
                first = i < first ? i : first;
                last = i > last ? i : last;
            }
        }
    }
    if ( last < 0 ) {
        return BLANK_W;
    }
    for ( row = 0; row < LETTER_H; row++ ) {
        for ( i = first; i <= last; i++ ) {
            dots[row][x + i - first] = DOT( row, i );
        }
    }
#undef DOT
    return last - first + 1 + !( of->flags & 0x100 );
}

// The whole line to dots, not wider than room. The blanks get what is left of it, up to the width of a letter. How wide it is.
static s32 PutLine( s32 count, s32 room )
{
    s32 width = 0, blanks = 0, more = 0, pass, row, i;

    for ( pass = 0; pass < 2; pass++ ) {
        memset( dots, 0, sizeof( dots ) );
        for ( width = blanks = i = 0; i < count; i++ ) {
            if ( letters[i].code % 0x100 == ' ' ) {
                width += BLANK_W + more;
                blanks++;
            } else {
                width += PutGlyph( &letters[i], width );
            }
        }
        if ( pass == 0 ) {
            if ( width >= room || blanks == 0 ) {
                break;
            }
            more = ( room - width ) / blanks;
            more = more > LETTER_W - BLANK_W ? LETTER_W - BLANK_W : more;
        }
    }
    if ( width <= room ) {
        return width;
    }
    for ( row = 0; row < LETTER_H; row++ ) {    // narrower: the strokes are two dots wide, so none gets lost before the line is half as wide
        for ( i = 0; i < room; i++ ) {
            dots[row][i] = dots[row][i * width / room];
        }
    }
    return room;
}

// How many dots of a line for so many letters the game shows: all of them, but for these.
static s32 RoomFor( s32 most )
{
    return most == 17 ? 132                     // the name of a place, in the lists of the options and in a save
           : most == 5 ? 36                     // "Yes" and "No"
           : most * LETTER_W;
}

// Several words behind each other, which the game shows in pieces: their places have to stay.
static s32 IsInPieces( const u8 *text )
{
    const char *at = (const char *)text;

    if ( screenStack[screenDepth] == MSCREEN_MAGIC_GUILD ) {
        return at == scriptBlock.texts[GUILDTEXT_MENU] || at == scriptBlock.texts[GUILDTEXT_BIND] || at == scriptBlock.texts[GUILDTEXT_PICKED];
    }
    return screenStack[screenDepth] == MSCREEN_CARD_SAVE && ( at == cardTexts[CARDTEXT_NO_DATA] || at == cardTexts[CARDTEXT_CONFIRM] );
}

s32 OwnText_DrawAhead( const u8 *text, const u8 *shown, s32 x, s32 y, s32 most, s32 flags, s32 isDrawn )
{
    static u8   line[LETTER_H * MOST_LETTERS * LETTER_W / 2];
    STATE_OUT( "used within one call", line );
    s32         room = RoomFor( most ), count, width, row, i;
    RECT        rect;

    if ( translationOn != TRANSLATION_OWN || !text || most > MOST_LETTERS || ( flags & 0x80 ) || IsInPieces( shown ) ) {
        return 0;
    }
    count = Spell( text, flags );
    if ( count * LETTER_W <= room ) {
        return 0;
    }
    if ( count == MOST_LETTERS || count * LETTER_W > room * 2 ) {       // nobody can read that
        Translation_IsCut( (const char *)text );
    }
    Menu_SetGlyphLayout( flags );
    width = PutLine( count, room );
    if ( isDrawn ) {
        for ( row = 0; row < LETTER_H; row++ ) {
            for ( i = 0; i < most * LETTER_W; i += 2 ) {
                line[( row * most * LETTER_W + i ) / 2] = i < width ? dots[row][i] | dots[row][i + 1] << 4 : 0;
            }
        }
        setRECT( &rect, x, y, most * LETTER_W / 4, LETTER_H );
        LoadImage( &rect, (u_long *)line );
        if ( flags & 0x40 ) {
            DrawSync( 0 );
        }
    }
    return width;
}

/* ===== In a window ===== */

#define MOST_LINES      3
#define EDGE            8                       // of a window, on each side
#define MOST_IN_TEXT    200

typedef struct {
    s32 from, length;
} line_t;

const char *OwnText_More( s32 which )
{
    const u32 *at = (u32 *)MORE_TEXTS_AT;

    return translationOn == TRANSLATION_OWN && at[0] == MORE_TEXTS_AT && IN_MEMORY( at[1 + which] ) ? (const char *)at[1 + which] : NULL;
}

void OwnText_Fill( char *to, s32 size, const char *text, s32 value )
{
    s32 length = 0;

    for ( text = Words_Shown( text ); *text && length < size - 12; text++ ) {
        if ( ( *text == 2 && text[1] ) || ( *text == '%' && text[1] == 'd' ) ) {
            length += snprintf( to + length, 12, "%d", (int)value );
            text++;
        } else if ( *text == 17 && text[1] ) {
            text++;
        } else if ( (u8)*text >= ' ' ) {
            to[length++] = *text;
        }
    }
    to[length] = 0;
}

// Where the lines of a text begin, each of at most so many letters. A word that is longer than a line is broken. How many lines there are; none has more than rows.
static s32 Break( const char *text, s32 most, s32 rows, line_t *to )
{
    s32 count = 0, at = 0, i;

    while ( count < rows ) {
        while ( text[at] == ' ' ) {
            at++;
        }
        if ( !text[at] ) {
            break;
        }
        to->from = at;
        to->length = 0;
        for ( i = 0; i <= most; i++ ) {
            if ( !text[at + i] || text[at + i] == ' ' ) {
                to->length = i;
                if ( !text[at + i] ) {
                    break;
                }
            }
        }
        if ( to->length == 0 ) {
            to->length = most;
        }
        at += to->length;
        to++;
        count++;
    }
    return count;
}

static void CheckEnd( const char *text, const line_t *lines, s32 count )
{
    s32 end = count > 0 ? lines[count - 1].from + lines[count - 1].length : 0;

    while ( text[end] == ' ' ) {
        end++;
    }
    if ( text[end] ) {
        Translation_IsCut( text );
    }
}

static void PrintLine( s32 x, s32 y, s32 colour, const char *text, const line_t *of )
{
    char one[MOST_IN_TEXT];

    memcpy( one, text + of->from, of->length );
    one[of->length] = 0;
    textSpacing.advance = -LETTER_W;
    Menu_Printf( x, y, colour, 0, "%s", one );
}

// The lines, all about as long as each other, around middle. y is the place of a line that is alone: more of them stand around it.
static void Print( s32 middle, s32 y, s32 width, s32 rows, s32 colour, const char *text )
{
    line_t  lines[MOST_LINES], others[MOST_LINES];
    s32     most = width / LETTER_W, count = Break( text, most, rows, lines ), i;

    CheckEnd( text, lines, count );
    while ( count > 1 && Break( text, --most, rows, others ) == count && others[count - 1].from + others[count - 1].length == lines[count - 1].from + lines[count - 1].length ) {
        memcpy( lines, others, sizeof( lines ) );
    }
    for ( i = 0; i < count; i++ ) {
        PrintLine( middle - lines[i].length * LETTER_W / 2, y + i * LETTER_H - ( count - 1 ) * LETTER_H / 2, colour, text, &lines[i] );
    }
    Menu_SetTPage( 0x3C0, 0x100 );
}

static void Say( const menuPanel_t *panel, s32 y, s32 rows, s32 colour, const char *text, s32 value )
{
    char filled[MOST_IN_TEXT];

    OwnText_Fill( filled, sizeof( filled ), text, value );
    Print( panel->rect.w / 2, y, panel->rect.w - 2 * EDGE, rows, colour, filled );
}

/* ===== The screen for the saves ===== */

#define ANSWER_W        0x20                    // "OK" and "Cancel" are pictures of the disc

static void PutAnswer( menuPanel_t *panel, s32 x, s32 which, s32 isLit )
{
    panel->bright = isLit ? 0x80 : 0x40;
    Menu_DrawSprt( x, 0x24, ANSWER_W, 0xC, 0x80, 0x60 + which * 0xC, 0x1A0, 0x1E7 );
    panel->bright = 0x80;
}

s32 OwnText_DrawStartChars( u_long *ot, s32 buf )
{
    char    text[MOST_IN_TEXT];
    line_t  lines[MOST_LINES];
    s32     i, j, k, face, count, left, width;

    if ( translationOn != TRANSLATION_OWN ) {
        return 0;
    }
    for ( i = 0; i < 3; i++ ) {
        menuPanel_t *panel = &startCharPanels[j = startCharOrder[startChar][i]];

        Menu_SetDrawTarget( ot, panel );
        panel->bright = i == 0 ? 0x80 : 0x40;
        OwnText_Fill( text, sizeof( text ), cardTexts[CARDTEXT_YOUTH + j], 0 );
        width = panel->rect.w - 2 * EDGE;
        left = 0;
        if ( Break( text, width / LETTER_W, 2, lines ) > 1 ) {          // two lines: beside the face
            left = 0x1E;
            width -= left;
        }
        count = Break( text, width / LETTER_W, 2, lines );
        CheckEnd( text, lines, count );
        for ( k = 0; k < count; k++ ) {
            PrintLine( left + 0xA, 0x1C - ( count - 1 - k ) * LETTER_H, 3, text, &lines[k] );
        }
        Menu_SetTPage( 0x3C0, 0x100 );
        Menu_SetTPage( 0x180, 0x100 );
        if ( i == 0 ) {
            Menu_DrawCursor( left + 8, 0x1B - ( count - 1 ) * LETTER_H, width, count * LETTER_H + 2, 2 );
        } else {
            Menu_DrawCursor( left + 8, 0x1C - ( count - 1 ) * LETTER_H, width, count * LETTER_H, 0x1F40 );
        }
        face = Game_GetCharLook( j );
        Menu_DrawSprt( 0xC, 8, 0x18, 0x20, face % 2 * 0x48, face / 2 * 32 + 0xC0, face * 16, 0x1EC );
        Menu_SetTPage( 0x3C0, 0x1C0 );
        Menu_DrawPanel( panel, ot, buf, 0 );
        if ( j == 1 ) {                         // below the three, on the screen itself
            panel->bright = 0x80;
            OwnText_Fill( text, sizeof( text ), cardTexts[CARDTEXT_PICK_CHAR], 0 );
            Print( 160 - panel->rect.x, 0x66, 304, 3, textColour, text );
            Menu_SetTPage( 0x180, 0x100 );
        }
    }
    return 1;
}

s32 OwnText_DrawSaveAsk( u_long *ot, s32 buf )
{
    s32         isSave = saveScreenMode == SAVEMODE_SAVE;
    const char  *text;

    if ( translationOn != TRANSLATION_OWN ) {
        return 0;
    }
    saveAskPanel.bright = 0x80;
    if ( cardMode == CARDMODE_FORMAT || cardScreenState == CARDSTATE_ASK ) {
        text = OwnText_More( cardMode == CARDMODE_FORMAT ? MORE_ASK_FORMAT : isSave ? MORE_ASK_SAVE : MORE_ASK_LOAD );
        if ( !text ) {
            return 0;
        }
        Say( &saveAskPanel, 0x10, 2, textColour, text, curCard + 1 );
        PutAnswer( &saveAskPanel, 0x40, 0, cardPick == 0 );
        PutAnswer( &saveAskPanel, 0x80, 1, cardPick == 1 );
        Menu_SetTPage( 0x180, 0x100 );
        Menu_DrawPanel( &saveAskPanel, ot, buf, 0 );
    } else if ( cardScreenState == CARDSTATE_RUN ) {
        if ( cardStep <= CARD_STEP_ERROR ) {
            Say( &saveAskPanel, 0x1A, 3, textColour, cardTexts[isSave ? CARDTEXT_SAVING : CARDTEXT_LOADING], 0 );
        } else {
            Say( &saveAskPanel, 0x10, 2, textColour, cardTexts[isSave ? CARDTEXT_SAVE_FAILED : CARDTEXT_LOAD_FAILED], 0 );
            PutAnswer( &saveAskPanel, ( saveAskPanel.rect.w - ANSWER_W ) / 2, 0, 1 );
            Menu_SetTPage( 0x180, 0x100 );
        }
        Menu_DrawPanel( &saveAskPanel, ot, buf, 0 );
    }
    return 1;
}

s32 OwnText_DrawSaveInfo( void )
{
    const char  *text;
    s32         state = cardSaves[saveCard][saveSlot].state;

    if ( translationOn != TRANSLATION_OWN ) {
        return 0;
    }
    if ( cardScreenState == CARDSTATE_READ ) {
        text = cardMode == CARDMODE_FORMAT ? OwnText_More( MORE_NOT_FORMATTED ) : NULL;
        Say( &saveInfoPanel, 0x12, 3, 4, text ? text : cardTexts[cardMode == CARDMODE_FORMAT ? CARDTEXT_NOT_FORMATTED : cardMode == CARDMODE_FORMATTING ? CARDTEXT_FORMATTING : CARDTEXT_CHECKING],
             curCard + 1 );
        return 1;
    }
    if ( cardScreenState < CARDSTATE_PICK || ( state != 0 && state != -1 ) ) {
        return 0;
    }
    text = OwnText_More( state == 0 ? MORE_NO_DATA : MORE_OTHER_DATA );
    if ( text ) {
        Say( &saveInfoPanel, 0x12, 3, textColour, text, 0 );
    }
    return text != NULL;
}

/* ===== The screen for the files ===== */

#define PICTURE( x, y, w, h, u, v )     Menu_DrawSprt( x, y, w, h, u, v, 0x1A0, 0x1E6 )

// The number of a card behind the words, and one of the pictures with words, of which some end with a piece of another.
#define PUT_CARD( x, y, card )          PICTURE( x, y, 8, 0x10, ( card ) * 8 + 0x40, 0xC0 )
#define PUT_WORDS( x, y, w, v )         PICTURE( x, y, w, 0x10, 0x30, v )
#define PUT_CARD_WORDS( x, y, w )       PICTURE( x, y, w, 0x10, 0x63, 0xB0 )

static void PutIcon( s32 x )
{
    const cardFile_t *file = &cardDirs[chosenCard][chosenFile];

    Menu_DrawSprt( x, 0x10, 0x10, 0x10, file->slot * 16, ( chosenCard * 3 + cardCounter / 12 % ( file->iconFrames > 0 ? file->iconFrames : 1 ) ) * 16, chosenCard * 16 + 0x180,
                   file->slot + 0x1F0 );
}

static void PutQuestion( void )
{
    switch ( cardMode ) {
    case CARDMODE_FORMAT:
        PUT_CARD( 0xB0, 0x10, curCard );
        PUT_WORDS( 0x28, 0x10, 0xA0, 0xB0 );
        break;
    case CARDMODE_COPY:
        PutIcon( 0x1E );
        PUT_CARD( 0xBF, 0x10, !chosenCard );
        PUT_WORDS( 0x2F, 0x10, 0xA8, 0x60 );
        break;
    case CARDMODE_DELETE:
        PutIcon( 0x14 );
        PUT_CARD( 0xCB, 0x10, chosenCard );
        PUT_WORDS( 0x24, 0x10, 0xB8, 0x70 );
        break;
    case CARDMODE_COPY_ALL:
        PUT_CARD( 0xAC, 8, chosenCard );
        PUT_WORDS( 0xC, 8, 0x50, 0x80 );
        PUT_CARD( 0xD5, 0x18, !chosenCard );
        PUT_WORDS( 0xC, 0x18, 0x80, 0x90 );
        PUT_CARD_WORDS( 0x57, 8, 0x58 );
        PUT_CARD_WORDS( 0x7F, 0x18, 0x68 );
        break;
    case CARDMODE_DELETE_ALL:
        PUT_CARD( 0xD4, 0x10, chosenCard );
        PUT_WORDS( 0xB, 0x10, 0xD0, 0xA0 );
        PUT_CARD_WORDS( 0x7F, 0x10, 0x68 );
        break;
    }
}

s32 OwnText_DrawFileAsk( u_long *ot, s32 buf )
{
    char    both[MOST_IN_TEXT], end[MOST_IN_TEXT];
    s32     j;

    if ( translationOn != TRANSLATION_OWN ) {
        return 0;
    }
    if ( cardMode >= CARDMODE_FORMAT && cardMode <= 9 && fileOpStep < 10 ) {
        for ( j = 0; j < 2; j++ ) {
            cardAskPanel.bright = cardPick == j ? 0x80 : 0x40;
            PICTURE( j * 0x40 + 0x48, 0x34, ANSWER_W, 0xC, 0, j * 0xC + 0xD0 );
        }
        cardAskPanel.bright = 0x80;
        PutQuestion();
        Menu_SetTPage( 0x180, 0x100 );
        Menu_DrawPanel( &cardAskPanel, ot, buf, 0 );
    }
    if ( cardMode >= CARDMODE_COPY && cardMode <= CARDMODE_DELETE_ALL && fileOpStep == 101 ) {
        OwnText_Fill( both, sizeof( both ), cardTexts[cardMode <= CARDMODE_COPY_ALL ? CARDTEXT_COPY_FAILED : CARDTEXT_DELETE_FAILED], 0 );
    } else if ( cardScreenState == CARDSTATE_READ && cardStep == 111 ) {
        OwnText_Fill( both, sizeof( both ), cardTexts[CARDTEXT_UNDELETE], 0 );
        OwnText_Fill( end, sizeof( end ), cardTexts[CARDTEXT_FAILED], 0 );
        snprintf( both + strlen( both ), sizeof( both ) - strlen( both ), " %s", end );
    } else {
        return 1;
    }
    cardAskPanel.bright = 0x80;
    Say( &cardAskPanel, 0x14, 3, textColour, both, 0 );
    PICTURE( ( cardAskPanel.rect.w - ANSWER_W ) / 2, 0x34, ANSWER_W, 0xC, 0, 0xD0 );
    Menu_SetTPage( 0x180, 0x100 );
    Menu_DrawPanel( &cardAskPanel, ot, buf, 0 );
    return 1;
}

// In the text itself, which lies in the game's memory: a blank becomes the code for the next line. The window has room for two; it can grow for a third.
void OwnText_BreakLines( char *text, menuPanel_t *panel, const RECT *rect )
{
    s32     most = ( rect->w - 3 * EDGE ) / LETTER_W, letters = 0, rows = 1;
    char    *first = text, *blank = NULL;

    if ( translationOn != TRANSLATION_OWN ) {
        return;
    }
    panel->rect = *rect;
    if ( !text || Words_Shown( text ) != text ) {
        return;
    }
    most = most > LINE_LETTERS ? LINE_LETTERS : most;
    for ( ; *text; text++ ) {
        if ( *text == NEXT_LINE ) {
            letters = 0;
            blank = NULL;
            rows++;
        } else if ( (u8)*text >= ' ' ) {
            blank = *text == ' ' ? text : blank;
            if ( ++letters > most && blank ) {
                *blank = NEXT_LINE;
                letters = text - blank;
                blank = NULL;
                rows++;
            }
        } else if ( ( ( *text >= 1 && *text <= 5 ) || *text == 17 ) && text[1] ) {
            text++;
        }
    }
    if ( rows > 2 ) {
        panel->rect.y -= EDGE;
        panel->rect.h += 2 * EDGE;
    }
    if ( rows > 3 ) {
        Translation_IsCut( first );
    }
}

/* ===== The menus of the later program ===== */

int OwnText_IsLater( void )
{
    return translationOn == TRANSLATION_OWN && Disc_Release() > 0;      // 0 is the English one
}

s32 OwnText_PageWidth( s32 page, s32 american )
{
    if ( !OwnText_IsLater() ) {
        return american;
    }
    return page == OPTION_MVS ? 144 : page == OPTION_CURSOR ? 160 : american;
}

s32 OwnText_PageCursor( s32 page, s32 entry, s32 american )
{
    static const u8 sound[2] = { 58, 64 }, cursor[2] = { 65, 72 };      // left, right

    if ( !OwnText_IsLater() ) {
        return american;
    }
    switch ( page ) {
    case OPTION_MVS:
        return 126;
    case OPTION_SOUND:
        return sound[entry & 1];
    case OPTION_CURSOR:
        return cursor[entry & 1];
    }
    return american;
}

// The longer of the two texts is in the middle of the window, with the icons before both
s32 OwnText_DrawItemMenu( const menuWindow_t *win )
{
    s32 letters = 0, left, i;

    if ( !OwnText_IsLater() ) {
        return 0;
    }
    for ( i = 0; i < 2; i++ ) {
        left = strlen( Words_Shown( itemMenuEntries[i]->text ) );
        letters = left > letters ? left : letters;
    }
    left = ( win->panel.rect.w - letters * LETTER_W ) / 2;
    for ( i = 0; i < 2; i++ ) {
        Menu_DrawSprt( left - 6, i * 20 + 16, 12, 12, itemMenuEntries[i]->col * 12, itemMenuEntries[i]->row * 12, itemMenuEntries[i]->palette * 16, 0x1F3 );
    }
    Menu_SetTPage( 0x340, 0x100 );
    textSpacing.advance = -LETTER_W;
    for ( i = 0; i < 2; i++ ) {
        Menu_Printf( left + 6, i * 20 + 17, textColour, 0, itemMenuEntries[i]->text );
    }
    Menu_SetTPage( 0x3C0, 0x100 );
    Menu_DrawCursor( left - 8, win->cursor[0] * 20 + 16, letters * LETTER_W + 16, 12, 2 );
    return 1;
}
