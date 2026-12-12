cmake_minimum_required(VERSION 3.20)

project(rp2350_calculator LANGUAGES CXX)

option(CALC_BUILD_EMULATOR "Build the SDL2 desktop emulator when SDL2 is available" ON)
option(CALC_BUILD_TESTS "Build host-side tests" ON)
option(CALC_USE_FLOAT "Use float instead of double for CalcReal" OFF)

add_library(calc_core
    src/core/calculator.cpp
    src/core/evaluator.cpp
    src/core/distributions.cpp
    src/core/integration.cpp
    src/core/differentiation.cpp
    src/core/extrema.cpp
    src/core/graph.cpp
    src/core/renderer.cpp
    src/core/statistics.cpp
    src/core/number_format.cpp
)

target_include_directories(calc_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(calc_core PUBLIC cxx_std_17)

if(CALC_USE_FLOAT)
    target_compile_definitions(calc_core PUBLIC CALC_USE_FLOAT=1)
endif()

if(MSVC)
    target_compile_options(calc_core PRIVATE /W4 /permissive- /GR-)
else()
    target_compile_options(calc_core PRIVATE -Wall -Wextra -Wpedantic -fno-rtti -fno-exceptions)
endif()

if(CALC_BUILD_TESTS)
    enable_testing()

    add_executable(calc_core_tests
        tests/core_tests.cpp
    )
    target_link_libraries(calc_core_tests PRIVATE calc_core)
    target_compile_features(calc_core_tests PRIVATE cxx_std_17)
    add_test(NAME calc_core_tests COMMAND calc_core_tests)

    add_executable(calc_graph_review_tests tests/graph_review_tests.cpp)
    target_link_libraries(calc_graph_review_tests PRIVATE calc_core)
    add_test(NAME calc_graph_review_tests COMMAND calc_graph_review_tests)
    set_tests_properties(calc_graph_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_distribution_review_tests tests/distribution_review_tests.cpp)
    target_link_libraries(calc_distribution_review_tests PRIVATE calc_core)
    add_test(NAME calc_distribution_review_tests COMMAND calc_distribution_review_tests)
    set_tests_properties(calc_distribution_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_distribution_tests tests/distribution_tests.cpp)
    target_link_libraries(calc_distribution_tests PRIVATE calc_core)
    add_test(NAME calc_distribution_tests COMMAND calc_distribution_tests)
    set_tests_properties(calc_distribution_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_distribution_ui_review_tests tests/distribution_ui_review_tests.cpp)
    target_link_libraries(calc_distribution_ui_review_tests PRIVATE calc_core)
    add_test(NAME calc_distribution_ui_review_tests COMMAND calc_distribution_ui_review_tests)
    set_tests_properties(calc_distribution_ui_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_solver_review_tests tests/solver_review_tests.cpp)
    target_link_libraries(calc_solver_review_tests PRIVATE calc_core)
    add_test(NAME calc_solver_review_tests COMMAND calc_solver_review_tests)
    set_tests_properties(calc_solver_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_piecewise_review_tests tests/piecewise_review_tests.cpp)
    target_link_libraries(calc_piecewise_review_tests PRIVATE calc_core)
    add_test(NAME calc_piecewise_review_tests COMMAND calc_piecewise_review_tests)
    set_tests_properties(calc_piecewise_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_piecewise_tests tests/piecewise_tests.cpp)
    target_link_libraries(calc_piecewise_tests PRIVATE calc_core)
    add_test(NAME calc_piecewise_tests COMMAND calc_piecewise_tests)
    set_tests_properties(calc_piecewise_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_piecewise_ui_review_tests tests/piecewise_ui_review_tests.cpp)
    target_link_libraries(calc_piecewise_ui_review_tests PRIVATE calc_core)
    add_test(NAME calc_piecewise_ui_review_tests COMMAND calc_piecewise_ui_review_tests)
    set_tests_properties(calc_piecewise_ui_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_calculus_tests tests/calculus_tests.cpp)
    target_link_libraries(calc_calculus_tests PRIVATE calc_core)
    add_test(NAME calc_calculus_tests COMMAND calc_calculus_tests)
    set_tests_properties(calc_calculus_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_calculus_review_tests tests/calculus_review_tests.cpp)
    target_link_libraries(calc_calculus_review_tests PRIVATE calc_core)
    add_test(NAME calc_calculus_review_tests COMMAND calc_calculus_review_tests)
    set_tests_properties(calc_calculus_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_calculus_ui_review_tests tests/calculus_ui_review_tests.cpp)
    target_link_libraries(calc_calculus_ui_review_tests PRIVATE calc_core)
    add_test(NAME calc_calculus_ui_review_tests COMMAND calc_calculus_ui_review_tests)
    set_tests_properties(calc_calculus_ui_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_derivative_tests tests/derivative_tests.cpp)
    target_link_libraries(calc_derivative_tests PRIVATE calc_core)
    add_test(NAME calc_derivative_tests COMMAND calc_derivative_tests)
    set_tests_properties(calc_derivative_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_derivative_review_tests tests/derivative_review_tests.cpp)
    target_link_libraries(calc_derivative_review_tests PRIVATE calc_core)
    add_test(NAME calc_derivative_review_tests COMMAND calc_derivative_review_tests)
    set_tests_properties(calc_derivative_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_derivative_ui_review_tests tests/derivative_ui_review_tests.cpp)
    target_link_libraries(calc_derivative_ui_review_tests PRIVATE calc_core)
    add_test(NAME calc_derivative_ui_review_tests COMMAND calc_derivative_ui_review_tests)
    set_tests_properties(calc_derivative_ui_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_extrema_tests tests/extrema_tests.cpp)
    target_link_libraries(calc_extrema_tests PRIVATE calc_core)
    add_test(NAME calc_extrema_tests COMMAND calc_extrema_tests)
    set_tests_properties(calc_extrema_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_extrema_review_tests tests/extrema_review_tests.cpp)
    target_link_libraries(calc_extrema_review_tests PRIVATE calc_core)
    add_test(NAME calc_extrema_review_tests COMMAND calc_extrema_review_tests)
    set_tests_properties(calc_extrema_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_extrema_ui_review_tests tests/extrema_ui_review_tests.cpp)
    target_link_libraries(calc_extrema_ui_review_tests PRIVATE calc_core)
    add_test(NAME calc_extrema_ui_review_tests COMMAND calc_extrema_ui_review_tests)
    set_tests_properties(calc_extrema_ui_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_catalog_ui_review_tests tests/catalog_ui_review_tests.cpp)
    target_link_libraries(calc_catalog_ui_review_tests PRIVATE calc_core)
    add_test(NAME calc_catalog_ui_review_tests COMMAND calc_catalog_ui_review_tests)
    set_tests_properties(calc_catalog_ui_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_catalog_review_tests tests/catalog_review_tests.cpp)
    target_link_libraries(calc_catalog_review_tests PRIVATE calc_core)
    add_test(NAME calc_catalog_review_tests COMMAND calc_catalog_review_tests)
    set_tests_properties(calc_catalog_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_e_variable_review_tests tests/e_variable_review_tests.cpp)
    target_link_libraries(calc_e_variable_review_tests PRIVATE calc_core)
    add_test(NAME calc_e_variable_review_tests COMMAND calc_e_variable_review_tests)
    set_tests_properties(calc_e_variable_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_e_variable_tests tests/e_variable_tests.cpp)
    target_link_libraries(calc_e_variable_tests PRIVATE calc_core)
    add_test(NAME calc_e_variable_tests COMMAND calc_e_variable_tests)
    set_tests_properties(calc_e_variable_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_e_variable_ui_review_tests tests/e_variable_ui_review_tests.cpp)
    target_link_libraries(calc_e_variable_ui_review_tests PRIVATE calc_core)
    add_test(NAME calc_e_variable_ui_review_tests COMMAND calc_e_variable_ui_review_tests)
    set_tests_properties(calc_e_variable_ui_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_hyperbolic_tests tests/hyperbolic_tests.cpp)
    target_link_libraries(calc_hyperbolic_tests PRIVATE calc_core)
    add_test(NAME calc_hyperbolic_tests COMMAND calc_hyperbolic_tests)
    set_tests_properties(calc_hyperbolic_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_hyperbolic_review_tests tests/hyperbolic_review_tests.cpp)
    target_link_libraries(calc_hyperbolic_review_tests PRIVATE calc_core)
    add_test(NAME calc_hyperbolic_review_tests COMMAND calc_hyperbolic_review_tests)
    set_tests_properties(calc_hyperbolic_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_hyperbolic_ui_review_tests tests/hyperbolic_ui_review_tests.cpp)
    target_link_libraries(calc_hyperbolic_ui_review_tests PRIVATE calc_core)
    add_test(NAME calc_hyperbolic_ui_review_tests COMMAND calc_hyperbolic_ui_review_tests)
    set_tests_properties(calc_hyperbolic_ui_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_font_review_tests tests/font_review_tests.cpp)
    target_link_libraries(calc_font_review_tests PRIVATE calc_core)
    add_test(NAME calc_font_review_tests COMMAND calc_font_review_tests)
    set_tests_properties(calc_font_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_font_ui_review_tests tests/font_ui_review_tests.cpp)
    target_link_libraries(calc_font_ui_review_tests PRIVATE calc_core)
    add_test(NAME calc_font_ui_review_tests COMMAND calc_font_ui_review_tests)
    set_tests_properties(calc_font_ui_review_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_statistics_tests tests/statistics_tests.cpp)
    target_link_libraries(calc_statistics_tests PRIVATE calc_core)
    add_test(NAME calc_statistics_tests COMMAND calc_statistics_tests)

    add_executable(calc_statistics_extreme_tests tests/statistics_extreme_tests.cpp)
    target_link_libraries(calc_statistics_extreme_tests PRIVATE calc_core)
    add_test(NAME calc_statistics_extreme_tests COMMAND calc_statistics_extreme_tests)

    add_executable(calc_statistics_review_tests tests/statistics_review_tests.cpp)
    target_link_libraries(calc_statistics_review_tests PRIVATE calc_core)
    add_test(NAME calc_statistics_review_tests COMMAND calc_statistics_review_tests)

    add_executable(calc_runtime_tests tests/runtime_tests.cpp)
    target_link_libraries(calc_runtime_tests PRIVATE calc_core)
    add_test(NAME calc_runtime_tests COMMAND calc_runtime_tests)

    add_executable(calc_session_store_tests tests/session_store_tests.cpp src/emulator/session_store.cpp)
    target_compile_features(calc_session_store_tests PRIVATE cxx_std_17)
    add_test(NAME calc_session_store_tests COMMAND calc_session_store_tests)

    add_executable(calc_persistence_tests tests/persistence_tests.cpp)
    target_link_libraries(calc_persistence_tests PRIVATE calc_core)
    add_test(NAME calc_persistence_tests COMMAND calc_persistence_tests)

    add_executable(calc_persistence_review_tests tests/persistence_review_tests.cpp)
    target_link_libraries(calc_persistence_review_tests PRIVATE calc_core)
    add_test(NAME calc_persistence_review_tests COMMAND calc_persistence_review_tests)

    add_executable(calc_interaction_stress_tests tests/interaction_stress_tests.cpp)
    target_link_libraries(calc_interaction_stress_tests PRIVATE calc_core)
    add_test(NAME calc_interaction_stress_tests COMMAND calc_interaction_stress_tests)
    set_tests_properties(calc_interaction_stress_tests PROPERTIES TIMEOUT 30)

    add_executable(calc_firmware_transport_tests tests/firmware_transport_tests.cpp)
    target_link_libraries(calc_firmware_transport_tests PRIVATE calc_core)
    target_include_directories(calc_firmware_transport_tests PRIVATE
                               ${CMAKE_CURRENT_SOURCE_DIR}/tests/support/pico_mock)
    add_test(NAME calc_firmware_transport_tests COMMAND calc_firmware_transport_tests)

    add_executable(calc_firmware_math_tests
                   tests/firmware_math_tests.cpp firmware/dcp_math.cpp)
    target_compile_features(calc_firmware_math_tests PRIVATE cxx_std_17)
    add_test(NAME calc_firmware_math_tests COMMAND calc_firmware_math_tests)

    add_executable(calc_evaluator_regression_tests tests/evaluator_regression_tests.cpp)
    target_link_libraries(calc_evaluator_regression_tests PRIVATE calc_core)
    add_test(NAME calc_evaluator_regression_tests COMMAND calc_evaluator_regression_tests)

    add_executable(calc_formatting_tests tests/formatting_tests.cpp)
    target_link_libraries(calc_formatting_tests PRIVATE calc_core)
    add_test(NAME calc_formatting_tests COMMAND calc_formatting_tests)

    add_executable(calc_fraction_entry_tests tests/fraction_entry_tests.cpp)
    target_link_libraries(calc_fraction_entry_tests PRIVATE calc_core)
    add_test(NAME calc_fraction_entry_tests COMMAND calc_fraction_entry_tests)

    add_executable(calc_number_format_tests tests/number_format_tests.cpp)
    target_link_libraries(calc_number_format_tests PRIVATE calc_core)
    add_test(NAME calc_number_format_tests COMMAND calc_number_format_tests)

    add_executable(calc_visual_verifier
        tests/visual_verifier.cpp
    )
    target_link_libraries(calc_visual_verifier PRIVATE calc_core)
    target_compile_features(calc_visual_verifier PRIVATE cxx_std_17)
    add_test(NAME calc_visual_verifier COMMAND calc_visual_verifier)

    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(
            NAME tether_protocol_tests
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/tether_viewer.py --self-test
        )
        add_test(NAME tether_input_tests
                 COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/tests/tether_input_tests.py)
        add_test(NAME calc_font_generator_tests
                 COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/tests/font_generator_tests.py)
    endif()
endif()

if(CALC_BUILD_EMULATOR)
    find_package(SDL2 QUIET)
    if(SDL2_FOUND)
        add_executable(calc_emulator
            src/emulator/main.cpp
            src/emulator/session_store.cpp
        )
        target_link_libraries(calc_emulator PRIVATE calc_core)
        target_compile_features(calc_emulator PRIVATE cxx_std_17)

        if(TARGET SDL2::SDL2)
            target_link_libraries(calc_emulator PRIVATE SDL2::SDL2)
        else()
            target_include_directories(calc_emulator PRIVATE ${SDL2_INCLUDE_DIRS})
            target_link_libraries(calc_emulator PRIVATE ${SDL2_LIBRARIES})
        endif()

        if(TARGET SDL2::SDL2main)
            target_link_libraries(calc_emulator PRIVATE SDL2::SDL2main)
        endif()
        if(CALC_BUILD_TESTS)
            find_package(Threads REQUIRED)
            add_executable(calc_session_event_loop_tests tests/session_event_loop_tests.cpp
                           src/emulator/main.cpp src/emulator/session_store.cpp)
            target_compile_definitions(calc_session_event_loop_tests PRIVATE CALC_EMULATOR_NO_MAIN=1)
            target_link_libraries(calc_session_event_loop_tests PRIVATE calc_core Threads::Threads)
            if(TARGET SDL2::SDL2)
                target_link_libraries(calc_session_event_loop_tests PRIVATE SDL2::SDL2)
            else()
                target_include_directories(calc_session_event_loop_tests PRIVATE ${SDL2_INCLUDE_DIRS})
                target_link_libraries(calc_session_event_loop_tests PRIVATE ${SDL2_LIBRARIES})
            endif()
            if(TARGET SDL2::SDL2main)
                target_link_libraries(calc_session_event_loop_tests PRIVATE SDL2::SDL2main)
            endif()
            add_test(NAME calc_session_event_loop_tests COMMAND calc_session_event_loop_tests)
            set_tests_properties(calc_session_event_loop_tests PROPERTIES TIMEOUT 15)
            if(Python3_Interpreter_FOUND)
                add_test(NAME calc_session_process_tests COMMAND ${Python3_EXECUTABLE} -B
                         ${CMAKE_CURRENT_SOURCE_DIR}/tests/session_process_tests.py $<TARGET_FILE:calc_emulator>)
                set_tests_properties(calc_session_process_tests PROPERTIES TIMEOUT 30)
            endif()
            add_test(NAME calc_emulator_input_tests COMMAND calc_emulator --self-test)
            add_test(NAME calc_emulator_workflows COMMAND calc_emulator --headless --script
                     ${CMAKE_CURRENT_SOURCE_DIR}/tests/emulator_workflows.txt)
        endif()
    else()
        message(STATUS "SDL2 not found; calc_emulator target will not be built.")
    endif()
endif()
