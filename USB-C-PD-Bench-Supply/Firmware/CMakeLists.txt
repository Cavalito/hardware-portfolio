cmake_minimum_required(VERSION 3.20)
project(usb_pd_bench C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

set(LINKER_SCRIPT ${CMAKE_SOURCE_DIR}/linker/STM32G031K8.ld)

add_executable(usb_pd_bench
    startup/startup_stm32g031.c
    Src/main.c
    Src/board.c
    Src/adc.c
    Src/i2c.c
    Src/ina226.c
    Src/pd.c
    Src/input.c
    Src/console.c
    Src/ssd1306.c
    Src/ui.c
    Src/convert.c
    Src/cc_filter.c
    Src/supply.c
    Src/text.c)

set_target_properties(usb_pd_bench PROPERTIES SUFFIX .elf LINK_DEPENDS ${LINKER_SCRIPT})
target_compile_definitions(usb_pd_bench PRIVATE STM32G031xx)
target_include_directories(usb_pd_bench PRIVATE Inc)
target_include_directories(usb_pd_bench SYSTEM PRIVATE Drivers/CMSIS/Core Drivers/CMSIS/Device)
target_compile_options(usb_pd_bench PRIVATE
    -mcpu=cortex-m0plus -mthumb -Os -g3
    -Wall -Wextra -Werror -Wshadow -Wundef
    -ffunction-sections -fdata-sections -ffreestanding)
target_link_options(usb_pd_bench PRIVATE
    -mcpu=cortex-m0plus -mthumb
    -T${LINKER_SCRIPT} -nostartfiles --specs=nano.specs
    -Wl,--gc-sections -Wl,--print-memory-usage
    -Wl,-Map=${CMAKE_BINARY_DIR}/usb_pd_bench.map)

add_custom_command(TARGET usb_pd_bench POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:usb_pd_bench> usb_pd_bench.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:usb_pd_bench> usb_pd_bench.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:usb_pd_bench>)
