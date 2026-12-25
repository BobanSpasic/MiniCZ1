cmake_minimum_required(VERSION 3.16)
project(MiniCZ1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(minicz_engine
    src/engine/audio_output.cpp
    src/engine/config.cpp
    src/engine/cz1_tone.cpp
    src/engine/cz1_sysex.cpp
    src/engine/cz1_pd.cpp
    src/engine/cz1_envelope.cpp
    src/engine/cz1_vibrato.cpp
    src/engine/cz1_key_follow.cpp
    src/engine/midi_parser.cpp
    src/engine/pd_oscillator.cpp
    src/engine/envelope.cpp
    src/engine/voice.cpp
    src/engine/synth.cpp
    src/engine/tone_bank.cpp
    src/engine/operation_memory.cpp
)
target_include_directories(minicz_engine PUBLIC include)
target_compile_options(minicz_engine PRIVATE -Wall -Wextra -Wpedantic)

option(MINICZ1_BUILD_TESTS "Build host-side tests" ON)
if(MINICZ1_BUILD_TESTS)
    enable_testing()
    add_executable(minicz_tests tests/test_engine.cpp)
    target_link_libraries(minicz_tests PRIVATE minicz_engine)
    target_compile_options(minicz_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME minicz_tests COMMAND minicz_tests)
    add_executable(minicz_config_tests tests/test_config.cpp)
    target_link_libraries(minicz_config_tests PRIVATE minicz_engine)
    target_compile_options(minicz_config_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME minicz_config_tests COMMAND minicz_config_tests)
    add_executable(minicz_tone_bank_tests tests/test_tone_bank.cpp)
    target_link_libraries(minicz_tone_bank_tests PRIVATE minicz_engine)
    target_compile_options(minicz_tone_bank_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME minicz_tone_bank_tests COMMAND minicz_tone_bank_tests)
    add_executable(minicz_audio_output_tests tests/test_audio_output.cpp)
    target_link_libraries(minicz_audio_output_tests PRIVATE minicz_engine)
    target_compile_options(minicz_audio_output_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME minicz_audio_output_tests COMMAND minicz_audio_output_tests)
    add_executable(minicz_operation_memory_tests tests/test_operation_memory.cpp)
    target_link_libraries(minicz_operation_memory_tests PRIVATE minicz_engine)
    target_compile_options(minicz_operation_memory_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME minicz_operation_memory_tests COMMAND minicz_operation_memory_tests)
endif()

# Offline renderer for repeatable tone/audio comparison against CZ-1 hardware.
add_executable(minicz_render tools/render_tone.cpp)
target_link_libraries(minicz_render PRIVATE minicz_engine)
target_compile_options(minicz_render PRIVATE -Wall -Wextra -Wpedantic)

# Host-side tone librarian: inspect MCZB banks and convert direct CZ SysEx banks.
add_executable(minicz_bank tools/tone_bank.cpp)
target_link_libraries(minicz_bank PRIVATE minicz_engine)
target_compile_options(minicz_bank PRIVATE -Wall -Wextra -Wpedantic)

# Host-side operation-memory librarian for decoded 20-byte CZ-1 records.
add_executable(minicz_ops tools/operation_bank.cpp)
target_link_libraries(minicz_ops PRIVATE minicz_engine)
target_compile_options(minicz_ops PRIVATE -Wall -Wextra -Wpedantic)

if(MINICZ1_BUILD_TESTS)
    add_executable(minicz_operation_bank_cli_tests tests/test_operation_bank_cli.cpp)
    target_link_libraries(minicz_operation_bank_cli_tests PRIVATE minicz_engine)
    target_compile_options(minicz_operation_bank_cli_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME minicz_operation_bank_cli_tests
             COMMAND minicz_operation_bank_cli_tests $<TARGET_FILE:minicz_ops>)
endif()
