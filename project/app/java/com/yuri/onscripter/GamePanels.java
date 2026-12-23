package com.yuri.onscripter;

import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Insets;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.LayerDrawable;
import android.graphics.drawable.RippleDrawable;
import android.graphics.drawable.StateListDrawable;
import android.os.Build;
import android.text.Layout;
import android.text.TextPaint;
import android.view.DisplayCutout;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.accessibility.AccessibilityEvent;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.RelativeLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.Toast;

import local.tsukihime.android.hd.R;

import com.yuri.onscripter.PanelControlIcon.Kind;

final class GamePanels {
    static final int OPEN_OPTIONS = 1;
    static final int OPEN_HISTORY = 2;
    static final int CLOSE = 3;
    static final int AUTO = 4;
    static final int SKIP = 5;
    static final int SAVE = 6;
    static final int LOAD = 7;
    static final int HIDE = 8;
    static final int ORIGINAL_MENU = 9;
    static final int QUICK_SAVE = 10;
    static final int QUICK_LOAD = 11;

    private static final int STORY_MENU = 1;
    private static final int PLAYBACK = 2;
    private static final int AUTO_ON = 4;
    private static final int SKIP_ON = 8;
    private static final int HAS_QUICK_SAVE = 16;
    private static final int CAN_QUICK_SAVE = 32;

    private static final int INK = 0xffeef7ff;
    private static final int SECONDARY = 0xffbbddf0;
    private static final int OPTIONS_SCRIM = 0x42020a15;
    private static final float GAME_ASPECT = 4f / 3f;
    private static final int PANEL_BOTTOM_DP = 8;
    private static final int HISTORY_BACK_SIZE_DP = 48;
    private static final int HISTORY_BACK_ICON_DP = 18;
    private static final String HISTORY_BACK_LABEL = "返回游戏";
    private static final Typeface LABEL_FACE = Typeface.create("sans-serif-medium", Typeface.NORMAL);
    private static final ColorStateList MENU_TEXT = new ColorStateList(
            new int[][] {{-android.R.attr.state_enabled}, {}},
            new int[] {0xff8995a4, INK});

    private enum OptionsPage { OPERATIONS, PLAYBACK, VOLUME }

    private final ONScripter activity;
    private final RelativeLayout gameLayout;
    private final View gameSurface;
    private final FrameLayout shade;
    private final Button[] actions = new Button[QUICK_LOAD + 1];
    private LinearLayout optionsPanel;
    private ScrollView operationsPage;
    private OptionsPage optionsPage;
    private HistoryScrollView historyScroll;
    private LinearLayout historyPages;
    private Typeface historyTypeface;
    private Button historyBack;
    private int historyBackFullWidth;
    private int historyBackSystemRight;
    private WindowInsets lastInsets;
    private int safeLeft;
    private int safeRight;
    private int request;
    private boolean historyVisible;

    GamePanels(ONScripter activity, RelativeLayout gameLayout, View gameSurface) {
        this.activity = activity;
        this.gameLayout = gameLayout;
        this.gameSurface = gameSurface;
        shade = new FrameLayout(activity);
        shade.setOnClickListener(view -> goBack());
        shade.setVisibility(View.GONE);
        gameLayout.addView(shade, new RelativeLayout.LayoutParams(
                RelativeLayout.LayoutParams.MATCH_PARENT, RelativeLayout.LayoutParams.MATCH_PARENT));
        activity.getWindow().getDecorView().setOnApplyWindowInsetsListener((view, insets) -> {
            // Read the reserved navigation space before the window consumes it.
            historyBackSystemRight = historyBackRightInset(insets);
            positionHistoryBack();
            return view.onApplyWindowInsets(insets);
        });
        gameLayout.setOnApplyWindowInsetsListener((view, insets) -> {
            applyInsets(insets);
            return insets;
        });
        gameLayout.addOnLayoutChangeListener((view, left, top, right, bottom,
                                            oldLeft, oldTop, oldRight, oldBottom) -> positionPanels());
        gameSurface.addOnLayoutChangeListener((view, left, top, right, bottom,
                                             oldLeft, oldTop, oldRight, oldBottom) -> positionHistoryBack());
        gameLayout.requestApplyInsets();
    }

    boolean isOpen() {
        return shade.getVisibility() == View.VISIBLE;
    }

    void open(boolean showHistory) {
        historyVisible = showHistory;
        request++;
        shade.removeAllViews();
        historyBack = null;
        if (lastInsets != null) applyInsets(lastInsets);
        shade.setBackgroundColor(showHistory ? Color.TRANSPARENT : OPTIONS_SCRIM);
        shade.setVisibility(View.VISIBLE);
        historyScroll = null;
        historyPages = null;

        LinearLayout panel = new LinearLayout(activity);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setClickable(true);
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(panelWidth(),
                showHistory ? FrameLayout.LayoutParams.MATCH_PARENT : FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        params.topMargin = dp(6);
        params.bottomMargin = dp(PANEL_BOTTOM_DP);
        shade.addView(panel, params);
        alignPanel(panel);

        if (showHistory) addHistory(panel);
        else addActions(panel);
        panel.setAlpha(0f);
        panel.setTranslationY(dp(showHistory ? 8 : -10));
        panel.animate().translationY(0).alpha(1f).setDuration(170).start();
        shade.sendAccessibilityEvent(AccessibilityEvent.TYPE_WINDOW_STATE_CHANGED);

        if (!activity.sendPanelAction(showHistory ? OPEN_HISTORY : OPEN_OPTIONS, request) && showHistory) {
            renderHistory(new String[0]);
        }
    }

    private int panelWidth() {
        int available = gameLayout.getWidth() - safeLeft - safeRight - dp(16);
        if (available <= 0 || gameLayout.getHeight() <= 0) return FrameLayout.LayoutParams.MATCH_PARENT;
        int canvasWidth = Math.round(gameLayout.getHeight() * GAME_ASPECT);
        return Math.min(available, Math.max(dp(430), canvasWidth));
    }

    private void alignPanel(View panel) {
        int width = panelWidth();
        if (panel.getLayoutParams().width != width) {
            panel.getLayoutParams().width = width;
            panel.requestLayout();
        }
        if (width <= 0) {
            panel.setTranslationX(0);
            return;
        }

        // The CG is centered in the game window. Keep this center if the
        // system leaves enough room on both sides of an asymmetric inset.
        int[] origin = new int[2];
        gameLayout.getLocationInWindow(origin);
        View decor = activity.getWindow().getDecorView();
        float windowCenter = decor.getWidth() * .5f - origin[0];
        float safeCenter = (gameLayout.getWidth() + safeLeft - safeRight) * .5f;
        float space = (gameLayout.getWidth() - safeLeft - safeRight - width) * .5f;
        panel.setTranslationX(Math.max(-space, Math.min(space, windowCenter - safeCenter)));
    }

    void goBack() {
        if (optionsPage == OptionsPage.VOLUME) showPlaybackSettings();
        else if (optionsPage == OptionsPage.PLAYBACK) showOperations();
        else dismiss();
    }

    private void dismiss() {
        closeView();
        activity.sendPanelAction(CLOSE, request);
    }

    void onEngineUpdate(int ticket, int state, int notice, String[] pages) {
        if (notice != 0) {
            String message;
            switch (notice) {
                case 1: message = "进度已快存"; break;
                case 2: message = "快存失败，原快存未替换"; break;
                case 5: message = "存档异常，已读取上一次的备份"; break;
                case 6: message = "存档和备份均无法读取，已保留当前进度"; break;
                case 7: message = "存档失败，原存档未替换"; break;
                case 3: message = "快速存档无法读取"; break;
                default: message = "当前画面暂时无法执行此操作"; break;
            }
            Toast.makeText(activity, message, Toast.LENGTH_SHORT).show();
            return;
        }
        if (ticket != request || !isOpen()) return;
        if (historyVisible) {
            renderHistory(pages == null ? new String[0] : pages);
            return;
        }

        boolean story = (state & STORY_MENU) != 0;
        boolean play = (state & PLAYBACK) != 0;
        boolean autoOn = (state & AUTO_ON) != 0;
        boolean skipOn = (state & SKIP_ON) != 0;
        updatePlaybackAction(AUTO, play || autoOn, autoOn ? "暂停自动" : "自动播放",
                autoOn ? Kind.PAUSE : Kind.PLAY);
        updatePlaybackAction(SKIP, play || skipOn, skipOn ? "停止快进" : "快进",
                skipOn ? Kind.STOP : Kind.SKIP);
        actions[SAVE].setEnabled(story);
        actions[LOAD].setEnabled(story);
        actions[HIDE].setEnabled(story);
        actions[ORIGINAL_MENU].setEnabled(story);
        actions[QUICK_SAVE].setEnabled(story && (state & CAN_QUICK_SAVE) != 0);
        actions[QUICK_LOAD].setEnabled(story && (state & HAS_QUICK_SAVE) != 0);
    }

    private void updatePlaybackAction(int action, boolean enabled, String label, Kind kind) {
        Button button = actions[action];
        button.setText(label);
        button.setCompoundDrawablesWithIntrinsicBounds(null, new PanelControlIcon(kind, dp(24)), null, null);
        button.setEnabled(enabled);
    }

    private void closeView() {
        if (!isOpen()) return;
        shade.setVisibility(View.GONE);
        shade.removeAllViews();
        historyScroll = null;
        historyPages = null;
        historyBack = null;
        optionsPanel = null;
        operationsPage = null;
        optionsPage = null;
        java.util.Arrays.fill(actions, null);
    }

    private void runAction(int action) {
        closeView();
        if (!activity.sendPanelAction(action, request)) {
            Toast.makeText(activity, "游戏正在启动", Toast.LENGTH_SHORT).show();
        }
    }

    private void addActions(LinearLayout panel) {
        optionsPanel = panel;
        GradientDrawable background = gradient(GradientDrawable.Orientation.TOP_BOTTOM, dp(5),
                0xf1091426, 0xee0b182a, 0xec070f1d);
        background.setStroke(dp(1), 0x8a667b95);
        panel.setBackground(background);
        panel.setPadding(dp(14), dp(10), dp(14), dp(8));
        LinearLayout stack = new LinearLayout(activity);
        stack.setOrientation(LinearLayout.VERTICAL);
        stack.addView(row(action(AUTO, "自动播放", Kind.PLAY, true),
                action(SKIP, "快进", Kind.SKIP, true),
                action(HIDE, "隐藏文字", Kind.HIDE, false),
                menuButton("设置", Kind.SETTINGS, false, this::showPlaybackSettings),
                menuButton("返回游戏", Kind.BACK, false, this::dismiss)));
        stack.addView(row(action(QUICK_SAVE, "快速存档", Kind.QUICK_SAVE, false),
                action(QUICK_LOAD, "快速读档", Kind.QUICK_LOAD, false),
                action(SAVE, "存档", Kind.SAVE, false),
                action(LOAD, "读档", Kind.LOAD, false),
                action(ORIGINAL_MENU, "原版菜单", Kind.MENU, false)));
        operationsPage = menuScroll(stack);
        showOperations();
    }

    private void showOperations() {
        showOptionsPage(OptionsPage.OPERATIONS, "游戏操作", operationsPage);
    }

    private void showPlaybackSettings() {
        LinearLayout content = submenu("播放设置", "返回操作", this::showOperations);
        content.addView(row(playbackButton("切换一次一页", Kind.PAGE, KeyEvent.KEYCODE_O),
                menuButton("游戏音量", Kind.VOLUME, false, this::showVolumeSettings),
                hdPicturesButton()));
        content.addView(row(playbackButton("慢速文字", Kind.PLAY, KeyEvent.KEYCODE_1),
                playbackButton("中速文字", Kind.SKIP, KeyEvent.KEYCODE_2),
                playbackButton("快速文字", Kind.FAST, KeyEvent.KEYCODE_3)));
        showOptionsPage(OptionsPage.PLAYBACK, "播放设置", menuScroll(content));
    }

    private Button hdPicturesButton() {
        boolean enabled = activity.hdPicturesEnabled();
        String label = enabled ? "高清模式　已开启" : "高清模式　已关闭";
        return menuButton(label, Kind.SETTINGS, enabled, () -> {
            if (activity.changeHdPictures(!activity.hdPicturesEnabled())) showPlaybackSettings();
            else Toast.makeText(activity, "暂时无法切换高清模式", Toast.LENGTH_SHORT).show();
        });
    }

    private Button playbackButton(String title, Kind kind, int key) {
        return menuButton(title, kind, false, () -> {
            showOperations();
            activity.sendKey(key);
        });
    }

    private void showVolumeSettings() {
        LinearLayout content = submenu("游戏音量", "取消", this::showPlaybackSettings);
        LinearLayout volumeRow = new LinearLayout(activity);
        volumeRow.setGravity(Gravity.CENTER_VERTICAL);
        volumeRow.setPadding(dp(3), dp(5), dp(3), dp(5));
        SeekBar volume = new SeekBar(activity);
        volume.setContentDescription("游戏音量");
        volume.setMax(ONScripter.MAX_VOLUME);
        volume.setProgress(activity.savedVolume());
        volume.setProgressTintList(ColorStateList.valueOf(0xff82c9ed));
        volume.setProgressBackgroundTintList(ColorStateList.valueOf(0xff36516c));
        volume.setThumbTintList(ColorStateList.valueOf(INK));
        volumeRow.addView(volume, new LinearLayout.LayoutParams(0, dp(48), 1f));

        TextView percent = optionsTitle(volume.getProgress() + "%");
        percent.setGravity(Gravity.CENTER);
        volumeRow.addView(percent, new LinearLayout.LayoutParams(dp(64), dp(48)));
        volume.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override
            public void onProgressChanged(SeekBar view, int progress, boolean fromUser) {
                percent.setText(progress + "%");
            }

            @Override public void onStartTrackingTouch(SeekBar view) {}
            @Override public void onStopTrackingTouch(SeekBar view) {}
        });
        content.addView(volumeRow);

        LinearLayout buttons = new LinearLayout(activity);
        buttons.setGravity(Gravity.END);
        buttons.setPadding(0, dp(4), 0, dp(5));
        buttons.addView(compactMenuButton("静音", false, () -> setVolumeAndGoBack(0)),
                new LinearLayout.LayoutParams(dp(92), dp(48)));
        LinearLayout.LayoutParams ok = new LinearLayout.LayoutParams(dp(92), dp(48));
        ok.setMarginStart(dp(9));
        buttons.addView(compactMenuButton("确定", true, () -> setVolumeAndGoBack(volume.getProgress())), ok);
        content.addView(buttons);
        showOptionsPage(OptionsPage.VOLUME, "游戏音量", menuScroll(content));
    }

    private void setVolumeAndGoBack(int level) {
        activity.changeVolume(level);
        showPlaybackSettings();
    }

    private LinearLayout submenu(String title, String backLabel, Runnable goBack) {
        LinearLayout content = new LinearLayout(activity);
        content.setOrientation(LinearLayout.VERTICAL);
        LinearLayout header = new LinearLayout(activity);
        header.setGravity(Gravity.CENTER_VERTICAL);
        header.setPadding(dp(3), dp(4), 0, dp(4));
        header.addView(optionsTitle(title), new LinearLayout.LayoutParams(0, dp(48), 1f));
        Button back = compactMenuButton(backLabel, false, goBack);
        back.setCompoundDrawablesWithIntrinsicBounds(
                new PanelControlIcon(Kind.BACK, dp(16)), null, null, null);
        back.setCompoundDrawablePadding(dp(6));
        header.addView(back, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, dp(48)));
        content.addView(header);
        return content;
    }

    private TextView optionsTitle(String text) {
        TextView title = new TextView(activity);
        title.setText(text);
        title.setGravity(Gravity.CENTER_VERTICAL | Gravity.START);
        title.setTextColor(INK);
        title.setTypeface(LABEL_FACE);
        title.setTextSize(16);
        title.setLetterSpacing(.045f);
        title.setShadowLayer(dp(1), 0, dp(1), 0xff02060e);
        return title;
    }

    private Button compactMenuButton(String label, boolean emphasized, Runnable action) {
        Button button = baseButton(label, action);
        button.setBackground(buttonPlate(emphasized));
        button.setTextSize(13);
        button.setTextColor(MENU_TEXT);
        button.setGravity(Gravity.CENTER);
        button.setPadding(dp(12), 0, dp(12), 0);
        return button;
    }

    private ScrollView menuScroll(LinearLayout content) {
        ScrollView scroll = new ScrollView(activity);
        scroll.setVerticalScrollBarEnabled(false);
        scroll.addView(content);
        return scroll;
    }

    private void showOptionsPage(OptionsPage page, String description, ScrollView content) {
        optionsPage = page;
        optionsPanel.setContentDescription(description);
        optionsPanel.removeAllViews();
        rule(optionsPanel, 0xb39fd3ed, dp(3), dp(3));
        optionsPanel.addView(content, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        optionsPanel.sendAccessibilityEvent(AccessibilityEvent.TYPE_WINDOW_STATE_CHANGED);
    }

    private LinearLayout row(Button... buttons) {
        LinearLayout row = new LinearLayout(activity);
        row.setPadding(0, dp(4), 0, dp(5));
        for (int i = 0; i < buttons.length; i++) {
            LinearLayout.LayoutParams item = new LinearLayout.LayoutParams(0, dp(64), 1f);
            if (i > 0) item.setMarginStart(dp(9));
            row.addView(buttons[i], item);
        }
        return row;
    }

    private Button action(int action, String label, Kind kind, boolean emphasized) {
        Button button = menuButton(label, kind, emphasized, () -> runAction(action));
        button.setEnabled(false);
        actions[action] = button;
        return button;
    }

    private Button menuButton(String label, Kind kind, boolean emphasized, Runnable click) {
        Button button = baseButton(label, click);
        button.setTextSize(13);
        button.setTextColor(MENU_TEXT);
        button.setGravity(Gravity.CENTER_HORIZONTAL | Gravity.BOTTOM);
        button.setCompoundDrawablesWithIntrinsicBounds(null, new PanelControlIcon(kind, dp(24)), null, null);
        LayerDrawable frame = new LayerDrawable(new Drawable[] {buttonPlate(emphasized)});
        frame.setLayerInset(0, 0, 0, 0, dp(19));
        button.setBackground(frame);
        button.setPadding(dp(3), dp(10), dp(3), dp(1));
        return button;
    }

    private Drawable buttonPlate(boolean emphasized) {
        StateListDrawable colors = new StateListDrawable();
        colors.addState(new int[] {-android.R.attr.state_enabled}, plate(emphasized, false));
        colors.addState(new int[0], plate(emphasized, true));
        GradientDrawable mask = gradient(GradientDrawable.Orientation.TOP_BOTTOM, dp(3), Color.WHITE, Color.WHITE);
        return new RippleDrawable(ColorStateList.valueOf(0x5497dffc), colors, mask);
    }

    private Drawable plate(boolean emphasized, boolean enabled) {
        int[] series;
        if (!enabled) {
            series = new int[] {0xff121a27, 0xff293747, 0xff121a27};
        } else if (emphasized) {
            series = new int[] {0xff081221, 0xff153855, 0xff215779, 0xff153855, 0xff081221};
        } else {
            series = new int[] {0xff081221, 0xff112b45, 0xff183c59, 0xff112b45, 0xff081221};
        }
        GradientDrawable face = gradient(GradientDrawable.Orientation.LEFT_RIGHT, dp(3), series);
        face.setStroke(dp(1), enabled ? 0xff607d98 : 0xff3d4a59);
        GradientDrawable sheen = gradient(GradientDrawable.Orientation.TOP_BOTTOM, dp(2),
                enabled ? 0x349fcae8 : 0x1b99aabc, 0x00091323, 0x26010811);
        LayerDrawable finish = new LayerDrawable(new Drawable[] {face, sheen});
        finish.setLayerInset(1, dp(1), dp(1), dp(1), dp(1));
        return finish;
    }

    private void addHistory(LinearLayout panel) {
        panel.setPadding(dp(29), 0, dp(23), 0);
        TextView title = new TextView(activity);
        title.setText("文字历史");
        title.setGravity(Gravity.CENTER_VERTICAL);
        title.setTextColor(INK);
        title.setTypeface(LABEL_FACE);
        title.setTextSize(17);
        title.setLetterSpacing(.10f);
        title.setShadowLayer(dp(2), 0, dp(1), 0xff02060e);
        panel.addView(title, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(32)));
        rule(panel, 0xa6c0e5f4, 0, dp(4));

        historyScroll = new HistoryScrollView(activity);
        historyScroll.setVerticalFadingEdgeEnabled(true);
        historyScroll.setFadingEdgeLength(dp(12));
        historyScroll.setContentDescription("文字历史，可上下滚动");
        historyPages = new LinearLayout(activity);
        historyPages.setOrientation(LinearLayout.VERTICAL);
        historyPages.setPadding(0, 0, dp(16), dp(6));
        historyPages.addView(historyText("正在读取文字…", true));
        historyScroll.addView(historyPages);
        LinearLayout.LayoutParams scrollParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f);
        scrollParams.bottomMargin = dp(HISTORY_BACK_SIZE_DP) + dp(5);
        panel.addView(historyScroll, scrollParams);
        addHistoryBack();
    }

    private void addHistoryBack() {
        Button back = baseButton(HISTORY_BACK_LABEL, this::dismiss);
        back.setContentDescription(HISTORY_BACK_LABEL);
        back.setBackground(buttonPlate(false));
        back.setTextColor(INK);
        back.setTextSize(14);
        back.setGravity(Gravity.CENTER);
        back.setCompoundDrawablesWithIntrinsicBounds(
                new PanelControlIcon(Kind.BACK, dp(HISTORY_BACK_ICON_DP)), null, null, null);
        back.setCompoundDrawablePadding(dp(9));
        back.setPadding(dp(14), 0, dp(14), 0);

        int height = dp(HISTORY_BACK_SIZE_DP);
        back.measure(View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED),
                View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY));
        historyBackFullWidth = back.getMeasuredWidth();
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(
                historyBackFullWidth, height, Gravity.RIGHT | Gravity.BOTTOM);
        params.bottomMargin = dp(PANEL_BOTTOM_DP);
        back.setVisibility(View.GONE);
        historyBack = back;
        shade.addView(back, params);
        positionHistoryBack();
    }

    private void positionHistoryBack() {
        if (historyBack == null) return;

        int surfaceWidth = gameSurface.getWidth();
        int surfaceHeight = gameSurface.getHeight();
        int[] location = new int[2];
        gameSurface.getLocationInWindow(location);
        int surfaceLeft = location[0];
        gameLayout.getLocationInWindow(location);
        // Match the engine's centered viewport, including its rounding.
        int cgWidth = Math.min(surfaceWidth, (int) Math.ceil(surfaceHeight * GAME_ASPECT));
        int cgRight = surfaceLeft - location[0] + (surfaceWidth + cgWidth) / 2;
        int gap = dp(6);
        int rightInset = Math.max(safeRight, historyBackSystemRight);
        int available = gameLayout.getWidth() - rightInset - Math.max(safeLeft, cgRight) - 2 * gap;
        int compactWidth = dp(HISTORY_BACK_SIZE_DP);
        if (surfaceWidth <= 0 || surfaceHeight <= 0 || available < compactWidth) {
            historyBack.setVisibility(View.GONE);
            return;
        }

        boolean compact = available < historyBackFullWidth;
        String label = compact ? "" : HISTORY_BACK_LABEL;
        if (!label.contentEquals(historyBack.getText())) {
            int padding = compact ? (compactWidth - dp(HISTORY_BACK_ICON_DP)) / 2 : dp(14);
            historyBack.setText(label);
            historyBack.setCompoundDrawablePadding(compact ? 0 : dp(9));
            historyBack.setPadding(padding, 0, padding, 0);
        }

        int width = compact ? compactWidth : historyBackFullWidth;
        int rightMargin = rightInset - safeRight + gap + (available - width) / 2;
        FrameLayout.LayoutParams params = (FrameLayout.LayoutParams) historyBack.getLayoutParams();
        if (params.width != width || params.rightMargin != rightMargin) {
            params.width = width;
            params.rightMargin = rightMargin;
            historyBack.setLayoutParams(params);
        }
        historyBack.setVisibility(View.VISIBLE);
    }

    private static int historyBackRightInset(WindowInsets insets) {
        if (Build.VERSION.SDK_INT >= 30) {
            return insets.getInsetsIgnoringVisibility(
                    WindowInsets.Type.navigationBars() | WindowInsets.Type.displayCutout()).right;
        }
        int right = insets.getStableInsetRight();
        if (Build.VERSION.SDK_INT >= 28) {
            DisplayCutout cutout = insets.getDisplayCutout();
            if (cutout != null) right = Math.max(right, cutout.getSafeInsetRight());
        }
        return right;
    }

    private void renderHistory(String[] pages) {
        historyPages.removeAllViews();
        for (String page : pages) {
            String formatted = HistoryText.formatPage(page);
            if (formatted.isEmpty()) continue;
            if (historyPages.getChildCount() > 0) rule(historyPages, 0x80c1d8e8, 0, 0);
            historyPages.addView(historyText(formatted, false));
        }
        if (historyPages.getChildCount() == 0) {
            historyPages.addView(historyText("当前没有文字记录", true));
        }
        historyScroll.showLatest();
    }

    private TextView historyText(String text, boolean status) {
        TextView page = status ? new TextView(activity) : new HistoryTextView(activity);
        page.setText(text);
        page.setTextSize(status ? 15 : 18);
        page.setTextAlignment(View.TEXT_ALIGNMENT_VIEW_START);
        page.setTextColor(status ? SECONDARY : INK);
        page.setTypeface(status ? LABEL_FACE : historyTypeface());
        page.setIncludeFontPadding(false);
        page.setLetterSpacing(.024f);
        page.setLineSpacing(dp(5), 1.0f);
        page.setShadowLayer(dp(1), 0, dp(1), 0xbd02060e);
        page.setPadding(0, dp(7), 0, dp(9));
        return page;
    }

    private Typeface historyTypeface() {
        if (historyTypeface == null) {
            try {
                historyTypeface = Typeface.createFromAsset(activity.getAssets(), "game/default.ttf");
            } catch (RuntimeException unavailable) {
                historyTypeface = Typeface.SERIF;
            }
        }
        return historyTypeface;
    }

    private void applyInsets(WindowInsets insets) {
        lastInsets = insets;
        safeLeft = insets.getSystemWindowInsetLeft();
        safeRight = insets.getSystemWindowInsetRight();
        int top = insets.getSystemWindowInsetTop();
        int bottom = insets.getSystemWindowInsetBottom();
        if (historyVisible) {
            // The history header and footer stay in place when transient bars appear.
            if (Build.VERSION.SDK_INT >= 30) {
                Insets bars = insets.getInsetsIgnoringVisibility(WindowInsets.Type.systemBars());
                safeLeft = bars.left;
                safeRight = bars.right;
                top = bars.top;
                bottom = bars.bottom;
            } else {
                safeLeft = insets.getStableInsetLeft();
                safeRight = insets.getStableInsetRight();
                top = insets.getStableInsetTop();
                bottom = insets.getStableInsetBottom();
            }
        }
        if (Build.VERSION.SDK_INT >= 28) {
            DisplayCutout cutout = insets.getDisplayCutout();
            if (cutout != null) {
                safeLeft = Math.max(safeLeft, cutout.getSafeInsetLeft());
                safeRight = Math.max(safeRight, cutout.getSafeInsetRight());
                top = Math.max(top, cutout.getSafeInsetTop());
                bottom = Math.max(bottom, cutout.getSafeInsetBottom());
            }
        }
        shade.setPadding(safeLeft, top, safeRight, bottom);
        positionPanels();
    }

    private void positionPanels() {
        if (shade.getChildCount() > 0) alignPanel(shade.getChildAt(0));
        positionHistoryBack();
    }

    private Button baseButton(String text, Runnable action) {
        Button button = new Button(activity);
        button.setText(text);
        button.setTypeface(LABEL_FACE);
        button.setLetterSpacing(.045f);
        button.setAllCaps(false);
        button.setSingleLine(true);
        button.setIncludeFontPadding(false);
        button.setMinWidth(0);
        button.setMinimumWidth(0);
        button.setMinHeight(0);
        button.setMinimumHeight(0);
        button.setStateListAnimator(null);
        button.setBackgroundTintList(null);
        button.setShadowLayer(dp(1), 0, dp(1), 0xff02060e);
        button.setOnClickListener(view -> action.run());
        return button;
    }

    private void rule(LinearLayout group, int centerColor, int topMargin, int bottomMargin) {
        View line = new View(activity);
        int edgeColor = centerColor & 0x00ffffff;
        line.setBackground(gradient(GradientDrawable.Orientation.LEFT_RIGHT, 0,
                edgeColor, centerColor, edgeColor));
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, dp(1));
        params.topMargin = topMargin;
        params.bottomMargin = bottomMargin;
        group.addView(line, params);
    }

    private static final class HistoryScrollView extends ScrollView {
        private boolean showLatestAfterLayout;

        HistoryScrollView(ONScripter activity) {
            super(activity, null, 0, R.style.HistoryScroll);
        }

        void showLatest() {
            showLatestAfterLayout = true;
            requestLayout();
        }

        @Override
        protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
            super.onLayout(changed, left, top, right, bottom);
            if (showLatestAfterLayout) {
                showLatestAfterLayout = false;
                View content = getChildAt(0);
                if (content != null) scrollTo(0, content.getBottom());
            }
        }
    }

    private static final class HistoryTextView extends TextView {
        private final TextPaint originalPaint = new TextPaint();
        private final float outlineWidth;

        HistoryTextView(ONScripter activity) {
            super(activity);
            outlineWidth = 1.45f * getResources().getDisplayMetrics().density;
            setGravity(Gravity.TOP | Gravity.START);
        }

        @Override
        protected void onDraw(Canvas canvas) {
            Layout layout = getLayout();
            if (layout != null) {
                TextPaint paint = layout.getPaint();
                originalPaint.set(paint);
                paint.clearShadowLayer();
                paint.setColor(0xd4061523);
                paint.setStyle(Paint.Style.STROKE);
                paint.setStrokeWidth(outlineWidth);
                paint.setStrokeJoin(Paint.Join.ROUND);
                int saved = canvas.save();
                canvas.translate(getTotalPaddingLeft(), getTotalPaddingTop());
                layout.draw(canvas);
                canvas.restoreToCount(saved);
                paint.set(originalPaint);
            }
            super.onDraw(canvas);
        }
    }

    private static GradientDrawable gradient(GradientDrawable.Orientation direction, int radius, int... colors) {
        GradientDrawable result = new GradientDrawable(direction, colors);
        result.setCornerRadius(radius);
        return result;
    }

    private int dp(float value) {
        return Math.round(value * activity.getResources().getDisplayMetrics().density);
    }
}
