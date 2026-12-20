cmake_minimum_required(VERSION 3.20)
project(noio_firmware C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(noio.elf
    startup/startup_stm32g0b1.c
    Src/main.c
    Src/system.c
    Src/io.c
    Src/adc.c
    Src/rs485.c
    Src/can.c
    Src/console.c
    Src/config.c
    Src/node.c
    Src/measure.c
    Src/modbus.c
    Src/can_protocol.c)

target_compile_definitions(noio.elf PRIVATE STM32G0B1xx)
target_include_directories(noio.elf PRIVATE Inc)
target_include_directories(noio.elf SYSTEM PRIVATE
    Drivers/CMSIS/Core Drivers/CMSIS/Device)
target_compile_options(noio.elf PRIVATE
    -mcpu=cortex-m0plus -mthumb -Os -g3
    -Wall -Wextra -Werror -Wshadow -Wconversion
    -ffunction-sections -fdata-sections -ffreestanding)

set(LD_SCRIPT ${CMAKE_SOURCE_DIR}/linker/stm32g0b1cb.ld)
set_target_properties(noio.elf PROPERTIES LINK_DEPENDS ${LD_SCRIPT})
target_link_options(noio.elf PRIVATE
    -mcpu=cortex-m0plus -mthumb -nostartfiles --specs=nano.specs
    -T${LD_SCRIPT} -Wl,--gc-sections -Wl,--fatal-warnings
    -Wl,-Map=${CMAKE_BINARY_DIR}/noio.map -Wl,--print-memory-usage)

add_custom_command(TARGET noio.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:noio.elf> noio.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:noio.elf> noio.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:noio.elf>)
