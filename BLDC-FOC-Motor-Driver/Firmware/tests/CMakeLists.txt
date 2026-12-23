# Testes da lógica pura, com o compilador do computador:
#   cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests
cmake_minimum_required(VERSION 3.20)
project(foc_tests C)
set(CMAKE_C_STANDARD 11)
enable_testing()
add_executable(test_logic
    test_main.c test_logic.c
    ../Src/foc.c ../Src/limits.c ../Src/drive.c ../Src/can_protocol.c)
target_include_directories(test_logic PRIVATE ../Inc)
if(NOT MSVC)
    target_link_libraries(test_logic PRIVATE m)
endif()
add_test(NAME logic COMMAND test_logic)
