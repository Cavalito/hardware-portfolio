cmake_minimum_required(VERSION 3.20)
project(snow_globe C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(globe.elf
    startup/startup_stm32g031.c
    Src/main.c
    Src/system.c
    Src/i2c.c
    Src/accel.c
    Src/matrix.c
    Src/audio.c
    Src/sense.c
    Src/app.c
    Src/motion.c
    Src/snow.c
    Src/supply.c
    Src/music.c
    Src/view.c)

target_compile_definitions(globe.elf PRIVATE STM32G031xx)
target_include_directories(globe.elf PRIVATE Inc)
target_include_directories(globe.elf SYSTEM PRIVATE
    Drivers/CMSIS/Core Drivers/CMSIS/Device)
target_compile_options(globe.elf PRIVATE
    -mcpu=cortex-m0plus -mthumb -Os -g3
    -Wall -Wextra -Werror -Wshadow -Wconversion
    -ffunction-sections -fdata-sections)

set(LD_SCRIPT ${CMAKE_SOURCE_DIR}/linker/stm32g031k8.ld)
set_target_properties(globe.elf PROPERTIES LINK_DEPENDS ${LD_SCRIPT})
target_link_options(globe.elf PRIVATE
    -mcpu=cortex-m0plus -mthumb -nostartfiles --specs=nano.specs
    -T${LD_SCRIPT} -Wl,--gc-sections -Wl,--fatal-warnings
    -Wl,-Map=${CMAKE_BINARY_DIR}/globe.map -Wl,--print-memory-usage)
add_custom_command(TARGET globe.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:globe.elf> globe.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:globe.elf> globe.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:globe.elf>)
