package com.xerenge.burnout;

import android.os.Bundle;
import android.os.Process;
import android.os.SystemClock;
import android.system.Os;
import android.widget.Toast;
import android.app.AlertDialog;
import android.content.Intent;
import android.view.Gravity;
import android.widget.FrameLayout;

import java.io.File;

import org.libsdl.app.SDLActivity;

/**
 * The game: SDL's activity with the recompiled title in libmain_eu.so (libmain_us.so for the American disc), started
 * the way the desktop launcher starts it - from xerenge.conf (Settings), which
 * the installer writes beside game/ in the app's external files directory
 * (/sdcard/Android/data/com.xerenge.burnout/files, reachable over adb):
 *   game/        the extracted disc
 *   user/        saves
 *   xerenge.conf the settings
 *   burnout.log  the log (with .1 and .2 before it)
 * and copies the logs into a folder the player picked, if any (LogExport).
 */
public class BurnoutActivity extends SDLActivity {
    private Settings settings;
    private TouchControls pad;
    private PerformanceOverlay performance;
    private static final int PICK_DRIVER = 41;
    private static native void nativeRemapping(int flags);

    @Override
    protected void onCreate(Bundle state) {
        // Before SDL loads the libraries: the game reads the environment when
        // it starts, the renderer when it creates its Vulkan instance.
        settings = Settings.load(this);
        settings.applyEnvironment();
        applyDebugProperty();
        // The last run's logs into the player's folder, if one is picked: the
        // game appends, so a run that crashed or hung is in them (LogExport).
        LogExport.exportAsync(this);
        String driver = getSharedPreferences(InstallerActivity.PREFS, MODE_PRIVATE)
                .getString(InstallerActivity.PREF_DRIVER, null);
        try {
            if (driver != null && new File(driver).isFile()) {
                Os.setenv("XERENGE_VULKAN_DRIVER", driver, true);
                Os.setenv("XERENGE_NATIVE_LIB_DIR", getApplicationInfo().nativeLibraryDir, true);
            } else {
                Os.unsetenv("XERENGE_VULKAN_DRIVER");
            }
        } catch (Exception ignored) {
        }
        super.onCreate(state);
        // The on-screen pad, over SDL's surface, with a menu button at its top right
        // whose one entry is the layout editor (drag and resize every control; kept
        // in touch_layout.conf). From PredatorWoah's XerengePlus fork.
        // touch_controls = auto hides the pad while a gamepad is connected.
        if (mLayout != null) {
            pad = new TouchControls(this, settings.touchOpacity, settings.touchControls, this::showGameMenu);
            mLayout.addView(pad,
                    new android.view.ViewGroup.LayoutParams(android.view.ViewGroup.LayoutParams.MATCH_PARENT,
                            android.view.ViewGroup.LayoutParams.MATCH_PARENT));
            performance = new PerformanceOverlay(this);
            FrameLayout panel = new FrameLayout(this);
            panel.addView(performance, new FrameLayout.LayoutParams(
                    FrameLayout.LayoutParams.WRAP_CONTENT, FrameLayout.LayoutParams.WRAP_CONTENT,
                    Gravity.TOP | Gravity.LEFT));
            mLayout.addView(panel, new android.view.ViewGroup.LayoutParams(
                    android.view.ViewGroup.LayoutParams.MATCH_PARENT, android.view.ViewGroup.LayoutParams.MATCH_PARENT));
            performance.setEnabledCounter(settings.fpsCounter);
        }
        applyRemapping();
        // The device's own vibrator, for the game's rumble when the pad has
        // no motors (vibration in xerenge.conf).
        DeviceVibration.start(getApplicationContext());
    }

    private void applyRemapping() {
        if (pad != null) pad.setRemapping(settings.swapABXY, settings.swapLB_LT, settings.swapRB_RT);
        nativeRemapping((settings.swapABXY ? 1 : 0) | (settings.swapLB_LT ? 2 : 0) | (settings.swapRB_RT ? 4 : 0));
    }

    private void showGameMenu() {
        settings = Settings.load(this);
        String on = getString(R.string.menu_on), off = getString(R.string.menu_off);
        String[] items = {
            getString(R.string.menu_performance) + "：" + (settings.fpsCounter ? on : off),
            getString(R.string.menu_driver),
            getString(R.string.menu_swap_abxy) + "：" + (settings.swapABXY ? on : off),
            getString(R.string.menu_swap_left) + "：" + (settings.swapLB_LT ? on : off),
            getString(R.string.menu_swap_right) + "：" + (settings.swapRB_RT ? on : off),
            getString(R.string.edit_layout)
        };
        new AlertDialog.Builder(this).setTitle(R.string.menu_title).setItems(items, (dialog, which) -> {
            if (which == 1) { showDriverMenu(); return; }
            if (which == 5) { pad.beginEdit(); return; }
            Settings changed = Settings.load(this);
            if (which == 0) changed.fpsCounter = !changed.fpsCounter;
            if (which == 2) changed.swapABXY = !changed.swapABXY;
            if (which == 3) changed.swapLB_LT = !changed.swapLB_LT;
            if (which == 4) changed.swapRB_RT = !changed.swapRB_RT;
            if (!changed.save(this)) {
                Toast.makeText(this, R.string.menu_save_failed, Toast.LENGTH_LONG).show();
                return;
            }
            settings = changed;
            applyRemapping();
            performance.setEnabledCounter(settings.fpsCounter);
            showGameMenu();
        }).setNegativeButton(R.string.close, null).show();
    }

    private void showDriverMenu() {
        File driver = DriverPackages.selected(this);
        String current = driver == null ? getString(R.string.menu_system_driver) : driver.getName();
        new AlertDialog.Builder(this).setTitle(getString(R.string.menu_current_driver, current))
                .setItems(new String[] {getString(R.string.pick_driver), getString(R.string.use_system_driver)},
                        (dialog, which) -> {
                    if (which == 0) {
                        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                        intent.addCategory(Intent.CATEGORY_OPENABLE);
                        intent.setType("*/*");
                        startActivityForResult(intent, PICK_DRIVER);
                    } else {
                        if (DriverPackages.useSystem(this)) offerDriverRestart();
                        else Toast.makeText(this, R.string.menu_save_failed, Toast.LENGTH_LONG).show();
                    }
                }).setNegativeButton(R.string.close, null).show();
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != PICK_DRIVER || result != RESULT_OK || data == null || data.getData() == null) return;
        android.app.ProgressDialog progress = new android.app.ProgressDialog(this);
        progress.setMessage(getString(R.string.menu_importing_driver));
        progress.setCancelable(false);
        progress.show();
        new Thread(() -> {
            String failure = null;
            try { DriverPackages.install(this, data.getData()); }
            catch (Exception error) { failure = String.valueOf(error.getMessage()); }
            final String message = failure;
            runOnUiThread(() -> {
                if (isFinishing() || isDestroyed()) return;
                progress.dismiss();
                if (message != null) {
                    new AlertDialog.Builder(this).setMessage(getString(R.string.driver_failed, message))
                            .setPositiveButton(android.R.string.ok, null).show();
                } else offerDriverRestart();
            });
        }, "driver-import").start();
    }

    private void offerDriverRestart() {
        new AlertDialog.Builder(this).setTitle(R.string.menu_driver)
                .setMessage(R.string.menu_driver_restart_message)
                .setPositiveButton(R.string.menu_restart, (dialog, which) -> restartGame())
                .setNegativeButton(R.string.menu_later, null).show();
    }

    private void restartGame() {
        DeviceVibration.pause();
        startActivity(new Intent(this, RestartActivity.class).putExtra("previous_pid", Process.myPid()));
    }

    // The device does not go on vibrating once the game is left: Android
    // pauses the activity before it stops or destroys it.
    @Override
    protected void onPause() {
        if (performance != null) performance.setEnabledCounter(false);
        DeviceVibration.pause();
        super.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        DeviceVibration.resume();
        if (performance != null) performance.setEnabledCounter(settings.fpsCounter);
    }

    // Variables for trying things out from a computer, without writing into
    // the app's folder (a file pushed there over adb is the shell's, and the
    // app loses it): adb shell setprop debug.xerenge.env "NAME=value;NAME2=value".
    // debug.* properties are the shell's to set and anyone's to read.
    private static void applyDebugProperty() {
        String value = "";
        try {
            java.lang.Process p = Runtime.getRuntime().exec(new String[] {"getprop", "debug.xerenge.env"});
            try (java.io.BufferedReader in = new java.io.BufferedReader(new java.io.InputStreamReader(p.getInputStream()))) {
                String line = in.readLine();
                value = line == null ? "" : line.trim();
            }
        } catch (Exception ignored) {
        }
        for (String pair : value.split(";")) {
            int equals = pair.indexOf('=');
            if (equals > 0) {
                try {
                    Os.setenv(pair.substring(0, equals).trim(), pair.substring(equals + 1).trim(), true);
                    android.util.Log.i("xerenge", "debug.xerenge.env: " + pair.trim());
                } catch (Exception ignored) {
                }
            }
        }
    }

    // And this run's, whenever it leaves the screen: the moment a player goes
    // to report something, or swipes a hung game away.
    @Override
    protected void onStop() {
        super.onStop();
        LogExport.exportAsync(this);
    }

    // Always landscape, either way up: SDL would otherwise allow any
    // orientation for a resizable window, and the game started in portrait.
    @Override
    public void setOrientationBis(int w, int h, boolean resizable, String hint) {
        setRequestedOrientation(android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
    }

    // Back (the gesture or the button) leaves the game only when given twice:
    // the first press says so, a second within EXIT_WINDOW_MS closes it for
    // good - not to the background, where it would keep its memory and its
    // sound, but out of the recent apps with the process gone.
    private static final long EXIT_WINDOW_MS = 2000;
    private long lastBackPress;
    private Toast exitToast;

    @Override
    public void onBackPressed() {
        long now = SystemClock.uptimeMillis();
        if (lastBackPress != 0 && now - lastBackPress < EXIT_WINDOW_MS) {
            if (exitToast != null) {
                exitToast.cancel();
            }
            DeviceVibration.pause();
            finishAndRemoveTask();
            Process.killProcess(Process.myPid());
            return;
        }
        lastBackPress = now;
        if (exitToast != null) {
            exitToast.cancel();
        }
        exitToast = Toast.makeText(this, R.string.press_back_to_exit, Toast.LENGTH_SHORT);
        exitToast.show();
    }

    @Override
    protected String[] getLibraries() {
        // SDL itself is linked into librexruntime.so, which the game needs;
        // libc++_shared.so first, as both of them do. The American release
        // has a game of its own, libmain_us.so.
        return new String[] { "c++_shared", "rexruntime", Settings.gameLibrary(this) };
    }

    @Override
    protected String[] getArguments() {
        if (settings == null) {
            settings = Settings.load(this);
        }
        return settings.arguments(this).toArray(new String[0]);
    }
}
