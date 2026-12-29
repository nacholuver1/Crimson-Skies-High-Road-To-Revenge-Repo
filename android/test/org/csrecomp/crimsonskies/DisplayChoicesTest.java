package org.csrecomp.crimsonskies;

import java.util.Arrays;

/** PC test of the frame rate choices (android/test/run.sh). */
public final class DisplayChoicesTest {
    private static void check(boolean ok, String what) {
        if (!ok) throw new AssertionError(what);
    }

    public static void main(String[] args) {
        check(DisplayChoices.rates(new float[] {60f}).equals(Arrays.asList(30, 60)), "60 Hz screen");
        check(DisplayChoices.rates(new float[] {48f}).equals(Arrays.asList(30, 60)), "below 60 keeps 30 and 60");
        check(DisplayChoices.rates(new float[] {60f, 90f, 119.99f}).equals(Arrays.asList(30, 60, 90, 120)), "120 Hz");
        check(DisplayChoices.rates(new float[] {144f}).equals(Arrays.asList(30, 60, 90, 120, 144)), "144 Hz");
        check(DisplayChoices.next(Arrays.asList(30, 60, 120), 60) == 120, "next");
        check(DisplayChoices.next(Arrays.asList(30, 60, 120), 120) == 30, "wraps");
        check(DisplayChoices.next(Arrays.asList(30, 60), 144) == 60, "unknown");
        float[] hz = {120f, 60f, 90f, 119.99f};
        check(DisplayChoices.mode(hz, 60) == -1, "60 leaves the phone alone");
        check(DisplayChoices.mode(hz, 90) == 2, "90");
        check(DisplayChoices.mode(hz, 120) == 3, "slowest mode that shows 120");
        check(DisplayChoices.mode(hz, 144) == -1, "none fast enough");
        check(DisplayChoices.rates(new float[] {240f}).equals(Arrays.asList(30, 60, 90, 120, 144, 165, 240)), "240 Hz");
        System.out.println("DisplayChoicesTest passed");
    }
}
