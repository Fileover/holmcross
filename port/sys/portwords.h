// portwords.h -- which language the port's own words are in, for who decides it (portwords.c). To say one: port/include/portwords.h
#ifndef SYS_PORTWORDS_H
#define SYS_PORTWORDS_H

#include "../include/portwords.h"

enum { WORDS_ENGLISH, WORDS_FRENCH, WORDS_GERMAN, WORDS_ITALIAN, WORDS_SPANISH, WORDS_LANGUAGES };     // as languageReleases (anydisc.h) has them

void PortWords_Choose( int language );          // once it is known: that of the disc's texts
int  PortWords_Force( const char *name );       // --own-language: this one, whatever the disc has. 0: it is none
// A help of two lines, which are one text in the other languages: that one is broken anew, between words. Rows of 64 letters.
void PortWords_Help( const char *const help[2], char to[2][64] );
#define WORDS_HELP_LETTERS    38                      // that fit on such a line
#define WORDS_SYMBOL_LETTERS  5                       // as wide as the picture of a button in it, at most
typedef enum { DATE_AND_TIME, DATE_AND_YEAR } dateWay_t;
void PortWords_Date( char *to, int size, long long at, dateWay_t way );     // day and month by the clock on the wall, and one of these, short
void PortWords_ForBox( const char *text, char *to, int size );      // for a message box of the system: in UTF-8, each of its paragraphs a text of its own
void Window_Language( char *to, int size );     // what the system speaks, "de" or "de_AT"; "": it does not say (window.c)

#endif
