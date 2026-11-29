package com.xerenge.burnout;

import android.content.Context;
import android.net.Uri;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.UUID;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import org.json.JSONObject;

/** Shared by first-time setup and the in-game menu. A failed import leaves the
 * currently selected driver and its loaded libraries intact. */
final class DriverPackages {
    static File selected(Context context) {
        String path = context.getSharedPreferences(InstallerActivity.PREFS, Context.MODE_PRIVATE)
                .getString(InstallerActivity.PREF_DRIVER, null);
        File file = path == null ? null : new File(path);
        return file != null && file.isFile() ? file : null;
    }

    static boolean useSystem(Context context) {
        return context.getSharedPreferences(InstallerActivity.PREFS, Context.MODE_PRIVATE).edit()
                .remove(InstallerActivity.PREF_DRIVER).commit();
    }

    static File install(Context context, Uri uri) throws Exception {
        File directory = new File(context.getFilesDir(), "driver-" + UUID.randomUUID());
        if (!directory.mkdirs()) throw new IOException("Cannot create driver directory");
        boolean installed = false;
        try {
            String library = null;
            try (InputStream in = context.getContentResolver().openInputStream(uri);
                 ZipInputStream zip = new ZipInputStream(in)) {
                ZipEntry entry;
                byte[] buffer = new byte[65536];
                long extracted = 0;
                while ((entry = zip.getNextEntry()) != null) {
                    String name = new File(entry.getName()).getName();
                    if (entry.isDirectory() || name.isEmpty()) continue;
                    if (!name.equals("meta.json") && !name.endsWith(".so")) continue;
                    ByteArrayOutputStream metadata = name.equals("meta.json") ? new ByteArrayOutputStream() : null;
                    try (java.io.OutputStream out = metadata != null ? metadata
                            : new FileOutputStream(new File(directory, name))) {
                        int got;
                        while ((got = zip.read(buffer)) != -1) {
                            extracted += got;
                            if (extracted > 256L * 1024 * 1024) throw new IOException("Driver package too large");
                            if (metadata != null && metadata.size() + got > 65536) throw new IOException("Invalid driver metadata");
                            out.write(buffer, 0, got);
                        }
                    }
                    if (metadata != null) library = new JSONObject(metadata.toString("UTF-8")).optString("libraryName", null);
                }
            }
            if (library == null) {
                File[] libraries = directory.listFiles((dir, name) -> name.endsWith(".so"));
                if (libraries != null && libraries.length == 1) library = libraries[0].getName();
            }
            if (library == null || !library.equals(new File(library).getName()) || !library.endsWith(".so")) {
                throw new IOException(context.getString(R.string.driver_not_a_package));
            }
            File driver = new File(directory, library);
            byte[] elf = new byte[20];
            try (FileInputStream in = new FileInputStream(driver)) {
                if (in.read(elf) != elf.length || elf[0] != 127 || elf[1] != 'E'
                        || elf[2] != 'L' || elf[3] != 'F' || elf[4] != 2 || elf[5] != 1
                        || (elf[18] & 255) != 183 || elf[19] != 0) {
                    throw new IOException("Driver must be an ARM64 ELF library");
                }
            }
            if (!context.getSharedPreferences(InstallerActivity.PREFS, Context.MODE_PRIVATE).edit()
                    .putString(InstallerActivity.PREF_DRIVER, driver.getAbsolutePath()).commit()) {
                throw new IOException("Cannot save driver selection");
            }
            installed = true;
            return driver;
        } finally {
            if (!installed) delete(directory);
        }
    }

    private static void delete(File file) {
        File[] children = file.listFiles();
        if (children != null) for (File child : children) delete(child);
        file.delete();
    }
}
