package com.xerenge.burnout;

import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Handler;
import android.os.Looper;
import android.widget.TextView;
import java.util.Locale;

/** A UI timer only reads native counters; it never counts UI refreshes as FPS. */
final class PerformanceOverlay extends TextView {
    private static native double[] nativeStats();
    private final Handler handler = new Handler(Looper.getMainLooper());
    private boolean enabled, attached;
    private double lastSample;
    private long changedAt;
    private final Runnable refresh = new Runnable() {
        @Override public void run() {
            if (!enabled || !attached) return;
            double[] stats = nativeStats();
            long now = android.os.SystemClock.uptimeMillis();
            if (stats != null && stats.length == 5) {
                if (lastSample != stats[3]) {
                    lastSample = stats[3];
                    changedAt = now;
                }
                if (stats[3] == 0 || now - changedAt > 2000) {
                    setText("FPS --\nCPU 游戏 -- ms\nCPU 渲染 -- ms\nGPU -- ms");
                } else {
                    setText(String.format(Locale.US, "FPS %.1f\nCPU 游戏 %s ms\nCPU 渲染 %s ms\nGPU %s ms",
                            stats[0], milliseconds(stats[4]), milliseconds(stats[1]), milliseconds(stats[2])));
                }
            }
            handler.postDelayed(this, 500);
        }
    };

    PerformanceOverlay(Context context) {
        super(context);
        setTextColor(Color.WHITE);
        setTextSize(14);
        setTypeface(Typeface.MONOSPACE);
        setBackgroundColor(0xB0000000);
        int padding = (int) (8 * getResources().getDisplayMetrics().density);
        setPadding(padding, padding / 2, padding, padding / 2);
        setClickable(false);
        setFocusable(false);
    }

    private static String milliseconds(double value) {
        return value < 0 ? "--" : String.format(Locale.US, "%.2f", value);
    }

    void setEnabledCounter(boolean value) {
        enabled = value;
        setVisibility(value ? VISIBLE : GONE);
        handler.removeCallbacks(refresh);
        if (value && attached) handler.post(refresh);
    }

    @Override protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        attached = true;
        if (enabled) handler.post(refresh);
    }

    @Override protected void onDetachedFromWindow() {
        attached = false;
        handler.removeCallbacks(refresh);
        super.onDetachedFromWindow();
    }
}
