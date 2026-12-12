<p align="center"><img src="assets/cover.png" alt="CardUI Launcher for Cardputer ADV" width="100%"></p>

# CardUI Launcher

**[中文](#中文) · [English](#english)**

> CardUI is a new front end for **[bmorcelli/Launcher](https://github.com/bmorcelli/Launcher)** (MIT).
> Every function behind the icons — SD install, OTA, WebUI, USB mass storage, partition manager, settings, app registry — is Launcher's original code. CardUI only replaces the boot screen, the main menu and the look of the list menus.
>
> CardUI 是 **[bmorcelli/Launcher](https://github.com/bmorcelli/Launcher)**（MIT 协议）的新界面。图标背后的所有功能（SD 安装、OTA、WebUI、USB 大容量存储、分区管理、设置、应用管理）都是 Launcher 的原版代码；CardUI 只替换了开机画面、主菜单和列表菜单的样式。

<p align="center">
<img src="assets/screens/boot.png" width="32%"> <img src="assets/screens/home-system.png" width="32%"> <img src="assets/screens/home-apps.png" width="32%">
</p>

---

## 中文

### 功能
- **开机选择**：RESUME（继续运行上次的应用）或 LAUNCHER（进入主屏），没有倒计时，选了才走。没有已安装的应用时直接进主屏。右上角显示版本号。
- **手机式主屏**：每页 4×2 个图标，`,` `/` 左右移动，到边缘自动翻页；`;` `.` 上下移动；翻页、光标和打开应用都有过渡动画。
- **第 1 页是系统功能**，每个都有专属图标：SD、OTA、WIFI、WEBUI、USB、PARTS、SETTINGS、POWER。
- **APPS 页放已安装的应用**，用通用图标：底色由名字算出来，中间写两个首字母，不需要为每个应用准备图片。按 Enter 打开原版的应用菜单（启动 / 重命名 / 备份 / 删除）。
- **状态栏**：连上 WiFi 时显示 4 格信号，按信号强度亮起对应格数；不再显示电池（这块板子读不到真实的充电状态，电量百分比也不准）。
- **充电指示**：检测到外接电源时，机身 RGB 灯亮绿色（需要屏幕背光开着；用充电头时顶部开关要打开）。
- **WiFi**：先列出扫描到的网络再连接，保存过密码的网络带 `*`；连接失败时可以直接改密码（Change Password）。
- 子菜单统一换成深蓝底、蓝色圆角高亮的样式。

### 按键
| 按键 | 作用 |
|---|---|
| `,` `/` | 左 / 右（到边缘翻页） |
| `;` `.` | 上 / 下 |
| Enter | 打开 |
| `` ` `` / Del | 返回 |

### 刷机
`firmware/CardUI-Launcher-v2.4-cardputer.bin` 是合并好的完整固件，用网页刷机工具或 M5Burner 从 **0x0** 烧录。
如果设备黑屏或进不去，按住 G0 键插上 USB 线进入下载模式，再重新刷一次。

### 编译
```bash
git clone https://github.com/INLEI12138/Cardputer-ADV-CardUI.git
cd Cardputer-ADV-CardUI
git submodule update --init lib/ArduinoJson lib/Arduino_GFX lib/SensorLib lib/XPowersLib lib/DisplayDrivers
pio run -e m5stack-cardputer-cardui
```
CardUI 的代码全部包在 `#ifdef CARDUI` 里，用原来的 `m5stack-cardputer` 环境编译，得到的就是原版 Launcher。

### 改动的文件
| 文件 | 内容 |
|---|---|
| `src/cardui.h` `src/cardui.cpp` | 开机选择、主屏、动画、按键、WiFi 列表（新增） |
| `src/cardui_draw.inc` | 图标、图块、状态栏等全部绘制代码（新增） |
| `src/cardui_fb.h` | 240×135 帧缓冲，整屏一次性推送到屏幕（新增） |
| `src/main.cpp` | 开机流程和主循环接入 CardUI |
| `src/display.cpp` | 列表菜单的新样式 |
| `src/onlineLauncher.cpp` | WiFi 连接失败时可改密码 |
| `src/settings.cpp` | 读取配置后保持 CardUI 配色 |
| `boards/m5stack-cardputer/platformio.ini` | 新增 `m5stack-cardputer-cardui` 编译环境 |
| `tools/cardui-preview/` | 在电脑上渲染界面预览（用的是同一份绘制代码） |

### 致谢与协议
本项目基于 [bmorcelli/Launcher](https://github.com/bmorcelli/Launcher)（commit `acf8920`），遵循 MIT 协议，原作者的版权声明保留在 [LICENSE](LICENSE) 中。原版的说明文档见 [README-Launcher.md](README-Launcher.md)。

---

## English

### Features
- **Boot chooser** — RESUME (run the current app) or LAUNCHER (open the home screen). No countdown: nothing happens until you pick. Goes straight to the home screen when no app is installed. The version is shown in the top-right corner.
- **Phone-style home screen** — 4×2 icons per page. `,` `/` move left/right and turn the page at the edges; `;` `.` move up/down. Page turns, the cursor and opening an app are all animated.
- **Page 1 holds the system functions**, each with its own icon: SD, OTA, WIFI, WEBUI, USB, PARTS, SETTINGS, POWER.
- **APPS pages list the installed apps** with a generic icon: the colour comes from the app name and the tile shows two initials, so no artwork is needed per app. Enter opens Launcher's app menu (launch / rename / backup / delete).
- **Status bar** — four WiFi signal bars while connected, lit by signal strength. No battery readout: this board cannot read its charge state and the voltage-based percentage was misleading.
- **Charge light** — the RGB LED turns green while external power is detected (needs the backlight on; with a wall charger the top switch must be on).
- **WiFi** — always lists the scanned networks before connecting (saved ones are marked `*`); after a failed connection you can fix the password with Change Password.
- List menus use the same navy theme with a blue rounded highlight.

### Keys
| Key | Action |
|---|---|
| `,` `/` | Left / right (turns the page at the edges) |
| `;` `.` | Up / down |
| Enter | Open |
| `` ` `` / Del | Back |

### Flashing
`firmware/CardUI-Launcher-v2.4-cardputer.bin` is a merged full image. Flash it at **0x0** with a web flasher or M5Burner.
If the screen stays dark, hold G0 while plugging in USB to enter download mode and flash again.

### Building
```bash
git clone https://github.com/INLEI12138/Cardputer-ADV-CardUI.git
cd Cardputer-ADV-CardUI
git submodule update --init lib/ArduinoJson lib/Arduino_GFX lib/SensorLib lib/XPowersLib lib/DisplayDrivers
pio run -e m5stack-cardputer-cardui
```
All CardUI code sits behind `#ifdef CARDUI`; building the stock `m5stack-cardputer` environment still gives you the original Launcher.

### Changed files
| File | What |
|---|---|
| `src/cardui.h` `src/cardui.cpp` | Boot chooser, home screen, animation, input, WiFi list (new) |
| `src/cardui_draw.inc` | All drawing: icons, tiles, status bar (new) |
| `src/cardui_fb.h` | 240×135 framebuffer pushed to the panel in one bulk transfer (new) |
| `src/main.cpp` | Boot flow and main loop hand over to CardUI |
| `src/display.cpp` | New look for list menus |
| `src/onlineLauncher.cpp` | Change Password after a failed WiFi connection |
| `src/settings.cpp` | Keeps the CardUI palette after config reloads |
| `boards/m5stack-cardputer/platformio.ini` | New `m5stack-cardputer-cardui` environment |
| `tools/cardui-preview/` | Desktop preview renderer using the same drawing code |

### Credits & license
Built on [bmorcelli/Launcher](https://github.com/bmorcelli/Launcher) (commit `acf8920`), MIT License. The original copyright notice is kept in [LICENSE](LICENSE). The upstream documentation is in [README-Launcher.md](README-Launcher.md).
