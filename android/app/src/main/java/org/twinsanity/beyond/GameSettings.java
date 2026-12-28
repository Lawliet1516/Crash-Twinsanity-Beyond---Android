package org.twinsanity.beyond;

import android.content.Context;
import android.content.SharedPreferences;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.FileWriter;
import java.io.IOException;
import java.util.LinkedHashMap;
import java.util.Map;

/**
 * Os ajustes: os do jogo nos arquivos dele (options.txt e resolution.txt, que o menu dentro do jogo também muda) e os que só o
 * Android tem nas preferências do app, passados ao jogo como variáveis.
 */
final class GameSettings {
    private final File folder;
    private final SharedPreferences prefs;
    private final Map<String, String> options;
    private final Map<String, String> resolution;

    GameSettings(Context context) {
        folder = folder(context);
        prefs = context.getSharedPreferences("beyond", Context.MODE_PRIVATE);
        options = read(new File(folder, "options.txt"));
        resolution = read(new File(folder, "resolution.txt"));
    }

    static File folder(Context context) {
        File folder = new File(context.getExternalFilesDir(null), "crash-twinsanity");
        folder.mkdirs();
        return folder;
    }

    /** Uma opção: "scale" da resolução, "app.nome" do app, as outras de options.txt. */
    int get(String key, int otherwise) {
        if (key.startsWith("app.")) {
            return prefs.getInt(key, otherwise);
        }
        String value = (key.equals("scale") ? resolution : options).get(key);
        try {
            return value == null ? otherwise : Integer.parseInt(value.trim());
        } catch (NumberFormatException e) {
            return otherwise;
        }
    }

    void set(String key, int value) {
        if (key.startsWith("app.")) {
            prefs.edit().putInt(key, value).apply();
            return;
        }
        (key.equals("scale") ? resolution : options).put(key, Integer.toString(value));
        save();
    }

    void save() {
        // Sempre em tela cheia: em janela o SDL deixa a barra de status à mostra
        resolution.put("fullscreen", "1");
        write(new File(folder, "options.txt"), options);
        write(new File(folder, "resolution.txt"), resolution);
    }

    boolean configured() {
        return prefs.getBoolean("configured", false);
    }

    void setConfigured() {
        prefs.edit().putBoolean("configured", true).apply();
    }

    String iso() {
        return prefs.getString("iso", null);
    }

    void setIso(String path) {
        prefs.edit().putString("iso", path).apply();
    }

    static final int SHAPE_ORIGINAL = 0, SHAPE_WIDE = 1, SHAPE_SCREEN = 2, SHAPE_CINEMA = 3, SHAPE_STRETCH = 4;

    void setShape(int shape) {
        prefs.edit().putInt("app.shape", shape).apply();
        options.put("widescreen", shape == SHAPE_ORIGINAL ? "0" : "1");
        options.put("ultrawide", shape == SHAPE_SCREEN || shape == SHAPE_CINEMA ? "1" : "0");
        options.put("super_ultrawide", "0");
        options.put("aspect_16_10", "0");
        save();
    }

    private static final int[] LIMITS = {0, 30, 40, 45};

    /** As variáveis do motor (GameActivity as põe antes de o jogo começar). */
    String environment() {
        StringBuilder env = new StringBuilder();
        int limit = LIMITS[Math.min(get("app.limit", 0), LIMITS.length - 1)];
        if (limit != 0) {
            env.append("TWIN_FRAME_LIMIT=").append(limit).append(';');
        }
        int skip = get("app.skip", 0);
        if (skip != 0) {
            env.append("TWIN_FRAME_SKIP=").append(skip == 1 ? "auto" : Integer.toString(skip - 1)).append(';');
        }
        int shape = get("app.shape", SHAPE_SCREEN);
        if (shape == SHAPE_SCREEN) {
            env.append("TWIN_ASPECT=window;");
        } else if (shape == SHAPE_STRETCH) {
            env.append("TWIN_ASPECT=stretch;");
        }
        return env.toString();
    }

    private static Map<String, String> read(File file) {
        Map<String, String> values = new LinkedHashMap<>();
        try (BufferedReader in = new BufferedReader(new FileReader(file))) {
            for (String line; (line = in.readLine()) != null;) {
                int equals = line.indexOf('=');
                if (equals > 0 && line.charAt(0) != '#') {
                    values.put(line.substring(0, equals), line.substring(equals + 1));
                }
            }
        } catch (IOException e) {
            // Ainda não existe: os valores padrão
        }
        return values;
    }

    private static void write(File file, Map<String, String> values) {
        try (FileWriter out = new FileWriter(file)) {
            for (Map.Entry<String, String> value : values.entrySet()) {
                out.write(value.getKey() + "=" + value.getValue() + "\n");
            }
        } catch (IOException e) {
            android.util.Log.e("Twinsanity", "ajustes", e);
        }
    }
}
