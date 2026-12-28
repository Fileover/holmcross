// Holmcross.java -- what the app begins with, and its one page: the disc image, the saves, the log, and what the game had to say when it stopped
//
// With a disc image and a game there is nothing to see here: the game (Game.java) comes at once, above this one. Without a disc image the page asks for it, and then the app builds the game
// (Kit.java, Builder.java) and the page shows how far it is. After an update of the app it asks whether to build the newer game now. When the game's process is gone, Android shows this
// one again: then the player has ended the game, and this ends too, or it says why the game has stopped, with a way to go on. The game's settings menu opens the page a second time, over the
// game ("Files and saves"), which stands still meanwhile.
//
// Plain buttons, which a finger, a controller and a keyboard can all press: the cross and the circle are what A and B are elsewhere on Android. Files come and go through Android's own
// picker, so the app has to ask for no permission: it sees what the player has chosen and nothing else.
package app.holmcross;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Process;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.util.Log;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;
import java.util.Locale;

public class Holmcross extends Activity {
    static final String         FILES = "app.holmcross.FILES";                  // the action of the page over the game
    private static final String NAME = "Holmcross";
    private static final int    PICK_DISC = 1, PICK_SAVES = 2, PUT_ALL = 3, PUT_CARD_1 = 4, PUT_CARD_2 = 5;

    private boolean             hasStarted;                                     // the game, from here; it has not come back yet
    private boolean             hasPage, isOverGame, isInFront;
    private Kit                 kit;
    private int                 shown;                                          // which page it is, for what comes later for one that is gone
    private boolean             toRestart;                                      // what has been taken in is read at the game's start only
    private Runnable            back;                                           // what the Back button does on this page; null: nothing now
    private volatile boolean    stop;                                           // of the copying
    private volatile Thread     working;

    @Override
    protected void onCreate( Bundle saved ) {
        super.onCreate( saved );
        isOverGame = FILES.equals( getIntent().getAction() );
        if ( !isOverGame && !isTaskRoot() ) {
            finish();                       // the list of apps has started a second one over the game, instead of showing what there is
            return;
        }
        hasStarted = saved != null && saved.getBoolean( "hasStarted" );
        kit = Folders.kit( this );
        Folders.disc( this ).mkdirs();
        getWindow().getDecorView().setBackgroundColor( GROUND );
    }

    @Override
    protected void onSaveInstanceState( Bundle to ) {
        super.onSaveInstanceState( to );
        to.putBoolean( "hasStarted", hasStarted );
    }

    @Override
    protected void onResume() {
        super.onResume();
        isInFront = true;
        if ( isFinishing() || ( hasPage && !hasStarted ) ) {
            return;
        }
        if ( isOverGame ) {
            showFiles( null );
            return;
        }
        String said = readEnded();

        if ( hasStarted && said != null && said.isEmpty() ) {
            kit.wasFine();
            finishAndRemoveTask();          // the player has ended the game
        } else if ( ( said != null && !said.isEmpty() ) || hasStarted ) {
            hasStarted = false;
            showEnded( said != null ? said : "The game was ended from outside, without a word of its own" + why() + "." );
        } else {
            goOn();
        }
    }

    @Override
    protected void onPause() {
        isInFront = false;
        super.onPause();
    }

    // What there is to do: ask for the disc image, build the game, or play it.
    private void goOn() {
        if ( Builder.isRunning() ) {
            showBuilding();
        } else if ( !Disc.isThere( Folders.disc( this ) ) ) {
            showStart( null );
        } else if ( !kit.isWanted() ) {
            startGame();
        } else if ( kit.toPlay() == null ) {
            build();
        } else {
            showUpdate();
        }
    }

    @Override
    protected void onDestroy() {
        stop = true;
        super.onDestroy();
    }

    /* ===== The game ===== */

    // Its process has ended with this, or is still there when nothing has been written.
    private String readEnded() {
        File file = Folders.ended( this );

        if ( !file.exists() ) {
            return null;
        }
        String text = readEnd( file, 8000 );

        if ( !file.delete() ) {
            Log.w( NAME, "ended.txt stays" );
        }
        return text;
    }

    // What Android knows of it.
    private String why() {
        List<ApplicationExitInfo> ends = ( (ActivityManager)getSystemService( ACTIVITY_SERVICE ) ).getHistoricalProcessExitReasons( null, 0, 8 );

        for ( ApplicationExitInfo end : ends ) {
            if ( end.getProcessName().endsWith( ":game" ) ) {
                return end.getReason() == ApplicationExitInfo.REASON_LOW_MEMORY ? ", because the memory was full"
                     : " (Android's reason " + end.getReason() + ( end.getDescription() != null ? ", " + end.getDescription() : "" ) + ")";
            }
        }
        return "";
    }

    private void startGame() {
        Folders.ended( this ).delete();
        hasStarted = true;
        startActivity( new Intent( this, Game.class ) );
        overridePendingTransition( 0, 0 );
    }

    // Android makes the game anew when this page goes away, and its state from the moment when the page came is taken up (port/sys/leave.c).
    private void endGame() {
        List<ActivityManager.RunningAppProcessInfo> all = ( (ActivityManager)getSystemService( ACTIVITY_SERVICE ) ).getRunningAppProcesses();

        for ( int i = 0; all != null && i < all.size(); i++ ) {
            if ( all.get( i ).processName.endsWith( ":game" ) ) {
                Process.killProcess( all.get( i ).pid );
            }
        }
    }

    private void leaveFiles() {
        if ( isOverGame ) {
            if ( toRestart ) {
                endGame();
            }
            finish();
        } else {
            goOn();
        }
    }

    /* ===== The building of the game ===== */

    private void build() {
        Builder.begin( this, kit.hasBegun() && wasShortOfMemory() );
        showBuilding();
    }

    // Whether Android has ended this app the last time to have its memory.
    private boolean wasShortOfMemory() {
        for ( ApplicationExitInfo end : ( (ActivityManager)getSystemService( ACTIVITY_SERVICE ) ).getHistoricalProcessExitReasons( null, 0, 8 ) ) {
            if ( end.getProcessName().equals( getPackageName() ) ) {
                return end.getReason() == ApplicationExitInfo.REASON_LOW_MEMORY;
            }
        }
        return false;
    }

    private void showBuilding() {
        ProgressBar bar = new ProgressBar( this, null, android.R.attr.progressBarStyleHorizontal );
        TextView    stage, part;

        beginPage( "The game is being built", "This device makes the game out of its source now. That takes some minutes, and only once for each version. You may do something else meanwhile; "
                   + "if it is ended, it goes on later where it was.", () -> moveTaskToBack( true ) );
        stage = addText( "", 17, WHITE );
        column.addView( bar );
        part = addText( "", 16, QUIET );
        addButton( "Stop", Builder::stop );
        getWindow().addFlags( WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON );
        followBuilding( shown, stage, bar, part );
    }

    private void followBuilding( int page, TextView stage, ProgressBar bar, TextView part ) {
        Kit.State   now = Builder.state();
        String      result;

        if ( isDestroyed() || page != shown ) {
            return;
        }
        if ( Builder.isRunning() ) {
            stage.setText( Kit.STAGES[now.stage] );
            bar.setIndeterminate( now.total == 0 );
            bar.setMax( now.total );
            bar.setProgress( now.done );
            part.setText( String.format( Locale.US, "%s%d:%02d", now.total == 0 ? "" : now.done + " of " + now.total + ( now.stage == Kit.STAGE_BUILD ? " files, " : now.stage == Kit.STAGE_TEST ? " pictures, " : " MB, " ),
                                         (int)now.seconds / 60, (int)now.seconds % 60 ) );
            new Handler( getMainLooper() ).postDelayed( () -> followBuilding( page, stage, bar, part ), 300 );
            return;
        }
        getWindow().clearFlags( WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON );
        result = Builder.result();
        if ( result != null ) {
            showNotBuilt( result );
        } else if ( isInFront ) {
            goOn();
        } else {
            hasPage = false;                // the player comes back to the game
        }
    }

    private void showNotBuilt( String why ) {
        boolean hasOlder = kit.toPlay() != null;

        beginPage( why.isEmpty() ? "The building has been stopped" : "The game has not been built", why.isEmpty() ? "It goes on where it was." : why, this::close );
        addButton( kit.hasBegun() ? "Go on with the building" : "Try again", this::build );
        if ( hasOlder ) {
            addButton( "Play the older version", this::startGame );
        }
        if ( why.contains( "disc image" ) ) {
            addButton( "Choose the disc image again", this::pickDisc );
        }
        addButton( "Files and saves", () -> showFiles( null ) );
        addButton( "Share the log", this::shareLog );
        addButton( "Close", this::close );
    }

    private void showUpdate() {
        beginPage( "There is a newer version of the game", "This version of the app brings it, and has to build it first, which takes some minutes. Your saves, save states, settings and mods stay as they are. "
                   + "The older version stays until the new one has been tried out.", this::close );
        addButton( kit.hasBegun() ? "Go on with the building" : "Build it now", this::build );
        addButton( "Play the older version", this::startGame );
        addButton( "Files and saves", () -> showFiles( null ) );
        addButton( "Close", this::close );
    }

    private void goBack() {
        try {
            kit.goBack();
            startGame();
        } catch ( IOException e ) {
            showResult( "That did not work: " + e.getMessage() );
        }
    }

    private void goForward() {
        kit.goForward();
        goOn();
    }

    /* ===== How a page looks ===== */

    private static final int    GROUND = 0xFF14141F, WHITE = 0xFFF0F0F0, QUIET = 0xFFA8A8B8, BUTTON = 0xFF2B2B40, CHOSEN = 0xFF4A5AA8, FRAME = 0xFFF0F0F0;

    private LinearLayout        column;
    private Button              first;

    private int dots( int size ) {
        return Math.round( size * getResources().getDisplayMetrics().density );
    }

    private void beginPage( String title, String text, Runnable onBack ) {
        ScrollView all = new ScrollView( this );

        hasPage = true;
        shown++;
        back = onBack;
        first = null;
        column = new LinearLayout( this );
        column.setOrientation( LinearLayout.VERTICAL );
        column.setPadding( dots( 48 ), dots( 20 ), dots( 48 ), dots( 20 ) );
        all.setBackgroundColor( GROUND );
        all.setFitsSystemWindows( true );
        all.setFillViewport( true );
        all.addView( column );
        addText( title, 24, WHITE );
        if ( text != null ) {
            addText( text, 16, QUIET );
        }
        setContentView( all );
    }

    private TextView addText( String text, int size, int colour ) {
        TextView to = new TextView( this );

        to.setText( text );
        to.setTextSize( size );
        to.setTextColor( colour );
        to.setPadding( 0, 0, 0, dots( 14 ) );
        column.addView( to );
        return to;
    }

    private GradientDrawable box( int colour, int frame ) {
        GradientDrawable box = new GradientDrawable();

        box.setColor( colour );
        box.setCornerRadius( dots( 6 ) );
        box.setStroke( dots( 2 ), frame );
        return box;
    }

    private void addButton( String text, Runnable does ) {
        Button                      button = new Button( this );
        StateListDrawable           looks = new StateListDrawable();
        LinearLayout.LayoutParams   place = new LinearLayout.LayoutParams( LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT );

        looks.addState( new int[] { android.R.attr.state_pressed }, box( CHOSEN, FRAME ) );
        looks.addState( new int[] { android.R.attr.state_focused }, box( CHOSEN, FRAME ) );
        looks.addState( new int[0], box( BUTTON, BUTTON ) );
        button.setBackground( looks );
        button.setText( text );
        button.setAllCaps( false );
        button.setTextSize( 17 );
        button.setTextColor( Color.WHITE );
        button.setGravity( Gravity.START | Gravity.CENTER_VERTICAL );
        button.setPadding( dots( 16 ), 0, dots( 16 ), 0 );
        button.setMinHeight( dots( 52 ) );                      // for a finger; Android's own guide says 48 at least
        button.setOnClickListener( new View.OnClickListener() {
            @Override
            public void onClick( View unused ) {
                does.run();
            }
        } );
        place.setMargins( 0, 0, 0, dots( 8 ) );
        column.addView( button, place );
        if ( first == null ) {
            first = button;
            button.requestFocus();
        }
    }

    // A controller's A and B, whatever Android's own tables make of them.
    @Override
    public boolean dispatchKeyEvent( KeyEvent event ) {
        int key = event.getKeyCode() == KeyEvent.KEYCODE_BUTTON_A ? KeyEvent.KEYCODE_DPAD_CENTER : event.getKeyCode() == KeyEvent.KEYCODE_BUTTON_B ? KeyEvent.KEYCODE_BACK : 0;

        if ( key == KeyEvent.KEYCODE_BACK ) {
            if ( event.getAction() == KeyEvent.ACTION_UP ) {
                onBackPressed();
            }
            return true;
        }
        if ( key == KeyEvent.KEYCODE_DPAD_CENTER && getCurrentFocus() == null && first != null ) {
            if ( event.getAction() == KeyEvent.ACTION_UP ) {
                first.requestFocusFromTouch();
            }
            return true;
        }
        return super.dispatchKeyEvent( key == 0 ? event : new KeyEvent( event.getDownTime(), event.getEventTime(), event.getAction(), key, event.getRepeatCount() ) );
    }

    @Override
    public void onBackPressed() {
        if ( back != null ) {
            back.run();
        }
    }

    /* ===== The pages ===== */

    private void close() {
        finishAndRemoveTask();
    }

    private void showStart( String text ) {
        beginPage( "Holmcross", ( text != null ? text + "\n\n" : "" ) + "The game needs the disc image of your own disc: the .bin file of Wild Arms, American or European, 637 MB. It is copied into this app once; "
                   + "after that you may delete the one that you have chosen." + ( kit.isWanted() ? " Then this device builds the game, which takes some minutes." : "" ), this::close );
        addButton( "Choose the disc image", this::pickDisc );
        addButton( "Files and saves", () -> showFiles( null ) );
        addButton( "Close", this::close );
    }

    private void showEnded( String text ) {
        beginPage( "The game has stopped", text, this::close );
        if ( Disc.isThere( Folders.disc( this ) ) ) {
            addButton( "Start again", this::startGame );
            if ( kit.canGoBack() ) {
                addButton( "Go back to the older version of the game", this::goBack );
            }
        }
        addButton( "Choose the disc image", this::pickDisc );
        addButton( "Files and saves", () -> showFiles( null ) );
        addButton( "Share the log", this::shareLog );
        addButton( "Close", this::close );
    }

    private void showFiles( String text ) {
        File    data = Folders.data( this );
        boolean hasDisc = Disc.isThere( Folders.disc( this ) );

        beginPage( "Files and saves", text, this::leaveFiles );
        addButton( isOverGame ? ( toRestart ? "Back to the game (it starts anew, where you were)" : "Back to the game" ) : hasDisc && !kit.isWanted() ? "Start the game" : "Back", this::leaveFiles );
        if ( !isOverGame && hasDisc && kit.isRefused() ) {
            addButton( "Use the newer version of the game again", this::goForward );
        }
        if ( !Saves.all( data ).isEmpty() ) {
            addButton( "Copy all saves out of this app (one ZIP file)", () -> put( PUT_ALL, "holmcross-saves-" + today() + ".zip", "application/zip" ) );
        }
        for ( int i = 1; i <= 2; i++ ) {
            int card = i;

            if ( new File( data, "card" + i + ".mcd" ).exists() ) {
                addButton( "Copy memory card " + i + " out of this app", () -> put( card == 1 ? PUT_CARD_1 : PUT_CARD_2, "card" + card + ".mcd", "application/octet-stream" ) );
            }
        }
        addButton( "Take saves in (a ZIP file or a memory card)", () -> pick( PICK_SAVES ) );
        addButton( hasDisc ? "Choose the disc image again" : "Choose the disc image", this::pickDisc );
        addButton( "Share the log", this::shareLog );
        addButton( "Licences", this::showLicences );
    }

    /* ===== What others have made ===== */

    private String licence( String name ) {
        try ( InputStream in = getAssets().open( "licences/" + name ) ) {
            return new String( Kit.readAll( in ), StandardCharsets.UTF_8 );
        } catch ( IOException e ) {
            return "(" + e.getMessage() + ")";
        }
    }

    private void showLicences() {
        String[] names;

        try {
            names = getAssets().list( "licences" );
        } catch ( IOException e ) {
            names = new String[0];
        }
        beginPage( "Licences", null, () -> showFiles( null ) );
        addButton( "Back", () -> showFiles( null ) );
        for ( String name : names ) {
            if ( !name.equals( "README.txt" ) ) {
                addButton( name, () -> showLicence( name ) );
            }
        }
        addText( licence( "README.txt" ), 14, QUIET );
    }

    private void showLicence( String name ) {
        beginPage( name, null, this::showLicences );
        addButton( "Back", this::showLicences );
        addText( licence( name ), 14, QUIET );
    }

    // After something has gone well or not.
    private void showResult( String text ) {
        if ( isOverGame || Disc.isThere( Folders.disc( this ) ) ) {
            showFiles( text );
        } else {
            showStart( text );
        }
    }

    private static String today() {
        return new SimpleDateFormat( "yyyy-MM-dd", Locale.US ).format( new Date() );
    }

    /* ===== Android's picker ===== */

    private void ask( Intent intent, int number ) {
        try {
            startActivityForResult( intent, number );
        } catch ( ActivityNotFoundException e ) {
            showResult( "This device has nothing to choose a file with." );
        }
    }

    // All kinds: Android has no name for a .bin or a memory card.
    private void pick( int number ) {
        ask( new Intent( Intent.ACTION_OPEN_DOCUMENT ).addCategory( Intent.CATEGORY_OPENABLE ).setType( "*/*" ), number );
    }

    private void pickDisc() {
        pick( PICK_DISC );
    }

    private void put( int number, String name, String type ) {
        ask( new Intent( Intent.ACTION_CREATE_DOCUMENT ).addCategory( Intent.CATEGORY_OPENABLE ).setType( type ).putExtra( Intent.EXTRA_TITLE, name ), number );
    }

    @Override
    protected void onActivityResult( int number, int result, Intent given ) {
        Uri file = result == RESULT_OK && given != null ? given.getData() : null;

        super.onActivityResult( number, result, given );
        if ( file == null ) {
            if ( !hasPage ) {               // Android had thrown this page away meanwhile
                showResult( null );
            }
        } else if ( number == PICK_DISC ) {
            takeDisc( file );
        } else if ( number == PICK_SAVES ) {
            work( "Looking at the file ...", () -> takeSaves( file ) );
        } else {
            work( "Copying ...", () -> putOut( number, file ) );
        }
    }

    /* ===== Work beside the page ===== */

    private interface Work {
        Runnable run() throws Exception;    // gives what comes after it, on the page's thread
    }

    private void work( String title, Work what ) {
        beginPage( title, null, null );
        begin( what );
    }

    private void begin( Work what ) {
        getWindow().addFlags( WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON );
        stop = false;
        working = new Thread( () -> {
            Runnable then;

            try {
                then = what.run();
            } catch ( Saves.Wrong e ) {
                String text = e.getMessage();

                then = () -> showResult( text );
            } catch ( Exception e ) {       // a card taken out, no room, a cloud that does not answer
                String text = e.getMessage() != null ? e.getMessage() : e.getClass().getSimpleName();

                Log.w( NAME, "not done", e );
                then = () -> showResult( "That did not work: " + text + "\n\nNothing of yours has been lost." );
            }
            Runnable after = then;

            runOnUiThread( () -> {
                getWindow().clearFlags( WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON );
                if ( !isDestroyed() ) {
                    after.run();
                }
            } );
        }, "files" );
        working.start();
    }

    /* ===== The disc image ===== */

    private void takeDisc( Uri file ) {
        String      name = "The file";
        long        bytes = -1;
        ProgressBar bar;
        TextView    part;

        try ( Cursor at = getContentResolver().query( file, new String[] { OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE }, null, null, null ) ) {
            if ( at != null && at.moveToFirst() ) {
                name = at.isNull( 0 ) ? name : at.getString( 0 );
                bytes = at.isNull( 1 ) ? -1 : at.getLong( 1 );
            }
        } catch ( RuntimeException e ) {
            Log.w( NAME, "the picker's file says nothing of itself", e );
        }
        String wrong = Disc.objection( name, bytes );

        if ( wrong != null ) {
            showResult( wrong );
            return;
        }
        File folder = Folders.disc( this );

        folder.mkdirs();
        long needed = Disc.BYTES + 50000000L + kit.roomMB() * 1048576L;

        if ( folder.getUsableSpace() < needed ) {
            showResult( String.format( Locale.US, "There is not enough room on this device: %,d MB are needed, and %,d are free.%s", needed / 1000000, folder.getUsableSpace() / 1000000,
                                       kit.roomMB() > 0 ? " Of that, 650 MB stay in use afterwards; the rest is for building the game." : "" ) );
            return;
        }
        beginPage( "The disc image is copied and checked", "Please leave this page open meanwhile.", () -> stop = true );
        bar = new ProgressBar( this, null, android.R.attr.progressBarStyleHorizontal );
        bar.setMax( (int)( Disc.BYTES >> 10 ) );
        column.addView( bar );
        part = addText( "0 of 637 MB", 16, QUIET );
        addButton( "Stop", () -> stop = true );
        begin( () -> {
            String[]    result = new String[1];
            long[]      told = new long[1];

            try ( InputStream from = getContentResolver().openInputStream( file ) ) {
                if ( from == null ) {
                    throw new IOException( "the file cannot be opened" );
                }
                result[0] = Disc.copy( from, folder, done -> {
                    if ( done - told[0] > 4000000 ) {
                        told[0] = done;
                        runOnUiThread( () -> {
                            bar.setProgress( (int)( done >> 10 ) );
                            part.setText( done / 1000000 + " of 637 MB" );
                        } );
                    }
                    return !stop;
                }, Disc.BYTES, Disc.SUM );
            }
            return () -> {
                if ( result[0] == null && !isOverGame && kit.isWanted() && kit.toPlay() == null ) {
                    build();
                } else if ( result[0] == null ) {
                    toRestart = isOverGame;
                    showFiles( "The disc image is here, and it is the right one. The file that you have chosen is not needed any more." );
                } else {
                    showResult( result[0].isEmpty() ? null : result[0] );
                }
            };
        } );
    }

    /* ===== The saves ===== */

    private Runnable putOut( int number, Uri file ) throws IOException {
        File    data = Folders.data( this );
        boolean isDone = false;

        try ( OutputStream to = getContentResolver().openOutputStream( file, "wt" ) ) {
            if ( to == null ) {
                throw new IOException( "the new file cannot be opened" );
            }
            if ( number == PUT_ALL ) {
                Saves.pack( data, Saves.all( data ), to );
            } else {
                try ( FileInputStream from = new FileInputStream( new File( data, number == PUT_CARD_1 ? "card1.mcd" : "card2.mcd" ) ) ) {
                    if ( Saves.copy( from, to, Saves.CARD ) != Saves.CARD ) {
                        throw new IOException( "the card in this app is none" );
                    }
                }
            }
            isDone = true;
        } finally {
            if ( !isDone ) {
                try {
                    DocumentsContract.deleteDocument( getContentResolver(), file );        // half a file
                } catch ( Exception e ) {
                    Log.w( NAME, "half a file stays", e );
                }
            }
        }
        return () -> showFiles( number == PUT_ALL ? "Your memory cards, save states and settings are copied." : "The memory card is copied." );
    }

    private File stage() {
        return new File( Folders.data( this ), "taken-in" );
    }

    private Runnable takeSaves( Uri file ) throws IOException, Saves.Wrong {
        List<String> names;

        Folders.data( this ).mkdirs();
        try ( InputStream from = getContentResolver().openInputStream( file ) ) {
            if ( from == null ) {
                throw new IOException( "the file cannot be opened" );
            }
            names = Saves.stage( from, stage() );
        }
        return () -> {
            if ( names.contains( Saves.CARD_ONLY ) ) {
                beginPage( "Which slot is this memory card for?", null, this::dropSaves );
                addButton( "Leave everything as it is", this::dropSaves );
                addButton( "Slot 1", () -> askSaves( names, 1 ) );
                addButton( "Slot 2", () -> askSaves( names, 2 ) );
            } else {
                askSaves( names, 0 );
            }
        };
    }

    private void dropSaves() {
        Saves.clear( stage() );
        showFiles( null );
    }

    private static String inWords( String name ) {
        return name.matches( "card[12]\\.mcd" ) ? "memory card " + name.charAt( 4 ) : name.endsWith( ".maps" ) ? "what you have seen of the maps (card " + name.charAt( 4 ) + ")" : name.startsWith( "card" ) ? "an older memory card (" + name + ")" : name.equals( "settings.txt" ) ? "the settings"
             : name.contains( "quick" ) ? "the quick save" : "save state " + Integer.parseInt( name.replaceAll( "\\D", "" ) );
    }

    private static String inWords( List<String> names ) {
        ArrayList<String>   words = new ArrayList<>();
        int                 states = 0;

        for ( String name : names ) {
            if ( name.matches( "states/state.*" ) && names.size() > 6 ) {
                states++;
            } else {
                words.add( inWords( name ) );
            }
        }
        if ( states > 0 ) {
            words.add( states + ( states == 1 ? " save state" : " save states" ) );
        }
        return String.join( ", ", words );
    }

    // Nothing of the player's is replaced without this question, and what is replaced is kept as well.
    private void askSaves( List<String> names, int card ) {
        List<String> old;

        try {
            old = Saves.replaced( Folders.data( this ), stage(), names, card );
        } catch ( IOException e ) {
            Saves.clear( stage() );
            showResult( "That did not work: " + e.getMessage() );
            return;
        }
        if ( old.isEmpty() ) {
            takeIn( names, card );
            return;
        }
        beginPage( "Replace what is here?", "This would take the place of " + inWords( old ) + ". What is here now is put aside first, in a ZIP file in the app's folder.", this::dropSaves );
        addButton( "No, leave everything as it is", this::dropSaves );
        addButton( "Replace", () -> takeIn( names, card ) );
    }

    private void takeIn( List<String> names, int card ) {
        ArrayList<String> targets = new ArrayList<>();

        for ( String name : names ) {
            targets.add( Saves.target( name, card ) );
        }
        work( "Copying ...", () -> {
            String kept = Saves.apply( Folders.data( this ), stage(), names, card, today() );

            return () -> {
                // the game looks at the cards and the states again by itself (port/sys/card.c), but at the settings only when it starts
                toRestart |= isOverGame && targets.contains( "settings.txt" );
                showFiles( "Taken in: " + inWords( targets ) + "." + ( kept != null ? " What was here before is in " + kept + "." : "" ) );
            };
        } );
    }

    /* ===== The log ===== */

    private static String readEnd( File file, int most ) {
        try ( FileInputStream from = new FileInputStream( file ) ) {
            long skip = Math.max( 0, file.length() - most );
            java.io.ByteArrayOutputStream room = new java.io.ByteArrayOutputStream();

            while ( skip > 0 ) {
                long n = from.skip( skip );

                if ( n <= 0 ) {
                    break;
                }
                skip -= n;
            }
            Saves.copy( from, room, most );
            return new String( room.toByteArray(), StandardCharsets.UTF_8 );
        } catch ( IOException e ) {
            return "(" + file.getName() + " cannot be read)";
        }
    }

    // As a text, to whatever app the player chooses. It has no names, passwords or saves in it (port/sys/log.c, achieve.c).
    private void shareLog() {
        StringBuilder   text = new StringBuilder( NAME + " on " + android.os.Build.MANUFACTURER + " " + android.os.Build.MODEL + ", Android " + android.os.Build.VERSION.RELEASE + "\n" );
        List<File>      files = kit.logs();

        files.add( new File( Folders.data( this ), "log.txt" ) );
        files.add( new File( Folders.data( this ), "log-previous.txt" ) );
        files.add( new File( Folders.data( this ), "log-standstill.txt" ) );
        files.add( new File( Folders.of( this ), "start.txt" ) );
        for ( File file : files ) {
            if ( file.length() > 0 ) {
                text.append( "\n== " + file.getName() + "\n" + readEnd( file, 60000 ) );
            }
        }
        text.append( "\n== what Android says of the last ends\n" );
        for ( ApplicationExitInfo end : ( (ActivityManager)getSystemService( ACTIVITY_SERVICE ) ).getHistoricalProcessExitReasons( null, 0, 8 ) ) {
            text.append( new Date( end.getTimestamp() ) + " " + end.getProcessName() + ": " + end.getReason() + " " + end.getStatus() + " " + end.getDescription() + "\n" );
        }
        try {
            startActivity( Intent.createChooser( new Intent( Intent.ACTION_SEND ).setType( "text/plain" ).putExtra( Intent.EXTRA_SUBJECT, "Holmcross, the log" ).putExtra( Intent.EXTRA_TEXT, text.toString() ), "Share the log" ) );
        } catch ( ActivityNotFoundException e ) {
            showResult( "This device has nothing to share it with." );
        }
    }
}
