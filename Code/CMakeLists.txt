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


set(STM_LIB_NAME "stm32_lib")
set(AVR_LIB_NAME "avr_lib")

# Includes
set(STAGE "${CMAKE_SOURCE_DIR}/include_stage")
file(REMOVE_RECURSE "${STAGE}")
file(MAKE_DIRECTORY "${STAGE}")
foreach (PLATFORM_LIB_NAME ${STM_LIB_NAME} ${AVR_LIB_NAME})
    file(MAKE_DIRECTORY "${STAGE}/${PLATFORM_LIB_NAME}")
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/${PLATFORM_LIB_NAME}/" "${STAGE}/${PLATFORM_LIB_NAME}/${PLATFORM_LIB_NAME}" SYMBOLIC)
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/common/" "${STAGE}/${PLATFORM_LIB_NAME}/common" SYMBOLIC)
endforeach ()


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
            ETL_NO_STL ETL_NO_CPP_NAN_SUPPORT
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
            "${PROJECT_SOURCE_DIR}/include_stage/${AVR_LIB_NAME}"
    )
endfunction()

function(add_stm32_firmware TARGET DEVICE)
    enable_language(ASM)
    find_program(STM32_OBJCOPY arm-none-eabi-objcopy REQUIRED)
    find_program(STM32_SIZE arm-none-eabi-size REQUIRED)

    include("${CMAKE_CURRENT_SOURCE_DIR}/mcu/${DEVICE}.cmake")

    file(GLOB_RECURSE SOURCE_FILES_SPECIFIC CONFIGURE_DEPENDS
            "${PROJECT_SOURCE_DIR}/src/stm32_lib/*.cpp"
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
            "${PROJECT_SOURCE_DIR}/include_stage/${STM_LIB_NAME}"
    )

    set(COMMON_FLAGS
            -Os -g3 -ffunction-sections -fdata-sections -nostdlib
            -fno-unwind-tables -fno-asynchronous-unwind-tables -Wall -Wextra
    )
    target_compile_options(${TARGET} PRIVATE
            ${MCU_CPU_FLAGS}
            "$<$<COMPILE_LANGUAGE:C,CXX>:${COMMON_FLAGS}>"
            "$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti>"
    )

    foreach(crt IN ITEMS crti crtbegin crtend crtn)
        execute_process(
                COMMAND "${CMAKE_CXX_COMPILER}" ${MCU_CPU_FLAGS} "-print-file-name=${crt}.o"
                OUTPUT_VARIABLE "${crt}"
                OUTPUT_STRIP_TRAILING_WHITESPACE
                COMMAND_ERROR_IS_FATAL ANY
        )
        if(NOT EXISTS "${${crt}}")
            message(FATAL_ERROR "ARM GCC could not locate ${crt}.o")
        endif()
    endforeach()

    target_link_options(${TARGET} PRIVATE
            ${MCU_CPU_FLAGS} -nostdlib "-T${MCU_LINKER_SCRIPT}"
            "LINKER:--gc-sections"
            "LINKER:-Map,${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.map"
            "${crti}" "${crtbegin}"
    )
    target_link_libraries(${TARGET} PRIVATE
            "-Wl,--start-group" c gcc "-Wl,--end-group"
            "${crtend}" "${crtn}"
            etl::etl
    )

    # Obj-copy
    set(BIN "${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.bin")

    add_custom_command(TARGET ${TARGET} POST_BUILD
            BYPRODUCTS "${BIN}"
            COMMAND "${STM32_OBJCOPY}" -O binary "$<TARGET_FILE:${TARGET}>" "${BIN}"
            VERBATIM
    )
endfunction()

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "avr")
    add_subdirectory(examples/shift_register)
    add_subdirectory(examples/spi)
    add_subdirectory(examples/oscillator)
elseif(CMAKE_SYSTEM_PROCESSOR STREQUAL "cortex-m4")
    add_subdirectory(examples/display)
endif()