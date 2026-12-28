// Disc.java -- the player's disc image: looked at, and copied into the app's folder. Nothing of Android's in here, so that port/tests/android_app.py can try it without a device
//
// It is copied, not read where it lies. Android's picker gives an open file and no path, and that file may be in a cloud or on a card that is taken out: the game would stand still in the
// middle of a fight. The sum is taken on the way, as Setup does (port/setup/build.c, which has the same words for what is wrong). A European disc has none that we know: it is known by its first
// program, and each of its sectors has a sum of its own (port/sys/anydisc.c).
package app.holmcross;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Locale;

final class Disc {
    static final long           BYTES = 637163856L;                             // track 1 of the American release, 2352 bytes a sector
    static final String         SUM = "19f6de83eb8b7525d7bf8eb27566ce30";       // its MD5
    static final String         NAME = "Wild Arms (USA).bin";
    static final long           MOST = 750000000L;                              // no disc has more
    private static final long   LEAST = 400000000L;
    private static final String WANTED = "Wanted is the .bin file of your own disc of Wild Arms, American or European, of about 637 MB.";
    private static final String DAMAGED = "This disc image has the right size, but something in it is different. It may be damaged, or have been changed. Please make a new one of your disc.";
    private static final int    SECTOR = 2352, DATA_AT = 24, DATA_BYTES = 2048;

    interface Bar {
        boolean isWanted( long done );                                          // whether to go on
    }

    static File find( File folder ) {                                           // null: there is none
        File[] files = folder.listFiles();

        for ( int i = 0; files != null && i < files.length; i++ ) {
            if ( files[i].getName().toLowerCase( Locale.ROOT ).endsWith( ".bin" ) && ( files[i].length() == BYTES || european( files[i] ) != null ) ) {
                return files[i];
            }
        }
        return null;
    }

    static boolean isThere( File folder ) {
        return find( folder ) != null;
    }

    // By its name and size: null, or what is wrong. bytes: -1 when nobody knows.
    static String objection( String name, long bytes ) {
        String low = name.toLowerCase( Locale.ROOT );

        if ( bytes == BYTES ) {
            return null;
        }
        if ( low.endsWith( ".cue" ) ) {
            return "This is the small .cue file, which only describes the disc. Please choose the large .bin file that belongs to it.\n\n" + WANTED;
        }
        if ( low.endsWith( ".zip" ) || low.endsWith( ".7z" ) || low.endsWith( ".rar" ) ) {
            return "This file is packed. Please unpack it first, and choose the .bin file in it.\n\n" + WANTED;
        }
        if ( low.matches( ".*\\.(chd|pbp|iso|img|ecm|cso)" ) ) {
            return "This is another kind of disc image than the game can read.\n\n" + WANTED;
        }
        if ( bytes < 0 || ( bytes >= LEAST && bytes <= MOST ) ) {              // then the copy is looked at
            return null;
        }
        return String.format( Locale.US, "\"%s\" has %,d bytes, so it is another disc, or not the whole one.\n\n%s", name, bytes, WANTED );
    }

    /* ===== A European disc ===== */

    // The data of a sector; null: the file ends before.
    private static ByteBuffer sector( RandomAccessFile file, long number ) throws IOException {
        byte[] data = new byte[DATA_BYTES];

        if ( number < 0 || ( number + 1 ) * SECTOR > file.length() ) {
            return null;
        }
        file.seek( number * SECTOR + DATA_AT );
        file.readFully( data );
        return ByteBuffer.wrap( data ).order( ByteOrder.LITTLE_ENDIAN );
    }

    // The first file of a folder of the disc whose name begins so: { its name, its sector as text }, or null.
    private static String[] entry( RandomAccessFile file, long folder, String begin ) throws IOException {
        ByteBuffer data;

        for ( int i = 0; i < 4 && ( data = sector( file, folder + i ) ) != null; i++ ) {
            for ( int at = 0, size; at + 34 <= DATA_BYTES && ( size = data.get( at ) & 255 ) >= 34; at += size ) {
                int length = data.get( at + 32 ) & 255;

                if ( at + 33 + length > DATA_BYTES ) {
                    break;
                }
                String name = new String( data.array(), at + 33, length, StandardCharsets.ISO_8859_1 );

                if ( name.startsWith( begin ) ) {
                    return new String[] { name, "" + data.getInt( at + 2 ) };
                }
            }
        }
        return null;
    }

    // "SCES-01174" when the file is the whole image of a European disc of the game, else null.
    static String european( File image ) {
        try ( RandomAccessFile file = new RandomAccessFile( image, "r" ) ) {
            ByteBuffer  volume = sector( file, 16 );
            String[]    programs = volume != null && volume.get( 1 ) == 'C' ? entry( file, volume.getInt( 158 ), "EXE" ) : null;
            String[]    boot = programs != null ? entry( file, Integer.parseInt( programs[1] ), "SCES_" ) : null;

            // SCES_003.21 is the English one, and SCES_011.71 to .74 are the others
            if ( boot == null || !boot[0].matches( "SCES_(003\\.21|011\\.7[1-4])(;.*)?" ) || sector( file, volume.getInt( 80 ) - 1 ) == null ) {
                return null;
            }
            return "SCES-" + boot[0].substring( 5, 8 ) + boot[0].substring( 9, 11 );
        } catch ( IOException e ) {
            return null;
        }
    }

    // Whether a sector has the sum that is written in it. Sound and films have none.
    private static boolean isSound( byte[] sectors, int at, int[] table ) {
        int sum = 0;

        if ( sectors[at] != 0 || sectors[at + 1] != -1 || sectors[at + 15] != 2 ) {
            return false;
        }
        if ( ( sectors[at + 18] & 0x20 ) != 0 ) {
            return true;
        }
        for ( int i = 16; i < 2072; i++ ) {
            sum = sum >>> 8 ^ table[( sum ^ sectors[at + i] ) & 255];
        }
        return sum == ByteBuffer.wrap( sectors, at + 2072, 4 ).order( ByteOrder.LITTLE_ENDIAN ).getInt();
    }

    private static boolean isWhole( File image ) throws IOException {
        int[]   table = new int[256];
        byte[]  sectors = new byte[256 * SECTOR];

        for ( int i = 0; i < 256; i++ ) {
            table[i] = i;
            for ( int bit = 0; bit < 8; bit++ ) {
                table[i] = table[i] >>> 1 ^ ( ( table[i] & 1 ) != 0 ? 0xD8018001 : 0 );
            }
        }
        try ( RandomAccessFile file = new RandomAccessFile( image, "r" ) ) {
            for ( long left = file.length() / SECTOR; left > 0; ) {
                int n = (int)Math.min( left, 256 );

                file.readFully( sectors, 0, n * SECTOR );
                for ( int i = 0; i < n; i++ ) {
                    if ( !isSound( sectors, i * SECTOR, table ) ) {
                        return false;
                    }
                }
                left -= n;
            }
        }
        return true;
    }

    /* ===== The copy ===== */

    // null: it is in its place, and no other one beside it. Else what is wrong, or "" when the bar did not want it any more; then nothing has changed.
    // size, sum: of the American one.
    static String copy( InputStream from, File folder, Bar bar, long size, String sum ) throws IOException {
        File            part = new File( folder, "copy.part" ), old = find( folder );
        byte[]          piece = new byte[1 << 20];
        String          name = NAME;
        MessageDigest   digest;
        long            done = 0;
        boolean         isRight = false;
        int             n;

        try {
            digest = MessageDigest.getInstance( "MD5" );
        } catch ( NoSuchAlgorithmException e ) {
            throw new IOException( e );
        }
        try ( FileOutputStream out = new FileOutputStream( part ) ) {
            while ( done <= MOST && ( n = from.read( piece ) ) >= 0 ) {
                digest.update( piece, 0, n );
                out.write( piece, 0, n );
                done += n;
                if ( !bar.isWanted( done ) ) {
                    return "";
                }
            }
            if ( done != size || !hex( digest.digest() ).equals( sum ) ) {
                String serial = european( part );

                if ( serial == null && done != size ) {
                    return ( done > size ? "The file is larger than it should be, or another disc.\n\n" : String.format( Locale.US, "The file ends after %,d bytes, or is another disc.\n\n", done ) )
                           + WANTED;
                }
                if ( serial == null || !isWhole( part ) ) {
                    return DAMAGED;
                }
                name = "Wild Arms (" + serial + ").bin";
            }
            out.getFD().sync();
            isRight = true;
        } finally {
            if ( !isRight ) {
                part.delete();
            }
        }
        if ( !part.renameTo( new File( folder, name ) ) ) {
            part.delete();
            throw new IOException( "the copy does not get its name" );
        }
        if ( old != null && !old.getName().equals( name ) ) {                   // the game takes one of them, and that has to be the one chosen last
            old.delete();
        }
        return null;
    }

    private static String hex( byte[] bytes ) {
        StringBuilder text = new StringBuilder();

        for ( byte b : bytes ) {
            text.append( String.format( Locale.US, "%02x", b ) );
        }
        return text.toString();
    }
}
