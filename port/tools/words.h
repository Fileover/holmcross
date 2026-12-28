// words.h -- the port's own words in other languages, made into C (words.c)
#ifndef TOOLS_WORDS_H
#define TOOLS_WORDS_H

void WriteWords( const char *path, int count, char **files );       // files: one for each language, in the order of port/sys/portwords.h without English

#endif
