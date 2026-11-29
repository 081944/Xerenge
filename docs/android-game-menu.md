# Android game menu

The Android launcher label is `火爆狂飙复仇`. The top-right three-dot menu
remains available with a connected physical controller and with touch controls
disabled. It provides:

- Performance display on/off, applied immediately and saved as `fps_counter`.
- Import a Turnip driver ZIP, or restore the system driver. The selection is
  saved for the next launch. The restart prompt reminds the player to save.
- A/B and X/Y swap (`swap_abxy`), independent LB/LT swap (`swap_lb_lt`), and
  independent RB/RT swap (`swap_rb_rt`). All apply immediately and persist.
- The existing touch layout editor. Touch labels reflect the active mapping.

Input remapping applies to SDL's physical and virtual controllers at state
read time, including keystrokes. Changing a mapping while holding a button
does not lose its eventual release. Swapped shoulders generate full trigger
pressure; swapped triggers become digital shoulders at the 30/255 threshold.
Disabling the swap restores the original analogue trigger values.

The performance panel samples the renderer every 500 ms:

- FPS counts completed swapchain presentations, including generated frames.
- CPU 游戏 is the title thread's CPU time between guest frames, including
  simulation and command generation, excluding pacing sleeps. It is per guest
  frame, while FPS can include additional generated presentations.
- CPU 渲染 is renderer-thread CPU time per presentation. It excludes sleeps
  for image acquisition, vsync and GPU fences, and does not represent guest
  simulation or total CPU use across all threads.
- GPU is the duration between the frame's GPU timestamps, read only after
  its existing fence is complete. Missing or stale samples display `--`.

The panel adds no new GPU waits. The desktop counter is unchanged. These
timing samples are supplied by the Plume renderer; another backend without
these counters displays `--` rather than substituting UI refresh frequency.

Driver imports use a fresh directory and validate an ARM64 ELF library before
changing preferences. Invalid packages preserve the previous selection and
loaded libraries. Restarting uses a separate foreground helper process so
the old game's Vulkan/SDL libraries are unloaded before the next launch.

Android input is generated from the SDK's SDL source by
`scripts/prepare-android-input.py` during CMake configuration. The SDK checkout
is unchanged; an incompatible source contract fails configuration explicitly.

`tests/android_remap_test.cpp` covers all 65,536 digital input states, all
eight option combinations, trigger boundaries, held inputs and restoration.
Compile it with the Android NDK, include `rexglue/src`, and run it through ADB.

The Windows APK script accepts `-ApplicationId` for a parallel test install;
the application label stays Chinese regardless of that identifier. Keep the
same signing keystore when updating an existing installation.

## Local validation (2026-11-11)

Built for ARM64 with NDK r29 / Clang 21 and installed as an update on AYN Thor
(Android 13), preserving its game data. Java/resources and native libraries
compiled; APK signature verification and the two existing Korean source tests
passed. The native remapping test ran successfully on the device.

The installed launcher label is Chinese. The performance panel displayed live
FPS, guest CPU, render CPU and GPU values in menus and a running event. All
three swap toggles saved their enabled values to the configuration. The driver
menu opened Android's document picker. Loading a real custom driver, restarting
through the new helper, and a complete race have not been verified here.
