include(CheckLinkerFlag)

add_library(fixture_host SHARED fixture_host.c)
set_target_properties(fixture_host PROPERTIES
    OUTPUT_NAME "mcpe_test_host"
    PREFIX "lib"
)
target_compile_options(fixture_host PRIVATE -fPIC)
target_link_options(fixture_host PRIVATE -nostdlib)

add_library(fixture_plain SHARED fixture_guest.c)
target_compile_options(fixture_plain PRIVATE -fPIC -O2)
target_link_options(fixture_plain PRIVATE -nostdlib -Wl,--no-as-needed)
target_link_libraries(fixture_plain PRIVATE fixture_host)

set(TEST_COMPILE_DEFS
    "FIXTURE_PLAIN_PATH=\"$<TARGET_FILE:fixture_plain>\""
)

check_linker_flag(C "-Wl,-z,pack-relative-relocs" HAVE_PACK_RELATIVE_RELOCS)
if(HAVE_PACK_RELATIVE_RELOCS)
    add_library(fixture_relr SHARED fixture_guest.c)
    target_compile_options(fixture_relr PRIVATE -fPIC -O2)
    target_link_options(fixture_relr PRIVATE -nostdlib -Wl,--no-as-needed -Wl,-z,pack-relative-relocs)
    target_link_libraries(fixture_relr PRIVATE fixture_host)
    list(APPEND TEST_COMPILE_DEFS
        "FIXTURE_RELR_PATH=\"$<TARGET_FILE:fixture_relr>\""
    )
endif()

add_executable(mcpe_linker_tests linker_tests.cpp)
target_link_libraries(mcpe_linker_tests PRIVATE linker)
target_compile_definitions(mcpe_linker_tests PRIVATE ${TEST_COMPILE_DEFS})

add_test(NAME mcpe_linker_tests COMMAND mcpe_linker_tests)
