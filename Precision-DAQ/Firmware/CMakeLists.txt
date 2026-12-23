cmake_minimum_required(VERSION 3.20)
project(precision_daq C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(daq.elf
    startup/startup_stm32g031.c
    Src/main.c
    Src/system.c
    Src/supply.c
    Src/rs485.c
    Src/ads124.c
    Src/scan.c
    Src/store.c
    Src/config.c
    Src/plan.c
    Src/sensors.c
    Src/daq.c
    Src/modbus.c)

target_compile_definitions(daq.elf PRIVATE STM32G031xx)
target_include_directories(daq.elf PRIVATE Inc)
target_include_directories(daq.elf SYSTEM PRIVATE
    Drivers/CMSIS/Core Drivers/CMSIS/Device)
target_compile_options(daq.elf PRIVATE
    -mcpu=cortex-m0plus -mthumb -Os -g3
    -Wall -Wextra -Werror -Wshadow -Wconversion
    -ffunction-sections -fdata-sections)

set(LD_SCRIPT ${CMAKE_SOURCE_DIR}/linker/stm32g031k8.ld)
set_target_properties(daq.elf PROPERTIES LINK_DEPENDS ${LD_SCRIPT})
target_link_options(daq.elf PRIVATE
    -mcpu=cortex-m0plus -mthumb -nostartfiles --specs=nano.specs
    -T${LD_SCRIPT} -Wl,--gc-sections -Wl,--fatal-warnings
    -Wl,-Map=${CMAKE_BINARY_DIR}/daq.map -Wl,--print-memory-usage)
target_link_libraries(daq.elf PRIVATE m)

add_custom_command(TARGET daq.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:daq.elf> daq.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:daq.elf> daq.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:daq.elf>)
