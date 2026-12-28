// relay.h -- a European disc, laid out anew as the American one (relay.c), and the list of how that is (relaylist.c)
#ifndef SYS_RELAY_H
#define SYS_RELAY_H

#include "disc.h"
#include "relaynames.h"

typedef int (*relayRead_t)( unsigned at, void *to, unsigned size );         // of the raw image; 0: it cannot be read

typedef struct {
    int         parts, partsLost;               // tables with their texts, and those of the American program that this one has nowhere
    int         pieces, piecesLost;             // of other data
    int         texts, textsMoved;              // single ones that an address leads to
    int         maps, mapsChanged, soundsMoved;
    int         mapsTooLong;                    // whose sounds and program do not fit into the room that a map has
    int         calls;                          // of a map's program in its scripts
    unsigned    bytes;                          // that take the place of the disc's own
    unsigned char letters[32];                  // a bit for each code: the letters of its texts that its font lacks and the port makes (accents.h)
} relayCounts_t;

// What has to be put over that disc, so that it is one like the American: "to" is of places in the raw image, and may go on behind its end; sectors: how
// many there are with those. 0, and why, when the disc cannot be used. from: its directory as it is; boot: the name of its first program in there.
int  Relay_Make( const discList_t *from, const discFile_t *boot, unsigned imageSectors, relayRead_t read, layer_t *to, unsigned *sectors, relayCounts_t *counts,
                 char *why, int size );

/* ===== The list: what the American data is made of, by addresses (port/tools/makelayout.c) ===== */

#define RELAY_FIRST         0x80000000u         // "to" of a word: below this it is a number, and so many words from there on hold what the other disc has: where
                                                // that leads into its tables it has to lead into ours
#define RELAY_WORDS         12                  // at most, under one sum
#define RELAY_ANCHORS       8                   // of one piece, at most

typedef struct { unsigned at, to; } relayWord_t;                        // the word there is an address, and has to lead to that one

typedef struct { unsigned at, to, room; } relayText_t;                  // the same with a single text, and how many bytes that one has

// A mark is a word that holds its own address. Behind it: tables, and from "texts" on what they lead to (0: nothing of the kind).
typedef struct { unsigned at, end, texts; int count; } relayPart_t;     // count: addresses right behind the mark

typedef struct { unsigned at; int words; unsigned sum; } relayAnchor_t; // what so many words have for a sum, by which to find the place

typedef struct { unsigned from, to; int anchors; } relayPiece_t;        // its anchors follow those of the one before

typedef struct {
    const char              *name;              // as in portModules; NULL ends the list
    const relayPart_t       *parts;             // each list ends with an "at" or a "from" of 0
    const relayPiece_t      *pieces;
    const relayAnchor_t     *anchors;
    const relayWord_t       *words;             // in the order of their places
    const relayText_t       *texts;
} relayModule_t;

extern const relayModule_t relayModules[];

#define RELAY_ADDRESS       0x80000000u         // what counts there for a word that is an address

#endif
