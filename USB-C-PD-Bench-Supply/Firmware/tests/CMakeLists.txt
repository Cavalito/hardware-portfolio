# Testes da lógica sem hardware. Usam o compilador do computador, não o da placa.
cmake_minimum_required(VERSION 3.20)
project(usb_pd_bench_tests C)

set(CMAKE_C_STANDARD 11)
add_executable(test_logic test_logic.c ../Src/cc_filter.c ../Src/convert.c ../Src/supply.c ../Src/text.c)
target_include_directories(test_logic PRIVATE ../Inc)

enable_testing()
add_test(NAME logic COMMAND test_logic)
