/*
 * GameActivity.java: the game itself, all of it native (the engine's android_main). It is told where its data is.
 */
package com.strutb.stuntracefx;

import android.app.NativeActivity;
import android.os.Bundle;
import android.system.ErrnoException;
import android.system.Os;

public final class GameActivity extends NativeActivity {
    @Override
    protected void onCreate(Bundle state) {
        try {
            Os.setenv("SRFX_HOME", getNoBackupFilesDir().getAbsolutePath(), true);      /* setup_android.c */
        } catch (ErrnoException e) {
            throw new IllegalStateException(e);
        }
        super.onCreate(state);
    }
}
