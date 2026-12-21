package com.yuri.onscripter;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.os.Bundle;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import java.io.IOException;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class PrepareActivity extends Activity {
    private static final ExecutorService WORKER = Executors.newSingleThreadExecutor();

    private ProgressBar progressBar;
    private TextView status;
    private Button retry;
    private GameContent.Location ready;
    private boolean resumed;
    private boolean launched;

    @Override
    protected void onPostResume() {
        super.onPostResume();
        resumed = true;
        openIfReady();
    }

    @Override
    protected void onPause() {
        resumed = false;
        super.onPause();
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        LinearLayout screen = new LinearLayout(this);
        screen.setOrientation(LinearLayout.VERTICAL);
        screen.setGravity(Gravity.CENTER);
        int padding = Math.round(32 * getResources().getDisplayMetrics().density);
        screen.setPadding(padding, padding, padding, padding);

        status = new TextView(this);
        status.setGravity(Gravity.CENTER);
        status.setTextSize(16);
        screen.addView(status);
        progressBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progressBar.setMax(100);
        screen.addView(progressBar, new LinearLayout.LayoutParams(padding * 7, padding));
        retry = new Button(this);
        retry.setText("重试");
        retry.setOnClickListener(view -> prepare());
        screen.addView(retry);
        setContentView(screen);
        prepare();
    }

    private void prepare() {
        progressBar.setProgress(0);
        progressBar.setVisibility(View.VISIBLE);
        retry.setVisibility(View.GONE);
        status.setText("正在准备游戏资源");
        Context context = getApplicationContext();
        WORKER.execute(() -> {
            try {
                int[] previous = {-1};
                GameContent.Location data = GameContent.prepare(context, percent -> {
                    if (previous[0] != percent) {
                        previous[0] = percent;
                        runOnUiThread(() -> progressBar.setProgress(percent));
                    }
                });
                runOnUiThread(() -> {
                    if (isFinishing() || isDestroyed() || launched) return;
                    ready = data;
                    openIfReady();
                });
            } catch (IOException error) {
                Log.e("Tsukihime", "Game content preparation failed", error);
                runOnUiThread(() -> {
                    if (isFinishing() || isDestroyed()) return;
                    progressBar.setVisibility(View.GONE);
                    status.setText(error.getMessage());
                    retry.setVisibility(View.VISIBLE);
                });
            }
        });
    }

    private void openIfReady() {
        // Launch only from the foreground instance. A rotation or another
        // launcher tap must never start a second process-global SDL_main.
        if (!resumed || ready == null || launched || isFinishing() || isDestroyed()) return;
        launched = true;
        GameContent.Location data = ready;
        ready = null;
        Intent intent = new Intent(this, ONScripter.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        intent.putExtra(ONScripter.GAME_PATH, data.game.getAbsolutePath());
        intent.putExtra(ONScripter.SAVE_PATH, data.saves.getAbsolutePath());
        startActivity(intent);
        finish();
    }
}
