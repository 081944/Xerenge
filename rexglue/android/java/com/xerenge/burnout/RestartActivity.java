package com.xerenge.burnout;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;

/** A separate, foreground process restarts the game so Vulkan and SDL unload
 * fully. No alarm permission or background activity launch is required. */
public final class RestartActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        int previous = getIntent().getIntExtra("previous_pid", -1);
        if (previous > 0 && previous != Process.myPid()) Process.killProcess(previous);
        new Handler(Looper.getMainLooper()).postDelayed(() -> {
            Intent launch = new Intent(this, InstallerActivity.class);
            launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
            startActivity(launch);
            finish();
            Process.killProcess(Process.myPid());
        }, 500);
    }
}
