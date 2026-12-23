# CasioEmu Android 移植修改日志

## 项目梗概

将原版 CasioEmuNeo（基于 SDL 的桌面计算器模拟器）逆向移植到 Android 平台。
核心架构：NDK C++ 仿真核心（nX-U8 指令集 CPU、MMU、外设模型）剥离 SDL 依赖，
渲染到 RGBA 内存缓冲区，Kotlin 层通过 JNI 桥接，使用原生 View 显示合成画面。
UI 沿用原版"背景图片 + 按钮坐标定位"方案，支持 fx-991CN X / fx-991CN CW 型号。

---

## 修改历史

### 2026-12-23 初版移植

**需求：** 逆向项目，移植到安卓，UI 用图片+按钮定位，自建设置界面选择型号。

**改动：**
- 新建 `android-app/` 工程，NDK C++ 核心剥离 SDL 依赖
- `jni_bridge.cpp`：JNI 桥接层，暴露 create/step/render/touch 等接口
- `EmulatorView.kt`：自定义 View，Choreographer 驱动帧循环
- `MainActivity.kt` / `SettingsActivity.kt`：主界面 + 型号选择设置
- `CMakeLists.txt`：NDK 编译配置，stb_image 解码背景图
- 从 assets 复制型号文件到内部存储

---

### 16KB 对齐修复

**需求：** libcasioemu.so 不符合 16KB 对齐，ELF 检查失败。

**改动：**
- `CMakeLists.txt`：链接选项加 `-Wl,-z,max-page-size=16384`
- readelf 验证 LOAD 段 Align 0x4000

---

### 状态栏空白 + 背景图乱码修复

**需求：** 顶部空出状态栏区域，背景图片是乱的。

**改动：**
- `MainActivity.kt`：布局改为 FrameLayout，设置按钮悬浮
- `Emulator.cpp`：stb_image RGBA 解码统一为小端 `0xAABBGGRR` 格式
- `EmulatorView.kt`：修正坐标变换矩阵

---

### 状态图标变方块修复

**需求：** LCD 上方那排图标整个方块变深色，正常是只有图标变深。

**改动：**
- `Emulator.cpp` `CompositeFrame()`：保留 PNG alpha 通道，先填白色再按 alpha 混合
- 不再强制 alpha=0xFF

---

### 横竖屏适配 + 平板分辨率

**需求：** 适配横竖屏，平板分辨率。

**改动：**
- `MainActivity.kt`：平板横屏、手机竖屏自动切换
- `EmulatorView.kt`：等比缩放居中显示

---

### 版本号自动递增

**需求：** 每次构建版本号递增。

**改动：**
- `app/build.gradle`：`version.counter` 文件自动递增 versionCode/versionName

---

### 多点触控支持

**需求：** 增加多点触控支持。

**改动：**
- `EmulatorView.kt`：`SparseArray<IntArray>` 跟踪多 pointer 坐标
- `Keyboard.cpp`：新增 `UpdatePressed(const int *coords, int count)` 批量增量按键更新
- 避免全量 release 导致多键同时按下时按键丢失

---

### 自检模式进入修复

**需求：** 同时按开机+SHIFT+AC+7 会卡住，恢复真机进入自检模式。

**问题分析：** 多点触控依次传递按键导致 Reset 时其他键未按下。

**改动：**
- `EmulatorView.kt`：每次触摸事件批量传递所有活跃手指坐标
- `Keyboard.cpp` `UpdatePressed`：延迟执行开机键 Reset，确保多键同步
- `Keyboard.cpp`：Reset 后基于当前 pressed 状态重新计算键盘状态
- 非 real_hardware 模式下设置 `keyboard_ready_emu` 就绪信号

---

### CNCW LCD 乱像素修复

**需求：** CNCW 的 LCD 显示异常。

**改动：**
- `Screen.cpp`：`new uint8_t[]` 加 `memset` 零初始化
- `ink_alpha_off` 加上界截断防溢出

---

### 状态栏自动隐藏修复（第一轮）

**需求：** 状态栏仍旧隐藏。

**改动：**
- 主题从 `Theme.NoTitleBar.Fullscreen` 改为 `Theme.Material.NoActionBar`
- 移除 `FLAG_FULLSCREEN` 标志

---

### 状态栏自动隐藏修复（第二轮）+ LCD 文字深度 + 自检按键 + 长按重复

**需求：**
1. 程序注册成全屏应用导致系统自动隐藏状态栏
2. 进入自检画面后按任何键没反应，按开机键闪一下屏幕
3. CNCW 输入文字太浅
4. 长按一个键没有像实机一样的连续触发

**改动：**

1. **状态栏隐藏：**
   - `MainActivity.kt`：移除 `enableFullscreen()` 方法及所有全屏 flag（`FLAG_LAYOUT_NO_LIMITS`、`SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN` 等）

2. **LCD 文字过浅：**
   - `Screen.cpp`：`ink_alpha_on` 基准从 `20 + contrast*16` 提升到 `120 + contrast*16`
   - case 6 覆盖值从 `80/20` 提升到 `200/30`

3. **自检模式按键无反应：**
   - `Keyboard.cpp` `Initialise()`：添加 `input_filter = 0xFF` 初始化（该变量此前从未初始化，默认为 0 时 `has_input` 永远不触发，键盘中断无法产生）
   - 添加 `has_input = 0` 初始化

4. **长按 key repeat：**
   - `EmulatorView.kt`：添加 `Handler` + `Runnable`，单指按下 500ms 后每 150ms 自动 release+press 循环
   - 多指触控时不启用 repeat
   - `release()` 时清理回调

---

### 本轮修改（2026-12-23 最新）

**需求：**
1. 每个按钮触摸识别区域扩大一点
2. 按任何键的时候加深那个键按钮
3. 进入自检之后按任何键还是没反应，看实机怎么实现的
4. 创建修改日志

**改动：**

1. **触摸区域扩大：**
   - `Keyboard.cpp`：添加 `HITBOX_PAD = 6` 常量
   - `PressAt()` 和 `UpdatePressed()` 命中检测区域四周各扩大 6 像素

2. **按钮按下高亮：**
   - `Keyboard.cpp` `ComposeOverlay()`：高亮色从黑色 alpha=127 改为深色(40,40,40) alpha=160，stuck 状态为红色(180,0,0)
   - `Chipset.hpp/cpp`：新增 `ComposeOverlay()` 方法转发给键盘
   - `Emulator.cpp` `CompositeFrame()`：在 `chipset.Frame()` 后调用 `chipset.ComposeOverlay()`
   - **关键修复：** `ComposeOverlay` 此前已定义但从未被调用

3. **自检模式按键诊断：**
   - `Keyboard.cpp`：添加 `__android_log_print` 日志
   - `UpdatePressed()` 每 30 次调用输出一次键盘状态（has_input/input_filter/keyboard_in/keyboard_out）
   - `RecalculateKI()` 每 5000 次调用输出一次矩阵扫描状态
   - 通过 logcat `CasioEmu-KB` tag 观察固件实际扫描行为

---

### gwp_asan TLS 冲突修复（2026-12-23 关键突破）

**需求：** 解决 NDK 编译生成的 libcasioemu.so 无法加载的问题（dlopen failed: TLS symbol using IE access model）。

**问题根因：**
- 使用 `-lc` 链接时，链接器优先拉入静态 `libc.a` 中的目标文件
- `libc.a` 包含 bionic 的 gwp_asan 初始化代码，其中有一个 TLS 局部变量 `_ZZN8gwp_asan15getThreadLocalsEvE6Locals`
- 该 TLS 变量以 IE（Initial Executable）访问模型引用自身，Android linker 拒绝共享库自引用 TLS IE 模型
- 导致 dlopen 直接失败，应用无法启动

**多次尝试：**
- `--exclude-libs,ALL`：排除静态库符号导出，无效
- `--gc-sections` + `--undefined=getauxval`：过度删除代码，导致静态初始化段错误（pc 在 getauxval+28）
- `--wrap` 包装 gwp_asan 函数：无效
- `-fno-sanitize=all`：禁用 sanitizer，无效
- `-static-libstdc++`：静态链接 libc++，gwp_asan 代码仍从 libc.a 拉入
- 二进制修补 ELF：清除 DT_FLAGS 的 STATIC_TLS 位 + 将 TLS_TPREL64 重定位改为 NONE，能加载但 gwp_asan 初始化代码段错误

**最终解决方案：**
- 使用 `-l:libc.so` 显式指定共享库文件名，强制链接器使用 `libc.so` 而非 `libc.a`
- 使用 `-Wl,-Bdynamic` 确保所有库以动态方式链接
- 使用 `-nostdlib++` 阻止 clang 自动链接 C++ 运行时，改为显式 `-l:libc++_shared.so`
- 结果：gwp_asan 符号从 .so 中完全消失（0 个），TLS_TPREL 重定位消失，STATIC_TLS 标志消失
- `getauxval` 从静态定义变为未定义符号（U），由 libc.so 在运行时解析
- 不再需要任何二进制修补

**改动文件：**
- `build_native.ps1`：链接命令改为显式共享库列表
- `EmuNative.kt`：先 `System.loadLibrary("c++_shared")` 再 `System.loadLibrary("casioemu")`
- `jni_bridge.cpp`：移除 gwp_asan 存根函数（不再需要）

---

### 修复多键同按"锁键"问题（2026-12-23）

**需求：** 用户报告 shift+AC+开机+7 同时按会"锁7"，shift+开机+7 同时按会"锁shift"。

**根因分析：**
- 在非 `real_hardware` 模式下（大多数计算器型号），`Keyboard::UpdatePressed()` 和 `Keyboard::ReleaseAll()` 在按键状态变化时，只更新 emu 寄存器（`keyboard_in_emu`/`keyboard_out_emu`），**不调用 `RecalculateKI()`**。
- 当固件进入自检模式后，通过 KO/KI 键盘矩阵扫描检测按键时，`keyboard_in` 矩阵结果没有被同步更新，固件读到的是过时的按键状态，导致某个键一直被"锁定"。
- emu 寄存器的 `break` 只报告第一个 pressed 的按钮，多键同按时固件只能看到其中一个，进一步加剧了状态不一致。

**修复：**
- `Keyboard::UpdatePressed()`：非 real_hardware 分支末尾添加 `RecalculateGhost()` 调用
- `Keyboard::ReleaseAll()`：非 real_hardware 分支末尾添加 `RecalculateGhost()` 调用
- `RecalculateGhost()` 内部会调用 `RecalculateKI()`，确保矩阵扫描状态与当前 pressed 状态实时同步

**改动文件：**
- `Keyboard.cpp`：`UpdatePressed()` 和 `ReleaseAll()` 的非 real_hardware 分支添加 `RecalculateGhost()`

---

### 修复多点触控"锁键"问题（2026-12-23 第二次）

**需求：** 用户报告 shift+AC+开机+7 同时按锁 7，shift+开机+7 同时按锁 shift，AC 也可能被锁（UI 保持高亮）。上一轮 RecalculateGhost 修复对 cw 型号无效（cw 是 real_hardware 模式，本来就调用 RecalculateGhost）。

**根因分析：**
- Android 系统可能将"手指抬起"事件（ACTION_POINTER_UP）合并/丢弃到后续的 ACTION_MOVE 中。
- 原代码只在 UP 事件里移除对应的 pointerId，一旦 UP 事件被合并，该 pid 就残留在 `activePointers` 里，带着旧坐标。
- 之后每次 `pushActivePointers` 都把这个"幽灵手指"推给原生层，对应按钮永远 `pressed=true`，UI 上保持高亮——就是"锁键"。
- 锁哪个键取决于哪次抬起被合并，所以有时是 7、有时 shift、有时 AC。

**修复：**
- `EmulatorView.kt`：新增 `reconcileActivePointers(event)`，每次 MOVE / UP / DOWN 事件都用事件中实际存在的 pointerId 对账 `activePointers`，清除不在事件中的幽灵 pid。
- DOWN/POINTER_DOWN 改为遍历事件所有 pointer 添加（防止批量 DOWN 丢失）。
- `Keyboard.cpp`：`UpdatePressed`/`ReleaseAll` 添加按键位图诊断日志（`CasioEmu-KB` tag），便于后续定位。

### 修复多点触控"锁键"问题（2026-12-23 第三次）

**需求：** 用户报告锁键仍然存在（7/shift/AC 都可能被锁，UI 保持高亮）。

**日志诊断结果（CasioEmu-KB）：**
- 日志显示 `count=8` 但只有 4 个真实手指坐标，后 4 个 touch 坐标是垃圾值 `(-1948482784,-1275068295)`、`(1684957538,842691173)`。
- 18 秒后 `has_input=0x24` 仍设置着，按钮没释放。

**根因：**
- `pushActivePointers()` 把 `coords.size`（=手指数×2）传给 C++ 的 `touchUpdate(handle, coords, count)`。
- 但 C++ `UpdatePressed()` 的语义是 `count` = **手指个数**（循环 `i<count`，每个取 `coords[i*2]`）。
- 结果 C++ 用 count=8 循环 8 次，越界读取 coords[8..15] 的垃圾内存。垃圾坐标若恰好落在按钮 hitbox 上，就错误按下/锁定按钮 = "锁键"。
- 这解释了为什么锁的键随机（7/shift/AC 都可能）——取决于越界读到什么垃圾值。

**修复：**
- `pushActivePointers()`：改为传 `n = activePointers.size()`（手指数），而非 `coords.size`。
- `onTouchEvent()`：ACTION_DOWN 时 `activePointers.clear()` 全新开始；区分 ACTION_DOWN 与 ACTION_POINTER_DOWN。
- 保留 reconcileActivePointers 对账幽灵 pid。

**改动文件：**
- `EmulatorView.kt`：count 参数修正 + DOWN 清空 + 事件分支拆分

### 修复"锁键"真正根因：repeat 循环多指未停止（2026-12-23 第四次）

**日志诊断（CasioEmu-KB）：**
- `13:16:35.314` 单指按下启动 repeat
- `13:16:35.386` 三指（含 power）进入自检，repeat 循环**未停止**
- `13:16:35.814`~`13:16:36.865` repeat 每 150ms `touchRelease + pushActivePointers`，**power=1 反复触发 chipset.Reset()**
- `should=80000000:00000000` = button 63（power）一直 pressed -> UI 高亮 = "锁键"

**根因：**
- `startRepeat()` 的 runnable 只检查 `activePointers.size() == 0`，不检查 `size != 1`
- 单指按下启动 repeat 后，用户加第二、第三指（组合键进入自检），repeat 循环继续跑
- repeat 每 150ms 执行 `touchRelease(释放所有键) + pushActivePointers(重新按下所有手指)`
- power 键被反复 release->repress，每次 repress 触发 `emulator.chipset.Reset()`
- 在自检模式下反复 Reset，且 power 键 pressed 状态不释放 -> UI 高亮"锁键"

**修复：**
- runnable 里检查 `activePointers.size() != 1` 时 stopRepeat + return
- ACTION_POINTER_DOWN 时主动 stopRepeat（加第二指即停止 repeat）

**改动文件：**
- `EmulatorView.kt`：startRepeat runnable 单指检查 + POINTER_DOWN 停止

### 移除 UI 层粗暴 repeat，还原真机固件自主 repeat（2026-12-23 第五次）

**需求：** 用户反馈"长按连续输入没了"，且"不能像真机一样长按四键进自检"。

**根因分析：**
- UI 层的 repeat 机制（`touchRelease + pushActivePointers`）在同一个 UI 事件里完成 release 和 press，emu 中间没有 step，固件检测不到 release->press 边沿，导致连续输入失效。
- 更严重的是，这个"release-all + press-all"机制在多指组合键时会破坏硬件矩阵状态，干扰四键进自检。
- 真机的 key repeat 是固件自己做的（固件扫描键盘矩阵，检测按键持续按下后自动重复），不需要 UI 层模拟。

**修复：**
- 完全移除 UI 层的 startRepeat/stopRepeat/repeatHandler 机制。
- 触摸处理只做正确的 press/release 同步（count 修正、ghost pid 清理、DOWN 清空）。
- 让固件直接检测按键持续状态，自主完成 key repeat 和组合键检测。

**改动文件：**
- `EmulatorView.kt`：移除 repeat 机制，简化触摸事件处理

### 修复 key repeat 根因：中断 pending 位不自动清除（2026-12-23 第六次）

**日志诊断（CasioEmu-KB）：**
- `Tick: has_input=0x04 enabled=1 pending=1` —— 按键持续按下，中断已启用，但 pending 位永远是 1，从未被清除。

**根因：**
- `AcceptInterrupt()` 接受中断时设置 `data_int_pending`（通过 `SetInterruptPendingSFR`），但不清除 pending 位。
- `CPU::Raise()` 也不清除 pending 位。
- 固件中断处理程序如果不手动写 `0xF014` 清除 pending，pending 位就一直保持。
- `TryRaise()` 检查 `GetInterruptPendingSFR(5)`，因为 pending=1，永远不重新触发中断。
- 结果：按键持续按下时，只触发一次中断，后续中断永远不触发 —— key repeat 失效。

**修复：**
- `AcceptInterrupt()` 接受中断后自动清除对应 pending 位：
  ```cpp
  if (index >= INT_MASKABLE && index < INT_SOFTWARE)
      data_int_pending &= ~(1 << (index - managed_interrupt_base));
  ```
- 模拟真实硬件行为：中断被接受后 pending 自动清除，下次 TryRaise 可重新触发。

**改动文件：**
- `Chipset.cpp`：AcceptInterrupt 自动清除 pending
- `Keyboard.cpp`：恢复 Tick 原始逻辑

---

### 按原版语义重写触摸层，清除调试日志（2026-12-23 第七次）

**需求：** 对照原版 CasioEmuNeo 的键盘/电源逻辑重写 Android 触摸层，只保留多点触控 + 真机进自检两个额外功能；按键无反应问题待诊断。

**对照原版分析：**
- 原版 `casioemu.cpp`：`PressAt(x,y)` 按一个键，`ReleaseAll()` 释放所有，一次只按一个键，**从不支持多点**。
- 原版 power 键：按下即 `chipset.Reset()`（同步，无延迟）。
- 原版 `Keyboard::Reset()`：清空 `buttons[i].pressed` 和 `buttons[i].stuck`，保证开机后无幽灵按键残留。
- Android 版为引入多点触控，改用 `UpdatePressed(coords, count)` 批量同步，语义与原版"一次一键"不同，导致状态脱钩。

**改动：**
- `Keyboard::Reset()`：添加循环清空所有按钮的 `pressed`/`stuck`（对齐原版），防止 power Reset 后残留幽灵按键。
- `power` 键：按下立即 `chipset.Reset()`（撤销上一轮引入的帧级延迟 pending，恢复原版同步行为）。
- `UpdatePressed()`：严格以 `should_press[bi]` 数组为准批量同步——有手指按的按钮 pressed，没手指按的按钮一律释放。从根上杜绝 Android 吞 UP 事件导致的幽灵残留。
- 移除全部 `KB_LOGI` 调试日志（touch/UpdatePressed/ReleaseAll/RecalculateKI 的诊断输出），恢复干净实现。

**诊断发现（临时日志已移除）：**
- 按 OK 键瞬间 `DIAG: has_input=0x40 input_filter=0xff ki=0xbf ko=0x007f int_en=1 running=0`。
- 按键矩阵数据全部正确（OK 键 ki_bit=0x40，ki=0xbf 是其单独按下的正确值），中断使能正常。
- `running=0` = CPU 处于 STOP/HALT 模式；但 `AcceptInterrupt` 会在 `Chipset::Tick` 里自动把 `run_mode` 恢复 `RM_RUN` 并 `cpu.Raise()`，唤醒链路完整。
- 按键无反应的真正原因待进一步定位（怀疑 doFrame 帧驱动周期或 STOP 唤醒时序）。

**改动文件：**
- `Keyboard.cpp`：Reset 清状态 + power 同步 Reset + UpdatePressed 干净实现 + 移除全部调试日志

### 修复按键无反应真正根因：AcceptInterrupt 过早清除 pending（2026-12-23 第八次）

**需求：** 用户反馈短按任何键（含 OK）无反应，长按单键能连续输入，连续按多键会关机。

**根因分析（对比原版 CasioEmuNeo）：**
- 原版 `Chipset::AcceptInterrupt()`：`SetInterruptPendingSFR(index)` 设置 pending 位后 `cpu.Raise()`，**从不自动清除 pending**。
- 原版靠固件自己写 `0xF014`（region setup 为 DefaultWrite）清除 pending 位——固件中断处理程序读完中断源、处理完键盘后写 SFR 清位。
- 第六次修复误加的 `data_int_pending &= ~bit` 行，在 CPU 执行中断处理**之前**就清除了 pending 位。
- 后果：`AcceptInterrupt` 先置 pending（261行）通知固件，紧接着立即清 pending（279行），然后 `cpu.Raise()` 跳转中断处理。固件读 `0xF014` 发现没有任何中断挂起，直接返回，**从不处理键盘**——按键完全无反应。
- 长按能"连续输入"是因为固件主循环轮询键盘矩阵路径仍工作，但中断驱动的按键检测被破坏。

**修复：**
- 删除 `Chipset::AcceptInterrupt()` 末尾的 `data_int_pending &= ~bit` 自动清除块。
- 恢复原版语义：pending 位由固件自己写 `0xF014` 清除，`TryRaise` 可重新触发。
- 同时修复"按键无反应"（固件能读到中断源）和"key repeat"（pending 由固件清除，下次 TryRaise 正常挂起）。

**诊断依据：**
- 临时 DIAG 日志：按 OK 键 `has_input=0x40 input_filter=0xff ki=0xbf ko=0x007f int_en=1 running=0`——矩阵数据全部正确，仅 CPU 在 HALT。
- 中断链路数据正确但固件不响应 → 定位到 pending 位时序。

**改动文件：**
- `Chipset.cpp`：AcceptInterrupt 删除自动清除 pending（对齐原版）

---

## 当前已知问题

- 连续按多键会关机（疑似 Android 多指触摸事件合并误触 power，待诊断）

### 修复后台/锁屏后按键失灵（2026-12-23 第九次）

**需求：** 退到系统后台或锁屏重开后，按键全部失灵，必须重启应用。

**根因分析：**
- 生命周期不对称：`onPause()` 调 `EmulatorView.release()`，该方法 `EmuNative.destroy(handle)` 销毁 native 句柄并 `handle = 0`。
- `onResume()` 只有 `model != currentModel` 才调 `attach()` 重新 `create()`。
- 退后台再回来时 model 未变，不触发 `attach()`，`handle` 保持 0。
- `doFrame()` 首行 `if (handle == 0L) return`，`pushActivePointers()` 同样 `if (handle == 0L) return` —— 所有 native 调用被拦截，按键完全失效。

**修复：**
- `EmulatorView.kt`：新增 `isAttached(): Boolean = handle != 0L`。
- `MainActivity.onResume()`：条件改为 `model != currentModel || !emuView.isAttached()`，handle 为 0（被 release）时自动重新 `attach()` 重建 native 句柄。

**备注：** 当前退后台会销毁 native 句柄，回来时计算器状态重置（Reset）。若需保留真机"放口袋再取出"的状态，后续可改为 release 只暂停 doFrame、不 destroy handle。

**改动文件：**
- `EmulatorView.kt`：新增 isAttached()
- `MainActivity.kt`：onResume 检查 isAttached 重建句柄

### UI 调整：白底 + 圆角淡灰按钮 + 设为默认按钮（2026-12-23 第十次）

**需求：** app 背景改白色；型号设置按钮移到右上、做圆角、淡灰色；型号列表每项内置「设为默认」按钮（带图标），单独设默认不退出；下次启动默认该机型。

**改动：**
- `MainActivity.kt`：根 FrameLayout 背景设白色；型号设置按钮移到右上（`Gravity.TOP or Gravity.END`），背景用 `bg_round_button`（淡灰圆角），文字深灰。
- `bg_round_button.xml`（新建 drawable）：淡灰 `#EEEEEE` 圆角矩形 + `#CCCCCC` 细描边，圆角 12dp。
- `ic_set_default.xml`（新建 vector）：星形默认图标。
- `list_item_model.xml`（新建布局）：水平行，左侧型号名 TextView（当前默认带 ✓），右侧「设为默认」圆角按钮（带星形图标）。
- `SettingsActivity.kt`：自定义 `ModelAdapter`，列表项绑定型号名 + 「设为默认」按钮；点按钮只写 prefs 设默认并刷新列表（不 finish）；点型号名仍设默认并返回主界面。

**行为：** 设为默认后 ✓ 立即刷新到对应型号；下次启动 `onResume` 读 prefs 的 model 自动加载。

**改动文件：**
- `MainActivity.kt` / `SettingsActivity.kt`
- `res/drawable/bg_round_button.xml` / `res/drawable/ic_set_default.xml` / `res/layout/list_item_model.xml`（新建）

### 列表项交互细化（2026-12-23 第十一次）

**需求：** 列表项可点击（仅这次切换，不设默认）；当前默认项按钮文字改为"已设置为默认"；设默认成功弹 Toast。

**改动：**
- `SettingsActivity.kt`：
  - 列表项点击（`onListItemClick`）：只写临时键 `temp_model` 并 finish，**不写默认 `model`**——返回主界面即用该型号，但不改变开机默认。
  - 「设为默认」按钮：写 `model` + `temp_model`，刷新列表并 Toast "已设为默认：xxx"。
  - 当前默认项：按钮文字变"已设置为默认"、置灰（`isEnabled=false` + `alpha=0.5f`）；非默认项显示"设为默认"可点。
  - ✓ 标记跟随 `tempModel`（当前显示的型号），不再只跟默认。
- `MainActivity.onResume`：优先读 `temp_model`，回退 `model`——列表临时切换后回来立即用该型号 attach。

**行为：** 点列表项 = 临时切换显示（重启后回默认）；点「设为默认」= 永久默认 + Toast；当前默认项按钮置灰显示"已设置为默认"。

**改动文件：**
- `SettingsActivity.kt` / `MainActivity.kt`

### 退后台保留状态，仅完全退出清数据（2026-12-23 第十二次）

**需求：** 退后台重进不重新加载、保留计算器原有数据；只有完全退出（进程被杀重建）才清临时型号回默认。

**根因：** 之前 `onPause()` 调 `release()` 销毁 native 句柄（`EmuNative.destroy`），回来 `onResume()` 重新 `create`，计算器状态全丢、强制重置。

**改动：**
- `EmulatorView.kt`：
  - 新增 `pause()`：仅 `removeFrameCallback` 停帧循环，**不销毁 handle**，native 计算器状态完整保留在内存。
  - 新增 `resume()`：重置 `lastFrameNs`（避免回来时 elapsed 跳变）+ 恢复 `postFrameCallback`。
  - `release()` 保持真销毁语义（仅型号切换 `attach()` 内部调用）。
- `MainActivity.kt`：
  - `onPause()`：改调 `emuView.pause()`（不再 destroy）。
  - `onResume()` 三分支：型号变了 → `attach()`（销毁旧 create 新）；handle==0（首次/被销毁）→ `attach()`；否则 → `emuView.resume()` 恢复帧循环。
- `temp_model` 清理时机：`onCreate()`（进程新建时）remove——完全退出后重开回默认型号；退后台来回（onPause→onResume 不经过 onCreate）保留当前临时型号。

**行为：**
- 退后台 → 计算器状态冻结保留（等价真机放口袋）。
- 重进 → 从原状态继续，不重置。
- 型号切换 → 正常销毁旧 create 新。
- 彻底杀进程重开 → 回默认 `model`。

**改动文件：**
- `EmulatorView.kt` / `MainActivity.kt`

### MD3 大色块重做按钮与列表（2026-12-23 第十三次）

**需求：** 用 Material Design 3 大色块设计重做按钮和列表，包括型号设置按钮。

**改动：**
- `colors.xml`（新建）：MD3 light 色板——primary `#6750A4`、primaryContainer `#EADDFF`、secondaryContainer `#E8DEF8`、surface 系列（surfaceContainer/High/Highest）、outline 等。
- `styles.xml`：主题改 `Theme.Material3.Light.NoActionBar`，套用全部 color role（colorPrimary/colorSurface/colorSecondaryContainer 等），状态栏白底深色图标。
- `MainActivity.kt`：型号设置按钮改 `MaterialButton`（filled primary 紫色大色块，圆角 20dp，elevation 3dp）。
- `list_item_model.xml`：列表项改 surfaceContainerHigh 色块圆角卡片（16dp 圆角，左右 16dp 边距，上下 6dp 间距），内置按钮用 `Widget.Material3.Button.TonalButton`（secondaryContainer 紫色调色块）。
- `bg_md_surface_card.xml`（新建 drawable）：surfaceContainerHigh 色块圆角背景。
- `SettingsActivity.kt`：列表项按钮类型改 `MaterialButton`，禁用态交给 MD3 自动处理（去掉手动 alpha）。

**效果：** 主界面紫色填充按钮；设置界面每行是淡紫灰 surfaceContainer 色块卡片，右侧淡紫 tonal 小按钮，整体 MD3 色调统一。

**改动文件：**
- `colors.xml`（新建）/ `styles.xml` / `list_item_model.xml` / `bg_md_surface_card.xml`（新建）
- `MainActivity.kt` / `SettingsActivity.kt`

### 型号设置改弹窗 + 按钮淡紫上移（2026-12-23 第十四次）

**需求：** 型号设置从独立页面改成弹窗；列表整体一个圆角矩形（前后留空）；主界面按钮改淡紫色并上移；记录最近更新与进度。

**改动：**
- `dialog_model_picker.xml`（新建）：弹窗布局——根 LinearLayout 圆角矩形背景（surfaceContainerLow 色块，28dp 圆角），顶部粗体标题"选择计算器型号"，下方细分隔线，ListView 填充。
- `bg_dialog_surface.xml`（新建 drawable）：弹窗圆角矩形背景（surfaceContainerLow 色块，28dp 圆角）。
- `list_item_model.xml`：去掉逐行卡片背景与 margin（整个列表现在是一个圆角矩形），改普通水平行（型号名 + tonal 小按钮）。
- `MainActivity.kt`：
  - 按钮改淡紫：`backgroundTintList` = secondaryContainer、文字 = onSecondaryContainer（淡紫色块）。
  - 按钮上移：topMargin 72dp → 48dp。
  - 点击不再 startActivity SettingsActivity，改为 `showModelPicker()` 弹 Dialog。
  - 新增 `ModelAdapter`（内部类）：装载 models 列表，点行 = 写 temp_model + dismiss + applyModel() 立即切换；点"设为默认"按钮 = 写 model + Toast + notifyDataSetChanged。
  - 弹窗宽度设为屏幕 90%（前后左右留空）。
  - 抽出 `applyModel()` 复用（onResume 与点行切换共用）。

**进度小结（本次会话累计）：**
1. 仿真核心：按键中断 pending 误清修复（按键全恢复）、Keyboard::Reset 清残留、后台保留 native 句柄不销毁。
2. 多点触控：批量同步 + 严格以当前手指为准，杜绝幽灵锁键；四指自检组合键可正常进入。
3. UI/UX：MD3 主题（色板 + MaterialToolbar + 返回按钮）、型号设置弹窗化、设默认/临时切换分离、后台状态冻结。

**改动文件：**
- `dialog_model_picker.xml`（新建）/ `bg_dialog_surface.xml`（新建）/ `list_item_model.xml`
- `MainActivity.kt`

### 启动图标 + 齿轮设置入口 + 太阳能板光线模拟（2026-12-23 第十五次）

**需求：** 画启动图标；右上角改纯齿轮图标（无文字无底色，MD3 圆形 ripple）；设置弹窗改为列表项（型号设置为其中一项、线条风图标）；用光线传感器模拟太阳能板——遮住光线时 LCD 显示低电量图标，设置里加开关。

**改动：**
- `ic_launcher.xml`（新建）：启动图标——紫色圆角底 + 白色计算器（LCD 窗 + 6 键点阵），Manifest `android:icon` 挂上。
- `ic_gear.xml`（新建）：MD 齿轮线条图标。
- `ic_calculator.xml` / `ic_light_sensor.xml`（新建）：设置行线条风图标（计算器轮廓、太阳光线）。
- `activity_main.xml`（新建）：主界面改为 XML 布局——EmulatorView + 右上角 `ImageButton`（`Widget.Material3.Button.IconButton` 样式，无底色、点击圆形 ripple、仅齿轮）。
- `settings_row.xml`（新建）：设置行模板（图标 + 标题 + 副标题 + MaterialSwitch）。
- `dialog_settings.xml`（新建）：设置弹窗——圆角矩形标题"设置"，两行：
  - 计算器型号（线条图标，副标题"当前：xxx"）→ 点击关闭设置弹窗并打开型号选择弹窗。
  - 太阳能板模拟（太阳图标 + MaterialSwitch），副标题"遮住光线时显示低电量"；无光线传感器的设备显示"设备无光线传感器"并禁用开关。
- `EmulatorView.kt`：新增 `lowBattery` 标志位，`onDraw` 在 LCD 左上角叠加绘制电池轮廓图标（空心 + 一格低电量填充）。
- `MainActivity.kt`：实现 `SensorEventListener`；pref `light_sim` 控制开关；`onResume/onPause` 注册/注销 `TYPE_LIGHT`；lux < 10 判定为遮挡 → `emuView.lowBattery = true`，恢复亮度时自动消失。

**效果：**
- 桌面启动器显示紫色计算器图标。
- 主界面右上角只有小齿轮（点击出现 MD3 圆形波纹）。
- 设置弹窗两行列表：点"计算器型号"进型号选择；打开"太阳能板模拟"开关后，用手遮住手机顶部光线传感器，计算器 LCD 左上角出现低电量电池图标，移开手恢复。

**改动文件：**
- `ic_launcher.xml` / `ic_gear.xml` / `ic_calculator.xml` / `ic_light_sensor.xml`（均新建）
- `activity_main.xml` / `settings_row.xml` / `dialog_settings.xml`（均新建）
- `EmulatorView.kt` / `MainActivity.kt` / `AndroidManifest.xml`
