package org.twinsanity.beyond;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.util.ArrayList;
import java.util.List;

/** Escolhe a imagem do disco (a do próprio jogador) e abre o jogo. */
public class LauncherActivity extends Activity {
    @Override
    protected void onResume() {
        super.onResume();
        LinearLayout list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setGravity(Gravity.CENTER_HORIZONTAL);
        int pad = (int) (24 * getResources().getDisplayMetrics().density);
        list.setPadding(pad, pad, pad, pad);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(list);
        setContentView(scroll);

        if (!allowed()) {
            text(list, "Para ler a imagem do seu disco, permita o acesso aos arquivos.");
            button(list, "Permitir acesso", this::ask);
            return;
        }
        List<File> images = new ArrayList<>();
        find(Environment.getExternalStorageDirectory(), 0, images);
        File own = getExternalFilesDir(null);
        if (own != null) {
            find(own, 0, images);
        }
        String last = getPreferences(MODE_PRIVATE).getString("iso", null);
        if (last != null && new File(last).canRead()) {
            button(list, "Jogar: " + new File(last).getName(), () -> play(last));
        }
        text(list, images.isEmpty()
                ? "Nenhuma imagem encontrada. Ponha o .iso do seu disco PAL (SLES-52568) na pasta Download."
                : "Escolha a imagem do disco:");
        for (File image : images) {
            button(list, image.getName(), () -> play(image.getAbsolutePath()));
        }
    }

    private void play(String path) {
        getPreferences(MODE_PRIVATE).edit().putString("iso", path).apply();
        startActivity(new Intent(this, GameActivity.class).putExtra("iso", path));
    }

    private boolean allowed() {
        if (Build.VERSION.SDK_INT >= 30) {
            return Environment.isExternalStorageManager();
        }
        return checkSelfPermission(android.Manifest.permission.READ_EXTERNAL_STORAGE) == 0;
    }

    private void ask() {
        if (Build.VERSION.SDK_INT >= 30) {
            startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName())));
        } else {
            requestPermissions(new String[] {android.Manifest.permission.READ_EXTERNAL_STORAGE}, 1);
        }
    }

    private static void find(File folder, int depth, List<File> found) {
        File[] files = folder.listFiles();
        if (files == null) {
            return;
        }
        for (File file : files) {
            String name = file.getName().toLowerCase();
            if (file.isDirectory()) {
                if (depth < 2 && !name.equals("android") && !name.startsWith(".")) {
                    find(file, depth + 1, found);
                }
            } else if ((name.endsWith(".iso") || name.endsWith(".bin") || name.endsWith(".img"))
                    && (name.contains("twins") || name.contains("sles") || name.contains("slus_209"))) {
                found.add(file);
            }
        }
    }

    private void text(LinearLayout list, String value) {
        TextView view = new TextView(this);
        view.setText(value);
        view.setTextSize(18);
        view.setGravity(Gravity.CENTER);
        list.addView(view);
    }

    private void button(LinearLayout list, String label, Runnable action) {
        Button button = new Button(this);
        button.setText(label);
        button.setAllCaps(false);
        button.setOnClickListener(v -> action.run());
        list.addView(button);
    }
}
