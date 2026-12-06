// cardui_draw.inc - drawing code shared by the firmware and the host preview.
// Included inside namespace cardui; needs tftWidth/tftHeight and String.

// ---------------------------------------------------------------- palette
static const uint16_t PAL[12] = {
    CUI_RGB(0x2f, 0x6b, 0xff),
    CUI_RGB(0x12, 0xa8, 0x73),
    CUI_RGB(0xf0, 0xa0, 0x20),
    CUI_RGB(0xe5, 0x40, 0x2f),
    CUI_RGB(0x7c, 0x4d, 0xff),
    CUI_RGB(0x0e, 0xa5, 0xe9),
    CUI_RGB(0xe2, 0x3d, 0x8b),
    CUI_RGB(0x15, 0x92, 0x4a),
    CUI_RGB(0xf9, 0x73, 0x16),
    CUI_RGB(0x0f, 0x76, 0x6e),
    CUI_RGB(0xa8, 0x55, 0xf7),
    CUI_RGB(0xc0, 0x26, 0x2d),
};
static const uint16_t C_WHITE = 0xFFFF;
static const uint16_t C_SHADOW = CUI_RGB(0x0c, 0x14, 0x3c);
static const uint16_t C_TXTSHADOW = CUI_RGB(0x08, 0x0c, 0x20);
static const uint16_t C_DOT = CUI_RGB(0x8a, 0x99, 0xd0);
static const uint16_t C_GREY = CUI_RGB(0x4b, 0x55, 0x63);

enum Icon : uint8_t {
    IC_SD,
    IC_OTA,
    IC_WIFI,
    IC_WEB,
    IC_USB,
    IC_PARTS,
    IC_SET,
    IC_POWER,
    IC_GRID,
    IC_GENERIC
};

static uint16_t hueOf(const String &name) {
    uint32_t h = 7;
    for (size_t i = 0; i < name.length(); ++i) h = h * 31u + static_cast<uint8_t>(name[i]);
    return PAL[h % 12];
}

static bool isSep(char c) { return c == ' ' || c == '_' || c == '-' || c == '.'; }

static String initialsOf(const String &n) {
    String a;
    char prev = 0;
    for (size_t i = 0; i < n.length(); ++i) {
        char c = n[i];
        if (isSep(c)) {
            prev = c;
            continue;
        }
        bool start =
            (prev == 0) || isSep(prev) || (isupper((unsigned char)c) && islower((unsigned char)prev));
        if (start && a.length() < 2) a += c;
        prev = c;
    }
    if (a.length() < 2) {
        a = "";
        for (size_t i = 0; i < n.length() && a.length() < 2; ++i)
            if (isalnum((unsigned char)n[i])) a += n[i];
    }
    a.toUpperCase();
    return a;
}

// ---------------------------------------------------------------- model
struct Item {
    String name;
    uint8_t icon;
    uint16_t color;
    std::function<void()> action;
    bool active;
};
struct Page {
    String title;
    std::vector<Item> items;
};
static std::vector<Page> pages;

struct RectF {
    float x, y, w, h;
};

static int curPage = 0;
static int curIdx = 0;
static bool cameBack = false; // an action just returned: play the close animation
static int lastBat = -1;
static bool lastChg = false;
static bool lastWifi = false;

// ---------------------------------------------------------------- primitives
template <class G> static void rrect(G &g, int x, int y, int w, int h, int r, uint16_t c) {
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r <= 0) {
        g.fillRect(x, y, w, h, c);
        return;
    }
    g.fillRect(x + r, y, w - 2 * r, h, c);
    g.fillRect(x, y + r, r, h - 2 * r, c);
    g.fillRect(x + w - r, y + r, r, h - 2 * r, c);
    g.fillCircle(x + r, y + r, r, c);
    g.fillCircle(x + w - r - 1, y + r, r, c);
    g.fillCircle(x + r, y + h - r - 1, r, c);
    g.fillCircle(x + w - r - 1, y + h - r - 1, r, c);
}

template <class G> static void rrStroke(G &g, int x, int y, int w, int h, int r, uint16_t c) {
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    g.fillRect(x + r, y, w - 2 * r, 1, c);
    g.fillRect(x + r, y + h - 1, w - 2 * r, 1, c);
    g.fillRect(x, y + r, 1, h - 2 * r, c);
    g.fillRect(x + w - 1, y + r, 1, h - 2 * r, c);
    auto plot = [&](int dx, int dy) {
        g.drawPixel(x + r - dx, y + r - dy, c);
        g.drawPixel(x + w - 1 - r + dx, y + r - dy, c);
        g.drawPixel(x + r - dx, y + h - 1 - r + dy, c);
        g.drawPixel(x + w - 1 - r + dx, y + h - 1 - r + dy, c);
    };
    int f = 1 - r, ddx = 1, ddy = -2 * r, px = 0, py = r;
    plot(0, r);
    plot(r, 0);
    while (px < py) {
        if (f >= 0) {
            py--;
            ddy += 2;
            f += ddy;
        }
        px++;
        ddx += 2;
        f += ddx;
        plot(px, py);
        plot(py, px);
    }
}

// align: 0 left, 1 centre, 2 right. Built-in 6x8 font.
template <class G>
static void
text(G &g, const String &s, int x, int y, uint16_t c, uint8_t size = 1, int align = 0, bool shadow = false) {
    int w = static_cast<int>(s.length()) * 6 * size - size;
    if (align == 1) x -= w / 2;
    else if (align == 2) x -= w;
    g.setTextDatum(0);
    g.setTextSize(size);
    if (shadow) {
        g.setTextColor(C_TXTSHADOW);
        g.drawString(s, x + 1, y + 1);
    }
    g.setTextColor(c);
    g.drawString(s, x, y);
}

static String fit(const String &s, int maxPx, uint8_t size = 1) {
    int maxChars = maxPx / (6 * size);
    if (static_cast<int>(s.length()) <= maxChars) return s;
    if (maxChars < 2) return s.substring(0, maxChars);
    return s.substring(0, maxChars - 1) + ".";
}

// Upper wedge (+-50 degrees around "up") of a ring centred on (cx, cy): the WiFi arcs.
template <class G> static void wedgeRing(G &g, int cx, int cy, int rin, int rout, uint16_t c) {
    const int in2 = rin * rin, out2 = rout * rout + rout;
    for (int dy = -rout; dy < 0; ++dy)
        for (int dx = -rout; dx <= rout; ++dx) {
            int d2 = dx * dx + dy * dy;
            if (d2 < in2 || d2 > out2) continue;
            if (abs(dx) * 100 > -dy * 119) continue;
            g.drawPixel(cx + dx, cy + dy, c);
        }
}

// ---------------------------------------------------------------- icons
// Glyphs live within +-9 px of (cx, cy) on a 30 px tile. w = glyph, k = tile.
template <class G>
static void glyph(G &g, uint8_t id, int cx, int cy, uint16_t w, uint16_t k, const String &name) {
    switch (id) {
        case IC_SD:
            g.fillRect(cx - 7, cy - 9, 14, 18, w);
            g.fillTriangle(cx + 7, cy - 10, cx + 2, cy - 10, cx + 7, cy - 5, k);
            for (int i = 0; i < 4; ++i) g.fillRect(cx - 5 + i * 3, cy - 7, 2, 4, k);
            break;
        case IC_OTA:
            g.fillCircle(cx - 4, cy + 1, 5, w);
            g.fillCircle(cx + 2, cy - 2, 6, w);
            g.fillCircle(cx + 7, cy + 2, 4, w);
            g.fillRect(cx - 4, cy + 1, 11, 6, w);
            g.fillRect(cx, cy - 4, 2, 6, k);
            g.fillTriangle(cx - 3, cy + 1, cx + 4, cy + 1, cx + 1, cy + 5, k);
            break;
        case IC_WIFI:
            wedgeRing(g, cx, cy + 6, 11, 13, w);
            wedgeRing(g, cx, cy + 6, 6, 8, w);
            g.fillCircle(cx, cy + 5, 2, w);
            break;
        case IC_WEB:
            g.fillCircle(cx, cy, 9, w);
            g.fillCircle(cx, cy, 7, k);
            g.fillEllipse(cx, cy, 4, 8, w);
            g.fillEllipse(cx, cy, 2, 6, k);
            g.fillRect(cx - 8, cy - 1, 17, 2, w);
            g.fillRect(cx - 1, cy - 8, 2, 17, w);
            break;
        case IC_USB:
            g.fillRect(cx - 1, cy - 6, 3, 13, w);
            g.fillTriangle(cx + 1, cy - 11, cx - 3, cy - 5, cx + 5, cy - 5, w);
            g.fillCircle(cx + 1, cy + 8, 2, w);
            for (int t = 0; t < 2; ++t) {
                g.drawLine(cx, cy + 3 + t, cx - 5, cy - 1 + t, w);
                g.drawLine(cx + 2, cy + 1 + t, cx + 7, cy - 3 + t, w);
            }
            g.fillRect(cx - 7, cy - 3, 3, 3, w);
            g.fillCircle(cx + 7, cy - 4, 2, w);
            break;
        case IC_PARTS:
            g.fillRect(cx - 9, cy - 8, 18, 4, w);
            g.fillRect(cx - 9, cy - 2, 12, 4, w);
            g.fillRect(cx - 9, cy + 4, 15, 4, w);
            break;
        case IC_SET:
            for (int i = 0; i < 8; ++i) {
                float a = i * 0.785398f;
                g.fillCircle(
                    cx + static_cast<int>(roundf(cosf(a) * 7.5f)),
                    cy + static_cast<int>(roundf(sinf(a) * 7.5f)),
                    2,
                    w
                );
            }
            g.fillCircle(cx, cy, 6, w);
            g.fillCircle(cx, cy, 2, k);
            break;
        case IC_POWER:
            g.fillCircle(cx, cy + 1, 9, w);
            g.fillCircle(cx, cy + 1, 7, k);
            g.fillRect(cx - 3, cy - 10, 7, 8, k);
            g.fillRect(cx - 1, cy - 10, 3, 10, w);
            break;
        case IC_GRID:
            for (int i = 0; i < 2; ++i)
                for (int j = 0; j < 2; ++j) rrect(g, cx - 8 + i * 9, cy - 8 + j * 9, 7, 7, 2, w);
            break;
        default: text(g, initialsOf(name), cx + 1, cy - 7, w, 2, 1); break;
    }
}

template <class G> static void tile(G &g, const Item &it, int x, int y, bool sel, int size = 30) {
    int s = size + (sel ? 2 : 0);
    int tx = x - (sel ? 1 : 0), ty = y - (sel ? 1 : 0);
    uint16_t col = it.active ? it.color : C_GREY;
    rrect(g, tx, ty + 2, s, s, 7, C_SHADOW);
    rrect(g, tx, ty, s, s, 7, col);
    glyph(g, it.icon, tx + s / 2, ty + s / 2, C_WHITE, col, it.name);
}

// ---------------------------------------------------------------- layout
static const int TILE = 30;
static int cellW() { return tftWidth / 4; }
static int rowY(int r) { return r ? 68 : 16; }
static RectF tileRect(int p, int i, float off) {
    int c = i % 4, r = i / 4;
    return {
        (p - off) * tftWidth + c * cellW() + (cellW() - TILE) / 2.0f, static_cast<float>(rowY(r)), TILE, TILE
    };
}

template <class G> static void background(G &g) {
    g.fillRectVGradient(0, 0, tftWidth, tftHeight, CUI_BG_TOP, CUI_BG_BOT);
}

template <class G> static void statusBar(G &g, const String &title) {
    text(g, title, 4, 2, C_WHITE, 1, 0, true);
    const int bx = tftWidth - 18;
    uint16_t bc = C_WHITE;
    // battery
    g.fillRect(bx, 2, 13, 1, bc);
    g.fillRect(bx, 8, 13, 1, bc);
    g.fillRect(bx, 2, 1, 7, bc);
    g.fillRect(bx + 12, 2, 1, 7, bc);
    g.fillRect(bx + 13, 4, 2, 3, bc);
    int bat = lastBat < 0 ? 0 : lastBat;
    int fw = (9 * bat + 50) / 100;
    if (fw < 1 && bat > 0) fw = 1;
    g.fillRect(bx + 2, 4, fw, 3, lastChg ? CUI_CHARGE : bc);
    if (lastBat > 0) text(g, String(lastBat) + "%", bx - 3, 2, C_WHITE, 1, 2, true);
    // wifi, only when connected
    if (lastWifi) {
        int wx = bx - 37;
        wedgeRing(g, wx, 9, 6, 7, C_WHITE);
        wedgeRing(g, wx, 9, 2, 3, C_WHITE);
        g.fillRect(wx, 8, 1, 2, C_WHITE);
    }
}

template <class G> static void dots(G &g, float off) {
    int n = pages.size();
    if (n < 2) return;
    int total = 0;
    for (int i = 0; i < n; ++i) total += (fabsf(off - i) < 0.5f ? 10 : 4) + 6;
    int x = tftWidth / 2 - (total - 6) / 2;
    for (int i = 0; i < n; ++i) {
        bool on = fabsf(off - i) < 0.5f;
        int w = on ? 10 : 4;
        rrect(g, x, tftHeight - 11, w, 4, 2, on ? C_WHITE : C_DOT);
        x += w + 6;
    }
}

template <class G> static void drawHome(G &g, float off, const RectF &cur, bool showCursor) {
    background(g);
    for (int p = 0; p < static_cast<int>(pages.size()); ++p) {
        if (fabsf(p - off) >= 1.0f) continue;
        const auto &items = pages[p].items;
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            RectF r = tileRect(p, i, off);
            if (r.x < -TILE - 4 || r.x > tftWidth + 4) continue;
            bool sel = showCursor && p == curPage && i == curIdx;
            tile(g, items[i], static_cast<int>(r.x), static_cast<int>(r.y), sel);
            text(
                g,
                fit(items[i].name, cellW() - 2),
                static_cast<int>(r.x) + TILE / 2,
                static_cast<int>(r.y) + TILE + 4,
                sel ? CUI_HILITE : C_WHITE,
                1,
                1,
                true
            );
        }
    }
    if (showCursor) {
        int cx = static_cast<int>(roundf(cur.x)), cy = static_cast<int>(roundf(cur.y));
        rrStroke(g, cx - 4, cy - 4, TILE + 8, TILE + 8, 10, C_WHITE);
        rrStroke(g, cx - 3, cy - 3, TILE + 6, TILE + 6, 9, C_WHITE);
    }
    int pi = static_cast<int>(roundf(off));
    if (pi < 0) pi = 0;
    if (pi >= static_cast<int>(pages.size())) pi = pages.size() - 1;
    statusBar(g, pages.empty() ? String("LAUNCHER") : pages[pi].title);
    dots(g, off);
}


template <class G> static void drawBoot(G &g, int sel, const String &appName) {
    background(g);
    text(g, "BOOT", tftWidth / 2, 4, C_WHITE, 1, 1, true);
    text(g, CARDUI_VERSION, tftWidth - 4, 4, C_DOT, 1, 2);
    const int cw = (tftWidth - 32) / 2, ch = 86, cy = 19;
    for (int i = 0; i < 2; ++i) {
        int cx = 10 + i * (cw + 12);
        bool on = sel == i;
        rrect(g, cx, cy, cw, ch, 9, on ? CUI_RGB(0x3a, 0x55, 0xb8) : CUI_RGB(0x12, 0x1b, 0x45));
        if (on) {
            rrStroke(g, cx, cy, cw, ch, 9, C_WHITE);
            rrStroke(g, cx + 1, cy + 1, cw - 2, ch - 2, 8, C_WHITE);
        }
        Item it = i == 0 ? Item{appName, IC_GENERIC, hueOf(appName), nullptr, true}
                         : Item{"LAUNCHER", IC_GRID, CUI_RGB(0x3b, 0x5b, 0xdb), nullptr, true};
        tile(g, it, cx + cw / 2 - TILE / 2, cy + 10, false);
        text(g, i == 0 ? "RESUME" : "LAUNCHER", cx + cw / 2, cy + 50, C_WHITE, 1, 1, true);
        text(
            g,
            i == 0 ? fit(appName, cw - 10) : String("HOME"),
            cx + cw / 2,
            cy + 66,
            on ? CUI_HILITE : CUI_SUB,
            1,
            1,
            true
        );
    }
    text(g, "< >  SELECT     ENTER  OK", tftWidth / 2, tftHeight - 13, CUI_SUB, 1, 1);
}

