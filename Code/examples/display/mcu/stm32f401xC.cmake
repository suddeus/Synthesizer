set(MCU_DEFINITIONS STM32F401xC USER_VECT_TAB_ADDRESS)
set(MCU_CPU_FLAGS -mcpu=cortex-m4 -mthumb -mfloat-abi=soft)

set(STM32_LL "${PROJECT_SOURCE_DIR}/vendor/stm32f4xx/hal-driver")
set(STM32_CMSIS_DEVICE "${PROJECT_SOURCE_DIR}/vendor/stm32f4xx/cmsis-device")
set(STM32_CMSIS_CORE  "${PROJECT_SOURCE_DIR}/vendor/cmsis-core/CMSIS/Core")

set(DEVICE_TEMPLATES ${STM32_CMSIS_DEVICE}/Source/Templates)
set(MCU_SOURCES
        "${DEVICE_TEMPLATES}/system_stm32f4xx.c"
        "${DEVICE_TEMPLATES}/gcc/startup_stm32f401xc.s"
)

set(MCU_LINKER_SCRIPT "${PROJECT_SOURCE_DIR}/scripts/stm32f401xx.ld")