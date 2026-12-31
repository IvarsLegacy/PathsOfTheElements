cmake_minimum_required(VERSION 3.21)
project(PfadeDll VERSION 1.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
# CommonLibSSE-NG is linked as a prebuilt static library. Both paths have to be given (Build.ps1 sets them):
set(COMMONLIB_SDK "" CACHE PATH "CommonLibSSE-NG source tree (include/, extern/openvr)")
set(COMMONLIB_PREBUILT "" CACHE PATH "CMake build of CommonLibSSE-NG (CommonLibSSE.lib under _deps/clib-build, vcpkg_installed with spdlog, fmt, DirectXTK)")
if(NOT EXISTS "${COMMONLIB_SDK}/include/SKSE/SKSE.h" OR NOT EXISTS "${COMMONLIB_PREBUILT}/_deps/clib-build/CommonLibSSE.lib")
	message(FATAL_ERROR "COMMONLIB_SDK and COMMONLIB_PREBUILT must point to CommonLibSSE-NG and to a build of it")
endif()
set(SDK "${COMMONLIB_SDK}")
set(PREBUILT "${COMMONLIB_PREBUILT}")
set(VCPKG_INC "${PREBUILT}/vcpkg_installed/x64-windows-static/include")

add_library(Pfade SHARED src/Main.cpp src/Tree.cpp src/Combat.cpp src/UI.cpp src/Settings.cpp src/Visuals.cpp src/Lang.cpp)
target_include_directories(Pfade PRIVATE src "${SDK}/include" "${SDK}/extern/openvr/headers" "${VCPKG_INC}" "${VCPKG_INC}/directxtk")
target_compile_definitions(Pfade PRIVATE ENABLE_SKYRIM_SE=1 ENABLE_SKYRIM_AE=1 ENABLE_SKYRIM_VR=1 HAS_SKYRIM_MULTI_TARGETING=1 SKSE_SUPPORT_PATCH_SAFETY=1 SPDLOG_COMPILED_LIB SPDLOG_FMT_EXTERNAL WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_link_libraries(Pfade PRIVATE
 "${PREBUILT}/_deps/clib-build/CommonLibSSE.lib"
 "${PREBUILT}/vcpkg_installed/x64-windows-static/lib/spdlog.lib"
 "${PREBUILT}/vcpkg_installed/x64-windows-static/lib/fmt.lib"
 "${PREBUILT}/vcpkg_installed/x64-windows-static/lib/DirectXTK.lib"
 "${SDK}/extern/openvr/lib/win64/openvr_api.lib" advapi32 bcrypt d3d11 d3dcompiler dbghelp dxgi ole32 version)
target_compile_options(Pfade PRIVATE /EHsc /utf-8 /W4 /permissive- /Zc:preprocessor /wd4100 /wd4189)
# the names of the source files that end up in the DLL (log and error texts) without the folders of whoever builds it
foreach(dir "${CMAKE_CURRENT_SOURCE_DIR}" "${SDK}")
	file(TO_NATIVE_PATH "${dir}/" dir)
	target_compile_options(Pfade PRIVATE "/d1trimfile:${dir}")
endforeach()
target_link_options(Pfade PRIVATE /OPT:REF /OPT:ICF)
