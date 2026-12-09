cmake_minimum_required(VERSION 3.20)
project(unishop_bug_lab VERSION 0.2.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)
option(ENABLE_COVERAGE "Enable GCC coverage instrumentation" OFF)
option(BUILD_FUZZERS "Build libFuzzer target with Clang" OFF)

add_library(unishop
    src/product.c
    src/cart.c
    src/pricing.c
    src/auth.c
    src/order.c
    src/storage.c
    src/files.c
)
target_include_directories(unishop PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(unishop PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
target_link_libraries(unishop PUBLIC m)

if(ENABLE_SANITIZERS)
    target_compile_options(unishop PUBLIC -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined)
    target_link_options(unishop PUBLIC -fsanitize=address,undefined)
endif()

if(ENABLE_COVERAGE)
    target_compile_options(unishop PUBLIC -O0 -g --coverage)
    target_link_options(unishop PUBLIC --coverage)
endif()

add_executable(unishop_cli src/main.c)
target_link_libraries(unishop_cli PRIVATE unishop)

include(CTest)
if(BUILD_TESTING)
    add_executable(unishop_tests tests/test_main.c)
    target_link_libraries(unishop_tests PRIVATE unishop)
    add_test(NAME unishop_tests COMMAND unishop_tests)

    add_executable(test_unit tests/test_unit.c)
    target_link_libraries(test_unit PRIVATE unishop)
    add_test(NAME test_unit COMMAND test_unit)

    add_executable(test_table tests/test_table.c)
    target_link_libraries(test_table PRIVATE unishop)
    add_test(NAME test_table COMMAND test_table)

    add_executable(test_integration tests/test_integration.c)
    target_link_libraries(test_integration PRIVATE unishop)
    add_test(NAME test_integration COMMAND test_integration)

    add_executable(test_memory tests/test_memory.c)
    target_link_libraries(test_memory PRIVATE unishop)
    add_test(NAME test_memory COMMAND test_memory)
endif()

if(BUILD_FUZZERS)
    target_compile_options(unishop PUBLIC -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined)
    target_link_options(unishop PUBLIC -fsanitize=address,undefined)

    add_executable(fuzz_driver
        fuzz/driver.c
        fuzz/fuzz_import.c
    )
    target_link_libraries(fuzz_driver PRIVATE unishop)

    add_executable(gen_seed fuzz/gen_seed.c)

    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        target_compile_options(fuzz_driver PRIVATE -g -O1 -fsanitize=fuzzer)
        target_link_options(fuzz_driver PRIVATE -fsanitize=fuzzer)
    endif()
endif()
