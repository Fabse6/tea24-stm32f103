# Übungsaufgabe 001: Rollladensteuerung mit Zustandsautomat
#
# Wird vom CMakeLists.txt im Hauptverzeichnis per add_subdirectory()
# eingebunden. Linker-Script, Start-up-Code und libopencm3 kommen von dort.

set(ROLLLADEN_TARGET rollladen)

# Baut eine Firmware-Variante aus denselben Quellen. Weitere Argumente sind
# Präprozessor-Definitionen für genau diese Variante.
function(rollladen_firmware NAME)
    add_executable(${NAME}
        src/main.cpp
        src/board.cpp
        src/eingaben.cpp
        src/rollladen.cpp
        ${CMAKE_SOURCE_DIR}/src/startup_stm32f103rb.c
        ${CMAKE_SOURCE_DIR}/src/syscalls.c
    )

    target_include_directories(${NAME} PRIVATE ${LIBOPENCM3_DIR}/include)
    target_compile_definitions(${NAME} PRIVATE STM32F1 ${ARGN})

    target_compile_options(${NAME}
        PRIVATE
            -mcpu=cortex-m3
            -mthumb
            -ffunction-sections
            -fdata-sections
            -fno-common
            -Wall
            -Wextra
            -Wpedantic
            $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
            $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
            $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>
    )

    target_link_options(${NAME}
        PRIVATE
            -mcpu=cortex-m3
            -mthumb
            -T${LINKER_SCRIPT}
            -Wl,--gc-sections
            -Wl,-Map=${NAME}.map
            -Wl,--print-memory-usage
            --specs=nosys.specs
    )

    target_link_libraries(${NAME} PRIVATE ${LIBOPENCM3_LIBRARY})
    add_dependencies(${NAME} libopencm3_build)
endfunction()

rollladen_firmware(${ROLLLADEN_TARGET})

# Musterlösung Teil 3.5: dieselbe Firmware OHNE nullptr-Prüfung vor dem
# Aufruf der Aktion. Nur zum Ausprobieren in Renode und GDB:
#   cmake --build --preset debug --target rollladen_ohne_pruefung
rollladen_firmware(rollladen_ohne_pruefung ROLLLADEN_OHNE_NULLPTR_PRUEFUNG)
set_target_properties(rollladen_ohne_pruefung PROPERTIES EXCLUDE_FROM_ALL TRUE)

# ---------------------------------------------------------------------------
# Tests (ausführen mit: ctest --test-dir build/debug --output-on-failure)
# ---------------------------------------------------------------------------

# Liegt die Übergangstabelle wirklich in .rodata (Flash)? Prüft arm-none-eabi-nm.
add_test(
    NAME rollladen_tabelle_in_rodata
    COMMAND ${CMAKE_COMMAND}
        -DNM=${CMAKE_NM}
        -DELF=$<TARGET_FILE:${ROLLLADEN_TARGET}>
        -DSYMBOL=uebergangstabelle
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_rodata.cmake
)

# Verhalten in Renode prüfen. Braucht Robot Framework, das (noch) nicht im
# Dev-Container installiert ist. Deshalb nur auf Wunsch:
#   cmake --preset debug -DROLLLADEN_ROBOT_TESTS=ON
option(ROLLLADEN_ROBOT_TESTS "Robot-Framework-Tests in Renode ausführen" OFF)
if(ROLLLADEN_ROBOT_TESTS)
    find_program(RENODE_TEST renode-test HINTS /opt/renode REQUIRED)
    add_test(
        NAME rollladen_renode_robot
        COMMAND ${RENODE_TEST}
            --variable ELF:@$<TARGET_FILE:${ROLLLADEN_TARGET}>
            --variable REPL:@${CMAKE_CURRENT_SOURCE_DIR}/renode/rollladen.repl
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/rollladen.robot
    )
endif()
