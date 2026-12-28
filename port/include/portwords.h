// portwords.h -- the port's own words in the player's language (port/sys/portwords.c)
//
// In the source they are English, and an English one is the key to the others: PortWord( "Speed" ) is "Vitesse" with a French disc. The other languages are in port/words/,
// a plain text file for each, which anybody can correct (port/words/README.md); port/tools/words.c makes C of them when the port is built.
//
// PORT_WORD stands around a word that lies in a table, or that is put together before anybody shows it: it does nothing, but port/tests/ownwords.py finds by it, as by PortWord,
// which words the files have to have. The tables of port/sys/settings.c do without, for the test knows them.
#ifndef PORT_PORTWORDS_H
#define PORT_PORTWORDS_H

#define PORT_WORD( english )    english

// In the letters that the game's font has them under, one byte for each (translation.h). It stays. Without a translation, and with the American disc, it is the English itself.
const char *PortWord( const char *english ) __attribute__(( format_arg( 1 ) ));
// The same where one English word means two things that other languages have two words for. key: what the files have for this one, as "Next (level)".
const char *PortWord_As( const char *english, const char *key );
// The same of a text that has been filled in already ("map 12 is missing"), and what it was filled with is looked up too. It stays for the next few calls.
const char *PortWords_Of( const char *text );
// How many letters of a text go on a line of so many: up to the last gap, and all of it when it is not longer. No line begins with a mark that French has a blank before.
int PortWords_LineOf( const char *text, int letters );

#endif
