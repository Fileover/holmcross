// trial_load.c -- starts a game that is a library, for trying it out (trial.c): the app for Android may not start a program that it wrote itself, but may load a library
//
//     libtrial.so LIBRARY OPTION...
//
// It comes ready made in the app. The game runs as it does there: its main() in a thread with the small stack that Java's have. port/tests/android_load.c is the same for other tests.
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#define JAVA_STACK  ( 1040 * 1024 )

static int  argCount;
static char **args;

static void *Run( void *unused )
{
    void    *library = dlopen( args[0], RTLD_NOW | RTLD_GLOBAL );
    int     (*game)( int, char ** ) = library ? (int (*)( int, char ** ))dlsym( library, "main" ) : NULL;

    if ( !game ) {
        fprintf( stderr, "%s\n", dlerror() );
        exit( 126 );
    }
    exit( game( argCount, args ) );
}

int main( int argc, char **argv )
{
    pthread_attr_t  how;
    pthread_t       thread;

    if ( argc < 2 ) {
        return 2;
    }
    argCount = argc - 1;
    args = argv + 1;
    pthread_attr_init( &how );
    pthread_attr_setstacksize( &how, JAVA_STACK );
    if ( pthread_create( &thread, &how, Run, NULL ) ) {
        return 125;
    }
    pthread_join( thread, NULL );
    return 0;
}
