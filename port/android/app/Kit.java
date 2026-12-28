// Kit.java -- the games that this app has built, and the building of one. Nothing of Android's in here, so that port/tests/android_app.py can try it without a device
//
// The app has no line of the game in it, but its source and a compiler: the kit. libsetup.so, a program that came in the app, builds the game with it (port/setup/app.c), as Setup does on
// a computer, tries it out and puts it here as games/libgame-KIT.so. KIT is of the kit's checksum, so an app with another kit does not find its game there, and builds.
//
// - Until the new game is there, tried out, the older one is. It stays until the new one has been played and ended as it should; before that the player can go back to it.
// - Android may end the building at any moment. What is done stays in building/, and the next start goes on there. When it was ended in want of memory, with half as many programs at a time.
// - An app that has the game compiled in it, for a device of our own (make-apk.sh), has no kit, and plays that one.
package app.holmcross;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Locale;

final class Kit {
    private static final String[] STAGES = { "Looking at what is needed", "Checking the disc image", "Unpacking", "Building the game", "Trying out the game", "Putting the game in its place" };
    static final int        STAGE_DISC = 1, STAGE_BUILD = 3, STAGE_TEST = 4;
    private static final int GIVE_UP = 3;                       // so often ended by Android without one more step done

    interface Assets {
        InputStream open( String name ) throws IOException;     // of the app's own files; an IOException when there is none
    }

    static final class State {                                  // how far it is; of the stage: files, pictures or MB
        int     stage, done, total, jobs;
        double  seconds;
        String  doing = "";
    }

    static String stageName( int stage ) {
        return Words.of( STAGES[stage] );
    }

    interface Watcher {
        void isAt( State state );
    }

    private static final class Program {                        // one run of libsetup.so
        String  last;                                           // its last line, null when it was ended before that
        String  said = "";                                      // the last of what else it said
    }

    final File              games, work;
    private final File      from, programs, refused;
    private final Assets    assets;
    private String          id = "";
    private int             roomMB;
    private Process         running;
    private boolean         isStopped;

    // own: a folder where libraries may be loaded from, so not the one that a cable reaches. programs: where Android has unpacked those of the app.
    Kit( File own, File programs, Assets assets ) {
        this.programs = programs;
        this.assets = assets;
        games = new File( own, "games" );
        work = new File( own, "building" );
        from = new File( own, "building-from" );
        refused = new File( games, "refused.txt" );
        try ( InputStream in = assets.open( "parts.txt" ) ) {
            byte[] text = readAll( in );

            id = sum( text ).substring( 0, 10 );
            for ( String line : new String( text, StandardCharsets.UTF_8 ).split( "\n" ) ) {
                String[] words = line.split( "\t" );

                if ( words[0].equals( "disk" ) ) {
                    roomMB = Integer.parseInt( words[1] ) + Integer.parseInt( words[2] );
                }
            }
        } catch ( IOException e ) {
            id = "";                                            // no kit
        }
    }

    /* ===== The games that are there ===== */

    private File own() {
        return new File( programs, "libgame.so" );
    }

    private File current() {
        return new File( games, "libgame-" + id + ".so" );
    }

    // The newest that is not of this kit, or null
    private File older() {
        File[]  files = games.listFiles();
        File    found = null;

        for ( int i = 0; files != null && i < files.length; i++ ) {
            if ( files[i].getName().matches( "libgame-[0-9a-f]+\\.so" ) && !files[i].equals( current() ) && ( found == null || files[i].lastModified() > found.lastModified() ) ) {
                found = files[i];
            }
        }
        return found;
    }

    // The library to play, or null: it has to be built first.
    File toPlay() {
        return own().exists() ? own() : current().exists() && !isRefused() ? current() : older() != null ? older() : current().exists() ? current() : null;
    }

    // The game of this app is not there yet.
    boolean isWanted() {
        return !id.isEmpty() && !own().exists() && !current().exists();
    }

    boolean hasBegun() {
        return isWanted() && new File( work, "unpacked.txt" ).exists();
    }

    int roomMB() {                                              // for the building
        return isWanted() ? roomMB : 0;
    }

    /* ===== The older one ===== */

    boolean canGoBack() {
        return !own().exists() && current().exists() && !isRefused() && older() != null;
    }

    boolean isRefused() {
        try ( InputStream in = new FileInputStream( refused ) ) {
            return !id.isEmpty() && new String( readAll( in ), StandardCharsets.UTF_8 ).equals( id );
        } catch ( IOException e ) {
            return false;
        }
    }

    void goBack() throws IOException {                          // until another kit comes, or the player wants the new one again
        try ( FileOutputStream out = new FileOutputStream( refused ) ) {
            out.write( id.getBytes( StandardCharsets.UTF_8 ) );
        }
    }

    void goForward() {
        refused.delete();
    }

    // The player has ended the game that toPlay gives, and it had gone well.
    void wasFine() {
        File file;

        while ( current().equals( toPlay() ) && ( file = older() ) != null && file.delete() ) {
        }
    }

    /* ===== The building ===== */

    // Builds the game, in some minutes. null: it is there. "": stopped, and it can go on later. Else what is wrong, for the player.
    String build( File disc, boolean isCareful, Watcher watcher ) throws IOException, InterruptedException {
        State   state = new State();
        int     halves = isCareful ? 1 : 0, ends = 0, furthest = -1;

        synchronized ( this ) {
            isStopped = false;
        }
        games.mkdirs();
        try {
            for ( ;; ) {
                Program program = run( disc, halves, state, watcher );

                if ( program.last != null && program.last.startsWith( "done" ) ) {
                    goForward();
                    return current().exists() ? null : Words.of( "The game was built, but it is not there." );
                }
                if ( program.last != null && program.last.startsWith( "failed\t" ) ) {
                    return program.last.substring( 7 ).replace( '\t', '\n' );
                }
                if ( program.last != null || isStopped ) {
                    return "";
                }
                int far = state.stage * 100000 + state.done;    // it was ended from outside

                ends = far > furthest ? 0 : ends + 1;
                furthest = Math.max( far, furthest );
                halves = Math.min( halves + 1, 4 );
                if ( ends >= GIVE_UP ) {
                    return Words.of( "Android ends the building each time, most likely for want of memory. Please close other apps, or start the device anew, and try again." ) +
                           ( program.said.isEmpty() ? "" : "\n\n" + program.said );
                }
            }
        } finally {
            remove( from );
        }
    }

    synchronized void stop() {
        isStopped = true;
        if ( running != null ) {
            try {
                running.getOutputStream().close();              // that is what it stops for
            } catch ( IOException e ) {
                running.destroy();
            }
        }
    }

    private Program run( File disc, int halves, State state, Watcher watcher ) throws IOException, InterruptedException {
        Program             program = new Program();
        ArrayDeque<String>  said = new ArrayDeque<>();
        String              line;

        takeOut();
        Process process = new ProcessBuilder( new File( programs, "libsetup.so" ).getPath(), "--from=" + from, "--programs=" + programs, "--work=" + work, "--to=" + games,
                                              "--disc=" + disc, "--halves=" + halves, "--language=" + Words.name() ).redirectErrorStream( true ).start();

        synchronized ( this ) {
            running = process;
            if ( isStopped ) {
                stop();
            }
        }
        try ( BufferedReader in = new BufferedReader( new InputStreamReader( process.getInputStream(), StandardCharsets.UTF_8 ) ) ) {
            while ( ( line = in.readLine() ) != null ) {
                String[] words = line.split( "\t", -1 );

                if ( words[0].equals( "at" ) && words.length == 7 ) {
                    state.stage = Integer.parseInt( words[1] );
                    state.done = Integer.parseInt( words[2] );
                    state.total = Integer.parseInt( words[3] );
                    state.jobs = Integer.parseInt( words[4] );
                    state.seconds = Double.parseDouble( words[5] );
                    state.doing = words[6];
                    watcher.isAt( state );
                } else if ( words[0].matches( "done|stopped|failed" ) ) {
                    program.last = line;
                } else {
                    said.add( line );
                    if ( said.size() > 5 ) {
                        said.remove();
                    }
                }
            }
        } catch ( IOException e ) {
            said.add( e.toString() );                           // the pipe goes with the program
        }
        said.add( "(it ended with " + process.waitFor() + ")" );
        program.said = String.join( "\n", said );
        synchronized ( this ) {
            running = null;
        }
        return program;
    }

    // The program wants files, and what an app has in it are none. Each time: it takes a moment, and an update of the app may have come meanwhile.
    private void takeOut() throws IOException {
        byte[] piece = new byte[1 << 16];

        from.mkdirs();
        for ( String name : new String[] { "parts.txt", "tools.tar.xz", "source.tar.xz" } ) {
            try ( InputStream in = assets.open( name ); OutputStream out = new FileOutputStream( new File( from, name ) ) ) {
                for ( int n; ( n = in.read( piece ) ) > 0; ) {
                    out.write( piece, 0, n );
                }
            }
        }
    }

    // What a building has said, of this one or the last: for "Share the log"
    ArrayList<File> logs() {
        ArrayList<File> found = new ArrayList<>();

        for ( File file : new File[] { new File( work, "log.txt" ), new File( games, "setup-log.txt" ) } ) {
            if ( file.exists() ) {
                found.add( file );
            }
        }
        return found;
    }

    // The last of these also for a cable, which does not reach where they are
    void putLog( File to ) throws IOException {
        for ( File file : logs() ) {
            try ( InputStream in = new FileInputStream( file ); OutputStream out = new FileOutputStream( to ) ) {
                out.write( readAll( in ) );
            }
        }
    }

    /* ===== Small things ===== */

    static byte[] readAll( InputStream in ) throws IOException {
        java.io.ByteArrayOutputStream   to = new java.io.ByteArrayOutputStream();
        byte[]                          piece = new byte[4096];

        for ( int n; ( n = in.read( piece ) ) > 0; ) {
            to.write( piece, 0, n );
        }
        return to.toByteArray();
    }

    private static String sum( byte[] bytes ) {
        StringBuilder text = new StringBuilder();

        try {
            for ( byte b : MessageDigest.getInstance( "MD5" ).digest( bytes ) ) {
                text.append( String.format( Locale.US, "%02x", b ) );
            }
        } catch ( NoSuchAlgorithmException e ) {
            throw new IllegalStateException( e );
        }
        return text.toString();
    }

    private static void remove( File file ) {
        File[] inside = file.listFiles();

        for ( int i = 0; inside != null && i < inside.length; i++ ) {
            remove( inside[i] );
        }
        file.delete();
    }
}
