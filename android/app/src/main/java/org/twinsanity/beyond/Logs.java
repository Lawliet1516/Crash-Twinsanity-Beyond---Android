package org.twinsanity.beyond;

import android.app.ActivityManager;
import android.content.ContentValues;
import android.content.Context;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.provider.MediaStore;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;

/** Os logs do jogo num .zip na pasta Download: o desta vez e o da anterior, os ajustes, o aparelho e o logcat do app. */
final class Logs {
    static String last(Context context) {
        try {
            byte[] all = bytes(new File(GameSettings.folder(context), "log.txt"));
            int from = Math.max(0, all.length - 60000);
            return new String(all, from, all.length - from, StandardCharsets.UTF_8);
        } catch (IOException e) {
            return "";
        }
    }

    /** A última partida terminou num erro. */
    static boolean crashed(Context context) {
        return last(context).contains("[native] fatal");
    }

    static void clear(Context context) {
        new File(GameSettings.folder(context), "log.txt").delete();
        new File(GameSettings.folder(context), "log.previous.txt").delete();
    }

    /** Salva e devolve o endereço para compartilhar (null abaixo do Android 10, onde só salva). */
    static Uri save(Context context, String gpu) throws IOException {
        String name = "CrashBeyond-log-" + new SimpleDateFormat("yyyyMMdd-HHmmss", Locale.US).format(new Date()) + ".zip";
        if (Build.VERSION.SDK_INT < 29) {
            File folder = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS);
            try (OutputStream out = new FileOutputStream(new File(folder, name))) {
                write(context, gpu, out);
            }
            return null;
        }
        ContentValues values = new ContentValues();
        values.put(MediaStore.Downloads.DISPLAY_NAME, name);
        values.put(MediaStore.Downloads.MIME_TYPE, "application/zip");
        Uri uri = context.getContentResolver().insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values);
        if (uri == null) {
            throw new IOException("a pasta Download recusou o arquivo");
        }
        try (OutputStream out = context.getContentResolver().openOutputStream(uri)) {
            write(context, gpu, out);
        }
        return uri;
    }

    private static void write(Context context, String gpu, OutputStream out) throws IOException {
        try (ZipOutputStream zip = new ZipOutputStream(out)) {
            for (String file : new String[] {"log.txt", "log.previous.txt", "options.txt", "resolution.txt"}) {
                File from = new File(GameSettings.folder(context), file);
                if (from.exists()) {
                    add(zip, file, bytes(from));
                }
            }
            add(zip, "aparelho.txt", device(context, gpu).getBytes(StandardCharsets.UTF_8));
            try (InputStream in = new ProcessBuilder("logcat", "-d", "-t", "3000").redirectErrorStream(true).start().getInputStream()) {
                add(zip, "logcat.txt", bytes(in));
            }
        }
    }

    static String device(Context context, String gpu) {
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        context.getSystemService(ActivityManager.class).getMemoryInfo(memory);
        android.util.DisplayMetrics screen = context.getResources().getDisplayMetrics();
        String chip = Build.VERSION.SDK_INT >= 31 ? Build.SOC_MANUFACTURER + " " + Build.SOC_MODEL : Build.HARDWARE;
        return "Aparelho: " + Build.MANUFACTURER + " " + Build.MODEL + "\nProcessador: " + chip + "\nGPU: " + gpu
                + "\nMemória: " + memory.totalMem / (1 << 20) + " MB\nTela: " + screen.widthPixels + "x" + screen.heightPixels
                + "\nAndroid " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT + ")\n";
    }

    private static void add(ZipOutputStream zip, String name, byte[] data) throws IOException {
        zip.putNextEntry(new ZipEntry(name));
        zip.write(data);
        zip.closeEntry();
    }

    private static byte[] bytes(File file) throws IOException {
        try (InputStream in = new FileInputStream(file)) {
            return bytes(in);
        }
    }

    private static byte[] bytes(InputStream in) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[65536];
        for (int n; (n = in.read(buffer)) > 0;) {
            out.write(buffer, 0, n);
        }
        return out.toByteArray();
    }
}
