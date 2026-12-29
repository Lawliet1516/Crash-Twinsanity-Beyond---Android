package org.twinsanity.beyond;

import android.content.Context;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.FileWriter;
import java.io.IOException;
import java.util.LinkedHashMap;
import java.util.Map;

/**
 * Os ajustes: os do jogo nos arquivos dele (options.txt e resolution.txt, que o menu dentro do jogo também muda) e os que só o
 * Android tem em beyond.txt, passados ao jogo como variáveis. Dentro do jogo
 * (live) cada mudança vai para o motor, que guarda as dele.
 */
final class GameSettings {
    private final File folder;
    private final Map<String, String> app;
    private final Live live;
    private final Map<String, String> options;
    private final Map<String, String> resolution;

    /** O motor do jogo aberto. */
    interface Live {
        void set(String key, int value);
    }

    GameSettings(Context context) {
        this(context, null);
    }

    GameSettings(Context context, Live live) {
        this.live = live;
        folder = folder(context);
        app = read(new File(folder, "beyond.txt"));
        options = read(new File(folder, "options.txt"));
        resolution = read(new File(folder, "resolution.txt"));
        // As correções vêm ligadas no Android: uma vez só, para respeitar quem as desligar depois
        if (live == null && !app.containsKey("app.fixes")) {
            app.put("app.fixes", "1");
            options.put("retail_fixes", "1");
            save();
        }
    }

    static File folder(Context context) {
        File folder = new File(context.getExternalFilesDir(null), "crash-twinsanity");
        folder.mkdirs();
        return folder;
    }

    boolean live() {
        return live != null;
    }

    private Map<String, String> place(String key) {
        return key.startsWith("app.") || key.startsWith("pad.") ? app : key.equals("scale") ? resolution : options;
    }

    /** Uma opção: "scale" da resolução, "app.nome" e "pad.nome" do app, as outras de options.txt. */
    int get(String key, int otherwise) {
        return (int) number(key, otherwise);
    }

    float number(String key, float otherwise) {
        String value = place(key).get(key);
        try {
            return value == null ? otherwise : Float.parseFloat(value.trim());
        } catch (NumberFormatException e) {
            return otherwise;
        }
    }

    /** Sem gravar: save() depois. */
    void put(String key, float value) {
        place(key).put(key, Float.toString(value));
    }

    void set(String key, int value) {
        place(key).put(key, Integer.toString(value));
        if (live != null) {
            if (key.equals("app.limit")) {
                live.set("live.limit", LIMITS[value]);
            } else if (key.equals("app.skip")) {
                live.set("live.skip", value - 1 == 0 ? -1 : Math.max(0, value - 1));
            } else {
                live.set(key, value);
            }
        }
        save();
    }

    void save() {
        write(new File(folder, "beyond.txt"), app);
        if (live != null) {
            // Os outros o motor grava
            return;
        }
        // Sempre em tela cheia: em janela o SDL deixa a barra de status à mostra
        resolution.put("fullscreen", "1");
        write(new File(folder, "options.txt"), options);
        write(new File(folder, "resolution.txt"), resolution);
    }

    boolean configured() {
        return get("app.configured", 0) != 0 || options.containsKey("fast_renderer");
    }

    void setConfigured() {
        set("app.configured", 1);
    }

    String iso() {
        return app.get("app.iso");
    }

    void setIso(String path) {
        if (path == null) {
            app.remove("app.iso");
        } else {
            app.put("app.iso", path);
        }
        save();
    }

    static final int SHAPE_ORIGINAL = 0, SHAPE_WIDE = 1, SHAPE_SCREEN = 2, SHAPE_CINEMA = 3, SHAPE_STRETCH = 4;

    void setShape(int shape) {
        set("app.shape", shape);
        set("super_ultrawide", 0);
        set("aspect_16_10", 0);
        set("ultrawide", shape == SHAPE_SCREEN || shape == SHAPE_CINEMA ? 1 : 0);
        set("widescreen", shape == SHAPE_ORIGINAL ? 0 : 1);
        if (live != null) {
            live.set("live.aspect", shape == SHAPE_SCREEN ? 1 : shape == SHAPE_STRETCH ? 2 : 0);
        }
    }

    private static final int[] LIMITS = {0, 30, 40, 45};

    /** As variáveis do motor (GameActivity as põe antes de o jogo começar). */
    String environment(Context context) {
        StringBuilder env = new StringBuilder();
        if (get("app.beyond", 1) != 0) {
            env.append("TWIN_BEYOND_TITLE=").append(new File(context.getExternalFilesDir(null), "beyond.bin")).append(';');
        }
        if (get("app.dive", 1) != 0) {
            env.append("TWIN_DIVE=").append(new File(context.getExternalFilesDir(null), "mergulho.bin")).append(';');
        }
        if (get("app.porto", 1) != 0) {
            env.append("TWIN_PORTO=").append(new File(context.getExternalFilesDir(null), "porto.bin")).append(';');
        }
        File voice = new File(context.getExternalFilesDir(null), "voz.wav");
        if (get("app.voice", 1) != 0) {
            env.append("TWIN_TITLE_VOICE=").append(voice).append(';');
        }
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
