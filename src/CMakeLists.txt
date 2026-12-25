cmake_minimum_required(VERSION 3.10)

# 静态 CRT（须在 project() 前设好策略）
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(DuiLib VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_definitions(-DCMAKE -DUNICODE -D_UNICODE)

if(MSVC OR "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
    add_compile_options(/W3 /WX- /utf-8)
endif()

# 兼容旧缓存 / 未走 MSVC_RUNTIME_LIBRARY 的生成器：Debug=/MTd，Release=/MT
foreach(_flag_var
    CMAKE_C_FLAGS_DEBUG CMAKE_CXX_FLAGS_DEBUG
    CMAKE_C_FLAGS_RELEASE CMAKE_CXX_FLAGS_RELEASE
    CMAKE_C_FLAGS_MINSIZEREL CMAKE_CXX_FLAGS_MINSIZEREL
    CMAKE_C_FLAGS_RELWITHDEBINFO CMAKE_CXX_FLAGS_RELWITHDEBINFO)
    if(DEFINED ${_flag_var})
        string(REGEX REPLACE "/MD" "/MT" ${_flag_var} "${${_flag_var}}")
    endif()
endforeach()

# 产物后缀：Debug → *_mtd，Release → *_mt
set(CMAKE_DEBUG_POSTFIX "_mtd")
set(CMAKE_RELEASE_POSTFIX "_mt")
set(CMAKE_MINSIZEREL_POSTFIX "_mt")
set(CMAKE_RELWITHDEBINFO_POSTFIX "_mt")

# 回归测试（src/Tests）。DUILIB_TESTS_ASAN：整库 + 测试用 AddressSanitizer 编译，
# 只能配 Release（ASan 不支持 /MTd），产物后缀改为 _asan，避免覆盖正式的 *_mt 库；不编 Demos。
option(DUILIB_BUILD_TESTS "Build DuiLib regression tests (src/Tests)" OFF)
option(DUILIB_TESTS_ASAN "Build DuiLib and tests with AddressSanitizer" OFF)
if(DUILIB_TESTS_ASAN)
    if(NOT "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
        message(FATAL_ERROR "DUILIB_TESTS_ASAN requires clang-cl")
    endif()
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
        message(FATAL_ERROR "DUILIB_TESTS_ASAN requires CMAKE_BUILD_TYPE=Release (ASan does not support /MTd)")
    endif()
    set(DUILIB_BUILD_TESTS ON CACHE BOOL "Build DuiLib regression tests (src/Tests)" FORCE)
    set(CMAKE_RELEASE_POSTFIX "_asan")

    execute_process(COMMAND ${CMAKE_CXX_COMPILER} /clang:-print-resource-dir
        OUTPUT_VARIABLE _clang_res OUTPUT_STRIP_TRAILING_WHITESPACE)
    file(TO_CMAKE_PATH "${_clang_res}" _clang_res)
    set(_asan_dir "${_clang_res}/lib/windows")
    set(DUILIB_ASAN_RUNTIME_DLL "${_asan_dir}/clang_rt.asan_dynamic-x86_64.dll")
    if(NOT EXISTS "${DUILIB_ASAN_RUNTIME_DLL}")
        message(FATAL_ERROR "ASan runtime not found under ${_asan_dir}")
    endif()

    add_compile_options(-fsanitize=address /Z7 -D_DISABLE_VECTOR_ANNOTATION -D_DISABLE_STRING_ANNOTATION)
    # CMake 直接调 lld-link 链接，不经过 clang-cl，ASan 运行时库要手动加
    string(APPEND CMAKE_EXE_LINKER_FLAGS
        " /DEBUG \"${_asan_dir}/clang_rt.asan_dynamic-x86_64.lib\""
        " \"/wholearchive:${_asan_dir}/clang_rt.asan_static_runtime_thunk-x86_64.lib\"")
endif()

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/../bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/../bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/../bin)

add_subdirectory(3rd)
add_subdirectory(DuiLib)
if(NOT DUILIB_TESTS_ASAN)
    add_subdirectory(Demos)
endif()
if(DUILIB_BUILD_TESTS)
    add_subdirectory(Tests)
endif()

# CMAKE_*_POSTFIX 默认只作用于库；可执行文件需显式设置
function(duilib_apply_crt_postfix_to_exes dir)
    get_property(_targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(_tgt IN LISTS _targets)
        get_target_property(_type ${_tgt} TYPE)
        if(_type STREQUAL "EXECUTABLE")
            set_target_properties(${_tgt} PROPERTIES
                DEBUG_POSTFIX "${CMAKE_DEBUG_POSTFIX}"
                RELEASE_POSTFIX "${CMAKE_RELEASE_POSTFIX}"
                MINSIZEREL_POSTFIX "${CMAKE_MINSIZEREL_POSTFIX}"
                RELWITHDEBINFO_POSTFIX "${CMAKE_RELWITHDEBINFO_POSTFIX}"
            )
        endif()
    endforeach()
    get_property(_subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    foreach(_subdir IN LISTS _subdirs)
        duilib_apply_crt_postfix_to_exes("${_subdir}")
    endforeach()
endfunction()
if(NOT DUILIB_TESTS_ASAN)
    duilib_apply_crt_postfix_to_exes("${CMAKE_CURRENT_SOURCE_DIR}/Demos")
endif()
if(DUILIB_BUILD_TESTS)
    duilib_apply_crt_postfix_to_exes("${CMAKE_CURRENT_SOURCE_DIR}/Tests")
endif()
