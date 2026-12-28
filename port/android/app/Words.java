// Words.java -- what the app says to the player in their language: that which they have chosen in Android for all apps or for this one, when it is one of ours
//
// The source has the English, and Words.of( "Close" ) gives what it is in the player's language. The files are Setup's (port/words/setup-*.txt), for much of it is the same there;
// make-apk.sh puts them into the app as they are. What they lack is English, and so is all in any other language. port/tests/setup_words.py compares them with the source.
// Nothing of Android's in here, so that the tests can use it without a device.
package app.holmcross;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Locale;

final class Words {
    private static final String[][] LANGUAGES = { { "fr", "french" }, { "de", "german" }, { "it", "italian" }, { "es", "spanish" } };

    private static Locale                   locale = Locale.US;
    private static String                   name = "english";
    private static HashMap<String, String>  words = new HashMap<>();

    static synchronized void choose( Locale wanted, Kit.Assets assets ) {
        HashMap<String, String> found = new HashMap<>();

        locale = Locale.US;
        name = "english";
        for ( String[] language : LANGUAGES ) {
            if ( language[0].equals( wanted.getLanguage() ) ) {
                try ( BufferedReader in = new BufferedReader( new InputStreamReader( assets.open( "words/setup-" + language[1] + ".txt" ), StandardCharsets.UTF_8 ) ) ) {
                    read( in, language[0], found );
                    locale = wanted;
                    name = language[1];
                } catch ( IOException e ) {
                    found.clear();
                }
            }
        }
        words = found;
    }

    // port/words/README.md says how the files look.
    private static void read( BufferedReader in, String code, HashMap<String, String> to ) throws IOException {
        String line, english = null;

        while ( ( line = in.readLine() ) != null ) {
            if ( line.startsWith( "en: " ) ) {
                english = plain( line );
            } else if ( line.startsWith( code + ": " ) && english != null ) {
                to.put( english, plain( line ) );
                english = null;
            }
        }
    }

    private static String plain( String line ) {
        return line.substring( 4 ).trim().replace( "\\n", "\n" );
    }

    // "german", as port/setup/app.c wants it
    static synchronized String name() {
        return name;
    }

    // what: for the %d and %s in it
    static synchronized String of( String english, Object... what ) {
        String text = words.get( english );

        if ( text == null ) {
            text = english;
        }
        return what.length == 0 ? text : String.format( locale, text, what );
    }
}
