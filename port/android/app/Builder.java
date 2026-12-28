// Builder.java -- keeps the building of the game (Kit.java) going while the player looks at something else: a "foreground service", as Android calls it
//
// The work is done by programs of their own, so nothing of it is in the way of the page. Android leaves an app alone that has such a service, and shows a line about it among its
// notifications. If it ends us all the same, the next start of the app goes on where it was. The page (Holmcross.java) looks at what is here now and then.
package app.holmcross;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.os.IBinder;
import android.util.Log;
import java.io.File;
import java.io.IOException;

public class Builder extends Service {
    private static final String CHANNEL = "building";
    private static final int    NOTE = 1;

    private static Kit          building;                       // null: none is going on
    private static Kit.State    state = new Kit.State();        // a copy of its own for each look
    private static String       result;                         // of the last one: Kit.build

    static synchronized boolean isRunning() {
        return building != null;
    }

    static synchronized Kit.State state() {
        return state;
    }

    static synchronized String result() {
        return result;
    }

    static void stop() {
        Kit kit;

        synchronized ( Builder.class ) {
            kit = building;
        }
        if ( kit != null ) {
            kit.stop();
        }
    }

    // From the page, which is in front: at another time Android lets no service begin.
    static void begin( Context app, boolean isCareful ) {
        Kit kit = Folders.kit( app );

        synchronized ( Builder.class ) {
            if ( building != null ) {
                return;
            }
            building = kit;
            state = new Kit.State();
            result = null;
        }
        File    disc = Disc.find( Folders.disc( app ) );
        Context whole = app.getApplicationContext();

        new Thread( () -> {
            String said;

            try {
                said = kit.build( disc, isCareful, Builder::take );
            } catch ( Exception e ) {
                Log.e( "Holmcross", "the building", e );
                said = Words.of( "That did not work: %s", e.getMessage() != null ? e.getMessage() : e.getClass().getSimpleName() );
            }
            try {
                kit.putLog( new File( Folders.of( whole ), "building-log.txt" ) );
            } catch ( IOException e ) {
                Log.w( "Holmcross", "the log", e );
            }
            synchronized ( Builder.class ) {
                building = null;
                result = said;
            }
        }, "building" ).start();
        try {
            app.startForegroundService( new Intent( app, Builder.class ) );
        } catch ( RuntimeException e ) {                        // then it goes on only as long as the page is there
            Log.w( "Holmcross", "no service", e );
        }
    }

    private static synchronized void take( Kit.State now ) {
        state = new Kit.State();
        state.stage = now.stage;
        state.done = now.done;
        state.total = now.total;
        state.jobs = now.jobs;
        state.seconds = now.seconds;
        state.doing = now.doing;
    }

    /* ===== The service ===== */

    @Override
    public int onStartCommand( Intent intent, int flags, int id ) {
        NotificationManager notes = getSystemService( NotificationManager.class );

        notes.createNotificationChannel( new NotificationChannel( CHANNEL, Words.of( "Building the game" ), NotificationManager.IMPORTANCE_LOW ) );
        startForeground( NOTE, note() );
        tell();
        return START_NOT_STICKY;                                // the page begins it, not Android
    }

    // It ends itself, and nobody else does: Android ends the whole app when a service is stopped before it has shown its line.
    private void tell() {
        if ( !isRunning() ) {
            stopSelf();
        } else {
            getSystemService( NotificationManager.class ).notify( NOTE, note() );
            new android.os.Handler( getMainLooper() ).postDelayed( this::tell, 1000 );
        }
    }

    private Notification note() {
        Kit.State       now = state();
        PendingIntent   page = PendingIntent.getActivity( this, 0, getPackageManager().getLaunchIntentForPackage( getPackageName() ), PendingIntent.FLAG_IMMUTABLE );

        return new Notification.Builder( this, CHANNEL ).setSmallIcon( getApplicationInfo().icon ).setContentTitle( Kit.stageName( now.stage ) ).setContentIntent( page )
            .setProgress( now.total, now.done, now.total == 0 ).setOngoing( true ).setOnlyAlertOnce( true ).build();
    }

    // Android 15 gives such a service six hours a day. It takes minutes; but one that does not stop then is ended with a fault.
    @Override
    public void onTimeout( int id, int type ) {
        stop();
        stopSelf();
    }

    @Override
    public IBinder onBind( Intent intent ) {
        return null;
    }
}
