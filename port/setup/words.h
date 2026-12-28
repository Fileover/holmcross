// words.h -- what Setup says to the player in their language: that of the system, for no disc is known yet when Setup begins (port/words/setup-*.txt)
//
// The source has the English, and Word( "Cancel" ) gives what it is in the player's language, in UTF-8. WORD( "Cancel" ) marks one that lies in a table, or that somebody else asks
// Word for; port/tests/setup_words.py looks for both and compares them with the files. What the files lack is English. The log and what Setup writes into files are always English:
// they are for us, and for Setup itself.
#ifndef SETUP_WORDS_H
#define SETUP_WORDS_H

#define WORD( text )    text

#ifdef __GNUC__
__attribute__(( format_arg( 1 ) ))
#endif
const char  *Word( const char *english );       // may also be another text than ours: that comes back as it is
int         Words_Choose( const char *name );   // "german", for tests and for the app; NULL: the system's. 0: there is no such language here. Without it all is English

#endif
