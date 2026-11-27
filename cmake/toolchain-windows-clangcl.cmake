# Cross-compile for Windows x64 (MSVC ABI) on Linux with clang-cl + lld-link,
# using the MSVC CRT and Windows SDK fetched by scripts/setup_xwin.sh.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_VERSION 10.0)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

set(PERDE_XWIN_DIR "${CMAKE_CURRENT_LIST_DIR}/../build/xwin" CACHE PATH "xwin splat output")
get_filename_component(PERDE_XWIN_DIR "${PERDE_XWIN_DIR}" ABSOLUTE)

# The current MSVC STL requires clang 19 or newer (apt: clang-19 lld-19 llvm-19).
set(PERDE_LLVM_BIN "/usr/lib/llvm-19/bin" CACHE PATH "LLVM 19+ bin directory")
set(_perde_cl "${CMAKE_CURRENT_LIST_DIR}/../build/tools/clang-cl")
if(NOT EXISTS "${_perde_cl}")
  get_filename_component(_perde_cl_dir "${_perde_cl}" DIRECTORY)
  file(MAKE_DIRECTORY "${_perde_cl_dir}")
  file(CREATE_LINK "${PERDE_LLVM_BIN}/clang" "${_perde_cl}" SYMBOLIC)   # clang runs in cl mode by name
endif()
get_filename_component(_perde_cl "${_perde_cl}" ABSOLUTE)
set(CMAKE_C_COMPILER "${_perde_cl}")
set(CMAKE_CXX_COMPILER "${_perde_cl}")
set(CMAKE_LINKER "${PERDE_LLVM_BIN}/lld-link")
set(CMAKE_AR "${PERDE_LLVM_BIN}/llvm-lib")
set(CMAKE_RC_COMPILER "${PERDE_LLVM_BIN}/llvm-rc")
set(CMAKE_MT "${PERDE_LLVM_BIN}/llvm-mt")
set(CMAKE_C_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-windows-msvc)

set(_inc "/imsvc${PERDE_XWIN_DIR}/crt/include /imsvc${PERDE_XWIN_DIR}/sdk/include/ucrt /imsvc${PERDE_XWIN_DIR}/sdk/include/um /imsvc${PERDE_XWIN_DIR}/sdk/include/shared /imsvc${PERDE_XWIN_DIR}/sdk/include/winrt")
get_filename_component(_perde_fix "${CMAKE_CURRENT_LIST_DIR}/win-clangcl-fixes.h" ABSOLUTE)
set(CMAKE_C_FLAGS_INIT "${_inc} /FI${_perde_fix}")
set(CMAKE_CXX_FLAGS_INIT "${_inc} /EHsc /FI${_perde_fix}")
set(CMAKE_RC_FLAGS_INIT "-I${PERDE_XWIN_DIR}/sdk/include/um -I${PERDE_XWIN_DIR}/sdk/include/shared -I${PERDE_XWIN_DIR}/crt/include")
set(_lib "/libpath:${PERDE_XWIN_DIR}/crt/lib/x86_64 /libpath:${PERDE_XWIN_DIR}/sdk/lib/um/x86_64 /libpath:${PERDE_XWIN_DIR}/sdk/lib/ucrt/x86_64")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_lib}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_lib}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_lib}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# xwin ships release CRT libraries only: compiler checks and the build use the static release CRT.
set(CMAKE_TRY_COMPILE_CONFIGURATION Release)
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
