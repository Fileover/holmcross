// words.h -- the port's own words in other languages, made into C (words.c)
#ifndef TOOLS_WORDS_H
#define TOOLS_WORDS_H

// files: one for each language, in the order of port/sys/portwords.h without English. isForGame: every letter has to be in the game's font, and there are tables with its codes too.
void WriteWords( const char *path, int count, char **files, int isForGame );

#endif
