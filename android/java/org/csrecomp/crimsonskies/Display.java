package org.csrecomp.crimsonskies;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.WindowManager;
import java.util.ArrayList;
import java.util.List;

/** The start screen's picture shape and frame rate. The game reads them when it starts (--option). */
final class Display {
    private Display() {}

    private static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences("display", Context.MODE_PRIVATE);
    }

    static boolean original43(Context c) {
        return prefs(c).getBoolean("original_aspect", false);
    }

    static void setOriginal43(Context c, boolean on) {
        prefs(c).edit().putBoolean("original_aspect", on).apply();
    }

    /** The saved rate, or the default while this screen cannot show it (the saved one is kept). */
    static int fps(Activity a) {
        return fps(a, rates(a));
    }

    private static int fps(Context c, List<Integer> rates) {
        int saved = prefs(c).getInt("game_fps", DisplayChoices.DEFAULT_FPS);
        return rates.contains(saved) ? saved : DisplayChoices.DEFAULT_FPS;
    }

    static void setFps(Context c, int fps) {
        prefs(c).edit().putInt("game_fps", fps).apply();
    }

    static void addArguments(Activity a, List<String> args) {
        args.add("--option");
        args.add("original_aspect=" + (original43(a) ? "1" : "0"));
        args.add("--option");
        args.add("game_fps=" + fps(a));
    }

    /** The screen's modes at the size in use: the only ones asked for, so the only ones offered. */
    @SuppressWarnings("deprecation")  // Context.getDisplay needs an Activity on API 30 too, this works on all
    private static List<android.view.Display.Mode> modes(Activity a) {
        android.view.Display screen = a.getWindowManager().getDefaultDisplay();
        android.view.Display.Mode now = screen.getMode();
        List<android.view.Display.Mode> out = new ArrayList<>();
        for (android.view.Display.Mode m : screen.getSupportedModes())
            if (m.getPhysicalWidth() == now.getPhysicalWidth() && m.getPhysicalHeight() == now.getPhysicalHeight())
                out.add(m);
        return out;
    }

    private static float[] refresh(List<android.view.Display.Mode> modes) {
        float[] out = new float[modes.size()];
        for (int i = 0; i < out.length; i++) out[i] = modes.get(i).getRefreshRate();
        return out;
    }

    static List<Integer> rates(Activity a) {
        return DisplayChoices.rates(refresh(modes(a)));
    }

    /**
     * Android 15 and later may hold a game at 60 unless its surface says how fast it draws. Said for faster rates only,
     * and again for every new surface.
     */
    static void hintFrameRate(Activity a, SurfaceHolder holder) {
        holder.addCallback(new SurfaceHolder.Callback() {
            @Override
            public void surfaceCreated(SurfaceHolder h) {}

            @Override
            public void surfaceChanged(SurfaceHolder h, int format, int width, int height) {
                int fps = fps(a);
                if (fps > 60 && h.getSurface().isValid())
                    h.getSurface().setFrameRate(fps, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
            }

            @Override
            public void surfaceDestroyed(SurfaceHolder h) {}
        });
    }

    /** A screen left at 60 would hold a faster game back: ask for one of its faster modes. */
    static void requestRefresh(Activity a) {
        List<android.view.Display.Mode> modes = modes(a);
        int pick = DisplayChoices.mode(refresh(modes), fps(a, DisplayChoices.rates(refresh(modes))));
        if (pick < 0) return;
        WindowManager.LayoutParams p = a.getWindow().getAttributes();
        p.preferredDisplayModeId = modes.get(pick).getModeId();
        a.getWindow().setAttributes(p);
    }
}
