// language_make.c -- maps as a translation would have them, made of those of the English European disc (port/tests/language.py)
//
//     language_make DISC TO SEED [words|turned]
//
// DISC is that disc's image, TO becomes its CDSTG.BIN with other texts: every one gets letters of ours in place of its own, with its number in front and mostly
// longer, and what a translator might do is done to the maps in turn: nothing more; a text less here and there; one more; both, so that there are as many as before
// but the first no longer stands for the first; and commands more and gone as well. All places behind move, and what leads to a script or a text is led there
// anew. The map's program behind them moves too and is not mended, for nobody runs it here.
//
// With "words" the texts stay readable, to be looked at while the game shows them (translation.py): their vowels get accents, letters above 7F, and every line
// has a word more. Then nothing else is done to any map. "turned" instead of "words": each vowel becomes another one of ours, so that the American program
// can be made to say the same.
//
// For each map it prints what a reader has to find: "MAP texts others paired byOrder added removed", and at the end how many letters above 7F there are and how
// many texts end with one that the American program would take for half of one. The reader of scripts is the port's own (language.c is a part of this file),
// so that it reads them rightly is another test's: make maps counts the same texts.
#include "../sys/language.c"

#define TAG     4                               // letters in front of each text: its number
#define ROOM    ( MAP_DATA + 0x8000 )

static unsigned state = 1;

static unsigned Random( unsigned below )
{
    state = state * 1103515245u + 12345;
    return ( state >> 8 ) % below;
}

typedef struct {
    unsigned char   bytes[ROOM];
    unsigned        size;
    unsigned        above, halves;              // letters above 7F, texts that end with a half
} made_t;

static void Put( made_t *to, int byte )
{
    if ( to->size < ROOM ) {
        to->bytes[to->size++] = byte;
    }
}

static int Letter( void )
{
    return Random( 12 ) ? 'a' + Random( 26 ) : 0xC0 + Random( 0x3D );
}

static int isReadable;

static int Accent( int c )
{
    static const char vowels[] = "aeiouAEOU";
    static const int  letters[] = { 0x85, 0x82, 0xA1, 0x93, 0x81, 0x8E, 0x90, 0x99, 0x9A };         // as in the picture of the European menus' letters
    const char        *at = c ? strchr( vowels, c ) : NULL;

    return !at ? c : isReadable == 1 ? letters[at - vowels] : "eiouaEOUA"[at - vowels];
}

static void PutWord( made_t *to )
{
    const char  *word;
    int         i, letters = 0;

    for ( i = to->size - 1; i >= 0 && to->bytes[i] && to->bytes[i] != '\r' && to->bytes[i] != OP_TEXT; i-- ) {
        letters += to->bytes[i] >= 0x20 ? 1 : 8;                // a code can put a name in
    }
    if ( isReadable == 2 && letters > 21 ) {
        return;                                 // no line is to be broken for its length
    }

    for ( word = isReadable == 1 ? " z\x94lf" : " wolf"; *word; word++ ) {
        Put( to, (unsigned char)*word );
    }
}

// The same names, numbers, pages and lines, and other letters.
static void PutText( made_t *to, const unsigned char *text, int size, int number, int more )
{
    unsigned    from = to->size;
    int         i;

    for ( i = 0; isReadable && i < size; i++ ) {
        int isCode = text[i] < 0x20 && TextSum( text + i, 1 ) && i + 1 < size;

        if ( text[i] == '\r' && i > 0 && text[i - 1] >= 'a' ) {
            PutWord( to );
        }
        Put( to, text[i] < 0x20 ? text[i] : Accent( text[i] ) );
        if ( isCode ) {
            Put( to, text[++i] );
        }
    }
    if ( isReadable ) {
        if ( size > 8 && text[size - 1] >= 'a' ) {
            PutWord( to );
        }
        Put( to, 0 );
        return;
    }
    for ( i = 0; i < TAG; i++ ) {
        Put( to, 'A' + ( number >> ( TAG - 1 - i ) * 4 & 15 ) );
    }
    for ( i = 0; i < size; i++ ) {
        if ( text[i] >= 0x20 ) {
            Put( to, Letter() );
        } else {
            Put( to, text[i] );
            if ( TextSum( text + i, 1 ) && i + 1 < size ) {             // a code with a number behind it
                Put( to, text[++i] );
            }
        }
    }
    while ( more-- > 0 ) {
        Put( to, Letter() );
    }
    for ( i = from; i < (int)to->size; i++ ) {
        to->above += to->bytes[i] >= 0x80;
    }
    to->halves += IsLead( to->bytes[to->size - 1] );
    Put( to, 0 );
}

static int isNowhere;

// 0, 1 and FFFE are no places for the game, so nothing that is led to may come to lie at 80150000 or right before.
static int HalfOf( unsigned place )
{
    int half = ( MAP_AT + place ) & 0xFFFF;

    isNowhere |= half < 2 || half == 0xFFFE;
    return half;
}

static void SetHalf( unsigned char *at, unsigned value )
{
    at[0] = value;
    at[1] = value >> 8;
}

// A command that can go without anything else having to change.
static int IsPlain( int op )
{
    return op == OP_SHOW || op == OP_HIDE || op == OP_PLACE;
}

enum { AS_IT_IS, FEWER, MORE, AS_MANY, COMMANDS_TOO, KINDS };

// 0: this one cannot be made: its program has instructions with the address of a text, it has hardly any texts, or something
// came to lie where nothing may. Then it stays as it was, or another try has other lengths.
static int Make( block_t *in, int kind, made_t *to, int found[6] )
{
    static unsigned newAt[MAP_DATA + 1];
    static char     what[MAP_DATA + 1];         // for each place: '-' without, '+' a text more before it, 'c' a command more
    items_t         items, code;
    block_t         program = *in;
    unsigned        begin, first, i, k, end, keep[2];
    int             texts = 0, number = 0, left = 0, isRight = 1, percent = 10 + Random( 30 ), wanted[4] = { 0 };

    memset( found, 0, 6 * sizeof( *found ) );
    to->above = to->halves = isNowhere = 0;
    StartItems( &items, in );
    ReadScripts( &items, in );
    begin = PlaceOf( in, Word( in, MAP_TABLES + KIND_SCRIPTS * 4 ) );
    first = items.count ? items.list[0].at : in->size;
    end = items.count ? items.list[items.count - 1].next : in->size;

    // What the code of the map's program points at: instructions are not changed here.
    program.bytes = calloc( 1, in->size + 4 );
    memcpy( program.bytes, in->bytes, PlaceOf( in, Word( in, 0 ) ) + 0x10 );
    StartItems( &code, &program );
    AskProgram( &code, &program, MAP_TABLES + MAP_TABLE_COUNT * 4 );
    for ( i = first; i < end; i++ ) {
        isRight &= !code.isPointedAt[i];
    }
    EndItems( &code );
    free( program.bytes );

    memset( what, 0, sizeof( what ) );
    for ( i = 0; i < (unsigned)items.count; i++ ) {
        texts += IsText( &items.list[i] );
        left += items.list[i].op == OP_TEXT;
    }
    wanted[0] = kind == FEWER ? 1 + Random( 3 ) : kind == AS_MANY || kind == COMMANDS_TOO ? 1 : 0;      // texts less
    wanted[1] = kind == MORE ? 1 + Random( 3 ) : kind == AS_MANY || kind == COMMANDS_TOO ? 1 : 0;       // texts more
    wanted[2] = wanted[3] = kind == COMMANDS_TOO ? 2 : 0;                                               // commands less, more
    isRight &= left >= 12;
    for ( k = 0; isRight && k < 4; k++ ) {
        int tries = 5000;

        while ( wanted[k] && --tries ) {
            const item_t    *one = &items.list[Random( items.count )];
            unsigned        near = one->at > 60 ? one->at - 60 : 0;

            // not two at one place: which of them is new nobody could say
            if ( ( k == 2 ? IsPlain( one->op ) : one->op == OP_TEXT ) && !memchr( what + near, '-', 120 ) && !memchr( what + near, '+', 120 )
                 && !memchr( what + near, 'c', 120 ) ) {
                what[one->at] = "-+-c"[k];
                wanted[k]--;
            }
        }
        isRight &= tries > 0;
    }

    to->size = 0;
    for ( i = 0; i < first; i++ ) {
        newAt[i] = i;
        Put( to, in->bytes[i] );
    }
    for ( k = 0; isRight && i < end; ) {
        const item_t *one = k < (unsigned)items.count ? &items.list[k] : NULL;

        if ( !one || one->at != i ) {
            newAt[i] = to->size;
            Put( to, in->bytes[i++] );
            continue;
        }
        newAt[i] = to->size;
        if ( what[i] == '+' ) {
            Put( to, OP_TEXT );
            keep[0] = to->above;                // nobody shows this one, so its letters are not to be counted
            keep[1] = to->halves;
            PutText( to, (const unsigned char *)"One more \r of ours.", 19, 0xFFFF, 0 );
            to->above = keep[0];
            to->halves = keep[1];
            found[1]++;
        } else if ( what[i] == 'c' ) {
            Put( to, OP_SHOW );
            Put( to, 1 );
            Put( to, 0x55 );
            found[4]++;
        }
        if ( what[i] == '-' ) {
            found[1] -= IsText( one );
            found[2] -= IsText( one );
            found[5] += !IsText( one );
        } else if ( IsText( one ) ) {
            if ( one->op == OP_TEXT ) {
                Put( to, OP_TEXT );
            }
            newAt[one->text] = to->size;
            i = one->text;
            PutText( to, in->bytes + one->text, one->textSize, number, one->textSize * percent / 100 );
        } else {
            for ( ; i < one->next; i++ ) {
                newAt[i] = to->size;
                Put( to, in->bytes[i] );
            }
        }
        number += IsText( one );
        while ( ++i < one->next ) {             // what leads into a text: to its beginning
            newAt[i] = newAt[i - 1];
        }
        i = one->next;
        k++;
    }
    while ( isRight && ( to->size - end ) % 4 ) {
        Put( to, 0 );
    }
    for ( ; isRight && i < in->size; i++ ) {
        newAt[i] = to->size;
        Put( to, in->bytes[i] );
    }
    newAt[in->size] = 0;
    isRight &= to->size < ROOM;                 // what runs over the end is of the program, or what the makers' memory held
    if ( !isRight ) {
        EndItems( &items );
        return 0;
    }

    // Every place anew: of the tables, of the commands, and the addresses of the program's data and behind the scripts.
    for ( k = KIND_SCRIPTS; k <= SCRIPTS; k++ ) {
        for ( i = PlaceOf( in, Word( in, MAP_TABLES + k * 4 ) ); i + 2 <= end && !items.isTaken[i] && !IsMark( in, i ); i += 2 ) {
            unsigned half = Half( in, i ), place = PlaceOf( in, ( half < 0xF000 ? 0x80150000u : 0x80140000u ) + half );

            if ( half >= 2 && place >= first && place < in->size ) {
                SetHalf( to->bytes + newAt[i], HalfOf( newAt[place] ) );
            }
        }
    }
    for ( i = 0; i < (unsigned)items.count; i++ ) {
        const item_t    *one = &items.list[i];
        item_t          again;
        reader_t        reader;

        if ( one->op == POINTED_AT || what[one->at] == '-' || !Decode( in, one->at, &again, &reader ) ) {
            continue;
        }
        for ( k = 0; k < 2; k++ ) {             // it is what stands last in a command
            if ( reader.to[k] < in->size ) {
                SetHalf( to->bytes + newAt[one->next - 2], HalfOf( newAt[reader.to[k]] ) );
            }
        }
        for ( k = one->at; k + 3 <= one->next && reader.points; k++ ) {
            int n;

            for ( n = 0; in->bytes[k] == 0x15 && n < reader.points; n++ ) {
                if ( reader.pointsAt[n] < in->size && Half( in, k + 1 ) == (unsigned)HalfOf( reader.pointsAt[n] ) ) {
                    SetHalf( to->bytes + newAt[k + 1], HalfOf( newAt[reader.pointsAt[n]] ) );
                    break;
                }
            }
        }
    }
    for ( i = 0; i + 4 <= in->size; i += 4 ) {
        unsigned place = PlaceOf( in, Word( in, i ) );

        if ( ( i < begin || i >= end ) && place >= first && place < in->size ) {
            SetHalf( to->bytes + newAt[i], HalfOf( newAt[place] ) );
            SetHalf( to->bytes + newAt[i] + 2, ( MAP_AT + newAt[place] ) >> 16 );
        }
    }
    if ( isNowhere ) {
        EndItems( &items );
        return 0;
    }
    found[0] = texts;
    found[1] += texts;
    found[2] += texts;
    found[3] = kind == AS_IT_IS;
    EndItems( &items );
    return 1;
}

int main( int argc, char **argv )
{
    char            why[200];
    otherDisc_t     *disc = argc >= 4 ? OtherImage_Open( argv[1], why, sizeof( why ) ) : NULL;
    unsigned char   *whole;
    static made_t   made;
    int             file, size, map, i, turn = 0, above = 0, halves = 0;
    FILE            *to;

    if ( !disc || !disc->find( disc, MAPS_FILE, &file, &size ) || !( whole = malloc( size + 4 ) ) || !disc->read( disc, file, 0, whole, size ) ) {
        return 2;
    }
    state = atoi( argv[3] );
    isReadable = argc > 4 ? 1 + !strcmp( argv[4], "turned" ) : 0;
    for ( map = 0; map < MAPS; map++ ) {
        block_t in = { calloc( 1, MAP_DATA + 4 ), MAP_DATA, MAP_AT, 1 };
        int     found[6] = { 0 };

        memcpy( in.bytes, whole + map * MAP_BYTES, MAP_DATA );
        for ( i = 0; i < 5 && ( map == 25 || !Make( &in, isReadable ? AS_IT_IS : (int)( turn % KINDS ), &made, found ) ); i++ ) {
        }
        if ( i < 5 ) {
            turn++;
            memcpy( whole + map * MAP_BYTES, made.bytes, MAP_DATA );
            above += made.above;
            halves += made.halves;
            printf( "%d", map );
            for ( i = 0; i < 6; i++ ) {
                printf( " %d", found[i] );
            }
            printf( "\n" );
        }
        free( in.bytes );
    }
    printf( "above %d halves %d\n", above, halves );
    to = fopen( argv[2], "wb" );
    return !to || fwrite( whole, 1, size, to ) != (size_t)size || fclose( to );
}
