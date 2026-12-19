cmake_minimum_required(VERSION 3.13)

project(mcpelauncher-linker LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED 17)

include(CheckSymbolExists)
set(CMAKE_REQUIRED_DEFINITIONS -D_GNU_SOURCE)
check_symbol_exists(strlcpy "string.h" HAVE_STRLCPY)
check_symbol_exists(strlcat "string.h" HAVE_STRLCAT)
unset(CMAKE_REQUIRED_DEFINITIONS)

add_library(linker STATIC
    bionic/linker/rt.cpp
    bionic/linker/linker_gdb_support.cpp
    bionic/libc/bionic/bionic_call_ifunc_resolver.cpp
    bionic/linker/linker_dlwarning.cpp
    bionic/linker/dlfcn.cpp
    bionic/linker/linker_phdr.cpp
    bionic/linker/linker_soinfo.cpp
    bionic/linker/linker.cpp
    bionic/linker/linker_utils.cpp
    bionic/linker/linker_debug.cpp
    bionic/linker/linker_block_allocator.cpp
    bionic/linker/linker_mapped_file_fragment.cpp
    bionic/linker/linker_relocate.cpp
    bionic/linker/linker_namespaces.cpp
    bionic/linker/linker_globals.cpp
    bionic/linker/linker_main.cpp
    bionic/linker/linker_sdk_versions.cpp
    bionic/linker/linker_logger.cpp
    bionic/linker/arch/arm_neon/linker_gnu_hash_neon.cpp
    bionic/libc/async_safe/async_safe_log.cpp
    bionic/libdl/libdl.cpp
    core/base/mapped_file.cpp
    core/base/file.cpp
    core/base/logging.cpp
    core/base/liblog_symbols.cpp
    core/base/stringprintf.cpp
    core/base/strings.cpp
    core/base/threads.cpp
    core/liblog/logger_write.cpp
    core/liblog/properties.cpp
    core/libziparchive/zip_archive.cc
    src/zip_archive_stream_entry.cc
    public_include/mcpelauncher/dlext.h
    public_include/mcpelauncher/linker.h
    src/linker.cpp
)
target_link_libraries(linker PUBLIC z pthread ${LINKER_LIBS})
target_include_directories(linker PRIVATE include core/base/include core/liblog/include core/libcutils/include)
target_compile_definitions(linker PRIVATE _GNU_SOURCE)
target_compile_options(linker PRIVATE -include compat.h)
target_include_directories(linker PUBLIC public_include)

if(HAVE_STRLCPY)
    target_compile_definitions(linker PRIVATE HAVE_STRLCPY=1)
else()
    target_sources(linker PRIVATE bionic/libc/upstream-openbsd/lib/libc/string/strlcpy.c)
endif()

if(HAVE_STRLCAT)
    target_compile_definitions(linker PRIVATE HAVE_STRLCAT=1)
else()
    target_sources(linker PRIVATE bionic/libc/upstream-openbsd/lib/libc/string/strlcat.c)
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    option(MCPE_LINKER_BUILD_TESTS "Build mcpe-linker tests" ON)
else()
    option(MCPE_LINKER_BUILD_TESTS "Build mcpe-linker tests" OFF)
endif()

if(MCPE_LINKER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()