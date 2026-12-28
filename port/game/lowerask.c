// lowerask.c -- what the game asks outside its menus, for a page on the second screen (port/sys/lowerask.c): in the shops, at the smith's, in the Magic Guild, whoever
// reloads the ARMs, and the questions with two answers in a talk, as whether to stay at an inn
//
// It is the same as with the menus (lowermenu.c). What there is to choose is read out of the game, and what a finger chooses comes in where a button would: the cursor is put on it
// as the direction buttons would do, and in the same frame the game hears the button that says yes. So the prices, the refusals, the money and the goods are the game's own work,
// and the controller goes on working beside it. The lists of the shops are on the page that the other lists have (lowerlist.c); what they need is here too.
//
// Each of these screens runs through steps (shopMode), and some of them only wait until a text has been typed or a window has opened. The page stays there meanwhile, but takes
// no finger. What the shopkeeper says is typed above as ever; the page has the same text, as it is remembered here when the game opens it (Menu_OpenTextBox).
//
// Nothing is told that the game's own windows do not tell at that moment: what something would bring only when it is about to be sold, what the smith asks only when he names
// his price, and in a talk of the last text only the lines that are still in the box.
//
// Without a finger all of it only looks on.
#include "common.h"
#include "main/main.h"
#include "main/fld_script.h"
#include "main/game_item.h"
#include "main/menu_name.h"
#include "main/menu_screen.h"
#include "main/menu_shop.h"
#include "main/gfx_screen.h"
#include "main/sys_main.h"
#include "main/sys_pad.h"
#include "../include/lower.h"
#include "../include/portwords.h"
#include "../include/state.h"
#include "lowerask.h"
#include "words.h"
#include "../sys/translation.h"
#include "../psyq/wide.h"

// the game's bits for what the player wants (Sys_ReadPads)
#define WANTS_UP            0x4000
#define WANTS_DOWN          0x8000
#define WANTS_LEFT          0x10000
#define WANTS_RIGHT         0x20000
#define WANTS_BACK          0x80000
#define WANTS_YES           0x200000
#define WANTS_PREVIOUS      0x400000            // in a name: one place back, and on
#define WANTS_NEXT          0x1000000

#define PICKS               0                   // shopMode: the list, or the menu of the Guild,
#define COUNTS              1                   // and how many
#define BUY_THANKS          2                   // for a second
#define BUY_SAYS_EQUIP      100                 // whether to put it on: first the text, then the answers
#define BUY_ASKS_EQUIP      101
#define BUY_SAYS_HAVE       102                 // and whether to buy one more
#define BUY_ASKS_HAVE       103
#define SMITH_STAT          1
#define SMITH_PRICE         2
#define GUILD_TYPE          1                   // the same for the list of the spells
#define GUILD_CRESTS        2
#define GUILD_SAYS          3
#define GUILD_ASKS          4
#define RELOAD_SAYS         0
#define RELOAD_ASKS         1
#define RELOAD_ENDS         3

#define NOTHING             0xFF                // an empty place of the spells
#define GLYPHS_LARGEST      0x100               // of a code in a text
#define TEXT_LINES          8
#define SCREEN_ENTRIES      3                   // as in sides.c
#define PATIENCE            30                  // frames that a finger's wish waits for a window that is opening

extern int snprintf( char *text, unsigned size, const char *format, ... );
extern __typeof__( Menu_ScreenInput )   __real_Menu_ScreenInput;
extern __typeof__( Fld_RunScript )      __real_Fld_RunScript;

const char  *lowerSaid = NULL;                  // the text of the box, as the scripts of the map have it: from before.S
STATE_CONSOLE( 1, lowerSaid );

static struct {
    s32 isThere, deed, number, which, left;
} wish;
static struct {
    s32 number;
} line;                                         // the cursor of a list is to go there, in this frame,
int lowerHasLine = 0;                           // if that is so: before.S asks it whenever the game moves a cursor
static struct {
    s32 which, number;                          // where a finger has put the cursor
} pointed;
static struct {
    s32 isThere, before;
} textPad;                                      // the button is only for the text
static s32 carried;                             // the buttons for a finger, in this frame
STATE_OUT( "a finger that has just been lifted", wish, line, lowerHasLine, pointed, textPad, carried );

/* ===== Where the game is ===== */

// The shop, or another one of these screens; 0: none is open.
static s32 Screen( void )
{
    s32 id = ( runFlags & RUNF_SCREEN ) && !( runFlags & RUNF_BATTLE ) && screenDepth > 0 ? screenStack[screenDepth] : 0;

    return id == MSCREEN_SHOP_BUY || id == MSCREEN_SHOP_SELL || id == MSCREEN_ARM_UPGRADE || id == MSCREEN_MAGIC_GUILD || id == MSCREEN_RELOAD || id == MSCREEN_NAME || id == MSCREEN_CARD_SAVE ? id : 0;
}

// A talk that waits for one of two answers (Fld_ScrText).
static s32 IsQuestion( void )
{
    const menuTextBox_t *box = fldMap.textBox;

    return !( runFlags & ( RUNF_SCREEN | RUNF_BATTLE ) ) && ( runFlags & RUNF_TEXTBOX ) && (u32)box >= 0x80010000 && box->open != 0
           && ( box->state == TEXTBOX_ASK_FIRST || box->state == TEXTBOX_ASK_SECOND ) && ( textBox.choice == 1 || textBox.choice == 2 );
}

static lowerAskKind_t KindOf( s32 screen )
{
    switch ( screen ) {
    case MSCREEN_SHOP_BUY:
        return shopMode == PICKS ? ASK_LIST : shopMode < BUY_SAYS_EQUIP ? ASK_COUNT : ASK_CHOICES;
    case MSCREEN_SHOP_SELL:
        return shopMode == PICKS ? ASK_LIST : ASK_COUNT;
    case MSCREEN_ARM_UPGRADE:
        return shopMode == PICKS ? ASK_LIST : ASK_CHOICES;
    case MSCREEN_MAGIC_GUILD:
        return shopMode == PICKS || shopMode > GUILD_ASKS ? ASK_CHOICES : shopChoice != GUILD_BIND ? ASK_LIST : shopMode == GUILD_CRESTS ? ASK_CRESTS : ASK_CHOICES;
    case MSCREEN_RELOAD:
        return ASK_CHOICES;
    case MSCREEN_NAME:
        return ASK_NAME;
    case MSCREEN_CARD_SAVE:
        return Saves_Kind();
    default:
        return IsQuestion() ? ASK_CHOICES : ASK_NONE;
    }
}

lowerAskKind_t LowerAsk_Kind( void )
{
    return lowerTakes & TAKES_MENU ? KindOf( Screen() ) : ASK_NONE;
}

int LowerAsk_IsBlack( void )
{
    s32 screen = Screen();

    return screen == MSCREEN_NAME || screen == MSCREEN_CARD_SAVE;
}

int LowerAsk_IsBetween( void )
{
    return ( lowerTakes & TAKES_MENU ) && !( runFlags & RUNF_BATTLE ) && ( runFlags & RUNF_SCRIPT ) && LowerAsk_Kind() == ASK_NONE;
}

// The window that has to be open before the game hears a button in this step; NULL: none.
static const menuPanel_t *Awaited( s32 screen )
{
    switch ( screen ) {
    case MSCREEN_SHOP_BUY:
        return shopMode == BUY_ASKS_EQUIP || shopMode == BUY_ASKS_HAVE ? &shopAskPanel : NULL;
    case MSCREEN_MAGIC_GUILD:
        return shopMode == PICKS ? &shopMoneyPanel : shopMode == GUILD_ASKS && shopChoice == GUILD_BIND ? &guildAskPanel : NULL;
    case MSCREEN_RELOAD:
        return shopMode == RELOAD_ASKS ? &shopEntryPanel : NULL;
    default:
        return NULL;
    }
}

// Whether it asks in this step at all, or only talks.
static s32 IsAsking( s32 screen )
{
    const menuPanel_t *panel = Awaited( screen );

    if ( panel != NULL ) {
        return panel->state != PANEL_CLOSING && panel->state != PANEL_FADE_OUT && panel->state != PANEL_CLOSED;
    }
    switch ( screen ) {
    case MSCREEN_SHOP_BUY:
    case MSCREEN_SHOP_SELL:
        return shopMode <= COUNTS;
    case MSCREEN_MAGIC_GUILD:
        return shopMode < GUILD_SAYS;
    case MSCREEN_RELOAD:
        return 0;
    case MSCREEN_NAME:
        return nameArmed;
    case MSCREEN_CARD_SAVE:
        return Saves_IsAsking();
    default:
        return 1;
    }
}

// The text has ended, and the game goes on only with a button.
static s32 WaitsForButton( s32 screen )
{
    if ( screen == MSCREEN_CARD_SAVE ) {
        return Saves_WaitsForButton();
    }
    return screen != 0 && !IsAsking( screen ) && textBox.state != TEXTBOX_DONE && textBox.prompt != 0;
}

static s32 Which( s32 screen )
{
    s32 step = screen == MSCREEN_SHOP_BUY && shopMode > BUY_THANKS && shopMode < BUY_SAYS_EQUIP ? BUY_THANKS : screen == MSCREEN_SHOP_SELL && shopMode > BUY_THANKS ? BUY_THANKS : shopMode;

    if ( screen == 0 ) {
        return 0x50000000 | ( (u32)lowerSaid & 0xFFFFFF );
    }
    if ( screen == MSCREEN_NAME || screen == MSCREEN_CARD_SAVE ) {
        step = screen == MSCREEN_NAME ? 0 : Saves_Step();
    }
    if ( screen == MSCREEN_MAGIC_GUILD && shopMode != PICKS ) {
        step |= ( shopChoice + 1 ) << 7;
    }
    return 0x40000000 | screen << 16 | step;
}

/* ===== A finger ===== */

void Lower_ReadAsked( lowerAsked_t *to )
{
    LowerMenu_Read( to );
    if ( LowerMenu_Now() == MENU_OF_NONE && LowerAsk_Kind() != ASK_NONE ) {
        to->what = ASKS_LINE;
        to->which = Which( Screen() );
        to->canGoBack = Screen() != MSCREEN_CARD_SAVE || Saves_CanGoBack();
    }
}

void Lower_Do( lowerDeed_t deed, int number, int which )
{
    if ( LowerAsk_Kind() == ASK_NONE ) {
        LowerMenu_Do( deed, number, which );
        return;
    }
    wish.isThere = 1;
    wish.deed = deed;
    wish.number = number;
    wish.which = which;
    wish.left = PATIENCE;
}

// The variable that the direction buttons change, and what it is for the first answer. NULL: the answers are not of that kind.
static s16 *Cursor( s32 screen, s32 *first )
{
    *first = 0;
    switch ( screen ) {
    case 0:
        *first = 1;
        return &textBox.choice;
    case MSCREEN_ARM_UPGRADE:
        return shopMode == SMITH_STAT ? &shopCount : &shopChoice;
    case MSCREEN_MAGIC_GUILD:
        return shopMode == PICKS ? &shopChoice : shopMode == GUILD_TYPE ? &magicType : &bindChoice;
    case MSCREEN_CARD_SAVE:
        return Saves_Cursor();
    default:
        return &shopChoice;
    }
}

static s32 Answers( s32 screen )
{
    if ( screen == MSCREEN_CARD_SAVE ) {
        return Saves_Answers();
    }
    return ( screen == MSCREEN_ARM_UPGRADE && shopMode == SMITH_STAT ) || ( screen == MSCREEN_MAGIC_GUILD && shopMode == PICKS ) ? 3 : 2;
}

static s32 PickAnswer( s32 screen )
{
    s32 first;
    s16 *cursor = Cursor( screen, &first );

    if ( wish.number < 0 || wish.number >= Answers( screen ) ) {
        return 0;
    }
    if ( wish.deed == DEED_CHOOSE && *cursor != wish.number + first ) {
        Snd_Play( 0 );
    }
    *cursor = wish.number + first;
    return wish.deed == DEED_TAKE ? WANTS_YES : 0;
}

// The first tap on a place of the grid only goes there, for the game tells then what that spell does. The second one takes it.
static s32 PickCrests( void )
{
    s32 row = wish.number / LOWER_CRESTS, col = wish.number % LOWER_CRESTS, isThere = pointed.which == wish.which && pointed.number == wish.number;

    if ( wish.number < 0 || row >= LOWER_CRESTS ) {
        return 0;
    }
    if ( row != crestOne || col != crestTwo ) {         // as Menu_BindSpellInput does it
        crestOne = row;
        crestTwo = col;
        Snd_Play( 0 );
        Menu_ShowBindSpell();
        shopTextTime = -1;
        isThere = 0;
    }
    pointed.which = wish.which;
    pointed.number = wish.number;
    return isThere && wish.deed == DEED_TAKE ? WANTS_YES : 0;
}

// The cursor goes to the letter, and yes types it, as with the buttons; and to "End" from everywhere.
static s32 TypeName( void )
{
    static const s32 moves[] = { WANTS_BACK, WANTS_PREVIOUS, WANTS_NEXT };

    if ( wish.deed == DEED_ADD ) {
        return wish.number >= 0 && wish.number < 3 ? moves[wish.number] : 0;
    }
    if ( wish.deed == DEED_CONFIRM ) {
        nameRow = NAME_BUTTON_ROW;
        nameCol = NAMEBTN_END;
        return WANTS_YES;
    }
    if ( wish.deed != DEED_TYPE || wish.number < 0 || wish.number > LOWER_KEYS + nameMax ) {
        return 0;
    }
    if ( wish.number >= LOWER_KEYS ) {
        if ( nameCursor != wish.number - LOWER_KEYS ) {
            Snd_Play( 0 );
        }
        nameCursor = wish.number - LOWER_KEYS;
        return 0;
    }
    nameRow = wish.number / NAME_COLS;
    nameCol = wish.number % NAME_COLS;
    return WANTS_YES;
}

// The buttons for what a finger wants, now that the game is about to listen.
static s32 Carry( void )
{
    static const s32    amounts[] = { WANTS_DOWN, WANTS_LEFT, WANTS_RIGHT, WANTS_UP };
    s32                 screen = Screen();
    lowerAskKind_t      kind = LowerAsk_Kind();
    const menuPanel_t   *panel = Awaited( screen );

    if ( !wish.isThere ) {
        return 0;
    }
    if ( kind == ASK_NONE || wish.which != Which( screen ) || !( IsAsking( screen ) || ( screen == MSCREEN_CARD_SAVE && WaitsForButton( screen ) ) ) || wish.left-- <= 0 ) {
        wish.isThere = 0;                       // the game has gone on
        return 0;
    }
    if ( panel != NULL && panel->state != PANEL_OPEN ) {
        return 0;
    }
    wish.isThere = 0;
    if ( kind == ASK_NAME ) {
        return TypeName();
    }
    if ( wish.deed == DEED_BACK ) {
        return WANTS_BACK;
    }
    if ( wish.deed == DEED_CONFIRM ) {
        return WANTS_YES;
    }
    switch ( kind ) {
    case ASK_LIST:
        lowerHasLine = wish.deed == DEED_TAKE || wish.deed == DEED_CHOOSE;
        line.number = wish.number;
        return wish.deed == DEED_TAKE ? WANTS_YES : 0;
    case ASK_COUNT:
        return wish.deed == DEED_ADD && wish.number >= 0 && wish.number < 4 ? amounts[wish.number] : 0;
    case ASK_CHOICES:
        return wish.deed == DEED_TAKE || wish.deed == DEED_CHOOSE ? PickAnswer( screen ) : 0;
    case ASK_CRESTS:
        return wish.deed == DEED_TAKE || wish.deed == DEED_CHOOSE ? PickCrests() : 0;
    case ASK_SAVES:
        return wish.deed == DEED_TAKE || wish.deed == DEED_CHOOSE ? Saves_Pick( wish.number, wish.deed == DEED_TAKE ) : 0;
    default:
        return 0;
    }
}

/* ===== In the game's frame =====

before.S leads the game's calls here, and only with the menus below. All but the two that go on to the function of the game run beside the game's stack (ASIDE), and
those two are for a frame with a finger's button. So nothing changes on that stack by looking on. */

// Menu_MoveCursor( win, count, rows, cols, .. ). As with the buttons the part that the game's window shows goes along.
void LowerAsk_BeforeCursor( const moveArgs_t *of )
{
    s32 row = line.number / of->cols, first = of->win->top / of->cols;

    if ( of->win != &shopListWin ) {
        return;
    }
    lowerHasLine = 0;
    if ( line.number < 0 || line.number >= of->count ) {
        return;
    }
    if ( line.number != of->win->cursor[0] && !( padActions & WANTS_YES ) ) {
        Snd_Play( 0 );
    }
    of->win->cursor[0] = line.number;
    of->win->top = row < first ? row * of->cols : row >= first + of->rows ? ( row - of->rows + 1 ) * of->cols : of->win->top;
}

// Menu_TypeText(): the button that lets it go on to the next text. Menu_ScreenInput, the next one that listens, does not hear it.
void LowerAsk_BeforeText( void )
{
    if ( wish.isThere && wish.deed == DEED_CONFIRM && !Saves_IsOpen() && LowerAsk_Kind() != ASK_NONE && WaitsForButton( Screen() ) && wish.which == Which( Screen() ) ) {
        wish.isThere = 0;
        textPad.isThere = 1;
        textPad.before = padActions;
        padActions |= WANTS_YES;
    }
}

// Menu_ScreenInput( pad ). Not 0: LowerAsk_ScreenInput is to call it, with a finger's button.
s32 LowerAsk_BeforeInput( void )
{
    if ( ( runFlags & RUNF_SCREEN ) && startState != 0 ) {      // before there is a field Sides_Frame does not say which list the windows are in
        Wide_SetScreenList( rootOts[displayState.buffer], SCREEN_ENTRIES );
    }
    if ( textPad.isThere ) {
        textPad.isThere = 0;
        padActions = textPad.before;
    }
    lowerHasLine = 0;
    carried = Screen() == 0 ? 0 : Carry();
    return carried;
}

s32 LowerAsk_ScreenInput( s32 pad )
{
    s32 before = padActions, result;

    padActions |= carried;
    result = __real_Menu_ScreenInput( pad | carried );
    padActions = before;
    return result == ( pad | carried ) ? pad : result;
}

// Fld_RunScript( pad ), in the same way.
s32 LowerAsk_BeforeScript( void )
{
    carried = IsQuestion() ? Carry() : 0;
    return carried;
}

s32 LowerAsk_RunScript( s32 pad )
{
    s32 before = padActions, result;

    padActions |= carried;
    result = __real_Fld_RunScript( pad );
    padActions = before;
    return result;
}

/* ===== What is above no longer ===== */

s32 LowerAsk_Takes( const menuPanel_t *panel )
{
    if ( panel == &textBox.choicePanel ) {
        return 1;
    }
    if ( panel == &nameLetterPanel ) {          // the name itself stays: there is nothing else
        return Screen() == MSCREEN_NAME;
    }
    if ( Screen() == MSCREEN_CARD_SAVE ) {
        return Saves_Takes( panel );
    }
    return Screen() != 0 && ( panel == &shopListWin.panel || panel == &shopMoneyPanel || panel == &shopEntryPanel || panel == &shopHelpPanel || panel == &shopAskPanel || panel == &guildAskPanel
                              || panel == &screenPanel );
}

/* ===== What the game says ===== */

typedef struct {
    char    *to;
    s32     size, length;
    s32     starts[TEXT_LINES];                 // of the lines that are in the box
    s32     lines;
    s32     keeps;                              // every blank stays: the text has columns
} plain_t;

static void PutLetter( plain_t *of, s32 letter )
{
    letter = letter == '~' ? '^' : letter == '^' ? '~' : letter;
    if ( letter == ' ' && !of->keeps && ( of->length == 0 || of->to[of->length - 1] == ' ' ) ) {
        return;                                 // the lines are broken anew
    }
    if ( of->length < of->size - 1 ) {
        of->to[of->length++] = letter;
    }
}

static void PutWords( plain_t *of, const char *text )
{
    char    words[LOWER_HELP];
    s32     i;

    if ( (u32)text < 0x80010000 || (u32)text >= 0x80200000 ) {
        return;
    }
    strncpy( words, Words_Shown( text ), sizeof( words ) - 1 );
    words[sizeof( words ) - 1] = 0;
    for ( i = 0; words[i]; i++ ) {
        if ( (u8)words[i] >= ' ' ) {
            PutLetter( of, words[i] );
        }
    }
}

static void NewLine( plain_t *of, s32 most )
{
    s32 i;

    PutLetter( of, ' ' );
    if ( of->lines >= most ) {                  // the first one leaves the box
        for ( i = 1; i < of->lines; i++ ) {
            of->starts[i - 1] = of->starts[i];
        }
        of->lines--;
    }
    of->starts[of->lines++] = of->length;
}

static void DropLine( plain_t *of )
{
    s32 i;

    for ( i = 1; i < of->lines; i++ ) {
        of->starts[i - 1] = of->starts[i];
    }
    of->lines -= of->lines > 1;
}

// The game's codes, as Menu_RunTextCode has them.
static const char *PutCode( plain_t *of, const char *text, s32 most )
{
    char    number[16];
    s32     code = *text, digit = text[1] - '0';

    switch ( code ) {
    case 12:                                    // the box is empty again
        of->length = of->starts[0] = 0;
        of->lines = 1;
        return text + 1;
    case 13:
        NewLine( of, most );
        return text + 1;
    case 15:
        DropLine( of );
        return text + 1;
    case 17:
    case 8:
    case 9:
    case 11:
        return text[1] ? text + 2 : text + 1;
    case 18:
        return text[1] && text[2] && text[3] ? text + 4 : text + 1;
    case 21:
    case 22:
        return text[1] && text[2] ? text + 3 : text + 1;
    case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 10:
        if ( digit < 0 || digit > 9 ) {
            return text + 1;
        }
        if ( code == 1 ) {
            PutWords( of, scriptBlock.vars[digit].str );
        } else if ( code == 5 ) {
            PutWords( of, charNames[digit >= 4 ? gameState.party.ids[0] : digit] );
        } else if ( code == 6 ) {
            PutWords( of, itemNames[scriptBlock.vars[digit].n & 0xFF]->name );
        } else if ( code == 7 ) {
            PutWords( of, spellNames[scriptBlock.vars[digit].n & 0x7F] + 1 );
        } else if ( code == 10 ) {
            PutWords( of, toolNames[scriptBlock.vars[digit].n % 12u] );
        } else {
            snprintf( number, sizeof( number ), code == 4 ? "%x" : code == 3 ? "%u" : "%d", (int)scriptBlock.vars[digit].n );
            for ( digit = 0; number[digit]; digit++ ) {
                PutLetter( of, number[digit] );
            }
        }
        return text + 2;
    default:
        return text + 1;
    }
}

// A text as plain letters: the lines of it that are in a box of so many at its end. The game marks where somebody begins to speak with '@', and with '*' what nobody says;
// for the two brackets see LowerList_CopyHelp.
static void CopyText( char *to, s32 size, const char *text, s32 most, s32 keeps )
{
    static char all[LOWER_TEXT * 4], shown[LOWER_TEXT * 16];
    STATE_OUT( "used within one call", all, shown );
    plain_t     of = { all, sizeof( all ) };
    const char  *is;

    to[0] = 0;
    if ( (u32)text < 0x80010000 || (u32)text >= 0x80200000 ) {
        return;
    }
    is = Words_Shown( text );
    if ( is != text && strlen( is ) < sizeof( shown ) ) {               // what it puts in is looked up in the same way
        strcpy( shown, is );
        text = shown;
    }
    most = most < 1 ? 1 : most > TEXT_LINES ? TEXT_LINES : most;
    of.lines = 1;
    of.keeps = keeps;
    while ( *text && *text != 23 && *text != 26 && *text != 27 ) {
        if ( of.length > (s32)sizeof( all ) - LOWER_TEXT ) {            // a long talk: only its end counts
            s32 from = of.starts[0], i;

            for ( i = from; i < of.length; i++ ) {
                all[i - from] = all[i];
            }
            for ( of.length -= from, i = 0; i < of.lines; i++ ) {
                of.starts[i] -= from;
            }
        }
        if ( (u8)*text >= 0x80 && translationOn != TRANSLATION_OWN && !( translationOn && text >= shown && text < shown + sizeof( shown ) ) ) {        // two bytes: a wide sign
            text += text[1] ? 2 : 1;
        } else if ( (u8)*text >= ' ' ) {
            if ( *text != '@' && *text != '*' ) {
                PutLetter( &of, *text );
            }
            text++;
        } else {
            text = PutCode( &of, text, most );
        }
    }
    while ( of.length > of.starts[0] && all[of.length - 1] == ' ' ) {
        of.length--;
    }
    all[of.length] = 0;
    snprintf( to, size, "%s", &all[of.starts[0]] );
}

void LowerAsk_CopyText( char *to, s32 size, const char *text, s32 most )
{
    CopyText( to, size, text, most, 0 );
}

static void PutSaid( char *to, s32 size )
{
    const menuTextBox_t *box = Screen() == 0 && (u32)fldMap.textBox >= 0x80010000 ? fldMap.textBox : &textBox;

    LowerAsk_CopyText( to, size, lowerSaid, box->lineCount );
}

// So many letters of a text that has several words behind each other: the game draws it once and then shows pieces of that. The columns are the same on every disc,
// but only the American words fill nearly all of them: elsewhere there are blanks before a word, behind it, and more than one in the middle. Where a word is cut short, the disc
// has it so, and the game's own window too.
static void PutPiece( char to[LOWER_NAME], s32 text, s32 at, s32 length )
{
    char    all[96];
    s32     i, count = 0;

    CopyText( all, sizeof( all ), scriptBlock.texts[text], 1, 1 );
    for ( i = (s32)strlen( all ) > at ? at : (s32)strlen( all ); all[i] && i < at + length && count < LOWER_NAME - 1; i++ ) {
        if ( all[i] != ' ' || ( count > 0 && to[count - 1] != ' ' ) ) {
            to[count++] = all[i];
        }
    }
    to[count - ( count > 0 && to[count - 1] == ' ' )] = 0;
}

static const char *Tight( const char *text )
{
    while ( *text == ' ' ) {                    // the game sets some to the right
        text++;
    }
    return text;
}

static void PutGella( char to[LOWER_NAME] )
{
    snprintf( to, LOWER_NAME, "%d Gella", (int)gameState.gella );
}

/* ===== The lists ===== */

lowerListKind_t LowerAsk_List( void )
{
    s32 screen;

    if ( LowerAsk_Kind() != ASK_LIST ) {
        return LIST_NONE;
    }
    screen = Screen();
    return screen == MSCREEN_SHOP_BUY ? LIST_BUY : screen == MSCREEN_SHOP_SELL ? LIST_SELL : screen == MSCREEN_ARM_UPGRADE ? LIST_UPGRADE : LIST_KNOWN;
}

static s32 IsEmpty( lowerListKind_t kind, s32 number )
{
    return kind == LIST_KNOWN ? menuListIds[number] == NOTHING : menuListCounts[number] == 0 && kind != LIST_UPGRADE;
}

void LowerAsk_PutOption( s32 number, lowerOption_t *to )
{
    lowerListKind_t kind = LowerAsk_List();
    s32             id;

    if ( number < 0 || number >= menuListLen || IsEmpty( kind, number ) ) {
        return;
    }
    id = menuListIds[number];
    switch ( kind ) {
    case LIST_BUY:                              // grey: Menu_ShopBuyInput refuses it
        LowerList_PutItem( to, id );
        snprintf( to->parts[0].text, sizeof( to->parts[0].text ), "%d", (int)itemDefs[id].price );
        to->isGrey = gameState.gella < itemDefs[id].price || Game_CountItem( id ) + Game_CountEquipped( id ) >= 99;
        break;
    case LIST_SELL:
        LowerList_PutItem( to, id );
        snprintf( to->parts[0].text, sizeof( to->parts[0].text ), "%d", menuListCounts[number] );
        break;
    case LIST_UPGRADE:
        LowerList_PutArm( menuListCounts[number], to );
        break;
    default:
        LowerList_PutMagic( id, to );
        break;
    }
}

static const char *HelpOf( lowerListKind_t kind, s32 number )
{
    s32 id;

    if ( number < 0 || number >= menuListLen || IsEmpty( kind, number ) ) {
        return NULL;
    }
    id = menuListIds[number];
    return kind == LIST_UPGRADE ? armHelp[id] : kind == LIST_KNOWN ? spellHelp[id] : itemHelp[id];
}

void LowerAsk_PutList( lowerList_t *to )
{
    static const char *const    titles[] = { PORT_WORD( "Buy" ), PORT_WORD( "Sell" ), PORT_WORD( "Upgrade an ARM" ) };
    lowerListKind_t             kind = LowerAsk_List();
    char                        word[LOWER_NAME];

    to->kind = kind;
    to->which = kind | 1 << 22 | ( kind == LIST_KNOWN ? shopChoice : 0 ) << 8;
    to->cols = kind == LIST_SELL || kind == LIST_KNOWN ? 2 : 1;
    to->count = to->used = menuListLen;
    while ( to->used > 0 && IsEmpty( kind, to->used - 1 ) ) {
        to->used--;
    }
    to->chosen = shopListWin.cursor[0] >= 0 && shopListWin.cursor[0] < to->count ? shopListWin.cursor[0] : 0;
    to->top = shopListWin.top;
    to->held = -1;
    to->lastRow = -1;
    if ( kind == LIST_KNOWN ) {
        PutPiece( word, GUILDTEXT_MENU, shopChoice == GUILD_DISSOLVE ? 4 : 12, shopChoice == GUILD_DISSOLVE ? 8 : 10 );
        strncpy( to->title, word, LOWER_HELP - 1 );
    } else {
        strncpy( to->title, PortWord( titles[kind - LIST_BUY] ), LOWER_HELP - 1 );
    }
    if ( kind == LIST_BUY || kind == LIST_SELL ) {
        PutGella( to->beside );
    }
    if ( shopTextTime > 0 ) {                   // why not
        PutSaid( to->help, LOWER_HELP );
    } else {
        LowerList_CopyHelp( to->help, HelpOf( kind, to->chosen ) );
    }
}

/* ===== Whom it fits ===== */

// The place of the equipment; EQUIP_SLOTS: it is none (Menu_DrawShopBuy).
static s32 SlotOf( s32 id )
{
    s32 slot;

    for ( slot = 0; slot < EQUIP_SLOTS && !( itemDefs[id].slots >> ( EQUIP_SLOTS - 1 - slot ) & 1 ); slot++ ) {
    }
    return slot;
}

void LowerAsk_PutWearers( lowerNotes_t *to )
{
    int row[PARTY_MOST];
    s32 isGear = menuListLen > 0 && SlotOf( menuListIds[shopListWin.cursor[0]] ) < EQUIP_SLOTS, i;

    for ( i = 0; i < menuListLen && SlotOf( menuListIds[i] ) == EQUIP_SLOTS; i++ ) {
    }
    to->count = i < menuListLen ? Lower_ReadRow( row ) : 0;             // a shop without anything to wear needs nobody there
    for ( i = 0; i < to->count; i++ ) {
        s32 id = gameState.party.ids[row[i]], fits = buyFits[row[i]];           // the game has just reckoned that for its own window

        strncpy( to->notes[i].text, Words_Shown( charNames[id] ), LOWER_NAME - 1 );
        to->notes[i].look = Game_GetCharLook( id );
        to->notes[i].isGrey = isGear && fits == BUYFIT_CANT_WEAR;
        strncpy( to->notes[i].more, !isGear ? "" : PortWord( fits == BUYFIT_CANT_WEAR ? PORT_WORD( "Cannot" ) : fits == BUYFIT_WORN ? PORT_WORD( "Wears it" ) : PORT_WORD( "Can wear" ) ), LOWER_NAME - 1 );
    }
}

static void PutCount( s32 screen, lowerAsk_t *to )
{
    s32 id = menuListIds[shopListWin.cursor[0]], slot = SlotOf( id ), i, k;
    int row[PARTY_MOST];

    LowerList_PutItem( &to->thing, id );
    to->isSelling = screen == MSCREEN_SHOP_SELL;
    to->amount = shopCount;
    to->sum = shopCount * ( to->isSelling ? itemDefs[id].price * 3 / 4 : itemDefs[id].price );
    to->have = Game_CountItem( id );
    PutGella( to->beside );
    if ( to->isSelling ) {
        return;
    }
    to->isGear = slot < EQUIP_SLOTS;
    to->slot = LowerList_Word( 80, slot * 8, 32 );
    for ( i = 0; i < LOWER_STATS; i++ ) {
        to->stats[i] = i < 4 ? LowerList_Word( 112, i * 8 + 8, 24 ) : LowerList_Word( 144, i * 8 - 32, 24 );
    }
    to->members = Lower_ReadRow( row );
    for ( i = 0; i < to->members; i++ ) {
        s32 place = row[i], who = gameState.party.ids[place];

        strncpy( to->wearers[i].name, Words_Shown( charNames[who] ), LOWER_NAME - 1 );
        to->wearers[i].look = Game_GetCharLook( who );
        to->wearers[i].canWear = to->isGear && buyFits[place] != BUYFIT_CANT_WEAR;
        to->wearers[i].wears = to->isGear && buyFits[place] == BUYFIT_WORN;
        for ( k = 0; k < LOWER_STATS; k++ ) {
            to->wearers[i].now[k] = buyStats[place].now[k];
            to->wearers[i].next[k] = buyStats[place].after[k];
        }
    }
}

/* ===== The questions ===== */

static void PutAnswer( lowerAsk_t *to, const char *text )
{
    lowerOption_t *answer = &to->answers[to->count++];

    answer->isThere = 1;
    answer->look = -1;
    LowerAsk_CopyText( answer->name, LOWER_NAME, text, 1 );
}

static void PutTwo( lowerAsk_t *to, s32 yes )
{
    PutAnswer( to, scriptBlock.texts[yes] );
    PutAnswer( to, scriptBlock.texts[yes + 1] );
}

static void PutPieces( lowerAsk_t *to, s32 text, const u8 *lengths )
{
    s32 at;

    for ( at = 0; *lengths; at += *lengths++ ) {
        lowerOption_t *answer = &to->answers[to->count++];

        answer->isThere = 1;
        answer->look = -1;
        PutPiece( answer->name, text, at, *lengths );
    }
}

static void PutSmith( lowerAsk_t *to )
{
    static const s16    words[][3] = { { 144, 0, 24 }, { 112, 48, 24 }, { 144, 48, 32 } };
    lowerOption_t       *arm = &to->thing;
    s32                 i;

    LowerList_PutArm( menuListCounts[shopListWin.cursor[0]], arm );
    strncpy( to->title, PortWord( "Upgrade an ARM" ), LOWER_HELP - 1 );
    if ( shopMode == SMITH_PRICE ) {
        PutGella( to->beside );
        PutTwo( to, ARMTEXT_YES );
        return;
    }
    for ( i = 0; i < 3; i++ ) {
        lowerOption_t *answer = &to->answers[to->count++];

        answer->isThere = 1;
        answer->look = -1;
        answer->label = LowerList_Word( words[i][0], words[i][1], words[i][2] );
        strncpy( answer->name, Tight( arm->parts[i].text ), LOWER_NAME - 1 );
    }
    to->isAcross = 1;
}

static void PutGuild( lowerAsk_t *to )
{
    static const u8 works[] = { 4, 8, 10, 0 }, types[] = { 5, 5, 0 }, yesNo[] = { 3, 3, 0 };        // letters

    if ( shopMode == PICKS || shopMode > GUILD_ASKS ) {
        strncpy( to->title, PortWord( "Magic Guild" ), LOWER_HELP - 1 );
        snprintf( to->beside, LOWER_NAME, "%s: %d", Tight( Words_Shown( itemNames[ITEM_CREST_GRAPH]->name ) ), (int)Game_CountItem( ITEM_CREST_GRAPH ) );
        PutPieces( to, GUILDTEXT_MENU, works );
        return;
    }
    if ( shopMode == GUILD_TYPE ) {
        PutPiece( to->title, GUILDTEXT_BIND, 32, 10 );
        PutPieces( to, GUILDTEXT_BIND, types );
        to->answers[0].icon = LowerList_Icon( 0x106, 1 );
        to->answers[1].icon = LowerList_Icon( 0x107, 11 );
        return;
    }
    PutPieces( to, GUILDTEXT_PICKED, yesNo );
}

static void PutCrests( lowerAsk_t *to )
{
    s32 i, k;

    PutPiece( to->thing.name, GUILDTEXT_BIND, magicType ? 5 : 0, 5 );
    to->thing.isThere = 1;
    to->thing.icon = magicType ? LowerList_Icon( 0x107, 11 ) : LowerList_Icon( 0x106, 1 );
    to->row = crestOne;
    to->col = crestTwo;
    for ( i = 0; i < LOWER_CRESTS; i++ ) {
        lowerSprite_t crest = { 896, i * 20, 80, 20, 14, 976, 266 };

        to->crests[i] = crest;
        LowerAsk_CopyText( to->crestNames[i], sizeof( to->crestNames[i] ), scriptBlock.texts[GUILDTEXT_CRESTS + i], 1 );
        for ( k = 0; k < LOWER_CRESTS; k++ ) {
            to->isKnown[i][k] = Game_KnowsSpell( bindSpells[magicGuild][magicType][i][k] );
        }
    }
}

static char Letter( char of )
{
    return of == '~' ? '^' : of == '^' ? '~' : of;          // as PutLetter has it
}

static void PutName( lowerAsk_t *to )
{
    s32 i;

    for ( i = 0; i < LOWER_KEYS && nameLetters[i]; i++ ) {
        to->keys[i] = Letter( nameLetters[i] );
    }
    to->most = nameMax;
    for ( i = 0; i < nameMax; i++ ) {
        to->typed[i] = nameText[i] ? Letter( nameText[i] ) : ' ';
    }
    to->at = nameCursor;
    to->row = nameRow;
    to->col = nameCol;
    to->look = nameKind == NAME_CHAR || nameKind == NAME_RUNNER ? Game_GetCharLook( nameId ) : -1;
}

static void PutChoices( s32 screen, lowerAsk_t *to )
{
    s32 first;

    switch ( screen ) {
    case MSCREEN_SHOP_BUY:
        strncpy( to->title, PortWord( "Buy" ), LOWER_HELP - 1 );
        LowerList_PutItem( &to->thing, menuListIds[shopListWin.cursor[0]] );
        PutGella( to->beside );
        PutTwo( to, SHOPTEXT_YES );
        break;
    case MSCREEN_ARM_UPGRADE:
        PutSmith( to );
        break;
    case MSCREEN_MAGIC_GUILD:
        PutGuild( to );
        break;
    case MSCREEN_RELOAD:
        strncpy( to->title, PortWord( "Reload" ), LOWER_HELP - 1 );
        if ( shopMode > RELOAD_SAYS ) {
            PutGella( to->beside );
        }
        if ( shopMode <= RELOAD_ASKS ) {
            PutTwo( to, RELOADTEXT_YES );
        }
        break;
    default:
        if ( showGella != 0 ) {
            PutGella( to->beside );
        }
        PutAnswer( to, scriptBlock.vars[10].text );
        PutAnswer( to, scriptBlock.vars[11].text );
        break;
    }
    to->chosen = *Cursor( screen, &first );
    to->chosen -= first;
}

void LowerAsk_Read( lowerAsk_t *to )
{
    s32 screen = Screen();

    memset( to, 0, sizeof( *to ) );
    to->kind = LowerAsk_Kind();
    if ( to->kind == ASK_NONE || to->kind == ASK_LIST ) {
        return;
    }
    to->which = Which( screen );
    to->isReady = IsAsking( screen );
    to->canGoBack = to->isReady && ( screen != MSCREEN_CARD_SAVE || Saves_CanGoBack() );
    to->canGoOn = WaitsForButton( screen );
    if ( to->kind == ASK_NAME ) {
        PutName( to );
        return;
    }
    if ( screen == MSCREEN_CARD_SAVE ) {
        Saves_Put( to );
        return;
    }
    PutSaid( to->text, LOWER_TEXT );
    switch ( to->kind ) {
    case ASK_COUNT:
        PutCount( screen, to );
        break;
    case ASK_CRESTS:
        PutCrests( to );
        break;
    default:
        PutChoices( screen, to );
        break;
    }
}
