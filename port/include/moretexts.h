// moretexts.h -- with a European disc: the texts of it that no place of the American program leads to. port/sys/relay.c puts them, behind a mark and as addresses
// as every table has them, where that program has machine code; port/game/owntext.c shows them. An address that is 0: the disc has no such text.
#ifndef PORT_MORETEXTS_H
#define PORT_MORETEXTS_H

#define MORE_TEXTS_AT       0x800213E0u         // the mark, a word with its own address; the first of them is behind it

enum {                                          // the first six in the order of a small table of their own on such a disc
    MORE_OTHER_DATA,                            // a place of the card with something else in it,
    MORE_NO_DATA,                               // and an empty one
    MORE_ASK_SAVE,
    MORE_ASK_LOAD,
    MORE_ASK_FORMAT,                            // with a %d for the card
    MORE_NOT_FORMATTED,                         // the same
    MORE_YES,                                   // the two answers in the shops: a disc has them only in the scripts of its maps
    MORE_NO,
    MORE_TEXTS
};
#define MORE_OF_TABLE       MORE_YES            // so many are from that table

#endif
