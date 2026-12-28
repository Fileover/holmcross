// lineup.c -- two rows laid beside each other, so that as much as possible of them agrees: the tables, the texts and the commands of two releases (language.c, relay.c)
#include <stdlib.h>
#include <string.h>
#include "lineup.h"

int LineUp( const void *a, int countA, const void *b, int countB, lineScore_t score, int *partner )
{
    unsigned char   *ways = malloc( (size_t)( countA + 1 ) * ( countB + 1 ) );      // 0: both, 1: one of the first is left out, 2: one of the second
    int             *sums = calloc( countB + 1, sizeof( *sums ) );
    int             i, j;

    if ( !ways || !sums ) {
        free( ways );
        free( sums );
        return 0;
    }
    memset( ways, 2, countB + 1 );
    for ( i = 1; i <= countA; i++ ) {
        unsigned char   *row = ways + (size_t)i * ( countB + 1 );
        int             before = 0;             // the sum to the left in the row above

        row[0] = 1;
        for ( j = 1; j <= countB; j++ ) {
            int worth = score( a, b, i - 1, j - 1 ), best = worth ? before + worth : -1, way = 0;

            before = sums[j];
            if ( sums[j] > best ) {
                best = sums[j];
                way = 1;
            }
            if ( sums[j - 1] > best ) {
                best = sums[j - 1];
                way = 2;
            }
            sums[j] = best;
            row[j] = way;
        }
    }
    for ( i = countA, j = countB; i > 0; ) {
        int way = j > 0 ? ways[(size_t)i * ( countB + 1 ) + j] : 1;

        partner[i - 1] = way == 0 ? j - 1 : -1;
        i -= way != 2;
        j -= way != 1;
    }
    free( ways );
    free( sums );
    return 1;
}
