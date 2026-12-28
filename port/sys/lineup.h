// lineup.h -- two rows laid beside each other, so that as much as possible of them agrees (lineup.c)
#ifndef SYS_LINEUP_H
#define SYS_LINEUP_H

typedef int (*lineScore_t)( const void *a, const void *b, int i, int j );       // how much number i of the first and number j of the second speak for each other; 0: not at all

// So that the sum of the scores is the highest, and nothing crosses: partner[i] is the number in the second row, or -1. 0: there is no memory.
int LineUp( const void *a, int countA, const void *b, int countB, lineScore_t score, int *partner );

#endif
