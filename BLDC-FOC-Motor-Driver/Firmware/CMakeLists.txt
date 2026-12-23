cmake_minimum_required(VERSION 3.20)
project(foc_firmware C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(foc.elf
    startup/startup_stm32g431.c
    Src/main.c
    Src/system.c
    Src/bridge.c
    Src/drv8323.c
    Src/encoder.c
    Src/can.c
    Src/console.c
    Src/settings.c
    Src/drive.c
    Src/foc.c
    Src/limits.c
    Src/can_protocol.c)

set(CPU_FLAGS -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
target_include_directories(foc.elf PRIVATE Inc)
target_include_directories(foc.elf SYSTEM PRIVATE
    Drivers/CMSIS/Core Drivers/CMSIS/Device)
target_compile_definitions(foc.elf PRIVATE STM32G431xx)
target_compile_options(foc.elf PRIVATE
    ${CPU_FLAGS} -Os -g3
    -Wall -Wextra -Werror -Wshadow -Wconversion -Wdouble-promotion
    -ffunction-sections -fdata-sections -ffreestanding -fno-math-errno -fsingle-precision-constant)

set(LD_SCRIPT ${CMAKE_SOURCE_DIR}/linker/stm32g431cb.ld)
set_target_properties(foc.elf PROPERTIES LINK_DEPENDS ${LD_SCRIPT})
target_link_options(foc.elf PRIVATE
    ${CPU_FLAGS} -nostartfiles --specs=nano.specs
    -T${LD_SCRIPT} -Wl,--gc-sections -Wl,--fatal-warnings
    -Wl,-Map=${CMAKE_BINARY_DIR}/foc.map -Wl,--print-memory-usage)

add_custom_command(TARGET foc.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:foc.elf> foc.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:foc.elf> foc.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:foc.elf>)
target_link_libraries(foc.elf PRIVATE m)
