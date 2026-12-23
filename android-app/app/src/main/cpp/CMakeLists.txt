cmake_minimum_required(VERSION 3.22.1)
set(CMAKE_C_COMPILER_WORLD TRUE)
set(CMAKE_CXX_COMPILER_WORLD TRUE)
project(casioemu)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD 99)

file(GLOB LUA_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/src/*.c")
list(REMOVE_ITEM LUA_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/src/lua.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/src/luac.c"
)

add_library(lua STATIC ${LUA_SOURCES})
target_include_directories(lua PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/include")
target_compile_definitions(lua PRIVATE LUA_USE_POSIX)

add_library(casioemu SHARED
    jni_bridge.cpp
    core/Emulator.cpp
    core/Logger.cpp
    core/Data/ModelInfo.cpp
    core/Chipset/Chipset.cpp
    core/Chipset/CPU.cpp
    core/Chipset/CPUArithmetic.cpp
    core/Chipset/CPUControl.cpp
    core/Chipset/CPULoadStore.cpp
    core/Chipset/CPUPushPop.cpp
    core/Chipset/InterruptSource.cpp
    core/Chipset/MMU.cpp
    core/Chipset/MMURegion.cpp
    core/Peripheral/BatteryBackedRAM.cpp
    core/Peripheral/BCDCalc.cpp
    core/Peripheral/Keyboard.cpp
    core/Peripheral/Miscellaneous.cpp
    core/Peripheral/Peripheral.cpp
    core/Peripheral/ROMWindow.cpp
    core/Peripheral/Screen.cpp
    core/Peripheral/StandbyControl.cpp
    core/Peripheral/Timer.cpp
)

target_include_directories(casioemu PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/include"
)

find_library(log-lib log)
find_library(android-lib android)
find_library(bitmap-lib jnigraphics)

target_link_libraries(casioemu
    lua
    ${log-lib}
    ${android-lib}
    ${bitmap-lib}
)

target_link_options(casioemu PRIVATE "-Wl,-z,max-page-size=16384")
