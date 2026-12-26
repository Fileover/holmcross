// AppKit.java -- the app's building of the game (port/android/app/Kit.java), tried on a computer with the very programs that are in the app (port/tests/android_kit.py starts it)
//
//     AppKit FOLDER ASSETS PROGRAMS DISC MADE
//
// MADE: what lies in the folder of the building when only the trial is left. The first run makes it, in as long as a building takes; the next ones begin there.
package app.holmcross;

import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.MessageDigest;
import java.util.Arrays;

public class AppKit {
    private static int  wrong;
    private static File own, assets, programs, disc, made;

    private static void check( boolean good, String what ) {
        System.out.println( ( good ? "ok    " : "WRONG " ) + what );
        System.out.flush();
        wrong += good ? 0 : 1;
    }

    private static void copy( File from, File to ) throws Exception {
        if ( new ProcessBuilder( "cp", "-a", from.getPath(), to.getPath() ).inheritIO().start().waitFor() != 0 ) {
            throw new IOException( "cp " + from );
        }
    }

    // The kit of an app: this one, or one that differs in a line of parts.txt and so is another one.
    private static byte[] parts( String from, String to ) throws IOException {
        String text = new String( Files.readAllBytes( new File( assets, "parts.txt" ).toPath() ), StandardCharsets.UTF_8 );

        return text.replaceFirst( from, to ).getBytes( StandardCharsets.UTF_8 );
    }

    private static Kit kit( byte[] parts, File programs, boolean isDamaged ) {
        return new Kit( own, programs, name -> {
            if ( name.equals( "parts.txt" ) ) {
                return new ByteArrayInputStream( parts );
            }
            byte[] all = Files.readAllBytes( new File( assets, name ).toPath() );

            if ( isDamaged ) {
                all[all.length / 2] ^= 1;
            }
            return new ByteArrayInputStream( all );
        } );
    }

    private static String id( byte[] parts ) throws Exception {
        StringBuilder text = new StringBuilder();

        for ( byte b : MessageDigest.getInstance( "MD5" ).digest( parts ) ) {
            text.append( String.format( "%02x", b ) );
        }
        return text.toString();
    }

    // As if a building with that kit had come as far as the trial
    private static File seed( Kit kit, byte[] parts ) throws Exception {
        new ProcessBuilder( "rm", "-rf", kit.work.getPath() ).start().waitFor();
        copy( made, kit.work );
        Files.write( new File( kit.work, "unpacked.txt" ).toPath(), id( parts ).getBytes( StandardCharsets.UTF_8 ) );
        return new File( kit.work, "build/port/wasm/android/libgame.so" );
    }

    private static final Kit.Watcher QUIET = state -> { };

    private static boolean isEmpty( File folder ) {
        String[] names = folder.list();

        return names == null || names.length == 0;
    }

    /* ===== A whole building, ended now and then ===== */

    private static void whole( byte[] parts ) throws Exception {
        Kit         first = kit( parts, programs, false ), second = kit( parts, programs, false );
        int[]       seen = new int[4];                          // the most jobs before and after, the first count of the second, how often killed
        long        began = System.currentTimeMillis();
        String      said;

        check( first.isWanted() && !first.hasBegun() && first.toPlay() == null && first.roomMB() > 300, "nothing is there yet, and " + first.roomMB() + " MB are wanted" );
        said = first.build( disc, false, state -> {
            if ( state.stage != Kit.STAGE_BUILD ) {
                return;
            }
            seen[seen[3]] = state.jobs;
            if ( state.done >= 60 && seen[3] == 0 ) {
                seen[3] = 1;
                ProcessHandle.current().children().forEach( ProcessHandle::destroyForcibly );      // as Android does it
            } else if ( state.done >= 200 ) {
                first.stop();
            }
        } );
        check( seen[3] == 1 && seen[1] > 0 && seen[1] <= Math.max( 1, seen[0] / 2 ), "killed: it goes on by itself with " + seen[1] + " at a time instead of " + seen[0] );
        check( "".equals( said ) && first.hasBegun() && first.toPlay() == null, "stopped by the player: " + said );
        seen[2] = -1;
        said = second.build( disc, false, state -> {
            if ( state.stage == Kit.STAGE_BUILD && state.total > 0 && seen[2] < 0 ) {      // (0 of 0 until it has read its list)
                seen[2] = state.done;
            } else if ( state.stage == Kit.STAGE_TEST ) {
                second.stop();
            }
        } );
        check( seen[2] >= 200, "the next start of the app goes on at " + seen[2] );
        check( "".equals( said ) && second.hasBegun(), "stopped again at the trial, after " + ( System.currentTimeMillis() - began ) / 1000 + " s: " + said );
        copy( second.work, made );
    }

    /* ===== The rest, which begins with one that is as good as done ===== */

    private static void updates( byte[] parts ) throws Exception {
        byte[]  parts2 = parts( "version\t", "version\t2-" ), parts3 = parts( "version\t", "version\t3-" ), parts4 = parts( "version\t", "version\t4-" );
        Kit     kit = kit( parts, programs, false ), kit2 = kit( parts2, programs, false ), kit3 = kit( parts3, programs, false );
        File    game, game2, half;
        byte[]  bytes;
        String  said;
        int[]   seen = { -1 };

        seed( kit, parts );
        check( kit.hasBegun(), "a building that has come to the trial" );
        said = kit.build( disc, false, QUIET );
        game = kit.toPlay();
        check( said == null && game != null && !kit.isWanted() && kit.roomMB() == 0, "the game is there: " + ( said == null ? game.getName() + ", " + game.length() + " bytes" : said ) );
        if ( said != null ) {
            return;
        }
        check( isEmpty( kit.work ) && !new File( own, "building-from" ).exists(), "    and nothing else of the building but its log: " + kit.logs() );
        check( !kit.canGoBack(), "    there is none to go back to" );

        check( kit2.isWanted() && !kit2.hasBegun() && game.equals( kit2.toPlay() ), "an update of the app: another one is wanted, the older one can be played meanwhile" );
        half = seed( kit2, parts2 );
        bytes = Files.readAllBytes( half.toPath() );
        Files.write( half.toPath(), Arrays.copyOf( bytes, bytes.length / 2 ) );
        said = kit2.build( disc, false, state -> seen[0] = state.stage == Kit.STAGE_BUILD && state.total > 0 && seen[0] < 0 ? state.done : seen[0] );
        game2 = kit2.toPlay();
        check( said == null && !game.equals( game2 ) && game2.length() == bytes.length, "a file that is only half there is made again, and the new game is there" + ( said != null ? ": " + said : "" ) );
        check( seen[0] > 600, "    it went on at " + seen[0] );
        check( game.exists() && kit2.canGoBack() && !kit2.isRefused(), "    the older one is still there" );
        kit2.goBack();
        check( game.equals( kit2.toPlay() ) && kit2.isRefused() && !kit2.isWanted() && !kit2.canGoBack(), "    going back to it" );
        kit2.wasFine();
        check( game.exists() && game2.exists(), "    where both stay" );
        kit2.goForward();
        check( game2.equals( kit2.toPlay() ), "    and to the new one again" );
        kit2.wasFine();
        check( !game.exists() && game2.equals( kit2.toPlay() ) && !kit2.canGoBack(), "    it has been played, and the older one is gone" );

        half = seed( kit3, parts3 );
        Arrays.fill( bytes, bytes.length / 4, bytes.length / 2, (byte)0 );
        Files.write( half.toPath(), bytes );
        said = kit3.build( disc, false, QUIET );
        check( said != null && said.length() > 20 && game2.equals( kit3.toPlay() ) && kit3.isWanted(), "a game that does not run is not taken: " + said );
        check( !kit3.hasBegun() && !kit3.logs().isEmpty(), "    the next building begins anew, and the log is there" );
        said = kit( parts4, programs, true ).build( disc, false, QUIET );
        check( said != null && said.length() > 20 && game2.exists(), "a damaged app: " + said );
        said = kit( parts( "disk\t\\d+", "disk\t9999999" ), programs, false ).build( disc, false, QUIET );
        check( said != null && said.contains( "room" ), "no room: " + said );
        said = kit( parts4, programs, false ).build( new File( assets, "parts.txt" ), false, QUIET );
        check( said != null && said.length() > 20, "no disc image: " + said );
    }

    private static void others( byte[] parts ) throws Exception {
        File    fake = new File( own, "fake" ), program = new File( fake, "libsetup.so" );
        String  said;
        Kit     kit;

        fake.mkdirs();
        Files.write( program.toPath(), "#!/bin/sh\nprintf 'at\\t3\\t7\\t638\\t2\\t1.0\\tx\\n'\nkill -9 $$\n".getBytes() );
        program.setExecutable( true );
        said = kit( parts( "version\t", "version\t5-" ), fake, false ).build( disc, false, QUIET );
        check( said != null && said.startsWith( "Android ends the building each time" ), "ended each time at the same place: " + said );
        Files.write( new File( fake, "libgame.so" ).toPath(), new byte[1] );
        kit = new Kit( own, fake, name -> {
            throw new FileNotFoundException( name );
        } );
        check( !kit.isWanted() && !kit.canGoBack() && new File( fake, "libgame.so" ).equals( kit.toPlay() ), "an app that has the game in it plays that one" );
        kit.wasFine();
    }

    public static void main( String[] args ) throws Exception {
        byte[] parts;

        own = new File( args[0] );
        assets = new File( args[1] );
        programs = new File( args[2] );
        disc = new File( args[3] );
        made = new File( args[4] );
        parts = Files.readAllBytes( new File( assets, "parts.txt" ).toPath() );
        own.mkdirs();
        if ( !made.exists() ) {
            whole( parts );
        }
        if ( made.exists() ) {
            updates( parts );
        }
        others( parts );
        System.exit( wrong == 0 ? 0 : 1 );
    }
}
