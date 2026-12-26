# 开发指南（给 AI Agent / 开发助手）

本文档面向接手本项目的 AI 编码助手或新开发者，读完应能立即着手开发，且**不会损坏现有文件、不会删除必要文件**。
Generate By. Trae CN
---

## 1. 项目概述

Android 平台的 Casio 科学计算器模拟器，移植自桌面端 [CasioEmuNeo](https://github.com/Kei-Tharp/CasioEmuNeo)。
支持三款机型：**fx-991CN X**、**fx-991CN CW**、**fx-999CN CW**。

架构：NDK C++ 仿真核心（nX-U8 CPU / MMU / 外设模型）+ Kotlin UI 层（JNI 桥接）。

---

## 2. 目录结构（务必理解）

```
e:\casioemu\
├── android-app/                    ★ Android 工程，所有编译相关代码在这里
│   ├── app/src/main/
│   │   ├── cpp/                   NDK C++ 仿真核心 + JNI
│   │   │   ├── core/              仿真核心（CPU/MMU/外设）
│   │   │   │   ├── Chipset/       CPU + MMU + 中断
│   │   │   │   └── Peripheral/   Screen.cpp / Keyboard.cpp / Timer.cpp ...
│   │   │   ├── third_party/lua/  Lua 5.3.6 型号配置解释器
│   │   │   └── jni_bridge.cpp     JNI 桥接层（Kotlin 调用入口）
│   │   ├── java/com/casioemu/emu/ Kotlin UI
│   │   │   ├── EmulatorView.kt   自定义 View + 帧循环 + 触摸处理
│   │   │   ├── MainActivity.kt    主界面 + 设置弹窗 + 型号选择
│   │   │   └── EmuNative.kt       JNI 声明（native 方法）
│   │   ├── assets/models/         ★★★ 编译用机型资源（每机型一目录）
│   │   │   ├── fx991cnx/          interface.png / model.lua / rom.bin
│   │   │   ├── fx991cncw/         interface.png / model.lua / rom.bin
│   │   │   └── fx999cncw/         interface.png / model.lua / rom.bin
│   │   └── jniLibs/arm64-v8a/     编译产物 libcasioemu.so
│   ├── build_native.ps1            ★ NDK 手动编译脚本（PowerShell）
│   └── gradle/wrapper/            Gradle wrapper 配置
├── dev/                           ★ 开发参考（编译资源副本 + 反汇编，不参与编译）
│   ├── fx991cnx/                  interface.png / model.lua / rom.bin / mem-spans.txt / _disas.txt
│   ├── fx991cncw/                 interface.png / model.lua / rom.bin / _disas.txt
│   └── fx999cncw/                 interface.png / model.lua / rom.bin / _disas.txt
├── android-sdk/                   NDK / SDK（git 已忽略，勿提交）
├── tools/                         辅助工具（git 已忽略）
├── CHANGELOG.md                   ★ 修改日志（每次改动必须追加）
├── README.md                      GitHub 项目说明
└── .gitignore                     忽略规则
```

---

## 3. ★ 不可删除 / 不可损坏的文件（红线）

| 文件 | 作用 | 误删后果 |
|------|------|----------|
| `assets/models/*/rom.bin` | 机型固件，模拟器运行必需 | 该机型无法启动 |
| `assets/models/*/model.lua` | 型号配置（按键坐标/屏幕矩形） | 按键无响应或屏幕错位 |
| `assets/models/*/interface.png` | 计算器界面背景图 | 界面空白 |
| `cpp/**/*.cpp` / `*.hpp` | 仿真核心源码 | 编译失败 |
| `build_native.ps1` | NDK 编译脚本 | 无法手动编译 native |
| `dev/*/_disas.txt` | 反汇编参考 | 逆向分析失去依据（用户明确要求保留） |

**铁律：**
- 用 `git mv` 移动文件，不要用 `Remove-Item` 删。
- 修改前先 `Read` 原文件，确认上下文。
- 不要删除 `assets/models/` 下任何文件——这些是编译产物依赖。
- `.gitignore` 已忽略 `rom.bin`（根目录临时副本）和 `_*`（根目录临时文件），**子目录的不忽略**——如需加忽略规则，用 `/` 前缀只忽略根目录。

---

## 4. 构建流程

### 4.1 编译 native 库（C++ 改动后必须）

```powershell
cd e:\casioemu\android-app
e:\casioemu\android-app\build_native.ps1
```

- 输出：`app/src/main/jniLibs/arm64-v8a/libcasioemu.so`
- NDK 版本：27.2.12479018（路径见脚本第 3 行）
- 目标架构：arm64-v8a
- 编译警告（-Wreturn-type / string-plus-int）是已知项，不影响功能，无需处理。

### 4.2 构建 APK

```powershell
# gradle wrapper 的 gradlew.bat 不存在，用本地 gradle 8.9 直接调用
& "C:\Users\xysixQ\.gradle\wrapper\dists\gradle-8.9-bin\78qddjpeqn5v6yec3xb8kv9ca\gradle-8.9\bin\gradle.bat" -p e:\casioemu\android-app :app:assembleDebug
```

- 输出：`app/build/outputs/apk/debug/app-debug.apk`

### 4.3 安装到真机

```powershell
adb devices                      # 确认设备在线
adb install -r e:\casioemu\android-app\app\build\outputs\apk\debug\app-debug.apk
```

---

## 5. 关键模块说明

### 5.1 Screen.cpp（点阵渲染）

文件：`cpp/core/Peripheral/Screen.cpp`

- `Frame()` 每帧渲染点阵。
- `screen_mode` 4/6 → `clear_dots=true`（固件清屏）；5 → `clear_dots=false`（正常显示）。
- CLASSWIZ_II（999 系）独立 `lcd_bitmap` 图层，由 Kotlin `EmulatorView.onDraw()` 叠加在 `framebuffer` 之上。
- **off 像素颜色**：当前恒为淡蓝 `0xFFF5E4D6`（`lcd_bg_transparent=true` 时），不随点阵状态变化——确保背景底色常驻不闪。
- 常量：`N_ROW=63`、`OFFSET=32`、`ROW_SIZE_DISP=24`（999/991CW 系）。

### 5.2 EmulatorView.kt（触摸 + 渲染合成）

文件：`java/com/casioemu/emu/EmulatorView.kt`

- `Choreographer` 驱动帧循环：`step()` → `render()`（framebuffer）→ `renderLcd()`（lcd_bitmap）→ `invalidate()`。
- `onDraw()`：先画 `bitmap`（framebuffer 背景），再按 `lcd_rect` 缩放画 `lcdBitmap`（点阵层）。
- 触摸：`ACTION_DOWN` / `ACTION_POINTER_DOWN` 时调用 `vibrate()`（40ms，振幅 255）。
- 多点触控：`activePointers` 用 pointerId 跟踪，`pushActivePointers()` 同步到 native。

### 5.3 model.lua（机型配置）

文件：`assets/models/<model>/model.lua`

- `rsd_interface`：背景图区域 `{x, y, w, h, ?, ?}`
- `rsd_lcd_rect`：玻璃区（点阵层叠加位置）`{x, y, w, h}`
- `keys` 数组：每键 `{x, y, w, h, keycode, label}`
- 改按键位置：改 `keys` 里的 x/y。
- 改玻璃位置：改 `rsd_lcd_rect` 的 x/y（注意保持底部间距）。

### 5.4 StandbyControl.cpp（待机/关机）

文件：`cpp/core/Peripheral/StandbyControl.cpp`

- 写 `SBYCON` → `Chipset::Halt()`（RM_HALT）。
- 写特定序列（999 走 F312 双字节 0x5A/0x3C）→ `Chipset::Stop()`（RM_STOP）。
- **自动待机和手动关机（SHIFT+AC）都进 RM_STOP**，无法用 `run_mode` 区分，只能看点阵内容。

---

## 6. 常见任务操作指南

### 6.1 调按键位置
改 `assets/models/fx999cncw/model.lua` 的 `keys` 数组坐标 → 无需重编译 native → 直接构建 APK（model.lua 是 assets 资源，gradle 自动打包）。

### 6.2 调玻璃区位置
改 `rsd_lcd_rect`。注意：`x+w` 和 `y+h` 要保持，改 x/y 同时调整 w/h 维持底部对齐。

### 6.3 改 off 像素颜色
`Screen.cpp` Frame() 里 `lcd_bitmap` 渲染循环的 `px` 赋值处。

### 6.4 加震动
`EmulatorView.kt` 的 `vibrate()` 方法。已在 ACTION_DOWN / ACTION_POINTER_DOWN 调用。

### 6.5 新增机型
1. 在 `assets/models/` 新建 `<modelid>/` 目录，放 `interface.png` / `model.lua` / `rom.bin`。
2. `MainActivity.copyModelsFromAssets()` 会自动从 assets 复制到内部存储。
3. `MainActivity.showModelPicker()` 自动列出 `assets/models/` 下所有目录。

---

## 7. 工作守则（给 AI 助手）

1. **先读后改**：任何文件修改前，必须用 `Read` 获取最新内容。
2. **改动最小化**：只改需求涉及的行，不顺手"优化"无关代码。
3. **编译验证**：C++ 改动后必须跑 `build_native.ps1`；Kotlin/资源改动必须跑 gradle 构建。
4. **真机验证**：能装真机就装真机，确认行为符合需求。
5. **CHANGELOG 必写**：每次改动追加到 `CHANGELOG.md` 末尾，注明日期、需求、改动文件。
6. **不主动提交**：除非用户明确说"推 GitHub"，否则只在本地改 + 构建。
7. **临时文件清理**：测试截图、脚本用完即删，或放根目录并确保被 `.gitignore` 忽略。

---

## 8. 已知坑

- **gradle wrapper 缺失**：`gradlew.bat` 不存在，用本地 gradle 8.9 全路径调用（见 4.2）。
- **NDK 路径**：`build_native.ps1` 里写死 `e:/casioemu/android-sdk/...`，如迁移目录需同步改。
- **点阵 off 像素逻辑**：历史上反复改动（IsStopped / clear_dots / ever_had_dots），当前定为"恒淡蓝"——如需再改，先读 CHANGELOG 第二十二~二十七次条目了解演变。
- **999 待机/关机同态**：都 RM_STOP，区分要靠点阵内容，不要假设 `IsStopped()` = 关机。
