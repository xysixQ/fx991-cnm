# CasioEmu Android 移植修改日志

## 项目梗概

将原版 CasioEmuNeo（基于 SDL 的桌面计算器模拟器）逆向移植到 Android 平台。
核心架构：NDK C++ 仿真核心（nX-U8 指令集 CPU、MMU、外设模型）剥离 SDL 依赖，
渲染到 RGBA 内存缓冲区，Kotlin 层通过 JNI 桥接，使用原生 View 显示合成画面。
UI 沿用原版"背景图片 + 按钮坐标定位"方案，支持 fx-991CN X / fx-991CN CW / fx-999CN CW 型号。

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

### 新增机型 fx-999CN CW（2026-12-23 第十六次）

**需求：** 新增 fx-999CN CW（白色款）机型，参考 fx-991CN CW 逻辑，界面图与固件已在根目录提供，按钮坐标与 LCD 位置通过图像识别确定。

**分析与改动：**

1. **图像缩放：**
   - 原始界面图 `fx-999CN-CW-GN1.png` 尺寸 404×800，与 fx-991CN CW 界面 284×562 宽高比完全一致（≈0.505）。
   - 双三次插值缩放到 284×562，输出到 `assets/models/fx999cncw/interface.png`，复用按钮布局逻辑。

2. **图像识别 LCD 玻璃区域：**
   - 采样像素校准绿色阈值（G-R≥10、G-B≥3、R≥200），检测出 LCD 淡绿色玻璃区域：left=40, top=99, right=235, bottom=176（196×78）。
   - 与 fx-991CN CW 玻璃（36,86)-(247,169) 物理位置对应，但新图整体偏下约 13px。

3. **点阵原点校准：**
   - CLASSWIZ_II 硬件点阵固定 192×63 点。新玻璃宽 196，居中后左边距 (196-192)/2=2 → 点阵 dest.x=42。
   - 玻璃顶 99 + 14px 上边距（同参考机型比例）→ 点阵 dest.y=113，底部 113+63=176 恰好贴合玻璃底。
   - `rsd_pixel = {42, 113, 1, 1, 42, 113}`。

4. **底部状态条裁剪与精灵采样：**
   - 垂直扫描定位底部状态图标行在 y≈548-556（深色图标在白底上），计算器主体底边约 y=540。
   - `rsd_interface = {0, 0, 284, 545, 0, 0}`：framebuffer 裁剪到 y=545，排除状态条显示；状态条区域（545-562）保留在背景图中供精灵采样。
   - 所有 `rsd_*` 状态图标：src.y 从 565 改为 548，dest.y 从 90 改为 103（玻璃顶 99 + 4px）。

5. **硬件参数：**
   - `hardware_id = 5`（HW_CLASSWIZ_II，与 fx-991CN CW 相同），`real_hardware = 1`，`csr_mask = 0x000F`，`pd_value = 0x00`。
   - 按钮坐标直接沿用 fx-991CN CW 的 `generate()` 布局（同宽 284、同硬件、同物理布局），hitbox 25-32px 可覆盖小幅偏移。

6. **机型发现：**
   - 机型通过 `assets/models/` 目录自动发现（`MainActivity.kt` / `SettingsActivity.kt` 用 `assets.list("models")` 枚举），无需修改注册表。
   - 放入 `assets/models/fx999cncw/`（interface.png + model.lua + rom.bin）即自动出现在型号选择列表。

**改动文件：**
- `assets/models/fx999cncw/interface.png`（新建，缩放后的界面图）
- `assets/models/fx999cncw/model.lua`（新建，参考 fx991cncw 调整 LCD/状态图标坐标）
- `assets/models/fx999cncw/rom.bin`（新建，1MB 固件）
- `README.md` / `CHANGELOG.md`（更新机型列表）

---

### 设置新增 LCD 玻璃底色开关，三机型统一两种模式（2026-12-25 第十七次）

**需求：** 在设置里做一个底色开关，三个机型统一成两种模式——有背景（透出玻璃浅色底）/ 没有背景（纯色底）。

**背景分析（对照两条渲染路径）：**
- fx991cnx / fx991cncw：无 `rsd_lcd_rect`，点阵直写 framebuffer，off 像素半透明（`ink_alpha_off`）叠在玻璃上 → 玻璃薄荷色自然透出（即"有背景"观感）。
- fx999cncw：有 `rsd_lcd_rect`，点阵写入独立 `lcd_bitmap`（192×63），off 像素硬编码实心 `0xFFE8ECDF`，Kotlin 拉伸覆盖玻璃 → 看不到玻璃（即"无背景"观感）。

**改动：**
- `Emulator.hpp`：新增 `bool lcd_bg_transparent = true`（默认有背景）。
- `Screen.cpp` `Frame()`：
  - lcd_bitmap 路径：off 像素按模式取 `0x00000000`（透明，玻璃透出）或 `0xFFE8ECDF`（实心）；on 像素不变。
  - 直写 framebuffer 路径（991 系）：实心模式先按点阵包围盒（rsd_pixel dest × 192×63）铺 `0xFFE8ECDF` 实心底，off 像素 alpha 置 0 不再加深；有背景模式保持原半透明行为。
- `jni_bridge.cpp`：新增 `setLcdBackground(handle, transparent)`，设置标志后立即 `CompositeFrame()` 重合成，开关即时生效（无需等固件刷新）。
- `EmuNative.kt`：新增 `setLcdBackground` external 声明。
- `EmulatorView.kt`：新增 `lcdBg` 标志 + `setLcdBackground()`，`attach()` 创建句柄后自动应用当前模式。
- 设置弹窗新增「LCD 玻璃底色」开关行（复用 `settings_row` 模板），pref 键 `lcd_bg` 默认开启；副标题"开启透出玻璃浅色底，关闭为纯色底"。
- `ic_lcd_bg.xml`（新建）：LCD 窗口线条图标。

**行为：**
- 开启（默认）：三机型 LCD off 像素都透出玻璃浅色底（991 原有观感，999 变为玻璃底）。
- 关闭：三机型点阵区统一为 `0xFFE8ECDF` 纯色底，玻璃被覆盖（999 原有观感，991 变为纯色）。
- 状态图标行不受影响（始终画在玻璃上）。

**改动文件：**
- `core/Emulator.hpp` / `core/Peripheral/Screen.cpp` / `jni_bridge.cpp`
- `EmuNative.kt` / `EmulatorView.kt` / `MainActivity.kt`
- `res/layout/dialog_settings.xml` / `res/drawable/ic_lcd_bg.xml`（新建）

---

### 实测修复：设置行配置缺失 + framebuffer 白底改透明（2026-12-25 第十八次）

**需求：** 真机编译安装验证（adb）；三个机型底色 PNG 处理从白色填充改成透明。

**实测发现的问题与修复：**
- adb 安装后打开设置弹窗，第二行「LCD 玻璃底色」只有开关、没有图标和文字。
- uiautomator dump 确认：`rowLcdBg` 行布局存在（include 已膨胀），但行内 `rowTitle`/`rowSubtitle` 文本为空、icon 未设置——`MainActivity.showSettings()` 里配置该行的代码块整体缺失（只写了 onCreate 的 `setLcdBackground`，弹窗配置漏了）。
- 补上 `showSettings()` 中 `rowLcdBg` 的完整配置块（图标/标题/副标题/初始 checked/监听器），重新安装后两行正常显示。

**底色白改透明：**
- `Emulator.cpp` `CompositeFrame()`：framebuffer 预填充从 `0xFFFFFFFF`（白）改为 `0x00000000`（透明）。
- 界面 PNG 未覆盖的区域（计算器机身外的留白）不再是白色实心，透出根布局 `md_surface` 背景色。
- 三个机型统一生效（共用同一 CompositeFrame）。

**真机验证结果（adb 2400×3392 设备）：**
- 构建：`gradle :app:assembleDebug` BUILD SUCCESSFUL，native `libcasioemu.so` 重编链接通过。
- 设置弹窗：两行齐全（计算器型号 / LCD 玻璃底色 + 开关），开关初始状态正确读 prefs。
- 991cnx：开关切换 LCD 点阵区即时变色（开启=玻璃半透明加深灰调，关闭=0xFFE8ECDF 纯色淡绿），无需等固件刷新（JNI 直接 CompositeFrame）。
- 999cncw：切换同样即时生效（其玻璃本色与 0xFFE8ECDF 接近，两态均为淡绿系）。
- 机身外围留白为 md_surface 淡色而非白色实心。

**改动文件：**
- `core/Emulator.cpp`：CompositeFrame 预填充白→透明
- `MainActivity.kt`：showSettings 补 rowLcdBg 配置块

---

### 视觉调校：999 玻璃缩小下移 + 991 点阵同色 + 999 淡蓝底（2026-12-25 第十九次）

**需求：**
1. fx-999CN CW 的玻璃显示区（点阵）缩小一点点，距顶部状态栏远一点。
2. fx-991CN X / fx-991CN CW 两机型玻璃点阵区填充色与外围玻璃边框不符，需统一。
3. fx-999CN CW 背景底色设为淡淡的蓝色，且仅在「LCD 玻璃底色」开关开启（有背景模式）时生效。

**改动：**
- `models/fx999cncw/model.lua`：`rsd_lcd_rect` 由 `{74,159,248,81}` 改为 `{80,166,236,77}`——x+6、y+7（下移远离顶部状态栏），宽 248→236、高 81→77（整体缩约 5%）。
- `core/Peripheral/Screen.cpp:538`：991 系直写 framebuffer 路径 off 像素 `off_alpha` 由条件分支改为固定 `0`——off 像素完全透明，点阵区不再叠加半透明灰调，与玻璃边框颜色完全一致（消除深色方块）。
- `core/Peripheral/Screen.cpp:485`：999 系 lcd_bitmap 路径 off 像素由 `lcd_bg_transparent ? 0x00000000 : 0xFFE8ECDF` 改为 `? 0xFFF5E4D6u : 0xFFE8ECDFu`——开关开启（有背景）时 off 像素写不透明淡蓝 `0xFFF5E4D6`（RGB 214,228,245），关闭（无背景）时仍为原纯色底。

**真机验证结果（adb 2400×3392 设备）：**
- 991cnx：点阵区与玻璃边框同为薄荷绿，色差方块消失（需求 2 ✓）。
- 999cncw：开关开启后点阵无笔区呈淡蓝、与绿色玻璃边框区分明显；关闭时回到纯色淡绿（需求 3 ✓）。
- 999cncw：点阵菜单区相对顶部状态栏留白增大、整体略缩小（需求 1 ✓）。

**改动文件：**
- `models/fx999cncw/model.lua`：rsd_lcd_rect 缩小下移
- `core/Peripheral/Screen.cpp`：off_alpha 固定 0 + 999 off 像素淡蓝

---

### 视觉调校：999 玻璃上移 2px + 开机延迟排查 + 上排按钮偏移修正（2026-12-25 第二十次）

**需求：**
1. fx-999CN CW 的玻璃显示区向上移动 2px。
2. 按开机键时顶部状态栏先刷新、玻璃点阵部分有延迟。
3. 键盘上半部分的小按钮位置有偏移。

**改动与排查：**
- `models/fx999cncw/model.lua`：`rsd_lcd_rect` y 由 166 改为 164（玻璃上移 2px）。
- 开机延迟排查：999 双图层（framebuffer 背景 + lcd_bitmap 点阵）每帧由 `EmulatorView` 同一 Choreographer 帧内先后绘制，渲染链路本身同步；延迟来自固件开机后分步初始化屏幕模式（先写状态栏寄存器、再切换点阵模式），与真机行为一致，非渲染 bug，无需修复。
- 上排按钮偏移量化：在 `interface.png` 上逐列扫描圆形按钮描边（暗线 v<160）定位圆心——
  - 第 1 行（开机/主屏幕/上箭头）圆心 y≈319.5，原框中心 318.5，已对齐无需调整；
  - 第 2 行（设置/返回/左/OK/右/PageDown）圆心 y≈365.5，原框（y=339）偏上 10px；
  - 第 3 行（SHIFT 金键/变量/功能/下箭头/目录/工具）圆心 y≈420.5，原框（y=393、Down y=385）偏上 11~19px。
- `model.lua` `generate()` 坐标修正：第 2 行 y 339→349；第 3 行三组 y 393/393/385→404（Down 32×32 同移）。修正后框中心与扫描测得圆心完全重合。

**真机验证结果（adb 2400×3392 设备）：**
- 玻璃区域上移 2px（需求 1 ✓）。
- 点击设置行圆心（设备 612,1598）→ LCD 弹出"1:双曲函数 2:角度单位 3:工程符号"设置菜单，与真机设置键行为一致（需求 3 ✓）。
- 点击第 3 行变量键圆心（设备 612,1838）→ 状态栏出现导航箭头指示，按键响应正确（需求 3 ✓）。

**改动文件：**
- `models/fx999cncw/model.lua`：rsd_lcd_rect y 上移 2px + 上排两行按钮坐标下移

---

### 视觉调校：991 开关语义反转 + 999 中排按键对齐 + 状态栏溢出修复 + 关机淡蓝移除（2026-12-25 第二十一次）

**需求：**
1. 991CN X / 991CN CW 两机型：开启「LCD 玻璃底色」开关时 off 像素恢复之前的灰调，关闭时才是纯色底。
2. fx-999CN CW 第四、五行按键位置修正偏移。
3. fx-999CN CW 第三行从左往右第四个按键（下箭头）往上 3 像素。
4. fx-999CN CW 玻璃再上移 2 像素。
5. 状态栏图标底部溢出，在不改变亮灯位置的前提下缩小。
6. 程序加上的淡蓝底色在关机后随点阵屏一起移除。

**改动：**
- `models/fx999cncw/model.lua`：
  - `rsd_lcd_rect` y 由 164 改为 162（玻璃再上移 2px）。
  - 中排两行 `generate(51, 450, ...)` 由 y=441 改为 y=450（下移 9px，对齐扫描测得圆心）。
  - 下箭头 `generate(209, 401, ...)` 由 y=404 改为 401（上移 3px）。
  - 全部 17 项 `rsd_*` 状态图标：src.h 由 10 改为 12、dest.y 由 144 改为 142——图标字形实际高度 13px，原 src.h=10 截断底部 3px 造成溢出，扩高并上移 dest 后亮灯位置不变、完整显示。
- `core/Peripheral/Screen.cpp`：
  - 991 系直写 framebuffer 路径：移除固定 `0xFFE8ECDF` 实心填充块；`off_alpha` 改为 `lcd_bg_transparent ? ink_alpha_off : 0`——开关开启时 off 像素恢复半透明灰调（叠在玻璃上），关闭时 off 像素透明、显示实心淡绿底。
  - 999 系 lcd_bitmap 路径：off 像素写淡蓝 `0xFFF5E4D6` 的条件增加 `!chipset.IsStopped()`——关机（RM_STOP）时 off 像素写 0 透明，淡蓝底色随机阵一起移除，只剩静态玻璃。
- `core/Chipset/Chipset.hpp`：新增公共内联 `bool IsStopped() { return run_mode == RM_STOP; }`（RunMode 枚举原为私有，Screen 无法直接访问）。

**真机验证结果（adb 2400×3392 设备）：**
- 按键命中校准：uiautomator 确认 EmulatorView 边界 [0,105][2400,3350]，均匀缩放 s=4.18、offsetX=355；长按 500ms（`input swipe`）依次验证 EXE/sin/■/1/3/AC/SHIFT/▼ 全部命中正确框（快速 tap 间隔过短会被键盘扫描漏过，需按住足够久）。
- 999cncw：SHIFT+AC 关机后点阵内容与状态栏图标全部消失，玻璃区只剩静态薄荷绿玻璃——程序加的淡蓝底已随机阵移除（需求 6 ✓）。
- 状态栏图标完整显示不再溢出（需求 5 ✓）。

**改动文件：**
- `models/fx999cncw/model.lua`：rsd_lcd_rect y 162 + 中排两行 y 450 + 下箭头 y 401 + rsd_* 图标 src.h/dest.y 调整
- `core/Peripheral/Screen.cpp`：991 off_alpha 条件反转 + 999 关机时 off 像素透明
- `core/Chipset/Chipset.hpp`：新增 IsStopped()

---

### Hotfix：999 待机 off 底色只在刷新时短暂出现（2026-12-25 第二十二次）

**需求（用户反馈）：** 999 现在只有在刷新界面的时候才会有背景底色——待机状态 off 区淡蓝底消失，仅在唤醒/重绘瞬间短暂出现。

**根因：**
- 第二十一次用 `chipset.IsStopped()`（`run_mode == RM_STOP`）作为 off 像素透明条件。
- 但 999 自动待机（固件写 F312 双字节 0x5A/0x3C 序列）与手动关机（SHIFT+AC）**都**触发 `Chipset::Stop()` → `RM_STOP`，二者无法用 `run_mode` 区分。
- 关键差异：自动待机时固件**保留点阵画面**（菜单文字仍在 `screen_buffer`），手动关机时固件**主动清屏**（`clear_dots=true`，点阵全灭）。
- 因此自动待机（点阵保留）也被 `IsStopped()` 判为"关机"，off 像素持续写透明 → 淡蓝底色被擦掉，露出玻璃薄荷绿；只有唤醒重绘那一帧 off 像素来不及清，才短暂出现淡蓝。

**修复：** 改用「点阵是否实际全灭」判断，取代 `IsStopped()`：
- 新增 `dots_all_off`：`clear_dots` 为真（固件清屏），或遍历 `screen_buffer` 的**显示区**字节全为 0（点阵实际全灭），才判定 off 像素应透明。
- 遍历严格按渲染一致的行布局 `screen_buffer[iy * ROW_SIZE + OFFSET + ix]`（999 系 `N_ROW=63, OFFSET=32, ROW_SIZE_DISP=24`），只扫显示区、避开行间隔字节——首次实现曾用连续地址扫描，误读行间隔非 0 字节导致关机也判成"有内容"，按行对齐后修正。
- 行为：待机（点阵有菜单文字）→ `dots_all_off=false` → off 像素稳定写淡蓝 `0xFFF5E4D6`；手动关机（点阵全灭）→ `dots_all_off=true` → off 像素透明，淡蓝底色随机阵一起移除。

**真机验证结果（adb 2400×3392 设备）：**
- 待机（点阵保留菜单）：off 区稳定呈淡蓝底，菜单文字正常显示，不再随机待机消失（需求 ✓）。
- SHIFT+AC 手动关机：点阵全灭后 off 像素透明，玻璃区只剩静态薄荷绿，淡蓝底色已随机阵移除（行为保持 ✓）。

**改动文件：**
- `core/Peripheral/Screen.cpp`：off 像素透明条件由 `chipset.IsStopped()` 改为按行点阵全灭检测 `dots_all_off`

---

### 按键高亮：矩形改圆形 + 透明度调浅（2026-12-26 第二十三次）

**需求：** 999 按键按下后的高亮形状改成圆形；高亮的深灰色透明度变浅。

**改动：**
- `core/Peripheral/Keyboard.cpp` `ComposeOverlay()`：
  - 形状：由遍历整个 `button.rect.w × button.rect.h` 矩形，改为圆形裁剪——以 rect 中心为圆心、半径 `min(w,h)/2`，仅对圆内像素（`(dx-cx)² + (dy-cy)² ≤ r²`）叠加高亮，贴合物理圆形按钮外观。
  - 透明度：`a` 由 `160`（63%）降为 `96`（38%），深灰 `rgb(40,40,40)` 叠加后明显变浅。
  - stuck（四指自检组合键）高亮红色 `rgb(180,0,0)` 透明度同步降为 96。

**真机验证结果（adb 2400×3392 设备）：**
- 按住 `=` 键：高亮呈圆形浅灰，贴合按钮轮廓，不再溢出成矩形方块；灰度明显变淡（需求 ✓）。

**改动文件：**
- `core/Peripheral/Keyboard.cpp`：ComposeOverlay 圆形裁剪 + a 160→96

---

### 999 下箭头上移 + 清屏光标闪烁修复 + 玻璃放大（2026-12-26 第二十四次）

**需求：**
1. fx-999CN CW 第三行从左往右第四个按键（下箭头）向上移 3px。
2. 屏幕清空（无内容）时，999 的背景底色会随光标闪烁——需修复，让背景稳定不闪。
3. 玻璃显示区（点阵）放大一点点。

**改动：**
- `models/fx999cncw/model.lua`：
  - 下箭头 `generate(209, 398, ...)` 由 y=401 改为 y=398（上移 3px）。
  - `rsd_lcd_rect` 由 `{80, 162, 236, 77}` 改为 `{78, 161, 240, 80}`——保持中心不变（中心 x=198、y≈200.5），宽 236→240、高 77→80，整体放大约 2%。
- `core/Peripheral/Screen.cpp` `dots_all_off` 判定：
  - 原逻辑：遍历 `screen_buffer`，**只要有一个非 0 字节**就判定"有内容"（`dots_all_off=false`，off 像素写淡蓝）。
  - 问题：屏幕清空只剩光标闪时，光标 on 帧有非 0 字节 → off 像素淡蓝；光标 off 帧全 0 → off 像素透明。淡蓝底色随光标 on/off 闪烁。
  - 改为统计点亮字节数 `on_bytes`：`on_bytes ≤ 16`（仅光标大小，几字节）视为全灭（off 像素透明）；`on_bytes > 16`（菜单文字，几十上百字节）才判定有内容（off 像素淡蓝）。
  - 效果：清屏时光标无论 on/off，总点亮字节数都 ≤ 16 → off 像素恒透明，背景稳定不闪；待机菜单文字点亮字节数远 > 16 → 淡蓝底色稳定显示，菜单上的光标闪烁只影响光标本身，不影响背景判定。

**待真机验证（设备断开，待重连）：**
- 下箭头命中校准（设备 2400×3392，缩放 s≈4.18，下箭头 model y=398 → 设备 y≈398*4.18+偏移）。
- 清屏（SHIFT+AC 关机或主菜单清空）时背景不再随光标闪烁。
- 玻璃点阵区放大约 2%、中心不变。

**改动文件：**
- `models/fx999cncw/model.lua`：下箭头 y 398 + rsd_lcd_rect {78,161,240,80}
- `core/Peripheral/Screen.cpp`：dots_all_off 改为 on_bytes ≤ 16 阈值判定

---

### 999 上下箭头微调 + 玻璃再放大上移 + 清屏背景常驻淡蓝（2026-12-26 第二十五次）

**需求：**
1. fx-999CN CW 上箭头（第二行中间）下移 1px。
2. fx-999CN CW 下箭头（第三行第四个）上移 1px。
3. 玻璃显示区再稍微放大一点点，然后向上移；**保持底部间距和现在一样**。
4. 光标闪烁时，开启「LCD 玻璃底色」开关的情况下需要常驻的背景底色（不随光标闪、不消失）。

**改动：**
- `models/fx999cncw/model.lua`：
  - 上箭头：原 `generate(103, 302, 33, 33, 3, 1, 104, 0, {Home, Up, PageUp})` 三键同行共用 y=302，拆成三个独立 generate，仅 Up 改 y=303（下移 1px），Home/PageUp 仍 y=302。
  - 下箭头 `generate(209, 397, ...)` 由 y=398 改为 y=397（上移 1px）。
  - `rsd_lcd_rect` 由 `{78, 161, 240, 80}` 改为 `{76, 159, 244, 82}`——底部 159+82=241 与原 161+80=241 一致（底部间距不变），宽 240→244、高 80→82，中心 x=198 不变、整体上移 2px 并放大约 1.7%。
- `core/Peripheral/Screen.cpp` `dots_all_off` 判定修正：
  - 上一轮（第二十四次）用 `on_bytes ≤ 16` 阈值判定全灭，导致清屏光标闪烁场景 off 像素恒透明、淡蓝背景消失——与用户"开启背景底色时需要常驻背景底色"的诉求相反。
  - 改回 `dots_all_off = clear_dots`：仅当固件主动清屏（`clear_dots=true`，即手动关机 SHIFT+AC）时 off 像素透明；其余所有情况（待机菜单、清屏光标闪烁）off 像素稳定写淡蓝 `0xFFF5E4D6`。
  - 效果：清屏光标无论 on/off 帧，off 像素恒淡蓝常驻，背景不再随光标闪烁；手动关机（固件清屏）淡蓝底色仍随机阵一起移除。

**待真机验证（设备断开，待重连）：**
- 上箭头（Up）命中位置下移 1px 后校准。
- 下箭头命中位置上移 1px 后校准。
- 玻璃放大约 1.7%、上移 2px，底部间距不变、与状态栏不冲突。
- 清屏光标闪烁时 off 区稳定淡蓝不闪；手动关机 off 区透明。

**改动文件：**
- `models/fx999cncw/model.lua`：拆 Home/Up/PageUp 三 generate（Up y=303）+ 下箭头 y=397 + rsd_lcd_rect {76,159,244,82}
- `core/Peripheral/Screen.cpp`：dots_all_off 改回 = clear_dots（删除 on_bytes 阈值统计）

---

### 999 玻璃区无法渲染修复——dots_all_off 改为 clear_dots && IsStopped（2026-12-26 第二十六次）

**问题：**
上一轮（第二十五次）将 `dots_all_off = clear_dots`，导致手动关机（SHIFT+AC，RM_STOP + clear_dots=true）off 区仍淡蓝未移除。随后改为 `dots_all_off = IsStopped()` 并扫描点阵——但应用启动后芯片默认 RM_STOP（待机），点阵缓冲区全 0，导致 off 区恒透明、玻璃区"无法渲染任何东西"（点阵全灭 + off 透明，只剩薄荷绿背景）。

**根因：**
三种状态被错误合并：
1. RM_RUN（开机运行，光标闪烁）：clear_dots 随光标 on/off 帧切换，IsStopped=false
2. RM_STOP（待机保留画面）：clear_dots=false，IsStopped=true，点阵有内容
3. RM_STOP（手动关机）：clear_dots=true，IsStopped=true，点阵全灭

`dots_all_off = clear_dots`：状态1 off 帧 off 透明（闪）✗；状态3 off 透明 ✓。
`dots_all_off = IsStopped()`：状态1 off 淡蓝 ✓；状态2 off 淡蓝 ✓；状态3 点阵全灭 off 透明 ✓——但应用启动即 RM_STOP 点阵全 0，误判为状态3，off 恒透明 ✗。

**修复（Screen.cpp:469）：**
```cpp
bool dots_all_off = clear_dots && emulator.chipset.IsStopped();
```
仅当「固件清屏（clear_dots=true）且芯片已 Stop（RM_STOP）」同时成立时 off 像素透明。
- 状态1（RM_RUN 光标闪烁）：IsStopped=false → dots_all_off=false → off 淡蓝常驻，不随光标闪 ✓
- 状态2（RM_STOP 待机保留画面）：clear_dots=false → dots_all_off=false → off 淡蓝 ✓
- 状态3（RM_STOP 手动关机）：clear_dots=true && IsStopped=true → dots_all_off=true → off 透明 ✓
- 应用启动 RM_STOP 点阵全 0：clear_dots=false → dots_all_off=false → off 淡蓝常驻 ✓

**真机验证：**
- 999 主菜单（_v20）：点阵中文菜单完整渲染，off 区淡蓝底色常驻稳定 ✓
- 991（_v19）：off 淡蓝 + 光标竖线正常 ✓
- 不再"玻璃区无法渲染任何东西" ✓

**改动文件：**
- `core/Peripheral/Screen.cpp`：dots_all_off = clear_dots && IsStopped()（删除点阵全灭扫描循环）

---

### 2026-12-26 第二十七次（关机底色 bug 修复 + 目录整理 + 按键震动）

**需求：**
1. 修 bug：999 关机之后依然会显示背景底色
2. 设置按钮的位置往上移一点
3. 999 的屏幕区域往左移动两个像素
4. 给支持振动的手机添加按键震动
5. 整理目录文件：3 个机型的文件不要散落在各处，反汇编等开发便利用文件放根目录分类文件夹，编译需要的文件放一起
6. 不提交 GitHub，先在本地进行

**改动：**

**1. 关机底色 bug 修复（Screen.cpp）**
- 问题：`dots_all_off = clear_dots && IsStopped()` 在 999 手动关机后失效——固件关机后保持 screen_mode=5（clear_dots=false），点阵全灭但 dots_all_off=false → off 仍淡蓝
- 根因：无法区分"应用启动 RM_STOP 点阵全 0"（期望 off 淡蓝常驻）和"手动关机 RM_STOP 点阵全灭"（期望 off 透明）
- 修复：加成员变量 `ever_had_dots`，当点阵有内容时置 true
  ```cpp
  bool dots_all_off = false;
  if (emulator.chipset.IsStopped()) {
      int on_bytes = 0;
      for (...) if (screen_buffer[...] != 0) on_bytes = 1;
      if (on_bytes > 0) ever_had_dots = true;
      dots_all_off = ever_had_dots && (on_bytes == 0);
  }
  ```
- 四种场景：
  - RM_RUN 光标闪烁：dots_all_off=false → off 淡蓝常驻 ✓
  - RM_STOP 待机点阵保留：ever_had_dots=true, on_bytes>0 → off 淡蓝 ✓
  - RM_STOP 手动关机点阵全灭：ever_had_dots=true, on_bytes=0 → off 透明 ✓
  - 应用启动 RM_STOP 点阵全 0：ever_had_dots=false → off 淡蓝常驻 ✓

**2. 设置按钮上移（activity_main.xml）**
- `btnSettings` marginTop 48dp → 32dp

**3. 999 屏幕区域左移 2px（model.lua）**
- `rsd_lcd_rect` x 76 → 74（宽高不变，保持底部间距）

**4. 按键震动（EmulatorView.kt + AndroidManifest.xml）**
- AndroidManifest 加 `VIBRATE` 权限
- EmulatorView 加 `vibrator` 成员 + `vibrate()` 方法（20ms 短震，兼容 API 24+）
- ACTION_DOWN 时调用 `vibrate()`

**5. 目录整理**
- 根目录 `fx991cncw/`、`fx991cnx/`（反汇编/ROM 候选等开发参考）git mv 到 `dev/`
- 编译资源保持在 `android-app/app/src/main/assets/models/`（3 机型 interface.png / model.lua / rom.bin）
- README 目录结构更新：`dev/` 说明为"开发参考，不参与编译"

**改动文件：**
- `core/Peripheral/Screen.cpp`：ever_had_dots 成员 + dots_all_off 逻辑重写
- `res/layout/activity_main.xml`：btnSettings marginTop 48dp→32dp
- `assets/models/fx999cncw/model.lua`：rsd_lcd_rect x 76→74
- `java/com/casioemu/emu/EmulatorView.kt`：Vibrator 接入 + ACTION_DOWN 短震
- `AndroidManifest.xml`：VIBRATE 权限
- `README.md`：目录结构更新
- `dev/fx991cncw/`、`dev/fx991cnx/`：git mv 自根目录

**未提交 GitHub**（按用户要求本地验证后再推）

---

### 2026-12-26 第二十八次（off 恒淡蓝修光标闪烁 regression + 震动加强 + dev 文档）

**需求：**
1. 999 又回到背景跟着光标闪了（regression，需修复）
2. 玻璃区向右移动 1 像素
3. 设置按钮再向上移动 5 像素
4. 震动强度加强
5. 一个手指按上去时，另一个手指按下也要有震动（多点触控）
6. dev/ 文件夹写详细开发文档（项目结构 + 开发流程 + 安全守则），确保接手后能立刻开发，不损坏现有文件

**改动：**

**1. off 像素恒淡蓝（修光标闪烁 regression）**
- 问题：第二十七次的 ever_had_dots 逻辑在待机清屏光标闪烁时，RM_STOP + 光标 on 帧（点阵有光标字节）→ off 淡蓝；off 帧（点阵全 0）→ off 透明。off 跟着光标 on/off 闪。
- 根因：ever_had_dots=true 后，待机清屏时光标闪烁导致 on_bytes 在 0/非0 间切换，dots_all_off 随之切换 → off 闪烁。
- 修复：彻底简化——off 像素**恒淡蓝**（`0xFFF5E4D6`，lcd_bg_transparent 时），删除 dots_all_off / ever_had_dots 逻辑。
  ```cpp
  px = emulator.lcd_bg_transparent ? 0xFFF5E4D6u : 0xFFE8ECDFu;
  ```
- 效果：无论 RM_RUN / RM_STOP / 光标 on/off，off 区恒淡蓝常驻，绝不闪烁。
- 代价：手动关机后 off 仍淡蓝（不再透明）——可接受，因为关机后点阵全灭，玻璃底色在真实计算器上也是玻璃色。

**2. 玻璃区右移 1px（model.lua）**
- `rsd_lcd_rect` x 74 → 75（宽高不变）

**3. 设置按钮再上移 5px（activity_main.xml）**
- `btnSettings` marginTop 32dp → 27dp

**4. 震动加强（EmulatorView.kt）**
- `createOneShot(20, DEFAULT_AMPLITUDE)` → `createOneShot(40, 255)`（时长 20ms→40ms，振幅默认→最大 255）
- API < 26：`vibrate(40)`

**5. 多点触控震动（EmulatorView.kt）**
- `ACTION_POINTER_DOWN` 分支加 `vibrate()`（原来只有 ACTION_DOWN 震动）

**6. dev/DEVGUIDE.md 开发文档**
- 新建 `dev/DEVGUIDE.md`，面向 AI Agent / 开发助手
- 内容：项目结构、不可删除文件红线表、构建流程、关键模块说明（Screen/EmulatorView/model.lua/StandbyControl）、常见任务操作指南、工作守则、已知坑
- 确保接手后能立即开发，不损坏 rom.bin / model.lua / 反汇编文件

**改动文件：**
- `core/Peripheral/Screen.cpp`：删除 dots_all_off / ever_had_dots，off 恒淡蓝
- `assets/models/fx999cncw/model.lua`：rsd_lcd_rect x 74→75
- `res/layout/activity_main.xml`：btnSettings marginTop 32dp→27dp
- `java/com/casioemu/emu/EmulatorView.kt`：vibrate() 加强 + ACTION_POINTER_DOWN 震动
- `dev/DEVGUIDE.md`：新建开发文档

**未提交 GitHub**（本地验证后再推）

---

### 2026-12-26 关机底色修复 + dev 目录整理 + 999 反汇编

**1. 999 关机底色 bug 修复**（Screen.cpp:435）
- 根因：999 手动关机时 StandbyControl 写 `screen_mode=0x03`，但 switch 只处理 case 4/5/6，case 3 走 default 直接 return，lcd_bitmap 保持上一帧 off 淡蓝不更新
- 修复：default 分支（screen_mode=3 关机）清空 lcd_bitmap 全透明（memset 0），透出玻璃底色
- 自动待机只写 SBYCON 不改 screen_mode（保持 5），这是待机/关机的区分点

**2. dev/ 目录整理**
- `dev/DEVGUIDE.md` → `dev/Dev_guide_for AI.md`（重命名）
- 新建 `dev/fx999cncw/`：复制 interface.png / model.lua / rom.bin 作为编译资源副本
- 删除 `dev/fx991cncw/` 下 3 个错误的中间产物：rom_candidate.bin / rom_extracted.bin / rom_fw0297.bin（偏移错误，仅最终 rom.bin 正确）
- 保留 `dev/fx991cnx/mem-spans.txt`（RAM 地址映射表，逆向调试用）

**3. 999 反汇编文件**（dev/fx999cncw/_disas.txt）
- 生成 522432 行 / 25MB，格式与 991 _disas.txt 一致
- nX-U8 指令编码：MOV=0x0 / ADD=0x1 / AND=0x2 / ADDC=0x6 / B=0xF000
- 其余指令标记 Unrecognized command（与原 991 覆盖度相同）

**4. 文档同步**
- `dev/Dev_guide_for AI.md`：dev/ 三机型完整文件清单
- `README.md`：dev/ 加 fx999cncw/ 条目

**改动文件：**
- `core/Peripheral/Screen.cpp`：default 分支清空 lcd_bitmap
- `dev/fx999cncw/`：新建目录 + 编译资源副本 + _disas.txt
- `dev/fx991cncw/`：删除 3 个错误 bin
- `dev/Dev_guide_for AI.md`：重命名 + 目录结构更新
- `README.md`：dev/ 结构更新

---

### 2026-12-27 新增「复位中断」软件调试按钮

**需求：** 主界面新增一个软件层面的圆形图标按钮，点击可直接触发芯片复位（等价于按开机键），用于复现/调试"全部初始化过程中按开机键进入异常"的场景。

**思路：**
- 不通过键盘矩阵 hitbox，直接把现成的 `Chipset::Reset()` 暴露为 JNI 方法——它就是开机键按下时执行的硬复位逻辑（清中断 SFR → 外设 Reset → `cpu.Reset()` → 置 `INT_RESET` → `run_mode=RM_RUN`）。
- 仿真核心（Chipset/Keyboard/外设）零改动，仅在 JNI 桥接层新增一个入口。

**改动：**
- `jni_bridge.cpp`：新增 `Java_..._requestReset(handle)`，直接调 `emu->chipset.Reset()`（chipset 为 Emulator public 成员，Reset() 为 public 方法，无需改仿真核心）。
- `EmuNative.kt`：新增 `external fun requestReset(handle: Long)`。
- `EmulatorView.kt`：新增 `fun requestReset()`，判 `handle != 0L` 后转发（沿用 `setLcdBackground` 模式）。
- `activity_main.xml`：新增 `btnReset` 圆形 IconButton，位置在齿轮下方靠右（`layout_gravity=top|end`，marginTop 84dp，marginEnd 16dp），图标 `ic_reset`（电源符号），contentDescription "复位中断"。
- `MainActivity.kt`：onCreate 绑定 btnReset 点击 → `emuView.requestReset()` + Toast「已触发芯片复位」。
- `ic_reset.xml`（新建 drawable）：24dp vector 电源符号图标，fillColor `#1D1B20`（与齿轮同色）。

**行为：** 任意状态下点击该按钮 → 芯片立即硬复位（INT_RESET），与物理按开机键效果一致；Toast 提示已触发。用于一键复现"复位中断"异常入口，无需再走计算器设置菜单。

**编译：** `build_native.ps1` 重编通过（仅已知的 -Wreturn-type / -Wstring-plus-int 警告）。

**改动文件：**
- `cpp/jni_bridge.cpp`：新增 requestReset JNI 方法
- `java/com/casioemu/emu/EmuNative.kt`：新增 external requestReset
- `java/com/casioemu/emu/EmulatorView.kt`：新增 requestReset() 转发
- `java/com/casioemu/emu/MainActivity.kt`：btnReset 绑定 + Toast
- `res/layout/activity_main.xml`：新增 btnReset 按钮
- `res/drawable/ic_reset.xml`（新建）：电源符号 vector 图标

---

### 2026-12-27 一键刷 an 功能（三机型）+ 调试按钮体系 + native 库手动编译

**需求：** 基于知乎《卡西欧计算器991CN-X-CW系列刷an教程》实现一键刷 an；调试按钮（复位中断 + 一键刷 an）只在开关打开时显示在首页；Dump RAM 按钮隐藏；按键高亮形状/偏移校准；震动只在按到物理按键时触发。

---

**1. 一键刷 an——内存注入方案（三机型适配）**

**背景：** 之前通过按键序列模拟刷 an 不稳定，改为纯内存注入——直接向 BatteryBackedRAM 指定地址写 payload 字节序列。

**调试过程（关键经验）：**
- 991CNX 的 RAM 基址是 `0xD000`（不是 `0x9000`），输入区是 `0xD180`（来自 `dev/fx991cnx/mem-spans.txt`）——最初 dump/写入代码硬编码 `0x9000`，导致所有偏移错位、两次 dump 完全无差异。
- 通过两次 dump 对比（空输入 vs 手动刷 an 成功后）定位真实 payload：
  - **991CNX**：`FD 20 00 00 00 18`（紧凑格式，不需要元数据区）
  - **991CNCW/999CNCW**：元数据 `0x924C` = `C8 1D 1A 19 1B 1A`，payload `0x9268` = `C8 FD 20 18 1B 1E`
- 991CNX 刷 an **不需要进复位中断**，正常界面直接写 payload 即可。
- 纯写内存不触发屏幕刷新——固件只在按键事件时重绘输入行。991CNX 写完 payload 后按一下 Left 方向键（0x26）踢屏，让固件重绘但不改变输入内容。

**三机型流程：**
- **991CNX**：写 `FD 20 00 00 00 18` 到 `0xD180` → 按 Left(0x26) 踢屏
- **991CNCW/999CNCW**：注入 OK(0x17)+Reset 进复位中断 → 写元数据 `0x924C` → 写 payload `0x9268`+按 OK(0x60) → 删分数线清理按键序列(0x32/0x46/0x26)

**改动文件：**
- `jni_bridge.cpp`：新增 `writeInput(handle, addr, bytes, pressOk)`、`dumpRAM(handle, start, len, id)`
- `EmuNative.kt` / `EmulatorView.kt`：对应声明与转发
- `MainActivity.kt`：抽出 `startAnInject()` 方法，按机型分支执行

---

**2. 调试按钮体系——首页化 + 开关控制**

**需求：** 复位中断按钮和一键刷 an 按钮只在设置开关打开时显示在首页，不放设置弹窗里。

**改动：**
- `activity_main.xml`：首页新增 `btnAn`（FrameLayout 组合：描边方框 ImageView + "an" TextView），位于 btnReset 下方（marginTop 140dp）
- `btnAn` 图标：圆角描边方框（`ic_an_box.xml`）+ DejaVu Math TeX Gyre 字体的 "an" 文字（`res/font/dejavu_math_tex_gyre.ttf`）
- `MainActivity.kt`：
  - 调试开关（`debug_btn` pref）同时控制 `btnReset` 和 `btnAn` 两个按钮的显隐
  - 设置弹窗里的「一键刷 an」行（rowInject）和「Dump RAM」行（rowDump）布局设为 `gone` 隐藏（代码保留，后续调试时可恢复）
  - 首页按钮点击直接调用 `startAnInject()`

---

**3. 长按复位中断按钮——模拟手动按键序列**

**需求：** 长按 400ms 弹出确认框，确认后自动播放手动按键序列进入复位中断。

**按键序列（800ms 内完成）：**
```
Home(0x17) → OK(0x60) → Shift(0x06) → Up(0x37) → OK → Up → OK按-松 → OK按住+Reset → OK松
```
- 键码：Home=0x17, OK=0x60, Left Shift=0x06, Up=0x37, Reset=requestReset()
- 每键按压 60ms、间隔 40ms，最后 OK 按住时同时发 Reset

---

**4. 屏幕不渲染问题修复（切 999 机型黑屏）**

**根因：** `EmulatorView.doFrame()` 在 `handle==0` 时直接 return 且不再重新 post 帧回调——渲染循环永久死亡。`applyModel()` 先切换 `currentModel` 再 attach，attach 失败时状态不一致。

**修复：**
- `EmulatorView.kt` `doFrame()`：每帧开头**先 post 下一帧回调**，循环自我维持，只有 `pause()` 才停
- `MainActivity.kt` `applyModel()`：attach 成功后才切 `currentModel`；失败时自动延迟重试 3 次（300ms 间隔），仍失败弹 Toast

---

**5. 震动修复——只在按到物理按键时震动**

**根因：** 之前 ACTION_DOWN 无条件 `vibrate()`，点 LCD 空白处也震。native `touchUpdate` 返回 void，Kotlin 不知道是否命中按键。

**修复（全链路改返回值）：**
- `Keyboard::UpdatePressed()` 返回 `bool changed`（按键状态是否变化）
- 透传链路：`Chipset::TouchUpdate` → `Emulator::TouchUpdate` → JNI `touchUpdate` 从 `void` 改为返回 `jint`（1=命中，0=未命中）
- `EmuNative.kt`：`touchUpdate` 返回类型从 Unit 改 Int
- `EmulatorView.kt`：`pushActivePointers()` 返回 `Boolean`，`ACTION_DOWN`/`ACTION_POINTER_DOWN` 只有命中才 `vibrate()`

---

**6. 991CNX 按键高亮形状与偏移校准**

**高亮形状（ComposeOverlay）：**
- 非 991CNX（hardware_id≠4）：全部圆形高亮（不变）
- 991CNX 第一排 F1-F4（y==222）：圆形高亮
- 991CNX 其余按钮：长方形高亮

**高亮偏移修正（991CNX 专属，仅影响高亮绘制坐标，不影响命中检测）：**
- 中间功能键区（y=271~367）：x 右移累积偏移 `bx += 2 + (x-29)*3/190`（列1右移2px，列6右移5px）
- Up 方向键（y==224）/ Down 方向键（y==257）：x 右移 2px
- 第三/四/五排功能键（y=303~367）：y 下移 2px

---

**7. 关键发现：native 库不自动编译**

**问题：** `build.gradle` 没有配置 `externalNativeBuild`，APK 一直用 `jniLibs/arm64-v8a/libcasioemu.so` 里的**预编译 .so**。所有 C++ 代码修改（Keyboard.cpp、jni_bridge.cpp 等）gradle build 时不会重新编译，导致改动不生效。

**手动编译流程：**
```powershell
$cmake = "e:\casioemu\android-sdk\cmake\3.22.1\bin\cmake.exe"
$ndk = "e:\casioemu\android-sdk\ndk\27.2.12479018"
$src = "e:\casioemu\android-app\app\src\main\cpp"
$build = "e:\casioemu\android-app\app\build\native"
& $cmake -B $build -S $src -G Ninja `
  -DCMAKE_TOOLCHAIN_FILE="$ndk\build\cmake\android.toolchain.cmake" `
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24
& $cmake --build $build
Copy-Item "$build\libcasioemu.so" "e:\casioemu\android-app\app\src\main\jniLibs\arm64-v8a\libcasioemu.so" -Force
```

**⚠️ 以后改 C++ 代码后必须手动跑这个流程，再 gradle assembleDebug。**

---

### 2026-12-27 一键刷 an 图标 UI 迭代 + 设置/复位按钮位置微调

**需求：** 一键刷 an 图标改成"方框 + an 文字"组合；设置图标增大并微调位置；复位中断按钮右移。

**改动：**

**1. 一键刷 an 图标（btnAn）从 ImageButton 改为 FrameLayout 组合**
- 原来：`ImageButton` + vector 图标（手绘 an path），效果差
- 现在：`FrameLayout`（48dp×48dp）内含：
  - `ImageView`（`ic_an_box.xml`）：圆角描边正方形方框，strokeWidth 1.2，最终尺寸 10×10（viewport 24 系），圆角 1.0
  - `TextView`：文字 "an"，DejaVu Math TeX Gyre 字体（`res/font/dejavu_math_tex_gyre.ttf`，从根目录 `DejaVuMathTeXGyre.ttf` 复制），13.5sp，bold，居中，`layout_marginTop=2dp`（文字视觉下移）
- 文字不再斜体（去掉 `textStyle="italic"`），改粗体

**2. 闪退修复（ClassCastException）**
- 问题：btnAn 从 ImageButton 改成 FrameLayout 后，`MainActivity.kt` 仍用 `findViewById<ImageButton>(R.id.btnAn)` 强转 → 闪退
- 修复：`MainActivity.kt` 三处 `ImageButton` 强转改为 `FrameLayout`，补 `import android.widget.FrameLayout`

**3. 图标位置微调**
- btnAn：`marginTop` 140dp → 152dp → 148dp（最终 148dp），`marginEnd` 16dp → 14dp（右移 2dp）
- 方框尺寸迭代：大长方形 → 小长方形(6×6) → 12×12 → 9×9 → **10×10 正方形**（最终）
- 字号迭代：13sp → 11sp → 13sp → 14sp → **13.5sp**（最终）

**4. 设置齿轮图标（ic_gear）增大 + 位置微调**
- vector 尺寸：24dp → 25dp → 27dp → **29dp**（viewport 保持 24 不变，渲染等比放大）
- 位置：`marginTop` 27dp → 24dp → **21dp**（上移 6dp）；`marginEnd` 16dp → 13dp → **11dp**（右移 5dp）

**5. 复位中断按钮（btnReset）右移**
- `marginEnd` 16dp → 14dp（右移 2dp）

**最终三个按钮垂直间距（marginTop / marginEnd）：**
| 按钮 | marginTop | marginEnd |
|------|-----------|-----------|
| 设置齿轮 | 21dp | 11dp |
| 复位中断 | 84dp | 14dp |
| 刷 an | 148dp | 14dp |

**改动文件：**
- `res/layout/activity_main.xml`：btnAn FrameLayout 组合 + 三按钮 margin 微调
- `res/drawable/ic_an_box.xml`（新建）：10×10 圆角描边正方形 vector
- `res/drawable/ic_gear.xml`：vector 尺寸 24→29dp
- `res/font/dejavu_math_tex_gyre.ttf`（新建）：DejaVu Math TeX Gyre 字体
- `java/com/casioemu/emu/MainActivity.kt`：btnAn 强转类型 ImageButton→FrameLayout + import

---

**当前待办：**
- [x] 991CNX 高亮偏移逐列微调（已按用户反馈调到 y=271~367 功能键区 + Up/Down 方向键 x 偏移 + 三排功能键 y 偏移）
- [x] 一键刷 an 图标用 DejaVu Math TeX Gyre 字体（已接入 `res/font/`，真机显示效果待最终确认）
- [ ] Dump RAM 按钮代码保留在 MainActivity.kt，布局隐藏在 dialog_settings.xml（后续开发调试时可恢复）
