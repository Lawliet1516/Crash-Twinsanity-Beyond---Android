package org.twinsanity.beyond;

import android.opengl.EGL14;
import android.opengl.EGLConfig;
import android.opengl.EGLContext;
import android.opengl.EGLDisplay;
import android.opengl.EGLSurface;
import android.opengl.GLES20;

import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** A GPU do aparelho pelo nome que o driver dá, e o perfil de gráficos que combina com ela. */
final class Gpu {
    static final int ECONOMY = 0, BALANCED = 1, QUALITY = 2, ULTRA = 3;
    static final String[] PROFILES = {"Economia", "Equilibrado", "Qualidade", "Ultra"};

    static String name() {
        EGLDisplay display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY);
        int[] version = new int[2];
        if (!EGL14.eglInitialize(display, version, 0, version, 1)) {
            return "desconhecida";
        }
        int[] wanted = {EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT, EGL14.EGL_SURFACE_TYPE, EGL14.EGL_PBUFFER_BIT,
                EGL14.EGL_NONE};
        EGLConfig[] configs = new EGLConfig[1];
        int[] count = new int[1];
        EGL14.eglChooseConfig(display, wanted, 0, configs, 0, 1, count, 0);
        if (count[0] == 0) {
            return "desconhecida";
        }
        EGLContext context = EGL14.eglCreateContext(display, configs[0], EGL14.EGL_NO_CONTEXT,
                new int[] {EGL14.EGL_CONTEXT_CLIENT_VERSION, 2, EGL14.EGL_NONE}, 0);
        EGLSurface surface = EGL14.eglCreatePbufferSurface(display, configs[0],
                new int[] {EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE}, 0);
        EGL14.eglMakeCurrent(display, surface, surface, context);
        String name = GLES20.glGetString(GLES20.GL_RENDERER);
        EGL14.eglMakeCurrent(display, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT);
        EGL14.eglDestroySurface(display, surface);
        EGL14.eglDestroyContext(display, context);
        return name == null ? "desconhecida" : name;
    }

    static int profileFor(String gpu) {
        String name = gpu.toLowerCase();
        Matcher matcher = Pattern.compile("(\\d{3,4}|g\\d{2,3}|t\\d{3})").matcher(name);
        String model = matcher.find() ? matcher.group() : "";
        int number = model.isEmpty() ? 0 : Integer.parseInt(model.replaceAll("\\D", ""));
        if (name.contains("adreno")) {
            return number >= 740 ? QUALITY : number >= 640 ? BALANCED : ECONOMY;
        }
        if (name.contains("immortalis")) {
            return QUALITY;
        }
        if (name.contains("mali")) {
            // G710 em diante são de topo; G610, G615, G68, G76 a G78 no meio; G5x, G7x antigas e as T simples
            return number >= 710 ? QUALITY : number >= 610 || number == 68 || (number >= 76 && number <= 78) ? BALANCED : ECONOMY;
        }
        return name.contains("xclipse") ? BALANCED : ECONOMY;
    }

    /** Os valores de um perfil. O renderizador rápido em todos: desenha o mesmo com menos processador. */
    static void apply(GameSettings settings, int profile) {
        int[] scale = {1, 2, 3, 4};
        settings.set("scale", scale[profile]);
        settings.set("fast_renderer", 1);
        settings.set("render_distance", profile == ECONOMY ? 1 : 0);
        settings.set("anti_aliasing", profile == ULTRA ? 4 : profile == QUALITY ? 1 : 0);
        settings.set("anisotropic_filtering", profile >= QUALITY ? 2 : 0);
        settings.set("crt_filter", 0);
        settings.set("app.skip", profile == ECONOMY ? 1 : 0);
        settings.set("app.limit", 0);
        settings.set("app.profile", profile);
    }
}
