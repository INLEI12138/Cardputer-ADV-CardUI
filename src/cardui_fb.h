// cardui_fb.h - small RGB565 framebuffer for CardUI.
// Everything is drawn here first and then pushed to the panel in one bulk transfer
// (see cardui.cpp). Header-only so the host preview uses the exact same code.
// Needs `font` (the classic 5x7 glcdfont) and String to be visible.
#ifndef __CARDUI_FB_H
#define __CARDUI_FB_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include <font/glcdfont.h> // classic 5x7 font, the same one the panel driver uses

struct CardFb {
    int W = 0, H = 0;
    uint16_t *px = nullptr;
    uint16_t tc = 0xFFFF;
    uint8_t ts = 1;

    bool alloc(int w, int h) {
        px = static_cast<uint16_t *>(malloc(static_cast<size_t>(w) * h * 2));
        if (!px) return false;
        W = w;
        H = h;
        return true;
    }
    void release() {
        free(px);
        px = nullptr;
        W = H = 0;
    }

    inline void drawPixel(int x, int y, uint16_t c) {
        if (static_cast<unsigned>(x) < static_cast<unsigned>(W) &&
            static_cast<unsigned>(y) < static_cast<unsigned>(H))
            px[y * W + x] = c;
    }
    void fillRect(int x, int y, int w, int h, uint16_t c) {
        int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
        int x1 = x + w > W ? W : x + w, y1 = y + h > H ? H : y + h;
        if (x0 >= x1 || y0 >= y1) return;
        for (int j = y0; j < y1; ++j) {
            uint16_t *p = px + j * W + x0;
            for (int i = x0; i < x1; ++i) *p++ = c;
        }
    }
    void fillCircle(int x0, int y0, int r, uint16_t c) {
        if (r < 0) return;
        const int rr = r * r + r;
        for (int dy = -r; dy <= r; ++dy) {
            int dx = static_cast<int>(sqrtf(static_cast<float>(rr - dy * dy)));
            fillRect(x0 - dx, y0 + dy, 2 * dx + 1, 1, c);
        }
    }
    void drawCircle(int x0, int y0, int r, uint16_t c) {
        for (int a = 0; a < 360; a += 3) {
            float t = a * 0.0174533f;
            drawPixel(
                x0 + static_cast<int>(roundf(cosf(t) * r)), y0 + static_cast<int>(roundf(sinf(t) * r)), c
            );
        }
    }
    void fillEllipse(int x0, int y0, int rx, int ry, uint16_t c) {
        if (rx <= 0 || ry <= 0) return;
        const float fy = ry * ry + 0.5f;
        for (int dy = -ry; dy <= ry; ++dy) {
            float k = 1.0f - (dy * dy) / fy;
            if (k < 0) continue;
            int dx = static_cast<int>(rx * sqrtf(k) + 0.25f);
            fillRect(x0 - dx, y0 + dy, 2 * dx + 1, 1, c);
        }
    }
    void drawLine(int x0, int y0, int x1, int y1, uint16_t c) {
        int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
        while (true) {
            drawPixel(x0, y0, c);
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * e;
            if (e2 >= dy) {
                e += dy;
                x0 += sx;
            }
            if (e2 <= dx) {
                e += dx;
                y0 += sy;
            }
        }
    }
    void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
        int minx = x0 < x1 ? x0 : x1, maxx = x0 > x1 ? x0 : x1, miny = y0 < y1 ? y0 : y1,
            maxy = y0 > y1 ? y0 : y1;
        if (x2 < minx) minx = x2;
        if (x2 > maxx) maxx = x2;
        if (y2 < miny) miny = y2;
        if (y2 > maxy) maxy = y2;
        for (int y = miny; y <= maxy; ++y)
            for (int x = minx; x <= maxx; ++x) {
                int a = (x1 - x0) * (y - y0) - (y1 - y0) * (x - x0);
                int b = (x2 - x1) * (y - y1) - (y2 - y1) * (x - x1);
                int d = (x0 - x2) * (y - y2) - (y0 - y2) * (x - x2);
                if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0)) drawPixel(x, y, c);
            }
    }
    void fillRectVGradient(int x, int y, int w, int h, uint16_t a, uint16_t b) {
        for (int j = 0; j < h; ++j) {
            int t = h > 1 ? (j * 256) / (h - 1) : 0;
            int r = (((a >> 11) & 31) * (256 - t) + ((b >> 11) & 31) * t) >> 8;
            int g = (((a >> 5) & 63) * (256 - t) + ((b >> 5) & 63) * t) >> 8;
            int bl = ((a & 31) * (256 - t) + (b & 31) * t) >> 8;
            fillRect(x, y + j, w, 1, static_cast<uint16_t>((r << 11) | (g << 5) | bl));
        }
    }
    void setTextDatum(uint8_t) {}
    void setTextSize(uint8_t s) { ts = s ? s : 1; }
    void setTextColor(uint16_t c) { tc = c; }
    int16_t drawString(const String &s, int x, int y, uint8_t = 1) {
        for (size_t n = 0; n < s.length(); ++n) {
            const unsigned char ch = static_cast<unsigned char>(s[n]);
            for (int col = 0; col < 5; ++col) {
                uint8_t bits = font[ch * 5 + col];
                for (int row = 0; row < 8; ++row, bits >>= 1)
                    if (bits & 1) fillRect(x + col * ts, y + row * ts, ts, ts, tc);
            }
            x += 6 * ts;
        }
        return static_cast<int16_t>(s.length() * 6 * ts);
    }
};

#endif
