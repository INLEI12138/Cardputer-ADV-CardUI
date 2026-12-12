// cardui.h - phone-style UI for the Cardputer build of Launcher.
// Replaces the boot screen and the main menu; every function screen behind
// the icons is still the original Launcher code.
#ifndef __CARDUI_H
#define __CARDUI_H
#ifdef CARDUI
#include <stdint.h>

// RGB888 -> RGB565
#define CUI_RGB(r, g, b) (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))

#define CUI_BG_TOP CUI_RGB(0x23, 0x40, 0xa8)
#define CUI_BG_BOT CUI_RGB(0x0b, 0x10, 0x22)
#define CUI_BG CUI_RGB(0x0d, 0x12, 0x20) // flat background for list screens
#define CUI_ACCENT CUI_RGB(0x2f, 0x6b, 0xff)
#define CUI_SUB CUI_RGB(0xc9, 0xd3, 0xff)
#define CUI_HILITE CUI_RGB(0xff, 0xe2, 0x7a)
#define CUI_LINE CUI_RGB(0x2a, 0x34, 0x55)
#define CUI_CHARGE CUI_RGB(0x3d, 0xdc, 0x6a)

#define CARDUI_VERSION "v2.4"

namespace cardui {
// Sets the global Launcher colours to the CardUI palette (used by list/menu screens).
void applyTheme();
// Background task: charge guess + WiFi signal every 2 s, green LED while on external power.
void startStatusTask();
// Boot chooser. Returns true when the user picks RESUME (boot the current app),
// false for LAUNCHER. Returns false at once when there is no app to resume.
bool bootMenu();
// Home screen loop; returns after one action so loop() can call it again.
void homeLoop();
} // namespace cardui

#endif
#endif
