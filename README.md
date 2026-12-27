# fx991-cnm

适用于 Android 的 Casio 科学计算器模拟器。

目前支持的型号：  
**fx-991CN X**  
**fx-991CN CW**  
**fx-999CN CW**  

未来可能支持（在吃大饼）：  
**fx-991CN CW II**  
**fx-82ES PLUS**  
**...**  

本项目由桌面端 [CasioEmuNeo](https://github.com/Kei-Tharp/CasioEmuNeo) 逆向移植而来，将其基于 SDL 的仿真核心剥离并迁移至 Android NDK，Kotlin 层通过 JNI 桥接驱动原生 View 渲染。——AI写的

## 架构（这个也是AI写的）

```
┌─────────────────────────────────────────┐
│  Kotlin (UI)                            │
│  ├─ MainActivity / 设置弹窗 / 型号选择    │
│  └─ EmulatorView (Choreographer 帧循环)  │
└──────────────┬──────────────────────────┘
               │ JNI
┌──────────────▼──────────────────────────┐
│  C++ 仿真核心 (NDK)                      │
│  ├─ nX-U8 指令集 CPU                     │
│  ├─ MMU / 中断控制器                     │
│  ├─ 外设模型 (键盘矩阵 / LCD / 定时器)    │
│  └─ Lua 5.3.6 型号配置脚本               │
└─────────────────────────────────────────┘
```

仿真核心直接渲染至 RGBA 内存缓冲区，由 Kotlin 侧的自定义 `View` 合成显示。触摸输入采用"背景图 + 坐标命中检测"方案，支持多点触控。程序目的在完全模拟真机操作，所以理论支持四键进自检以及刷an和复位中断/刷字等玩法，实际异常表现可能由于环境原因不如意，但基本操作仍可实现。

## 功能

- fx-991CN X / fx-991CN CW / fx-999CN CW 多型号切换
- 多点触控同步，无锁键（部分系统需要自行寻找方法如添加至游戏模式列表来防止触发系统手势）
- 长按方向键使用固件原生重复移动光标
- 退后台状态冻结（需要系统不杀后台）
- 按键震动
- MD 3 设置界面
- 包括刷an和复位中断等快捷功能
- 预留 Dump RAM 方法（调试用），要使用仅需在界面添加一个按钮

## 构建

环境要求：Android Studio（或命令行 Gradle），NDK 27.2.12479018，CMake 3.22.1。  
本机使用Gradle 8.9

```bash
# 原生库
cmake -B app/.manual-build/cmake-build -S app/src/main/cpp
cmake --build app/.manual-build/cmake-build

# APK
gradle :app:assembleDebug
```

生成的 APK 位于 `app/build/outputs/apk/debug/`。

- minSdk 24，targetSdk 36，arm64-v8a 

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

## 开发  

如果你使用ai进行开发，请务必先让ai阅读/dev下的Dev_guide_for_AI.md，里面有项目总览和开发注意事项。  

## 致谢

- 仿真核心移植自 **CasioEmuNeo**（Kei-Tharp）
- Lua 5.3.6 嵌入式解释器
- stb_image 图像解码

## 许可

本项目仅供学习与研究用途。Casio、fx-991CN 为 Casio Computer Co., Ltd. 的注册商标，固件版权归原厂商所有。
如侵权请联系本人删库。

---

# EN_VER

This is a repository of a Casio calculator emulator on Android.  

Now it supports:    
**fx-991CN X**  
**fx-991CN CW**  
**fx-999CN CW**  

May add support in the future:  
**fx-991CN CW II**  
**fx-82ES PLUS**  
**...**  

This project is based on Desktop version [CasioEmuNeo](https://github.com/Kei-Tharp/CasioEmuNeo) .  

## FUNCTIONS

- fx-991CN X / fx-991CN CW / fx-999CN CW Multi-model switching
- multi-point touching with no block button ( you may add the app to Gaming mode list on some customized ROM to avoid calling system gesture )  
- long press the arrow keys to move the cursor like the real calculator
- freeze in the background state ( requires [Don't kill my app!](https://dontkillmyapp.com/))
- vibration
- MD 3 setting page
- shortcuts of flashing 'an' and resetting interrupt
- reserved Dump RAM method（ for debugging ），adding an entry button is the only thing to do when needed

## DEVELOPPING  

If you use AI to help you complete your program, please let your AI agent read Dev_guide_for_AI.md ( In Chinese ) at /dev first, here is the guide, description of every file and developing notice point. THANKS.

## COMPLAINTS

? Author is an idiot that use AI to write CN version and complete EN version by herself.   
? My cat is lying on the edge of my keyboard, so you may see some mistakes in the documents. This is normal. Please do **NOT** add new issue due to this or similar reason!
