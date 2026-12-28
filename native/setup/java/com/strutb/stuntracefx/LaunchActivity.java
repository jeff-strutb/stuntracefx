/*
 * LaunchActivity.java: what the app's icon starts: the game, or, where its data has not been made on this device
 * or is another version's, the setup. It shows nothing itself.
 */
package com.strutb.stuntracefx;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.os.Bundle;

public final class LaunchActivity extends Activity {
    static final int ASK = 0, READY = 3;        /* setup.h */

    static { System.loadLibrary("stuntracefx"); }

    private static native int look(String home);    /* setup_android.c */

    static int look(Context c) {
        return look(c.getNoBackupFilesDir().getAbsolutePath());
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        startActivity(new Intent(this, look(this) == READY ? GameActivity.class : SetupActivity.class));
        finish();
    }
}
