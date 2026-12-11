# SPDX-License-Identifier: GPL-2.0-or-later
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86)
if(NOT DC_LLVM_ROOT)
  message(FATAL_ERROR "Set DC_LLVM_ROOT to the extracted LLVM-MinGW UCRT host directory.")
endif()
file(TO_CMAKE_PATH "${DC_LLVM_ROOT}" DC_LLVM_ROOT)
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES DC_LLVM_ROOT)
set(CMAKE_C_COMPILER "${DC_LLVM_ROOT}/bin/i686-w64-mingw32-clang.exe")
set(CMAKE_CXX_COMPILER "${DC_LLVM_ROOT}/bin/i686-w64-mingw32-clang++.exe")
set(CMAKE_RC_COMPILER "${DC_LLVM_ROOT}/bin/i686-w64-mingw32-windres.exe")
# Use MinGW startup code and the target's LLVM C++ runtime. Windows supplies UCRT.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static -Wl,--no-insert-timestamp")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-static-libgcc -static-libstdc++ -Wl,--no-insert-timestamp")
