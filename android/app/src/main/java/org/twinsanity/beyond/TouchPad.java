package org.twinsanity.beyond;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.View;

/**
 * O controle na tela. No jogo manda para um controle virtual do SDL (android/jni/touch.cpp); no editor as peças são arrastadas.
 * Os botões aceitam o dedo deslizando de um para outro.
 */
public class TouchPad extends View {
    private static native void nativePad(int buttons, float lx, float ly, float rx, float ry, int triggers);

    // Os índices de SDL_GamepadButton
    private static final int UP = 11, DOWN = 12, LEFT = 13, RIGHT = 14;
    private static final int[] BITS = {-1, -1, 0, 1, 2, 3, 9, 10, -1, -1, -1, 4, 6};
    private static final int[] COLOURS = {0xFFFF9A1F, 0xFFB45BFF, 0xFF5AA8FF, 0xFFFF5B57, 0xFFFF7AC8, 0xFF3FDDA0, 0xFFFFC93C,
            0xFFFFC93C, 0xFFFFC93C, 0xFFFFC93C, 0xFFFF9A1F, 0xFFFFE7B0, 0xFFFFE7B0};
    private static final String[] LABELS = {"", "", "", "", "", "", "L1", "R1", "L2", "R2", "", "SELECT", "START"};

    PadLayout layout;
    private final boolean editing;
    private boolean floating, dragCamera, cameraStick, haptic, off;
    private int opacity;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path path = new Path();
    private final RectF box = new RectF();
    private final Typeface font;
    private final boolean[] pressed = new boolean[PadLayout.COUNT];
    private int stickPointer = -1, cameraPointer = -1, dpad, lastMask;
    private float stickX, stickY, cameraX, cameraY, lx, ly, rx, ry;
    private boolean hidden;
    int selected = -1;
    Runnable onSelect;

    public TouchPad(Context context, boolean editing) {
        super(context);
        this.editing = editing;
        reload();
        font = Typeface.createFromAsset(context.getAssets(), "fonts/LuckiestGuy-Regular.ttf");
    }

    /** Os ajustes lidos de novo (a barra lateral pode tê-los mudado). */
    void reload() {
        layout = new PadLayout(getContext());
        GameSettings prefs = new GameSettings(getContext());
        floating = prefs.get("app.floating", 1) != 0;
        int camera = prefs.get("app.camera", 0);
        dragCamera = camera != 1;
        cameraStick = camera != 2;
        haptic = prefs.get("app.haptic", 1) != 0;
        opacity = 25 + 15 * prefs.get("app.opacity", 3);
        off = !editing && prefs.get("app.touch", 1) == 0;
        hidden = off;
        stickPointer = cameraPointer = -1;
        invalidate();
    }

    /** Escondido por um controle físico em uso; um toque o traz de volta. */
    void hide() {
        if (!hidden && !editing) {
            hidden = true;
            nativePad(0, 0, 0, 0, 0, 0);
            invalidate();
        }
    }

    private boolean shown(int item) {
        return item != PadLayout.CAMERA || cameraStick;
    }

    private float x(int item) {
        return item == PadLayout.STICK && stickPointer >= 0 ? stickX
                : layout.x[item] * getWidth();
    }

    private float y(int item) {
        return item == PadLayout.STICK && stickPointer >= 0 ? stickY
                : layout.y[item] * getHeight();
    }

    @Override
    protected void onDraw(Canvas canvas) {
        if (hidden) {
            return;
        }
        int layer = canvas.saveLayerAlpha(0, 0, getWidth(), getHeight(), opacity * 255 / 100);
        for (int item = 0; item < PadLayout.COUNT; item++) {
            if (!shown(item)) {
                continue;
            }
            float x = x(item), y = y(item), r = layout.radius(item, getHeight());
            if (item <= PadLayout.CAMERA) {
                stick(canvas, x, y, r, item == 0 ? lx : rx, item == 0 ? ly : ry, COLOURS[item]);
            } else if (item == PadLayout.DPAD) {
                cross(canvas, x, y, r);
            } else if (item >= PadLayout.L1) {
                pill(canvas, item, x, y, r);
            } else {
                face(canvas, item, x, y, r);
            }
            if (editing && item == selected) {
                paint.setStyle(Paint.Style.STROKE);
                paint.setColor(0xFFFFFFFF);
                paint.setStrokeWidth(r * 0.06f);
                canvas.drawCircle(x, y, r * 1.2f, paint);
                paint.setStyle(Paint.Style.FILL);
            }
        }
        canvas.restoreToCount(layer);
    }

    private void disc(Canvas canvas, float x, float y, float r, int colour, boolean down) {
        // Sombra, aro colorido com brilho em cima, miolo escuro (cheio da cor quando apertado)
        paint.setColor(0x66000000);
        canvas.drawCircle(x, y + r * 0.08f, r, paint);
        paint.setShader(new LinearGradient(x, y - r, x, y + r, lighter(colour), darker(colour), Shader.TileMode.CLAMP));
        canvas.drawCircle(x, y, r, paint);
        paint.setShader(down ? new RadialGradient(x, y, r, lighter(colour), colour, Shader.TileMode.CLAMP)
                : new RadialGradient(x, y - r * 0.3f, r * 1.2f, 0xFF4A2B66, 0xFF1C0F2E, Shader.TileMode.CLAMP));
        canvas.drawCircle(x, y, r * 0.86f, paint);
        paint.setShader(null);
    }

    private void face(Canvas canvas, int item, float x, float y, float r) {
        boolean down = pressed[item];
        if (down) {
            r *= 0.93f;
        }
        disc(canvas, x, y, r, COLOURS[item], down);
        paint.setColor(down ? 0xFF2A1240 : COLOURS[item]);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(r * 0.15f);
        paint.setStrokeJoin(Paint.Join.ROUND);
        paint.setStrokeCap(Paint.Cap.ROUND);
        float s = r * 0.4f;
        path.reset();
        if (item == PadLayout.SOUTH) {
            path.moveTo(x - s, y - s);
            path.lineTo(x + s, y + s);
            path.moveTo(x + s, y - s);
            path.lineTo(x - s, y + s);
        } else if (item == PadLayout.EAST) {
            path.addCircle(x, y, s * 1.08f, Path.Direction.CW);
        } else if (item == PadLayout.WEST) {
            path.addRect(x - s, y - s, x + s, y + s, Path.Direction.CW);
        } else {
            path.moveTo(x, y - s * 1.15f);
            path.lineTo(x + s * 1.15f, y + s * 0.8f);
            path.lineTo(x - s * 1.15f, y + s * 0.8f);
            path.close();
        }
        canvas.drawPath(path, paint);
        paint.setStyle(Paint.Style.FILL);
    }

    private void pill(Canvas canvas, int item, float x, float y, float r) {
        boolean small = item >= PadLayout.SELECT, down = pressed[item];
        float w = r * (small ? 2f : 1.35f), h = r * (small ? 0.72f : 0.85f);
        box.set(x - w, y - h, x + w, y + h);
        paint.setShader(new LinearGradient(x, y - h, x, y + h, lighter(COLOURS[item]), darker(COLOURS[item]), Shader.TileMode.CLAMP));
        canvas.drawRoundRect(box, h, h, paint);
        paint.setShader(null);
        box.inset(r * 0.12f, r * 0.12f);
        paint.setColor(down ? COLOURS[item] : 0xFF2A1740);
        canvas.drawRoundRect(box, h, h, paint);
        paint.setColor(down ? 0xFF2A1240 : COLOURS[item]);
        text(canvas, LABELS[item], x, y, small ? r * 0.72f : r * 0.95f);
    }

    private void text(Canvas canvas, String value, float x, float y, float size) {
        paint.setTypeface(font);
        paint.setTextAlign(Paint.Align.CENTER);
        paint.setTextSize(size);
        canvas.drawText(value, x, y + size * 0.36f, paint);
    }

    private void stick(Canvas canvas, float x, float y, float r, float dx, float dy, int colour) {
        paint.setShader(new RadialGradient(x, y, r, 0x55140A24, 0xCC2A1740, Shader.TileMode.CLAMP));
        canvas.drawCircle(x, y, r, paint);
        paint.setShader(null);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(r * 0.07f);
        paint.setColor(colour);
        canvas.drawCircle(x, y, r * 0.96f, paint);
        paint.setStyle(Paint.Style.FILL);
        for (int i = 0; i < 4; i++) {
            canvas.save();
            canvas.rotate(i * 90, x, y);
            path.reset();
            path.moveTo(x, y - r * 0.86f);
            path.lineTo(x + r * 0.09f, y - r * 0.74f);
            path.lineTo(x - r * 0.09f, y - r * 0.74f);
            path.close();
            canvas.drawPath(path, paint);
            canvas.restore();
        }
        float kx = x + dx * r * 0.62f, ky = y + dy * r * 0.62f, k = r * 0.46f;
        paint.setColor(0x77000000);
        canvas.drawCircle(kx, ky + k * 0.14f, k, paint);
        paint.setShader(new RadialGradient(kx - k * 0.3f, ky - k * 0.4f, k * 1.5f, lighter(colour), darker(colour), Shader.TileMode.CLAMP));
        canvas.drawCircle(kx, ky, k, paint);
        paint.setShader(null);
        paint.setColor(0x33000000);
        canvas.drawCircle(kx, ky, k * 0.62f, paint);
    }

    private void cross(Canvas canvas, float x, float y, float r) {
        float arm = r * 0.36f;
        for (int pass = 0; pass < 2; pass++) {
            float in = pass * r * 0.09f;
            paint.setColor(pass == 0 ? COLOURS[PadLayout.DPAD] : 0xFF2A1740);
            box.set(x - arm + in, y - r + in, x + arm - in, y + r - in);
            canvas.drawRoundRect(box, arm * 0.5f, arm * 0.5f, paint);
            box.set(x - r + in, y - arm + in, x + r - in, y + arm - in);
            canvas.drawRoundRect(box, arm * 0.5f, arm * 0.5f, paint);
        }
        int[] bits = {UP, RIGHT, DOWN, LEFT};
        for (int i = 0; i < 4; i++) {
            canvas.save();
            canvas.rotate(i * 90, x, y);
            paint.setColor((dpad & 1 << bits[i]) != 0 ? 0xFFFFFFFF : COLOURS[PadLayout.DPAD]);
            path.reset();
            path.moveTo(x, y - r * 0.8f);
            path.lineTo(x + r * 0.17f, y - r * 0.52f);
            path.lineTo(x - r * 0.17f, y - r * 0.52f);
            path.close();
            canvas.drawPath(path, paint);
            canvas.restore();
        }
    }

    private static int mix(int colour, int with, float part) {
        int out = 0xFF000000;
        for (int shift = 0; shift <= 16; shift += 8) {
            int from = colour >> shift & 255, to = with >> shift & 255;
            out |= Math.round(from + (to - from) * part) << shift;
        }
        return out;
    }

    private static int lighter(int colour) {
        return mix(colour, 0xFFFFFFFF, 0.45f);
    }

    private static int darker(int colour) {
        return mix(colour, 0xFF30103A, 0.45f);
    }

    /** A peça sob o dedo (a mais perto), ou -1. */
    private int at(float x, float y) {
        int found = -1;
        float best = 1.2f;
        for (int item = 0; item < PadLayout.COUNT; item++) {
            if (!shown(item)) {
                continue;
            }
            float r = layout.radius(item, getHeight()) * (item >= PadLayout.L1 && item != PadLayout.DPAD ? 1.3f : 1);
            float far = (float) Math.hypot(x - layout.x[item] * getWidth(), y - layout.y[item] * getHeight()) / r;
            if (far < best) {
                best = far;
                found = item;
            }
        }
        return found;
    }

    private boolean edit(MotionEvent event) {
        if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
            selected = at(event.getX(), event.getY());
            if (onSelect != null) {
                onSelect.run();
            }
        } else if (event.getActionMasked() == MotionEvent.ACTION_MOVE && selected >= 0) {
            layout.x[selected] = Math.max(0.02f, Math.min(0.98f, event.getX() / getWidth()));
            layout.y[selected] = Math.max(0.04f, Math.min(0.96f, event.getY() / getHeight()));
        }
        invalidate();
        return true;
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        if (editing) {
            return edit(event);
        }
        if (off) {
            return false;
        }
        int action = event.getActionMasked(), index = event.getActionIndex(), id = event.getPointerId(index);
        hidden = false;
        boolean down = action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN;
        boolean lift = action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP;
        boolean cancel = action == MotionEvent.ACTION_CANCEL;
        if (down) {
            float x = event.getX(index), y = event.getY(index);
            int item = at(x, y);
            boolean left = x < getWidth() * 0.45f && y > getHeight() * 0.3f;
            if (stickPointer < 0 && (item == PadLayout.STICK || (floating && item < 0 && left))) {
                stickPointer = id;
                stickX = floating ? x : layout.x[PadLayout.STICK] * getWidth();
                stickY = floating ? y : layout.y[PadLayout.STICK] * getHeight();
            } else if (cameraPointer < 0 && (item == PadLayout.CAMERA || (dragCamera && item < 0 && x > getWidth() * 0.45f))) {
                cameraPointer = id;
                // (No analógico, a partir do meio dele; fora, de onde o dedo tocou)
                boolean onStick = item == PadLayout.CAMERA;
                cameraX = onStick ? layout.x[PadLayout.CAMERA] * getWidth() : x;
                cameraY = onStick ? layout.y[PadLayout.CAMERA] * getHeight() : y;
            }
        }
        if (cancel || (lift && id == stickPointer)) {
            stickPointer = -1;
        }
        if (cancel || (lift && id == cameraPointer)) {
            cameraPointer = -1;
        }
        lx = ly = rx = ry = 0;
        dpad = 0;
        java.util.Arrays.fill(pressed, false);
        for (int i = 0; !cancel && i < event.getPointerCount(); i++) {
            if (lift && i == index) {
                continue;
            }
            float x = event.getX(i), y = event.getY(i);
            int pointer = event.getPointerId(i);
            if (pointer == stickPointer || pointer == cameraPointer) {
                boolean move = pointer == stickPointer;
                float r = layout.radius(move ? PadLayout.STICK : PadLayout.CAMERA, getHeight()) * 0.75f;
                float dx = (x - (move ? stickX : cameraX)) / r, dy = (y - (move ? stickY : cameraY)) / r;
                float length = Math.max(1, (float) Math.hypot(dx, dy));
                if (move) {
                    lx = dx / length;
                    ly = dy / length;
                } else {
                    rx = dx / length;
                    ry = dy / length;
                }
                continue;
            }
            int item = at(x, y);
            if (item == PadLayout.DPAD) {
                float dx = x - x(item), dy = y - y(item), dead = layout.radius(item, getHeight()) * 0.25f;
                dpad |= (dx < -dead ? 1 << LEFT : dx > dead ? 1 << RIGHT : 0) | (dy < -dead ? 1 << UP : dy > dead ? 1 << DOWN : 0);
            } else if (item > PadLayout.CAMERA) {
                pressed[item] = true;
            }
        }
        int mask = dpad;
        for (int item = 0; item < PadLayout.COUNT; item++) {
            if (pressed[item] && BITS[item] >= 0) {
                mask |= 1 << BITS[item];
            }
        }
        int triggers = (pressed[PadLayout.L2] ? 1 : 0) | (pressed[PadLayout.R2] ? 2 : 0), now = mask | triggers << 30;
        if (haptic && (now & ~lastMask) != 0) {
            performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
        }
        lastMask = now;
        nativePad(mask, lx, ly, rx, ry, triggers);
        invalidate();
        return true;
    }
}
