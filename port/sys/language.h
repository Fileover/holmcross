// language.h -- the texts of a European release, each beside the American one that it stands for (language.c)
//
// The port plays the American disc. A second disc of the player's own, one of the five European releases, has the same texts in another language: the same
// tables in its programs, the same commands in the scripts of its maps. Here one is found by the other: by a table and a number, by the address that a text has
// in the console's memory, or by a map and a place in it. What is found are the other disc's bytes as they are. A letter is one byte there, from 0x20 to 0xFF, and
// the codes below 0x20 are the game's own (reports/mapdata.md, section 6).
//
// Nothing here is the game's, and nothing stops the program. Every number that a disc says is held against what there is before it is used.
#ifndef SYS_LANGUAGE_H
#define SYS_LANGUAGE_H

#include "othermusic.h"

/* ===== The releases ===== */

typedef struct {
    const char  *boot;                          // the file that the console starts
    const char  *serial, *name;                 // "SCES-01171", "French"
    int         isTried;                        // somebody has had this disc and this code together
} languageRelease_t;

#define LANGUAGE_RELEASES   5

extern const languageRelease_t languageReleases[LANGUAGE_RELEASES];

/* ===== The tables ===== */

// In the order of languageTables. Those that say so have a text of the game's own in every place, the same number of them on every disc.
enum {
    LANGUAGE_CHARS, LANGUAGE_CLASSES, LANGUAGE_CONDITIONS, LANGUAGE_MENU_CAPTIONS, LANGUAGE_ITEMS, LANGUAGE_ITEM_HELP, LANGUAGE_ARMS, LANGUAGE_ARM_HELP,
    LANGUAGE_FAST_DRAWS, LANGUAGE_FAST_DRAW_HELP, LANGUAGE_SPELLS, LANGUAGE_SPELL_HELP, LANGUAGE_AUTO_BATTLES, LANGUAGE_AUTO_BATTLE_HELP, LANGUAGE_SKILLS,
    LANGUAGE_OPTIONS, LANGUAGE_OPTION_HELP, LANGUAGE_ITEM_MENU, LANGUAGE_OPTION_LABELS, LANGUAGE_ITEM_MENU_HELP, LANGUAGE_EQUIP_TEXTS, LANGUAGE_NONE_TEXTS,
    LANGUAGE_TOOLS, LANGUAGE_TOOL_HELP, LANGUAGE_PLACES, LANGUAGE_CARD_MESSAGES, LANGUAGE_ICON_EDITOR, LANGUAGE_WINDOW_EDITOR, LANGUAGE_CARD_TEXTS,
    LANGUAGE_CONTROLLER, LANGUAGE_RUNNERS, LANGUAGE_RUNNERS_TITLE, LANGUAGE_BATTLE_MESSAGES, LANGUAGE_MONSTERS, LANGUAGE_BATTLE_CAPTIONS, LANGUAGE_ENEMY_SKILLS,
    LANGUAGE_FORCES, LANGUAGE_FORCE_HELP, LANGUAGE_GUARDIANS,
    LANGUAGE_FIRST_SPELLS, LANGUAGE_FIRST_CHARS,                // of UT0.OVR: what spells and people are called before the player calls them something else
    LANGUAGE_COMMON_SCRIPTS,                                    // the texts in the scripts of the program itself, in their order
    LANGUAGE_TABLES
};

typedef struct {
    const char  *name;                          // as the matching source has it
    unsigned    at;                             // its address on the American disc; 0: it is looked for (UT0.OVR)
    short       count;
    signed char lead;                           // bytes before the letters: a colour, a place in a picture
    signed char size;                           // of each text, where they lie one behind the other; 0: a table of addresses
} languageTable_t;

extern const languageTable_t languageTables[LANGUAGE_TABLES];

/* ===== The texts ===== */

typedef struct {
    unsigned            at;                     // the address of the American text on the console, its lead with it
    int                 size;                   // bytes, without the 0 at its end; the lead counts
    const unsigned char *ours;
    const unsigned char *text;                  // the other one, with a 0 or another end behind it; NULL: it has no partner
    int                 textSize;
    short               table, number;          // or -1, and which one of the map
    signed char         lead;                   // of both
} languageText_t;

// In the order of their addresses.
typedef struct {
    languageText_t  *texts;
    int             count;
} languageList_t;

typedef struct {
    languageList_t  list;                       // the American ones, whether they have a partner or not
    int             isThere;                    // both discs have this map
    int             isByOrder;                  // as many texts on both, and lining the commands up puts the first beside the first, and so on
    int             isTooFar;                   // it could not be lined up: there is too much
    int             paired;
    int             others;                     // texts of the other disc's map...
    int             othersLeft;                 // ...and those of them that stand for none
    int             commands[2];                // but for texts: ours, the other's
    int             added, removed, changed;    // of them: what the other one has more, what it lacks, the same ones with other numbers
    int             lost[2];                    // places that a script goes to where no command is: ours, the other's
} languageMap_t;

typedef struct language_s language_t;

// Both may be closed only after this. why: in words for the player, when it is NULL.
language_t  *Language_Open( otherDisc_t *ours, otherDisc_t *other, char *why, int size );
void        Language_Close( language_t *of );

const languageRelease_t *Language_Release( const language_t *of );
int         Language_HasTable( const language_t *of, int table );                       // 0: that one was not found on the other disc

const languageText_t    *Language_OfTable( const language_t *of, int table, int number );       // NULL: there is none such
const languageList_t    *Language_Program( const language_t *of );                      // all of these: of WILDARMS.EXE, UT0.OVR behind them
const languageMap_t     *Language_Map( language_t *of, int map );                       // read when it is asked for, and there until the next one is

// The text that begins at this address or right behind its lead. NULL: none does.
const languageText_t    *Language_At( const languageList_t *in, unsigned address );

/* ===== The letters ===== */

typedef struct {
    const unsigned char *letters;               // 16 bytes each, a bit for a dot, from the code 0x20 on; NULL: it was not found
    int                 count;                  // up to the last one that is not empty
    unsigned            at;                     // its address on the other console
    unsigned char       made[32];               // a bit for each code: the disc has only a box there, and the port has made the letter (accents.c)
} languageFont_t;

#define LANGUAGE_LETTER_BYTES   16

languageFont_t Language_Font( language_t *of, int isOther );            // 0: the American one

#endif
