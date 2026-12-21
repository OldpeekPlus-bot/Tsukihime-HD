package com.yuri.onscripter;

import android.content.Context;
import android.content.res.Configuration;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewConfiguration;

import org.libsdl.app.SDLSurface;

final class GameSwipeSurface extends SDLSurface {
    private static final int LONG_PRESS_MS = 1200;
    private final ONScripter activity;
    private final int threshold;
    private final int touchSlop;
    private MotionEvent firstTouch;
    private int swipeDirection;

    GameSwipeSurface(Context context, ONScripter activity) {
        super(context);
        this.activity = activity;
        touchSlop = ViewConfiguration.get(context).getScaledTouchSlop();
        threshold = Math.max(touchSlop * 4,
                Math.round(48 * context.getResources().getDisplayMetrics().density));
    }

    @Override
    public boolean onTouch(View view, MotionEvent event) {
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            discardTouch();
            if (event.isFromSource(InputDevice.SOURCE_TOUCHSCREEN)
                    && getResources().getConfiguration().orientation == Configuration.ORIENTATION_LANDSCAPE
                    && activity.canOpenGamePanels()) {
                firstTouch = MotionEvent.obtain(event);
                return true;
            }
        }
        if (firstTouch == null) return super.onTouch(view, event);

        if (action == MotionEvent.ACTION_CANCEL) {
            discardTouch();
            return true;
        }
        if (action == MotionEvent.ACTION_POINTER_DOWN) {
            deliverFirstTouch(view);
            return super.onTouch(view, event);
        }

        float dx = event.getX() - firstTouch.getX();
        float dy = event.getY() - firstTouch.getY();
        boolean vertical = Math.abs(dy) > Math.abs(dx) * 1.35f;
        if (action == MotionEvent.ACTION_MOVE) {
            if (swipeDirection == 0 && vertical && Math.abs(dy) >= threshold) {
                swipeDirection = dy > 0 ? 1 : -1;
            } else if (swipeDirection == 0 && Math.abs(dx) > touchSlop * 2
                    && Math.abs(dx) > Math.abs(dy) * 1.2f) {
                deliverFirstTouch(view);
                return super.onTouch(view, event);
            }
            return true;
        }
        if (action != MotionEvent.ACTION_UP) return true;

        int direction = swipeDirection;
        if (direction == 0 && vertical && Math.abs(dy) >= threshold) {
            direction = dy > 0 ? 1 : -1;
        }
        if (direction != 0 || (vertical && Math.abs(dy) > touchSlop * 2)) {
            discardTouch();
            if (direction != 0) activity.openGamePanel(direction < 0);
            return true;
        }

        boolean longPress = event.getEventTime() - firstTouch.getEventTime() >= LONG_PRESS_MS;
        deliverFirstTouch(view);
        if (longPress) activity.preserveLongPress();
        return super.onTouch(view, event);
    }

    void discardTouch() {
        if (firstTouch != null) firstTouch.recycle();
        firstTouch = null;
        swipeDirection = 0;
    }

    private void deliverFirstTouch(View view) {
        super.onTouch(view, firstTouch);
        discardTouch();
    }
}
