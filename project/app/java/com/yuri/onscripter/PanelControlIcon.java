package com.yuri.onscripter;

import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.graphics.drawable.Drawable;

final class PanelControlIcon extends Drawable {
    enum Kind {
        PLAY, PAUSE, SKIP, STOP, HIDE, SETTINGS, BACK, SAVE, LOAD, QUICK_SAVE, QUICK_LOAD, MENU, PAGE, FAST, VOLUME
    }

    private static final ColorStateList COLORS = new ColorStateList(
            new int[][] {{-android.R.attr.state_enabled}, {}},
            new int[] {0xff7d8b98, 0xffe8faff});

    private final Kind kind;
    private final int size;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path path = new Path();
    private int alpha = 255;

    PanelControlIcon(Kind kind, int size) {
        this.kind = kind;
        this.size = size;
        paint.setStrokeWidth(1.65f);
        paint.setStrokeCap(Paint.Cap.ROUND);
        paint.setStrokeJoin(Paint.Join.ROUND);
    }

    @Override
    public void draw(Canvas canvas) {
        Rect bounds = getBounds();
        int save = canvas.save();
        canvas.translate(bounds.left, bounds.top);
        canvas.scale(bounds.width() / 24f, bounds.height() / 24f);
        paint.setColor(COLORS.getColorForState(getState(), COLORS.getDefaultColor()));
        paint.setAlpha(alpha);
        paint.setStyle(Paint.Style.STROKE);
        switch (kind) {
            case PLAY:
                triangle(canvas, 8, 19);
                break;
            case PAUSE:
                paint.setStyle(Paint.Style.FILL);
                canvas.drawRoundRect(7, 5, 10, 19, .8f, .8f, paint);
                canvas.drawRoundRect(14, 5, 17, 19, .8f, .8f, paint);
                break;
            case SKIP:
                triangle(canvas, 3.5f, 12);
                triangle(canvas, 12.5f, 21);
                break;
            case FAST:
                triangle(canvas, 2, 8);
                triangle(canvas, 9, 15);
                triangle(canvas, 16, 22);
                break;
            case PAGE:
                canvas.drawRoundRect(5, 3, 19, 21, 1, 1, paint);
                canvas.drawLine(8, 8, 16, 8, paint);
                canvas.drawLine(8, 12, 16, 12, paint);
                canvas.drawLine(8, 16, 13, 16, paint);
                break;
            case VOLUME:
                path.reset();
                path.moveTo(3, 9);
                path.lineTo(7, 9);
                path.lineTo(12, 5);
                path.lineTo(12, 19);
                path.lineTo(7, 15);
                path.lineTo(3, 15);
                path.close();
                canvas.drawPath(path, paint);
                canvas.drawArc(10, 8, 18, 16, -48, 96, false, paint);
                canvas.drawArc(8, 4, 24, 20, -45, 90, false, paint);
                break;
            case STOP:
                paint.setStyle(Paint.Style.FILL);
                canvas.drawRoundRect(6, 6, 18, 18, 1, 1, paint);
                break;
            case HIDE:
                path.reset();
                path.moveTo(2, 12);
                path.cubicTo(7, 4, 17, 4, 22, 12);
                path.cubicTo(17, 20, 7, 20, 2, 12);
                canvas.drawPath(path, paint);
                canvas.drawCircle(12, 12, 2.7f, paint);
                canvas.drawLine(4, 20, 20, 4, paint);
                break;
            case SETTINGS:
                slider(canvas, 6, 9);
                slider(canvas, 12, 15);
                slider(canvas, 18, 11);
                break;
            case BACK:
                canvas.drawLine(5, 12, 20, 12, paint);
                canvas.drawLine(5, 12, 11, 6, paint);
                canvas.drawLine(5, 12, 11, 18, paint);
                break;
            case SAVE:
            case LOAD:
                storage(canvas, 0, kind == Kind.LOAD);
                break;
            case QUICK_SAVE:
            case QUICK_LOAD:
                storage(canvas, -3, kind == Kind.QUICK_LOAD);
                paint.setStyle(Paint.Style.FILL);
                path.reset();
                path.moveTo(20, 3);
                path.lineTo(16, 10);
                path.lineTo(19, 10);
                path.lineTo(17, 15);
                path.lineTo(23, 8);
                path.lineTo(20, 8);
                path.close();
                canvas.drawPath(path, paint);
                break;
            case MENU:
                canvas.drawLine(5, 6, 19, 6, paint);
                canvas.drawLine(5, 12, 19, 12, paint);
                canvas.drawLine(5, 18, 15, 18, paint);
                break;
        }
        canvas.restoreToCount(save);
    }

    private void triangle(Canvas canvas, float left, float right) {
        paint.setStyle(Paint.Style.FILL);
        path.reset();
        path.moveTo(left, 5.5f);
        path.lineTo(right, 12);
        path.lineTo(left, 18.5f);
        path.close();
        canvas.drawPath(path, paint);
    }

    private void slider(Canvas canvas, float y, float knob) {
        canvas.drawLine(4, y, knob - 1.8f, y, paint);
        canvas.drawCircle(knob, y, 1.8f, paint);
        canvas.drawLine(knob + 1.8f, y, 20, y, paint);
    }

    private void storage(Canvas canvas, float offset, boolean up) {
        final float x = 12 + offset;
        final float tip = up ? 4.5f : 14;
        final float tail = up ? 14 : 4.5f;
        final float notch = up ? 8.5f : 10;
        canvas.drawLine(x, tail, x, tip, paint);
        canvas.drawLine(x, tip, x - 4, notch, paint);
        canvas.drawLine(x, tip, x + 4, notch, paint);
        path.reset();
        path.moveTo(4 + offset, 14);
        path.lineTo(4 + offset, 19.5f);
        path.lineTo(20 + offset, 19.5f);
        path.lineTo(20 + offset, 14);
        canvas.drawPath(path, paint);
    }

    @Override
    public int getIntrinsicWidth() {
        return size;
    }

    @Override
    public int getIntrinsicHeight() {
        return size;
    }

    @Override
    public boolean isStateful() {
        return true;
    }

    @Override
    protected boolean onStateChange(int[] state) {
        invalidateSelf();
        return true;
    }

    @Override
    public void setAlpha(int alpha) {
        this.alpha = alpha;
        invalidateSelf();
    }

    @Override
    public void setColorFilter(ColorFilter filter) {
        paint.setColorFilter(filter);
        invalidateSelf();
    }

    @Override
    public int getOpacity() {
        return PixelFormat.TRANSLUCENT;
    }
}
