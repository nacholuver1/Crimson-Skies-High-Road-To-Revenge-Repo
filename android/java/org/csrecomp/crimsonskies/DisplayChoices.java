package org.csrecomp.crimsonskies;

import java.util.ArrayList;
import java.util.List;

/** Which frame rates the start screen offers, and which screen mode a chosen one needs. */
final class DisplayChoices {
    private DisplayChoices() {}

    static final int DEFAULT_FPS = 60;
    private static final int[] RATES = {30, 60, 90, 120, 144, 165, 240};

    /** 30 and 60 always; above that only what the screen can show (a screen says 119.99 for 120). */
    static List<Integer> rates(float[] refresh) {
        float most = 60;
        for (float r : refresh) most = Math.max(most, r);
        List<Integer> out = new ArrayList<>();
        for (int rate : RATES) if (rate <= 60 || rate <= most + 1) out.add(rate);
        return out;
    }

    /** The rate after this one, back to the first after the last; an unknown one gives the default. */
    static int next(List<Integer> rates, int fps) {
        int i = rates.indexOf(fps);
        return i < 0 ? DEFAULT_FPS : rates.get((i + 1) % rates.size());
    }

    /**
     * The index of the slowest refresh that shows fps in full, or -1: at 60 and below the phone is left to choose,
     * as before.
     */
    static int mode(float[] refresh, int fps) {
        if (fps <= 60) return -1;
        int best = -1;
        for (int i = 0; i < refresh.length; i++)
            if (refresh[i] >= fps - 1 && (best < 0 || refresh[i] < refresh[best])) best = i;
        return best;
    }
}
