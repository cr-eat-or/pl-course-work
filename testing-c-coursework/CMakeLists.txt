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
    add_test(NAME unishop_cli_smoke COMMAND unishop_cli)

    add_executable(unishop_tests
        tests/test_main.c
        tests/minitest.c
        tests/test_catalog.c
        tests/test_account_order.c
        tests/test_storage_files.c
    )
    target_include_directories(unishop_tests PRIVATE tests)
    target_link_libraries(unishop_tests PRIVATE unishop)
    add_test(NAME unishop_tests COMMAND unishop_tests)

    add_executable(unishop_tests_pcp tests/test_product_cart_pricing.c tests/minitest.c)
    target_link_libraries(unishop_tests_pcp PRIVATE unishop)
    foreach(pcp_test
        test_product_init_long_strings
        test_product_init_negative_price
        test_product_reserve_whole_stock
        test_product_reserve_zero_quantity
        test_product_release_invalid_quantity
        test_cart_add_capacity
        test_cart_add_zero_quantity
        test_cart_add_same_sku_sums
        test_cart_remove_middle_and_full
        test_cart_subtotal_large_values
        test_pricing_negative_tax
        test_pricing_fixed_coupon_cap
        test_pricing_tax_overflow
        test_pricing_invalid_cart
        test_pricing_table_regression
        test_pricing_error_keeps_output)
        add_test(NAME ${pcp_test} COMMAND unishop_tests_pcp ${pcp_test})
    endforeach()
endif()

if(BUILD_FUZZERS)
    if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "BUILD_FUZZERS requires Clang")
    endif()
    add_executable(fuzz_import fuzz/fuzz_import.c)
    target_link_libraries(fuzz_import PRIVATE unishop)
    target_compile_options(fuzz_import PRIVATE -g -O1 -fsanitize=fuzzer,address,undefined)
    target_link_options(fuzz_import PRIVATE -fsanitize=fuzzer,address,undefined)
endif()
