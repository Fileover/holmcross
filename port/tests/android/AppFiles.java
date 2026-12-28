// AppFiles.java -- the app's Java that has nothing of Android's in it, tried on a computer: Disc, Saves, Web, Words (port/tests/android_app.py starts it)
//
//     AppFiles FOLDER CARD STATE DISC [URL WITHOUT_CERTIFICATE]       a real memory card, a real save state, the disc image or "none", then European ones
package app.holmcross;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;
import java.util.TreeSet;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

public class AppFiles {
    private static int  wrong;
    private static File folder;

    private static void check( boolean good, String what ) {
        System.out.println( ( good ? "ok    " : "WRONG " ) + what );
        wrong += good ? 0 : 1;
    }

    private static void put( File to, byte[] what ) throws IOException {
        to.getParentFile().mkdirs();
        Files.write( to.toPath(), what );
    }

    private static byte[] get( File from ) throws IOException {
        return Files.readAllBytes( from.toPath() );
    }

    private static byte[] zip( Object... namesAndBytes ) throws IOException {
        ByteArrayOutputStream to = new ByteArrayOutputStream();

        try ( ZipOutputStream zip = new ZipOutputStream( to ) ) {
            for ( int i = 0; i < namesAndBytes.length; i += 2 ) {
                zip.putNextEntry( new ZipEntry( (String)namesAndBytes[i] ) );
                zip.write( (byte[])namesAndBytes[i + 1] );
            }
        }
        return to.toByteArray();
    }

    private static String refused( byte[] file, File stage ) throws IOException {
        try {
            return "taken: " + Saves.stage( new ByteArrayInputStream( file ), stage );
        } catch ( Saves.Wrong e ) {
            return e.getMessage();
        }
    }

    private static void saves( byte[] card, byte[] state ) throws Exception {
        File    data = new File( folder, "data" ), stage = new File( data, "taken-in" );
        byte[]  other = card.clone(), settings = "volume = 7\n".getBytes( StandardCharsets.UTF_8 );
        ByteArrayOutputStream   out = new ByteArrayOutputStream();
        TreeSet<String>         names = new TreeSet<>();
        ZipEntry                entry;

        other[5000] ^= 1;
        put( new File( data, "card1.mcd" ), card );
        put( new File( data, "card1.mcd.old" ), other );
        put( new File( data, "card1.mcd.maps" ), "WAMAPS1\n and so on".getBytes() );
        put( new File( data, "settings.txt" ), settings );
        put( new File( data, "achievements.txt" ), "TheKey".getBytes() );
        put( new File( data, "log.txt" ), "log".getBytes() );
        put( new File( data, "states/state-07.wastate" ), state );
        put( new File( data, "states/resume.wastate" ), state );
        Saves.pack( data, Saves.all( data ), out );
        try ( ZipInputStream zip = new ZipInputStream( new ByteArrayInputStream( out.toByteArray() ) ) ) {
            while ( ( entry = zip.getNextEntry() ) != null ) {
                names.add( entry.getName() );
            }
        }
        check( names.equals( new TreeSet<>( Arrays.asList( "wildarms/card1.mcd", "wildarms/card1.mcd.maps", "wildarms/card1.mcd.old", "wildarms/settings.txt", "wildarms/states/state-07.wastate" ) ) ), "out: " + names );

        List<String> taken = Saves.stage( new ByteArrayInputStream( out.toByteArray() ), stage );
        check( taken.size() == 5 && Saves.replaced( data, stage, taken, 0 ).isEmpty(), "in again: the same files, so nothing to ask" );
        check( Saves.apply( data, stage, taken, 0, "D" ) == null && !stage.exists(), "    and nothing to put aside" );

        put( new File( data, "card1.mcd" ), other );
        taken = Saves.stage( new ByteArrayInputStream( out.toByteArray() ), stage );
        check( Saves.replaced( data, stage, taken, 0 ).equals( Arrays.asList( "card1.mcd" ) ), "another card here: only that one is asked about" );
        check( Arrays.equals( get( new File( data, "card1.mcd" ) ), other ), "    and is still there" );
        String kept = Saves.apply( data, stage, taken, 0, "D" );
        check( "before-D.zip".equals( kept ) && Arrays.equals( get( new File( data, "card1.mcd" ) ), card ), "taken in; the old one is in " + kept );
        List<String> back = Saves.stage( new FileInputStream( new File( data, kept ) ), stage );
        check( back.equals( Arrays.asList( "card1.mcd" ) ) && Arrays.equals( get( new File( stage, "card1.mcd" ) ), other ), "    whole, and can be taken in itself" );
        check( "before-D-2.zip".equals( Saves.apply( data, stage, back, 0, "D" ) ), "    a second one of that day has another name" );

        taken = Saves.stage( new ByteArrayInputStream( card ), stage );
        check( taken.equals( Arrays.asList( Saves.CARD_ONLY ) ) && Saves.replaced( data, stage, taken, 2 ).isEmpty() && Saves.replaced( data, stage, taken, 1 ).equals( Arrays.asList( "card1.mcd" ) ), "a card alone, for either slot" );
        Saves.apply( data, stage, taken, 2, "D" );
        check( Arrays.equals( get( new File( data, "card2.mcd" ) ), card ) && Arrays.equals( get( new File( data, "card1.mcd" ) ), other ), "    into slot 2" );

        taken = Saves.stage( new ByteArrayInputStream( zip( "Saved Games/Wild Arms/card2.mcd", other, "x\\states\\quick.wastate", state, "x/log.txt", settings, "../../evil.sh", settings, "x/achievements.txt", settings,
                                                             "x/states/resume.wastate", state, "x/states/state-41.wastate", state ) ), stage );
        check( taken.equals( Arrays.asList( "card2.mcd", "states/quick.wastate" ) ) && !new File( folder, "evil.sh" ).exists(), "a ZIP of a PC's folder: " + taken );
        Saves.clear( stage );

        check( refused( Arrays.copyOf( card, 131071 ), stage ).contains( "no image of a memory card" ), "a card that is too short" );
        check( refused( Arrays.copyOf( card, 131073 ), stage ).contains( "no image of a memory card" ), "    too long" );
        check( refused( new byte[131072], stage ).contains( "no image of a memory card" ), "    empty" );
        check( refused( new byte[0], stage ).contains( "no image of a memory card" ), "    of no bytes" );
        check( refused( zip( "a.txt", settings ), stage ).contains( "no saves in this ZIP" ), "a ZIP without any" );
        check( refused( zip( "a/card1.mcd", card, "b/card1.mcd", other ), stage ).contains( "more than once" ), "    with one twice" );
        check( refused( zip( "card1.mcd", settings ), stage ).contains( "\"card1.mcd\" in this ZIP" ), "    with a wrong card" );
        check( refused( zip( "card1.mcd.maps", card ), stage ).contains( "of the maps" ), "    with wrong maps" );
        check( refused( zip( "state-01.wastate", card ), stage ).contains( "no save state" ), "    with a wrong state" );
        check( refused( zip( "settings.txt", card ), stage ).contains( "settings" ), "    with wrong settings" );
        check( refused( Arrays.copyOf( out.toByteArray(), out.size() / 2 ), stage ).contains( "damaged" ), "    cut off" );
        byte[] flipped = out.toByteArray();
        flipped[2000] ^= 0x55;
        String said = refused( flipped, stage );
        check( !said.startsWith( "taken" ), "    with a byte changed: " + said );
        check( Arrays.equals( get( new File( data, "card1.mcd" ) ), other ) && Arrays.equals( get( new File( data, "states/state-07.wastate" ) ), state ), "none of these has changed anything" );
        Saves.clear( stage );
    }

    private static void disc( File real ) throws Exception {
        File        to = new File( folder, "disc" );
        byte[]      small = new byte[3000000];
        String      sum = "";
        Disc.Bar    all = done -> true;

        to.mkdirs();
        new java.util.Random( 1 ).nextBytes( small );
        for ( byte b : MessageDigest.getInstance( "MD5" ).digest( small ) ) {
            sum += String.format( "%02x", b );
        }
        check( Disc.objection( "x.bin", Disc.BYTES ) == null && Disc.objection( "x", -1 ) == null, "a disc image of the right size, or of an unknown one, is looked at" );
        for ( String[] pair : new String[][] { { "a.CUE", ".cue file" }, { "a.zip", "unpack" }, { "a.chd", "another kind" }, { "a.bin", "another disc" } } ) {
            String said = Disc.objection( pair[0], 1234567 );

            check( said != null && said.contains( pair[1] ), "    " + pair[0] + ": " + ( said == null ? "" : said.split( "\n" )[0] ) );
        }
        check( Disc.copy( new ByteArrayInputStream( small ), to, all, small.length, sum ) == null && Arrays.equals( get( new File( to, Disc.NAME ) ), small ), "copied" );
        check( Disc.copy( new ByteArrayInputStream( small ), to, done -> false, small.length, sum ).isEmpty(), "stopped" );
        check( Disc.copy( new ByteArrayInputStream( small, 0, 2999999 ), to, all, small.length, sum ).contains( "ends after 2,999,999" ), "cut off" );
        check( Disc.copy( new ByteArrayInputStream( Arrays.copyOf( small, 3000001 ) ), to, all, small.length, sum ).contains( "larger" ), "too long" );
        small[1] ^= 1;
        check( Disc.copy( new ByteArrayInputStream( small ), to, all, small.length, sum ).contains( "different" ), "a byte changed" );
        try {
            InputStream cloud = new InputStream() {
                private int left = 100000;

                @Override
                public int read() throws IOException {
                    if ( left-- <= 0 ) {
                        throw new IOException( "away" );
                    }
                    return 1;
                }
            };
            Disc.copy( cloud, to, all, small.length, sum );
            check( false, "goes away" );
        } catch ( IOException e ) {
            check( e.getMessage().equals( "away" ), "goes away in the middle" );
        }
        check( Arrays.equals( to.list(), new String[] { Disc.NAME } ), "nothing half is left" );
        check( !Disc.isThere( to ) && !Disc.isThere( new File( folder, "none" ) ), "one of another size is none" );
        if ( real != null ) {
            long began = System.nanoTime();

            check( Disc.copy( new FileInputStream( real ), to, all, Disc.BYTES, Disc.SUM ) == null && Disc.isThere( to ), String.format( "the real one: %.1f s", ( System.nanoTime() - began ) / 1e9 ) );
        }
    }

    // A European disc in the place of what is there, and what is wrong with one
    private static void european( File real ) throws Exception {
        File        to = new File( folder, "disc" ), damaged = new File( folder, "damaged" );

        damaged.mkdirs();
        String      serial = Disc.european( real );
        Disc.Bar    all = done -> true;
        long        began = System.nanoTime();

        check( serial != null && Disc.objection( "x.bin", real.length() ) == null, "a European disc: " + serial );
        check( Disc.copy( new FileInputStream( real ), to, all, Disc.BYTES, Disc.SUM ) == null, String.format( "    copied and checked: %.1f s", ( System.nanoTime() - began ) / 1e9 ) );
        check( Arrays.equals( to.list(), new String[] { "Wild Arms (" + serial + ").bin" } ) && Disc.find( to ).getName().equals( to.list()[0] ), "    it is the only one there, and is found" );
        check( Disc.copy( new Spoilt( real, 0, 500000000 ), damaged, all, Disc.BYTES, Disc.SUM ).contains( "ends after" ), "    cut off" );
        check( Disc.copy( new Spoilt( real, 300000000, Long.MAX_VALUE ), damaged, all, Disc.BYTES, Disc.SUM ).contains( "different" ), "    a byte changed" );
        check( damaged.list().length == 0, "    nothing of them is left" );
    }

    // The bytes of a file until a place, and one of them, unless it is the first, is another
    private static final class Spoilt extends FileInputStream {
        private final long  wrongAt, until;
        private long        at;

        Spoilt( File file, long wrongAt, long until ) throws IOException {
            super( file );
            this.wrongAt = wrongAt;
            this.until = until;
        }

        @Override
        public int read( byte[] to ) throws IOException {
            int n = at >= until ? -1 : super.read( to );

            if ( wrongAt > at && wrongAt < at + n ) {
                to[(int)( wrongAt - at )] ^= 1;
            }
            at += Math.max( n, 0 );
            return n;
        }
    }

    private static void web( String url, String insecure ) {
        int[]   status = new int[1];
        byte[]  body = Web.ask( "Holmcross/test", url + "/dorequest.php", "r=login2&u=Testplayer&p=wrong".getBytes(), null, status );

        check( status[0] == 401 || status[0] == 403 || status[0] == 200, "a question, and its answer: " + status[0] + ", " + body.length + " bytes" );
        body = Web.ask( "Holmcross/test", url + "/no-such-thing", null, null, status );
        check( status[0] != 0, "without anything sent: " + status[0] );
        body = Web.ask( "Holmcross/test", insecure + "/dorequest.php", "r=x".getBytes(), null, status );
        check( status[0] == 0 && new String( body ).contains( "no secure connection" ), "a server with a certificate of nobody's: " + new String( body ) );
        body = Web.ask( "Holmcross/test", "http://127.0.0.1:9/", null, null, status );
        check( status[0] == 0 && new String( body ).contains( "cannot be reached" ), "no server: " + new String( body ) );
        body = Web.ask( "Holmcross/test", "http://192.0.2.1/", null, null, status );
        check( status[0] == 0 && new String( body ).contains( "no secure connection" ), "without encryption to somewhere else: " + new String( body ) );
    }

    // Every text of the app in the four other languages, filled in as the app does it: the numbers as that language writes them.
    private static void words() throws IOException {
        String[][] languages = { { "fr", "CA", "french", "Fermer" }, { "de", "AT", "german", "Schließen" }, { "it", "IT", "italian", "Chiudi" }, { "es", "MX", "spanish", "Cerrar" } };

        for ( String[] language : languages ) {
            int count = 0, same = 0;

            Words.choose( new Locale( language[0], language[1] ), name -> new FileInputStream( "port/" + name ) );
            for ( String line : Files.readAllLines( new File( "port/words/setup-" + language[2] + ".txt" ).toPath(), StandardCharsets.UTF_8 ) ) {
                if ( line.startsWith( "en: " ) && !line.contains( "%lld" ) && !line.matches( ".*%\\.\\d+f.*" ) ) {      // those are of the C only
                    String          english = line.substring( 4 ).replace( "\\n", "\n" );
                    List<Object>    what = new ArrayList<>();
                    Matcher         sign = Pattern.compile( "%[,.\\d]*([ds])" ).matcher( english );

                    while ( sign.find() ) {
                        what.add( sign.group( 1 ).equals( "d" ) ? (Object)1234567 : "x" );
                    }
                    same += Words.of( english, what.toArray() ).equals( String.format( Locale.US, what.isEmpty() ? "%s" : english, what.isEmpty() ? new Object[]{ english } : what.toArray() ) ) ? 1 : 0;
                    count++;
                }
            }
            check( count > 200 && same < 20 && Words.name().equals( language[2] ) && Words.of( "Close" ).equals( language[3] ) && Words.of( "not there" ).equals( "not there" ),
                   language[2] + ": " + count + " texts, " + same + " as in English; " + Words.of( "There is not enough room on this device: %,d MB are needed, and %,d are free.", 1750, 1234 ) );
        }
        Words.choose( new Locale( "nl" ), name -> { throw new IOException( name ); } );
        check( Words.name().equals( "english" ) && Words.of( "Close" ).equals( "Close" ), "another language: English" );
        Words.choose( Locale.FRENCH, name -> { throw new IOException( name ); } );
        check( Words.name().equals( "english" ) && Words.of( "Close" ).equals( "Close" ), "a file that is not there: English" );
    }

    public static void main( String[] args ) throws Exception {
        folder = new File( args[0] );
        words();
        saves( get( new File( args[1] ) ), get( new File( args[2] ) ) );
        disc( args[3].equals( "none" ) ? null : new File( args[3] ) );
        if ( args.length > 5 ) {
            web( args[4], args[5] );
        }
        for ( int i = 6; i < args.length; i++ ) {
            european( new File( args[i] ) );
        }
        System.exit( wrong == 0 ? 0 : 1 );
    }
}
