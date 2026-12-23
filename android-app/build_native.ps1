$ErrorActionPreference = "Continue"

$NDK = "C:/Users/xysixQ/Desktop/casioemu/android-sdk/ndk/27.2.12479018"
$TOOL = "$NDK/toolchains/llvm/prebuilt/windows-x86_64"
$CXX = "$TOOL/bin/clang++.exe"
$CC = "$TOOL/bin/clang.exe"
$SRC = "C:/Users/xysixQ/Desktop/casioemu/android-app/app/src/main/cpp"
$BUILD = "C:/Users/xysixQ/Desktop/casioemu/android-app/app/.manual-build"
$OUT = "C:/Users/xysixQ/Desktop/casioemu/android-app/app/src/main/jniLibs/arm64-v8a"

$TARGET = "--target=aarch64-linux-android24"
$includeFlags = @("-I$SRC", "-I$SRC/core", "-I$SRC/third_party/lua/include")
$cFlags = @("-O2", "-fPIC", "-DANDROID", "-DLUA_USE_POSIX", "-fno-sanitize=all")
$cxxFlags = @("-O2", "-fPIC", "-std=c++17", "-DANDROID", "-fno-sanitize=all")

Remove-Item -Recurse -Force $BUILD -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Path "$BUILD/obj" -Force | Out-Null

$cppFiles = @(
    "jni_bridge.cpp",
    "core/Emulator.cpp",
    "core/Logger.cpp",
    "core/Data/ModelInfo.cpp",
    "core/Chipset/Chipset.cpp",
    "core/Chipset/CPU.cpp",
    "core/Chipset/CPUArithmetic.cpp",
    "core/Chipset/CPUControl.cpp",
    "core/Chipset/CPULoadStore.cpp",
    "core/Chipset/CPUPushPop.cpp",
    "core/Chipset/InterruptSource.cpp",
    "core/Chipset/MMU.cpp",
    "core/Chipset/MMURegion.cpp",
    "core/Peripheral/BatteryBackedRAM.cpp",
    "core/Peripheral/BCDCalc.cpp",
    "core/Peripheral/Keyboard.cpp",
    "core/Peripheral/Miscellaneous.cpp",
    "core/Peripheral/Peripheral.cpp",
    "core/Peripheral/ROMWindow.cpp",
    "core/Peripheral/Screen.cpp",
    "core/Peripheral/StandbyControl.cpp",
    "core/Peripheral/Timer.cpp"
)

$objFiles = @()
foreach ($f in $cppFiles) {
    $name = $f -replace "[/\\]", "_"
    $obj = "$BUILD/obj/$name.o"
    Write-Host "CXX $f"
    & $CXX $TARGET @cxxFlags @includeFlags -c "$SRC/$f" -o $obj 2>&1
    if ($LASTEXITCODE -ne 0) { Write-Host "FAILED: $f"; exit 1 }
    $objFiles += $obj
}

$luaSrc = Get-ChildItem "$SRC/third_party/lua/src/*.c" | Where-Object { $_.Name -ne "lua.c" -and $_.Name -ne "luac.c" }
foreach ($f in $luaSrc) {
    $obj = "$BUILD/obj/lua_$($f.Name).o"
    Write-Host "CC $($f.Name)"
    & $CC $TARGET @cFlags @includeFlags -c $f.FullName -o $obj 2>&1
    if ($LASTEXITCODE -ne 0) { Write-Host "FAILED: $($f.Name)"; exit 1 }
    $objFiles += $obj
}

Write-Host "LINK libcasioemu.so"
$sysLibs = "$TOOL/sysroot/usr/lib/aarch64-linux-android"
$linkFlags = @(
    "--target=aarch64-linux-android24",
    "-shared",
    "-nostdlib++",
    "-Wl,-Bdynamic",
    "-Wl,-z,max-page-size=16384",
    "-o", "$OUT/libcasioemu.so"
)
$libFlags = @(
    "-L$sysLibs",
    "-l:libc.so",
    "-l:libm.so",
    "-llog",
    "-landroid",
    "-ljnigraphics",
    "-l:libc++_shared.so"
)
& $CXX @linkFlags @objFiles @libFlags 2>&1
if ($LASTEXITCODE -ne 0) { Write-Host "LINK FAILED"; exit 1 }

Write-Host "BUILD SUCCESS: $OUT/libcasioemu.so"
