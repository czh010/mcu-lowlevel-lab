cmake_minimum_required(VERSION 3.20)

# 交叉编译：arm-none-eabi-gcc
set(CMAKE_SYSTEM_NAME      Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

project(stm32_dma_uart C ASM)

set(MCU_FLAGS "-mcpu=cortex-m3 -mthumb -mfloat-abi=soft")

# STM32CubeF1 仓库路径：默认放在 third_party/ 下，也可 -DCUBE_F1_PATH=... 覆盖
if(NOT DEFINED CUBE_F1_PATH)
    set(CUBE_F1_PATH "${CMAKE_CURRENT_SOURCE_DIR}/third_party/STM32CubeF1")
endif()
if(NOT EXISTS "${CUBE_F1_PATH}/Drivers/CMSIS/Device/ST/STM32F1xx/Include")
    message(FATAL_ERROR
        "STM32CubeF1 not found at ${CUBE_F1_PATH}\n"
        "git clone --depth 1 https://github.com/STMicroelectronics/STM32CubeF1 third_party/STM32CubeF1")
endif()

set(HAL_DIR  "${CUBE_F1_PATH}/Drivers/STM32F1xx_HAL_Driver")
set(CMSIS_DIR "${CUBE_F1_PATH}/Drivers/CMSIS")

add_compile_definitions(
    STM32F103xB
    USE_HAL_DRIVER
    HAL_MODULE_ENABLED
)

add_compile_options(${MCU_FLAGS} -Wall -Wextra -O2 -ffunction-sections -fdata-sections)

include_directories(
    Core/Inc
    ${HAL_DIR}/Inc
    ${HAL_DIR}/Inc/Legacy
    ${CMSIS_DIR}/Device/ST/STM32F1xx/Include
    ${CMSIS_DIR}/Include
)

# 只编译本工程实际用到的 HAL 模块，避免拉满整个 HAL 库
set(HAL_SOURCES
    ${HAL_DIR}/Src/stm32f1xx_hal.c
    ${HAL_DIR}/Src/stm32f1xx_hal_cortex.c
    ${HAL_DIR}/Src/stm32f1xx_hal_rcc.c
    ${HAL_DIR}/Src/stm32f1xx_hal_rcc_ex.c
    ${HAL_DIR}/Src/stm32f1xx_hal_gpio.c
    ${HAL_DIR}/Src/stm32f1xx_hal_dma.c
    ${HAL_DIR}/Src/stm32f1xx_hal_uart.c
    ${CMSIS_DIR}/Device/ST/STM32F1xx/Source/Templates/system_stm32f1xx.c
)

set(APP_SOURCES
    Core/Src/main.c
    Core/Src/usart.c
    Core/Src/dma.c
    Core/Src/stm32f1xx_it.c
)

set(STARTUP "${CUBE_F1_PATH}/Drivers/CMSIS/Device/ST/STM32F1xx/Source/Templates/gcc/startup_stm32f103xb.s")

add_executable(${PROJECT_NAME}.elf ${APP_SOURCES} ${HAL_SOURCES} ${STARTUP})

set_target_properties(${PROJECT_NAME}.elf PROPERTIES SUFFIX ".elf")

target_link_options(${PROJECT_NAME}.elf PRIVATE
    ${MCU_FLAGS}
    -T${CMAKE_CURRENT_SOURCE_DIR}/STM32F103C8Tx_FLASH.ld
    --specs=nano.specs
    --specs=nosys.specs
    -Wl,--gc-sections
    -Wl,-Map=${PROJECT_NAME}.map
)

# 生成 hex / bin，便于 ST-Link Utility 或 OpenOCD 烧录
add_custom_command(TARGET ${PROJECT_NAME}.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:${PROJECT_NAME}.elf> ${PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${PROJECT_NAME}.elf> ${PROJECT_NAME}.bin
    COMMAND ${CMAKE_SIZE}   $<TARGET_FILE:${PROJECT_NAME}.elf>
    COMMENT "generate hex/bin and show size"
)
