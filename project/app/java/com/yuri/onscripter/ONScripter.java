package com.yuri.onscripter;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowInsets;
import android.widget.RelativeLayout;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLAudioManager;
import org.libsdl.app.SDLSurface;

public final class ONScripter extends SDLActivity {
    static final String GAME_PATH = "gamePath";
    static final String SAVE_PATH = "savePath";
    private static final String VOLUME = "volume";
    // Start the corrected renderer in HD when upgrading from the earlier switch.
    private static final String HD_PICTURES = "hd_artwork_enabled";
    static final int MAX_VOLUME = 100;
    private static final int PRESERVE_LONG_PRESS = 12;
    private static final int ENABLE_HD_PICTURES = 13;
    private static final int DISABLE_HD_PICTURES = 14;

    private GamePanels panels;
    private Runnable unregisterBack;

    // Keep API 33 types out of the class loaded by legacy Android.
    private static final class BackApi33 {
        static Runnable attach(ONScripter activity) {
            android.window.OnBackInvokedDispatcher dispatcher = activity.getOnBackInvokedDispatcher();
            android.window.OnBackInvokedCallback callback = activity::onBackPressed;
            dispatcher.registerOnBackInvokedCallback(
                android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, callback);
            return () -> dispatcher.unregisterOnBackInvokedCallback(callback);
        }
    }

    private native int nativeInitJavaCallbacks();
    private native boolean nativePanelAction(int action, int request);

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new GameSwipeSurface(context, this);
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2", "SDL2_image", "SDL2_mixer", "SDL2_ttf", "lua", "jpeg", "bz2", "onsyuri"
        };
    }

    @Override
    protected String[] getArguments() {
        String root = getIntent().getStringExtra(GAME_PATH);
        return new String[] {
            "--root", root,
            "--font", root + "/default.ttf",
            "--save-dir", getIntent().getStringExtra(SAVE_PATH),
            "--enc:gbk", "--fullscreen",
            hdPicturesEnabled() ? "--hd-pictures" : "--original-pictures"
        };
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (mLayout == null) return;
        nativeInitJavaCallbacks();
        setVolumeControlStream(android.media.AudioManager.STREAM_MUSIC);
        SDLAudioManager.setGameVolume(savedVolume() / (float) MAX_VOLUME);
        mLayout.setBackgroundColor(Color.BLACK);
        panels = new GamePanels(this, (RelativeLayout) mLayout, mSurface);
        if (Build.VERSION.SDK_INT >= 33) unregisterBack = BackApi33.attach(this);
        hideSystemBars();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideSystemBars();
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getKeyCode() != KeyEvent.KEYCODE_BACK || mSDLThread == null) {
            return super.dispatchKeyEvent(event);
        }
        if (event.getAction() == KeyEvent.ACTION_UP && !event.isCanceled()) {
            onBackPressed();
        }
        return true;
    }

    @Override
    public void onBackPressed() {
        if (panels != null && panels.isOpen()) {
            panels.goBack();
            return;
        }
        if (!sendKey(KeyEvent.KEYCODE_ESCAPE)) super.onBackPressed();
    }

    private void hideSystemBars() {
        if (Build.VERSION.SDK_INT >= 30 && getWindow().getInsetsController() != null) {
            getWindow().getInsetsController().setSystemBarsBehavior(
                    android.view.WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            getWindow().getInsetsController().hide(WindowInsets.Type.systemBars());
        } else {
            getWindow().getDecorView().setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }

    @Override
    protected void onPause() {
        if (mSurface instanceof GameSwipeSurface) ((GameSwipeSurface) mSurface).discardTouch();
        super.onPause();
    }

    boolean canOpenGamePanels() {
        return panels != null && mSDLThread != null && !panels.isOpen();
    }

    void openGamePanel(boolean history) {
        if (canOpenGamePanels()) panels.open(history);
    }

    boolean sendPanelAction(int action, int request) {
        return mSDLThread != null && nativePanelAction(action, request);
    }

    void preserveLongPress() {
        sendPanelAction(PRESERVE_LONG_PRESS, 0);
    }

    // Called on the engine thread with a snapshot of the original page buffer.
    public void onNativePanelUpdate(int request, int state, int notice, String[] pages) {
        runOnUiThread(() -> {
            if (!isFinishing() && !isDestroyed() && panels != null) {
                panels.onEngineUpdate(request, state, notice, pages);
            }
        });
    }

    private SharedPreferences playbackSettings() {
        return getSharedPreferences("playback", MODE_PRIVATE);
    }

    boolean hdPicturesEnabled() {
        return playbackSettings().getBoolean(HD_PICTURES, true);
    }

    boolean changeHdPictures(boolean enabled) {
        if (!sendPanelAction(enabled ? ENABLE_HD_PICTURES : DISABLE_HD_PICTURES, 0)) return false;
        playbackSettings().edit().putBoolean(HD_PICTURES, enabled).apply();
        return true;
    }

    int savedVolume() {
        return playbackSettings().getInt(VOLUME, MAX_VOLUME);
    }

    void changeVolume(int level) {
        playbackSettings().edit().putInt(VOLUME, level).apply();
        SDLAudioManager.setGameVolume(level / (float) MAX_VOLUME);
    }

    boolean sendKey(int key) {
        if (mSDLThread == null) return false;
        SDLActivity.onNativeKeyDown(key);
        SDLActivity.onNativeKeyUp(key);
        return true;
    }

    // JNI uses these callbacks to support directory providers in the general-purpose engine.
    // This app supplies an ordinary, app-private filesystem path.
    public int getFD(byte[] path, int mode) {
        return -1;
    }

    public int mkdir(byte[] path) {
        return -1;
    }

    public void playVideo(byte[] path) {
        Log.e("Tsukihime", "An unexpected external video request was issued");
    }
    @Override
    protected void onDestroy() {
        if (unregisterBack != null) unregisterBack.run();
        super.onDestroy();
    }
}
