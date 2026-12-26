# fx991-cnm

Android 平台的 Casio 科学计算器模拟器，支持 **fx-991CN X**、**fx-991CN CW** 与 **fx-999CN CW** 三款机型。

本项目由桌面端 [CasioEmuNeo](https://github.com/Kei-Tharp/CasioEmuNeo) 逆向移植而来，将其基于 SDL 的仿真核心剥离并迁移至 Android NDK，Kotlin 层通过 JNI 桥接驱动原生 View 渲染。

## 架构

```
┌─────────────────────────────────────────┐
│  Kotlin (UI)                            │
│  ├─ MainActivity / 设置弹窗 / 型号选择   │
│  └─ EmulatorView (Choreographer 帧循环)   │
└──────────────┬──────────────────────────┘
               │ JNI
┌──────────────▼──────────────────────────┐
│  C++ 仿真核心 (NDK)                     │
│  ├─ nX-U8 指令集 CPU                    │
│  ├─ MMU / 中断控制器                    │
│  ├─ 外设模型 (键盘矩阵 / LCD / 定时器)   │
│  └─ Lua 5.3.6 型号配置脚本              │
└─────────────────────────────────────────┘
```

仿真核心直接渲染至 RGBA 内存缓冲区，由 Kotlin 侧的自定义 `View` 合成显示。触摸输入采用"背景图 + 坐标命中检测"方案，支持多点触控，包括 SHIFT + AC + 7 + 电源四键组合进入自检模式。

## 功能

- fx-991CN X / fx-991CN CW / fx-999CN CW 多型号切换，可设为默认
- 多点触控同步，无幽灵锁键
- 长按按键自动重复（固件原生 repeat）
- 退后台状态冻结，重进不重置
- Material Design 3 设置界面

## 构建

环境要求：Android Studio（或命令行 Gradle），NDK 27.2.12479018，CMake 3.22.1。

```bash
# 原生库
cmake -B app/.manual-build/cmake-build -S app/src/main/cpp
cmake --build app/.manual-build/cmake-build

# APK
gradle :app:assembleDebug
```

生成的 APK 位于 `app/build/outputs/apk/debug/`。

- minSdk 24，targetSdk 36，arm64-v8a
- 固件（`rom.bin`）与型号配置（`model.lua`）已内置在 `assets/models/` 中

## 目录结构

```
├── android-app/              Android 工程
│   └── app/src/main/
│       ├── cpp/              NDK 仿真核心 + JNI 桥接
│       ├── java/com/casioemu/emu/   Kotlin UI
│       └── assets/models/     fx991cnx / fx991cncw / fx999cncw 编译固件（interface.png / model.lua / rom.bin）
├── dev/                     开发参考（编译资源副本 / 反汇编，不参与编译）
│   ├── fx991cnx/            fx-991CN X 反汇编与型号文件
│   ├── fx991cncw/           fx-991CN CW 反汇编与型号文件
│   └── fx999cncw/           fx-999CN CW 编译资源副本与反汇编
└── CHANGELOG.md              开发修改日志
```

## 致谢

- 仿真核心移植自 **CasioEmuNeo**（Kei-Tharp）
- Lua 5.3.6 嵌入式解释器
- stb_image 图像解码

## 许可

本项目仅供学习与研究用途。Casio、fx-991CN 为 Casio Computer Co., Ltd. 的注册商标，固件版权归原厂商所有。
