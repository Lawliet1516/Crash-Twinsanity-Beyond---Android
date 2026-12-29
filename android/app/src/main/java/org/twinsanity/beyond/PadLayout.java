package org.twinsanity.beyond;

import android.content.Context;

/** Onde fica cada peça do controle na tela: o centro em frações da tela e o tamanho, os do jogador ou os padrões. */
final class PadLayout {
    static final int STICK = 0, CAMERA = 1, SOUTH = 2, EAST = 3, WEST = 4, NORTH = 5, L1 = 6, R1 = 7, L2 = 8, R2 = 9, DPAD = 10,
            SELECT = 11, START = 12, COUNT = 13;
    // x, y (frações), raio (em vigésimos da altura)
    private static final float[][] DEFAULTS = {{0.13f, 0.72f, 3.3f}, {0.715f, 0.82f, 1.9f}, {0.89f, 0.86f, 1.5f},
            {0.955f, 0.71f, 1.5f}, {0.825f, 0.71f, 1.5f}, {0.89f, 0.56f, 1.5f}, {0.16f, 0.11f, 1.35f}, {0.84f, 0.11f, 1.35f},
            {0.06f, 0.11f, 1.35f}, {0.94f, 0.11f, 1.35f}, {0.08f, 0.37f, 1.9f}, {0.44f, 0.93f, 0.95f}, {0.56f, 0.93f, 0.95f}};

    final float[] x = new float[COUNT], y = new float[COUNT], size = new float[COUNT];
    private final GameSettings settings;

    PadLayout(Context context) {
        settings = new GameSettings(context);
        for (int i = 0; i < COUNT; i++) {
            x[i] = settings.number("pad.x" + i, DEFAULTS[i][0]);
            y[i] = settings.number("pad.y" + i, DEFAULTS[i][1]);
            size[i] = settings.number("pad.s" + i, 1);
        }
    }

    float radius(int item, float height) {
        return DEFAULTS[item][2] * size[item] * height / 20f;
    }

    void reset() {
        for (int i = 0; i < COUNT; i++) {
            x[i] = DEFAULTS[i][0];
            y[i] = DEFAULTS[i][1];
            size[i] = 1;
        }
    }

    void save() {
        for (int i = 0; i < COUNT; i++) {
            settings.put("pad.x" + i, x[i]);
            settings.put("pad.y" + i, y[i]);
            settings.put("pad.s" + i, size[i]);
        }
        settings.save();
    }
}
