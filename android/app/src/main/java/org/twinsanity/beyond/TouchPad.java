package org.twinsanity.beyond;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.view.View;

/**
 * Controle na tela: manda para um controle virtual do SDL (android/jni/touch.cpp), então o jogo o trata como um controle de
 * verdade. Toques fora dos botões passam para o jogo (menus com o dedo).
 */
public class TouchPad extends View {
    private static native void nativePad(int buttons, float lx, float ly, float rx, float ry, int triggers);

    // Os índices de SDL_GamepadButton
    private static final int SOUTH = 0, EAST = 1, WEST = 2, NORTH = 3, BACK = 4, START = 6, L1 = 9, R1 = 10, UP = 11,
            DOWN = 12, LEFT = 13, RIGHT = 14, L2 = 30, R2 = 31;

    private static final class Button {
        final String label;
        final int bit;
        float x, y, r;

        Button(String label, int bit) {
            this.label = label;
            this.bit = bit;
        }
    }

    private final Button[] buttons = {
            new Button("✕", SOUTH), new Button("○", EAST), new Button("□", WEST), new Button("△", NORTH),
            new Button("SELECT", BACK), new Button("START", START), new Button("L1", L1), new Button("R1", R1),
            new Button("L2", L2), new Button("R2", R2), new Button("▲", UP), new Button("▼", DOWN),
            new Button("◀", LEFT), new Button("▶", RIGHT)};
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private float unit, stickX, stickY, stickR, lx, ly, rx, ry;
    private int stickPointer = -1, cameraPointer = -1;
    private float cameraX, cameraY;
    private boolean hidden;

    public TouchPad(Context context) {
        super(context);
    }

    public void hide() {
        if (!hidden) {
            hidden = true;
            invalidate();
        }
    }

    private void place(int index, float x, float y, float r) {
        buttons[index].x = x;
        buttons[index].y = y;
        buttons[index].r = r;
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldW, int oldH) {
        unit = h / 20f;
        float faceX = w - 4.2f * unit, faceY = h - 5.2f * unit, gap = 2.3f * unit, r = 1.35f * unit;
        place(0, faceX, faceY + gap, r);
        place(1, faceX + gap, faceY, r);
        place(2, faceX - gap, faceY, r);
        place(3, faceX, faceY - gap, r);
        place(4, w / 2f - 2.2f * unit, h - 1.4f * unit, unit);
        place(5, w / 2f + 2.2f * unit, h - 1.4f * unit, unit);
        place(6, 5f * unit, 2.2f * unit, 1.3f * unit);
        place(7, w - 5f * unit, 2.2f * unit, 1.3f * unit);
        place(8, 2f * unit, 2.2f * unit, 1.3f * unit);
        place(9, w - 2f * unit, 2.2f * unit, 1.3f * unit);
        float dx = 3.6f * unit, dy = 7.2f * unit, d = 1.5f * unit;
        place(10, dx, dy - d, 0.9f * unit);
        place(11, dx, dy + d, 0.9f * unit);
        place(12, dx - d, dy, 0.9f * unit);
        place(13, dx + d, dy, 0.9f * unit);
        stickX = 6f * unit;
        stickY = h - 4.5f * unit;
        stickR = 3f * unit;
    }

    @Override
    protected void onDraw(Canvas canvas) {
        if (hidden) {
            return;
        }
        paint.setTextAlign(Paint.Align.CENTER);
        for (Button button : buttons) {
            paint.setColor(0x55000000);
            canvas.drawCircle(button.x, button.y, button.r, paint);
            paint.setColor(0xBBFFFFFF);
            paint.setTextSize(button.label.length() > 2 ? button.r * 0.5f : button.r);
            canvas.drawText(button.label, button.x, button.y - (paint.ascent() + paint.descent()) / 2, paint);
        }
        paint.setColor(0x44000000);
        canvas.drawCircle(stickX, stickY, stickR, paint);
        paint.setColor(0x99FFFFFF);
        canvas.drawCircle(stickX + lx * stickR, stickY + ly * stickR, stickR * 0.4f, paint);
    }

    private Button at(float x, float y) {
        for (Button button : buttons) {
            if (Math.hypot(x - button.x, y - button.y) < button.r * 1.15f) {
                return button;
            }
        }
        return null;
    }

    private static float clamp(float value) {
        return Math.max(-1f, Math.min(1f, value));
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked(), index = event.getActionIndex(), id = event.getPointerId(index);
        if (hidden) {
            hidden = false;
            invalidate();
        }
        if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
            float x = event.getX(index), y = event.getY(index);
            if (stickPointer < 0 && Math.hypot(x - stickX, y - stickY) < stickR * 1.3f) {
                stickPointer = id;
            } else if (at(x, y) == null) {
                if (x > getWidth() / 2f && cameraPointer < 0) {
                    cameraPointer = id;
                    cameraX = x;
                    cameraY = y;
                } else if (action == MotionEvent.ACTION_DOWN) {
                    return false;
                }
            }
        }
        boolean lift = action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP;
        if (lift && id == stickPointer) {
            stickPointer = -1;
        }
        if (lift && id == cameraPointer) {
            cameraPointer = -1;
        }
        if (action == MotionEvent.ACTION_CANCEL) {
            stickPointer = cameraPointer = -1;
        }
        lx = ly = rx = ry = 0;
        int mask = 0, triggers = 0;
        for (int i = 0; action != MotionEvent.ACTION_CANCEL && i < event.getPointerCount(); i++) {
            if (lift && i == index) {
                continue;
            }
            float x = event.getX(i), y = event.getY(i);
            int pointer = event.getPointerId(i);
            if (pointer == stickPointer) {
                lx = clamp((x - stickX) / stickR);
                ly = clamp((y - stickY) / stickR);
            } else if (pointer == cameraPointer) {
                // Arrastar na direita vazia: o analógico da câmera
                rx = clamp((x - cameraX) / stickR);
                ry = clamp((y - cameraY) / stickR);
            } else {
                Button button = at(x, y);
                if (button != null && button.bit >= L2) {
                    triggers |= button.bit == L2 ? 1 : 2;
                } else if (button != null) {
                    mask |= 1 << button.bit;
                }
            }
        }
        nativePad(mask, lx, ly, rx, ry, triggers);
        invalidate();
        return true;
    }
}
