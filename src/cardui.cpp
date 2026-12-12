// cardui.cpp - phone-style home screen and boot chooser for Launcher (Cardputer).
//
// Layout (240x135): status bar on top, 4x2 icon grid per page, page dots at the
// bottom. Page 1 holds the Launcher's own functions with their own icons; the
// following pages list the installed apps with a generic icon (colour from a
// hash of the name + two initials). Keys: , / = left/right (page turns at the
// edges), ; . = up/down, Enter = open, ` / Del = back.
//
// Everything behind an icon (SD browser, OTA, WiFi, WebUI, USB, partitions,
// settings) is the original Launcher code; only this front end is new.
#ifdef CARDUI
#include "cardui.h"

#include <globals.h>

#include "app_registry.h"
#include "cardui_fb.h"
#include "display.h"
#include "idf/idf_wifi.h"
#include "idf/launcher_platform.h"
#include "massStorage.h"
#include "mykeyboard.h"
#include "onlineLauncher.h"
#include "partitioner.h"
#include "sd_functions.h"
#include "settings.h"
#include "utils.h"
#include "webInterface.h"
#include <esp_system.h>
#include <esp_wifi.h>
#include <functional>
#include <math.h>
#include <vector>

extern String ssid;

namespace cardui {

#include "cardui_draw.inc"

// ---------------------------------------------------------------- canvas
// Frames are drawn into a full-screen RGB565 buffer (~64 KB) and pushed to the panel
// in one bulk transfer. The buffer is only held while the home screen / boot chooser
// is up and is released before any action runs. Without enough heap the UI draws
// straight to the panel, without animation.
static CardFb fb;

static bool canvasOn() {
    if (fb.px) return true;
    const size_t need = static_cast<size_t>(tftWidth) * tftHeight * 2;
    if (ESP.getMaxAllocHeap() < need + 30000) return false;
    return fb.alloc(tftWidth, tftHeight);
}

static void canvasOff() { fb.release(); }

// tft_display keeps its Arduino_GFX object protected; a pointer-to-member taken
// through a derived class is the legal way to reach it without touching the library.
struct GfxPeek : tft_display {
    static Arduino_GFX *tft_display::*member() { return &GfxPeek::_gfx; }
};
static Arduino_GFX *panelGfx() { return tft ? tft->*GfxPeek::member() : nullptr; }

static void present() {
    if (fb.px) {
        Arduino_GFX *g = panelGfx();
        if (g) g->draw16bitRGBBitmap(0, 0, fb.px, fb.W, fb.H); // one bulk SPI transfer
    }
    tft->display(false);
    vTaskDelay(1); // let the idle task (and its watchdog) run between frames
}

static void renderHome(float off, const RectF &cur, bool showCursor = true) {
    if (fb.px) drawHome(fb, off, cur, showCursor);
    else drawHome(*tft, off, cur, showCursor);
    present();
}

static float easeOut(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }

// ---------------------------------------------------------------- status polling
// ---------------------------------------------------------------- power status + LED
// One background task owns the charge guess and the WiFi signal reading (isCharging() keeps
// state between calls, so it must have a single caller). It refreshes the cached
// values every 2 s, wherever the user is - also inside SD, OTA or settings screens -
// and lights the Stamp's RGB LED green while external power is detected.
//
// Stamp-S3A (Cardputer ADV): WS2812 data on GPIO21; its power rides on GPIO38, the
// LCD backlight line, so the LED is only lit while the screen backlight is on.
#define CUI_LED_PIN 21
static volatile bool sChg = false;
static volatile int sBars = 0;

static void ledSet(bool on) { rgbLedWrite(CUI_LED_PIN, 0, on ? 60 : 0, 0); }

static int wifiBars() {
    if (!launcherWifiIsConnected()) return 0;
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) != ESP_OK) return 1;
    return barsFromRssi(ap.rssi);
}

static void statusTask(void *) {
    bool ledOn = false;
    uint8_t refresh = 0;
    for (;;) {
        sChg = isCharging();
        sBars = wifiBars();
        // Re-send now and then too: the LED loses its colour whenever the backlight
        // (its power) has been switched off.
        if (sChg != ledOn || ++refresh >= 5) {
            ledOn = sChg;
            refresh = 0;
            ledSet(ledOn);
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void startStatusTask() {
    static bool started = false;
    if (started) return;
    started = true;
    ledSet(false);
    // An app booted from here must not inherit a lit LED.
    esp_register_shutdown_handler([]() { rgbLedWrite(CUI_LED_PIN, 0, 0, 0); });
    xTaskCreate(statusTask, "CardUIStatus", 3072, nullptr, 1, nullptr);
}

static bool pollStatus() {
    int bars = sBars;
    bool changed = bars != lastBars;
    lastBars = bars;
    return changed;
}

// ---------------------------------------------------------------- input
// The press that opened something must not also count as a press inside it: wait
// until no select event has arrived for a short while (covers held keys that the
// input task keeps re-reporting) before handing over to the next screen.
static void waitRelease() {
    resetGlobals();
    uint32_t quietSince = launcherMillis();
    uint32_t start = quietSince;
    while (launcherMillis() - quietSince < 150 && launcherMillis() - start < 1500) {
        if (SelPress || EscPress) {
            resetGlobals();
            quietSince = launcherMillis();
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    resetGlobals();
}

// ---------------------------------------------------------------- actions
// Always show the scanned networks and let the user pick (the stock connectWifi()
// auto-joins a saved network without showing the list). Saved ones get a '*';
// picking one reuses the stored password inside wifiConnect().
static void wifiList() {
    displayRedStripe("Scanning...");
    std::vector<LauncherWifiAp> nets;
    int n = launcherWifiScan(nets);
    if (n < 0) {
        displayError("WiFi scan failed");
        return;
    }
    std::vector<Option> o;
    std::vector<String> seen;
    for (const LauncherWifiAp &ap : nets) {
        String name = ap.ssid.c_str();
        if (name.isEmpty()) continue;
        bool dup = false;
        for (const String &x : seen)
            if (x == name) dup = true;
        if (dup) continue;
        seen.push_back(name);
        String pw;
        bool saved = getWifiCredential(name, pw);
        int auth = static_cast<int>(ap.authmode);
        o.push_back({name + (saved ? " *" : ""), [name, auth]() { wifiConnect(name, auth); }});
    }
    o.push_back({"Hidden SSID", []() {
                     String s = keyboard("", 32, "Your SSID");
                     if (s != String(KEY_ESCAPE)) wifiConnect(s.c_str(), 8);
                 }});
    o.push_back({"Back", []() {}});
    tft->fillScreen(BGCOLOR);
    loopOptions(o);
}

static void wifiMenu() {
    if (launcherWifiIsConnected()) {
        std::vector<Option> o = {
            {"Connected: " + ssid, []() {}                     },
            {"Disconnect",         []() { launcherWifiStop(); }},
            {"Other network",      []() { wifiList(); }        },
            {"Back",               []() {}                     },
        };
        loopOptions(o);
    } else {
        wifiList();
    }
}

static void sdAction() {
    if (!sdcardMounted && !setupSdCard()) {
        displayError("Insert SD Card");
        return;
    }
    loopSD(false);
}

#if defined(SOC_USB_OTG_SUPPORTED) && !defined(DISABLE_MASS_STORAGE)
static void usbAction() {
    if (setupSdCard()) {
        MassStorage();
        tft->drawPixel(0, 0, 0);
        tft->fillScreen(BGCOLOR);
    } else {
        displayError("Insert SD Card");
    }
}
#endif

static void buildPages() {
    pages.clear();
    Page sys{"LAUNCHER", {}};
    sys.items.push_back({"SD", IC_SD, PAL[0], sdAction, sdcardMounted});
#ifndef DISABLE_OTA
    sys.items.push_back({"OTA", IC_OTA, PAL[1], []() { ota_function(); }, true});
#endif
    sys.items.push_back({"WIFI", IC_WIFI, PAL[5], wifiMenu, true});
    sys.items.push_back({"WEBUI", IC_WEB, PAL[4], []() { loopOptionsWebUi(); }, true});
#if defined(SOC_USB_OTG_SUPPORTED) && !defined(DISABLE_MASS_STORAGE)
    sys.items.push_back({"USB", IC_USB, PAL[2], usbAction, sdcardMounted});
#endif
    sys.items.push_back({"PARTS", IC_PARTS, PAL[9], []() { partList(); }, true});
    sys.items.push_back({"SETTINGS", IC_SET, CUI_RGB(0x6b, 0x72, 0x80), []() { settings_menu(); }, true});
    sys.items.push_back({"POWER", IC_POWER, PAL[3], []() { powerOff(); }, true});
    pages.push_back(sys);

    Page cur{"APPS", {}};
    for (const LauncherAppMetadata &app : launcherListInstalledApps()) {
        String label = app.label;
        String name = app.name.isEmpty() ? app.label : app.name;
        if (cur.items.size() == 8) {
            pages.push_back(cur);
            cur.items.clear();
        }
        cur.items.push_back(
            {name, IC_GENERIC, hueOf(name), [label]() { launcherShowAppActions(label.c_str()); }, true}
        );
    }
    if (!cur.items.empty()) pages.push_back(cur);

    if (curPage >= static_cast<int>(pages.size())) curPage = pages.size() - 1;
    if (curPage < 0) curPage = 0;
    int n = pages[curPage].items.size();
    if (curIdx >= n) curIdx = n - 1;
    if (curIdx < 0) curIdx = 0;
}

// ---------------------------------------------------------------- animations
static void animateTo(int fromPage, int fromIdx, int toPage, int toIdx) {
    RectF a = tileRect(fromPage, fromIdx, fromPage);
    RectF b = tileRect(toPage, toIdx, toPage);
    if (!fb.px) {
        renderHome(toPage, b);
        return;
    }
    const int frames = (fromPage != toPage) ? 8 : 5;
    for (int f = 1; f <= frames; ++f) {
        float e = easeOut(static_cast<float>(f) / frames);
        float off = fromPage + (toPage - fromPage) * e;
        // cursor rides with the page: screen position = own page position shifted by off
        RectF fa = tileRect(fromPage, fromIdx, off), fb = tileRect(toPage, toIdx, off);
        RectF c = {fa.x + (fb.x - fa.x) * e, fa.y + (fb.y - fa.y) * e, TILE, TILE};
        renderHome(off, c);
    }
    (void)a;
    (void)b;
}

static void zoom(const Item &it, const RectF &from, bool opening) {
    if (!fb.px) return;
    const int frames = 6;
    for (int f = 0; f <= frames; ++f) {
        float t = static_cast<float>(f) / frames;
        float e = easeOut(opening ? t : 1.0f - t);
        int x = static_cast<int>(from.x * (1 - e)), y = static_cast<int>(from.y * (1 - e));
        int w = static_cast<int>(from.w + (tftWidth - from.w) * e),
            h = static_cast<int>(from.h + (tftHeight - from.h) * e);
        drawHome(fb, curPage, from, !opening || f == 0);
        rrect(fb, x, y, w, h, static_cast<int>(7 * (1 - e)), it.active ? it.color : C_GREY);
        if (e < 0.6f)
            glyph(fb, it.icon, x + w / 2, y + h / 2, C_WHITE, it.active ? it.color : C_GREY, it.name);
        present();
    }
}

// ---------------------------------------------------------------- public
void applyTheme() {
    FGCOLOR = 0xFFFF;
    BGCOLOR = CUI_BG;
    ALCOLOR = CUI_ACCENT;
    odd_color = CUI_LINE;
    even_color = CUI_RGB(0x1c, 0x26, 0x48);
}

bool bootMenu() {
    if (!bootToApp) return false;
    if (launcherListInstalledApps().empty()) return false;
    String appName = launcherSelectedBootAppName();
    if (appName.isEmpty()) return false;

    canvasOn();
    int sel = 0;
    auto draw = [&]() {
        if (fb.px) drawBoot(fb, sel, appName);
        else drawBoot(*tft, sel, appName);
        present();
    };
    draw();
    launcherDelayMs(200);
    resetGlobals();
    bool result = false;
    while (true) {
        int before = sel;
        if (check(PrevPress) || check(UpPress)) sel = 0;
        if (check(NextPress) || check(DownPress)) sel = 1;
        if (check(SelPress)) {
            result = sel == 0;
            break;
        }
        if (check(EscPress)) {
            result = false;
            break;
        }
        if (sel != before) draw();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    canvasOff();
    tft->fillScreen(BGCOLOR);
    waitRelease();
    return result;
}

void homeLoop() {
    buildPages();
    pollStatus();
    canvasOn();
    const Item *opened = nullptr;
    if (cameBack && fb.px) {
        const Item &it = pages[curPage].items[curIdx];
        zoom(it, tileRect(curPage, curIdx, curPage), false);
    }
    cameBack = false;
    renderHome(curPage, tileRect(curPage, curIdx, curPage));
    waitRelease();
    returnToMenu = false;

    uint32_t statusT = launcherMillis();
    while (true) {
        const int np = pages.size();
        const int n = pages[curPage].items.size();
        int p = curPage, i = curIdx;
        int col = i % 4, row = i / 4;

        if (check(NextPress)) {
            if (col < 3 && i + 1 < n) i++;
            else if (p + 1 < np) {
                p++;
                i = row * 4;
                if (i >= static_cast<int>(pages[p].items.size())) i = pages[p].items.size() - 1;
            }
        } else if (check(PrevPress)) {
            if (col > 0) i--;
            else if (p > 0) {
                p--;
                i = row * 4 + 3;
                if (i >= static_cast<int>(pages[p].items.size())) i = pages[p].items.size() - 1;
            }
        } else if (check(UpPress)) {
            if (row > 0) i -= 4;
        } else if (check(DownPress)) {
            if (row == 0 && n > 4) i = (i + 4 < n) ? i + 4 : n - 1;
        }
        if (p != curPage || i != curIdx) {
            int fp = curPage, fi = curIdx;
            curPage = p;
            curIdx = i;
            animateTo(fp, fi, p, i);
            if (p != fp) { // a page turn: drop anything queued up during the animation
                check(SelPress);
                check(EscPress);
            }
        }

        if (check(SelPress)) {
            Item it = pages[curPage].items[curIdx];
            zoom(it, tileRect(curPage, curIdx, curPage), true);
            canvasOff();
            tft->fillScreen(BGCOLOR);
            waitRelease();
            if (it.action) it.action();
            tft->drawPixel(0, 0, 0);
            tft->fillScreen(BGCOLOR);
            returnToMenu = false;
            cameBack = true;
            (void)opened;
            return; // loop() calls homeLoop() again, which rebuilds the pages
        }
        check(EscPress); // nothing to go back to on the home screen

        if (launcherMillis() - statusT > 3000) {
            statusT = launcherMillis();
            if (pollStatus()) renderHome(curPage, tileRect(curPage, curIdx, curPage));
        }

#if defined(HAS_KEYBOARD)
        // Boot a file bound to a keyboard shortcut (Settings -> Manage shortcuts / SD "Bind to key")
        {
            keyStroke key = _getKeyPress();
            if (key.pressed && !key.enter && !key.exit_key && !key.word.empty()) {
                char pressedChar = key.word[0];
                if (pressedChar >= 'A' && pressedChar <= 'Z') pressedChar += ('a' - 'A');
                String pressedKey = String(pressedChar);
                String boundPath;
                if (sdcardMounted && getKeyBinding(pressedKey, boundPath)) {
                    canvasOff();
                    if (SDM.exists(boundPath)) {
                        updateFromSD(boundPath); // reboots on success; only returns on failure
                    } else {
                        displayError("File not found");
                        removeKeyBinding(pressedKey);
                        displayMsg(String("'") + pressedKey + "' removed");
                    }
                    tft->fillScreen(BGCOLOR);
                    returnToMenu = false;
                    return;
                }
            }
        }
#endif
        checkReboot();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

} // namespace cardui
#endif
