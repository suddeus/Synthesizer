cmake_minimum_required(VERSION 4.0)
project(Synthesizer LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

include(FetchContent)
FetchContent_Declare(
        etl
        GIT_REPOSITORY https://github.com/ETLCPP/etl.git
        GIT_TAG        20.49.0
)
FetchContent_MakeAvailable(etl)


file(GLOB_RECURSE SOURCE_FILES_COMMON CONFIGURE_DEPENDS
        "${PROJECT_SOURCE_DIR}/src/common/*.cpp"
)


function(add_avr_firmware TARGET MCU F_CPU)
    find_program(AVR_OBJCOPY avr-objcopy REQUIRED)
    find_program(AVR_SIZE avr-size REQUIRED)

    file(GLOB_RECURSE SOURCE_FILES_SPECIFIC CONFIGURE_DEPENDS
            "${PROJECT_SOURCE_DIR}/src/avr_lib/*.cpp"
    )

    add_executable(${TARGET}
            ${SOURCE_FILES_COMMON}
            ${SOURCE_FILES_SPECIFIC}
            ${ARGN}
    )

    set_target_properties(${TARGET}
            PROPERTIES SUFFIX ".elf"
    )

    target_compile_definitions(${TARGET}
            PRIVATE F_CPU=${F_CPU}
            PUBLIC PLATFORM_${MCU}
    )

    target_compile_options(${TARGET} PRIVATE
            -mmcu=${MCU}
            -Os
            -Wall
            -Wextra
            -ffunction-sections
            -fdata-sections
    )

    target_link_options(${TARGET} PRIVATE
            -mmcu=${MCU}
            -Wl,--gc-sections
    )

    target_link_libraries(${TARGET} PRIVATE
        etl::etl
    )

    set(hex_file "${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.hex")

    add_custom_command(TARGET ${TARGET} POST_BUILD
            BYPRODUCTS "${hex_file}"
            COMMAND "${AVR_OBJCOPY}" -O ihex -R .eeprom
            "$<TARGET_FILE:${TARGET}>" "${hex_file}"
            COMMAND "${AVR_SIZE}" "$<TARGET_FILE:${TARGET}>"
            VERBATIM
    )

    target_include_directories(${TARGET} PRIVATE
            ${PROJECT_SOURCE_DIR}/include
    )
endfunction()

function(add_stm32_firmware TARGET DEVICE)
    enable_language(ASM)
    find_program(STM32_OBJCOPY arm-none-eabi-objcopy REQUIRED)
    find_program(STM32_SIZE arm-none-eabi-size REQUIRED)

    include("${CMAKE_CURRENT_SOURCE_DIR}/mcu/${DEVICE}.cmake")

    file(GLOB_RECURSE SOURCE_FILES_SPECIFIC CONFIGURE_DEPENDS
            "${PROJECT_SOURCE_DIR}/src/stm_lib/*.cpp"
#            "${STM32_CMSIS_DEVICE}/*.c"
#            "${STM32_CMSIS_CORE}/*.c"
#            "${STM32_LL}/*.c"
    )

    # Compilation
    add_executable(${TARGET}
            ${SOURCE_FILES_COMMON}
            ${SOURCE_FILES_SPECIFIC}
            ${MCU_SOURCES}
            ${ARGN}
    )

    target_sources(${TARGET} PRIVATE ${MCU_SOURCES})

    set_target_properties(${TARGET}
            PROPERTIES SUFFIX ".elf"
    )

    target_compile_definitions(${TARGET}
            PRIVATE ${MCU_DEFINITIONS}
            PUBLIC PLATFORM_${MCU}
    )

    target_include_directories(${TARGET} SYSTEM PRIVATE
            "${STM32_CMSIS_CORE}/Include"
            "${STM32_CMSIS_DEVICE}/Include"
            "${STM32_LL}/Inc"
            "${PROJECT_SOURCE_DIR}/include"
    )

    set(COMMON_FLAGS
            -Os -g3 -ffreestanding -ffunction-sections -fdata-sections
            -fno-unwind-tables -fno-asynchronous-unwind-tables -Wall -Wextra
    )
    target_compile_options(${TARGET} PRIVATE
            ${MCU_CPU_FLAGS}
            "$<$<COMPILE_LANGUAGE:C,CXX>:${COMMON_FLAGS}>"
            "$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti>"
    )
    target_link_options(${TARGET} PRIVATE
            ${MCU_CPU_FLAGS} -nostdlib "-T${MCU_LINKER_SCRIPT}"
            "LINKER:--gc-sections" "LINKER:-Map,${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.map"
    )
    target_link_libraries(${TARGET} PRIVATE gcc)

    # Obj-copy
    set(BIN "${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.bin")

    add_custom_command(TARGET ${TARGET} POST_BUILD
            BYPRODUCTS "${BIN}"
            COMMAND "${STM32_OBJCOPY}" -O binary "$<TARGET_FILE:${TARGET}>" "${BIN}"
            VERBATIM
    )
#    add_custom_command(OUTPUT "${BIN}"
#            COMMAND "${ARM_OBJCOPY}" -O binary "$<TARGET_FILE:${TARGET}>" "${BIN}"
#            DEPENDS ${TARGET}
#            VERBATIM
#    )
#    add_custom_target(${TARGET} ALL DEPENDS "${BIN}")
endfunction()

add_subdirectory(examples/shift_register)
add_subdirectory(examples/spi)
add_subdirectory(examples/oscillator)
add_subdirectory(examples/display)
