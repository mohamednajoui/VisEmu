cmake_minimum_required(VERSION 3.20)
project(VisEmu VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Opciones de compilador para mÃ¡xima calidad y rendimiento
if (MSVC)
    add_compile_options(/W4 /permissive- /utf-8 /Zc:__cplusplus)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Asegurar que los binarios se generen en directorios consistentes
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# 1. Biblioteca del NÃºcleo (Core puro)
set(CORE_SOURCES
    src/core/cpu/cpu.cpp
    src/core/cpu/disassembler.cpp
    src/core/bus/bus.cpp
    src/core/cartridge/cartridge.cpp
    src/core/timer/timer.cpp
    src/core/serial/serial.cpp
    src/core/joypad/joypad.cpp
    src/core/ppu/ppu.cpp
    src/core/apu/apu.cpp
    src/core/accessibility/accessibility_pipeline.cpp
    src/core/settings/settings.cpp
    src/core/system.cpp
)

set(CORE_HEADERS
    include/tremu/core.hpp
    include/tremu/accessibility.hpp
    src/core/types.hpp
    src/core/cpu/registers.hpp
    src/core/cpu/cpu.hpp
    src/core/cpu/disassembler.hpp
    src/core/bus/bus.hpp
    src/core/cartridge/cartridge.hpp
    src/core/timer/timer.hpp
    src/core/serial/serial.hpp
    src/core/joypad/joypad.hpp
    src/core/ppu/ppu.hpp
    src/core/apu/apu.hpp
    src/core/settings/settings.hpp
    src/core/system.hpp
)

add_library(tremu_core STATIC ${CORE_SOURCES} ${CORE_HEADERS})
target_include_directories(tremu_core PUBLIC 
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
    $<INSTALL_INTERFACE:include>
)

# 2. Ejecutable Headless (para pruebas de CPU, Blargg, CI)
add_executable(tremu_headless src/headless_main.cpp)
target_link_libraries(tremu_headless PRIVATE tremu_core)

# 3. Suite de Tests Unitarios
add_executable(tremu_tests tests/cpu_unit_tests.cpp)
target_link_libraries(tremu_tests PRIVATE tremu_core)

add_executable(tremu_accessibility_tests tests/accessibility_unit_tests.cpp)
target_link_libraries(tremu_accessibility_tests PRIVATE tremu_core)

add_executable(tremu_settings_tests tests/settings_unit_tests.cpp)
target_link_libraries(tremu_settings_tests PRIVATE tremu_core)

# ==============================================================
# 4. Runtime Embebido de Python con nanobind (Fase 4)
# ==============================================================
find_package(Python 3.14 COMPONENTS Interpreter Development REQUIRED)
message(STATUS "Python_LIBRARIES: ${Python_LIBRARIES}")
message(STATUS "Python_INCLUDE_DIRS: ${Python_INCLUDE_DIRS}")

execute_process(
    COMMAND "${Python_EXECUTABLE}" -m nanobind --cmake_dir
    OUTPUT_STRIP_TRAILING_WHITESPACE
    OUTPUT_VARIABLE nanobind_DIR
)
list(APPEND CMAKE_PREFIX_PATH "${nanobind_DIR}")
find_package(nanobind CONFIG REQUIRED)

# ==============================================================
# 4.5. VisEmu Nodes / Visual Scripting Subsystem
# ==============================================================
set(NODE_SOURCES
    src/core/nodes/node_graph.cpp
    src/core/nodes/node_compiler.cpp
    src/core/nodes/node_registry.cpp
    src/core/nodes/node_external_bridge.cpp
    src/core/nodes/node_debugger.cpp
    src/core/nodes/node_plugin_exporter.cpp
)
set(NODE_HEADERS
    src/core/nodes/node_types.hpp
    src/core/nodes/node_pin.hpp
    src/core/nodes/node_item.hpp
    src/core/nodes/node_graph.hpp
    src/core/nodes/node_compiler.hpp
    src/core/nodes/node_registry.hpp
    src/core/nodes/node_external_bridge.hpp
    src/core/nodes/node_debugger.hpp
    src/core/nodes/node_plugin_exporter.hpp
)
file(GLOB VISEMU_API_BINDINGS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/core/plugins/bindings/bind_*.cpp")
set(VISEMU_NODE_CATALOG "${CMAKE_CURRENT_BINARY_DIR}/visemu_queries.inc")
add_custom_command(OUTPUT "${VISEMU_NODE_CATALOG}"
    COMMAND "${Python_EXECUTABLE}" -X utf8 "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_docs_and_stubs.py" --nodes "${VISEMU_NODE_CATALOG}"
    DEPENDS tools/generate_docs_and_stubs.py ${VISEMU_API_BINDINGS}
    VERBATIM)
add_library(visemu_nodes STATIC ${NODE_SOURCES} ${NODE_HEADERS} "${VISEMU_NODE_CATALOG}")
target_include_directories(visemu_nodes PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(visemu_nodes PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
execute_process(
    COMMAND "${Python_EXECUTABLE}" -c "from importlib.util import find_spec; from pathlib import Path; spec = find_spec('nlohmann_json'); print(Path(spec.origin).parent / 'include' if spec else '')"
    OUTPUT_VARIABLE JSON_PYTHON_INCLUDE OUTPUT_STRIP_TRAILING_WHITESPACE)
find_path(VISEMU_JSON_INCLUDE nlohmann/json.hpp HINTS
    "${JSON_PYTHON_INCLUDE}" "${CMAKE_BINARY_DIR}/json-deps/nlohmann_json/include")
if(NOT VISEMU_JSON_INCLUDE)
    message(FATAL_ERROR "Node Studio necesita nlohmann/json.hpp. Ejecuta python -m pip install nlohmann_json==3.12.0")
endif()
target_include_directories(visemu_nodes SYSTEM PRIVATE "${VISEMU_JSON_INCLUDE}")

add_executable(node_unit_tests tests/node_unit_tests.cpp)
target_include_directories(node_unit_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(node_unit_tests PRIVATE
    visemu_nodes
)

execute_process(
    COMMAND "${Python_EXECUTABLE}" -m nanobind --include_dir
    OUTPUT_STRIP_TRAILING_WHITESPACE
    OUTPUT_VARIABLE nanobind_INCLUDE_DIR
)
get_filename_component(NANOBIND_BASE "${nanobind_INCLUDE_DIR}" DIRECTORY)

set(PLUGIN_SOURCES
    src/core/plugins/plugin_manager.cpp
    src/core/plugins/bindings/bind_audio.cpp
    src/core/plugins/bindings/bind_cartridge.cpp
    src/core/plugins/bindings/bind_cheats.cpp
    src/core/plugins/bindings/bind_cpu.cpp
    src/core/plugins/bindings/bind_debug.cpp
    src/core/plugins/bindings/bind_drawing.cpp
    src/core/plugins/bindings/bind_input.cpp
    src/core/plugins/bindings/bind_memory.cpp
    src/core/plugins/bindings/bind_ppu.cpp
    src/core/plugins/bindings/bind_settings.cpp
    src/core/plugins/bindings/bind_system.cpp
    src/core/plugins/bindings/bind_timer.cpp
    src/core/plugins/bindings/bind_ui.cpp
    src/core/plugins/bindings/bind_video.cpp
    src/core/plugins/bindings/bindings_common.cpp
    src/core/plugins/bindings/visemu_module.cpp
    ${NANOBIND_BASE}/src/nb_combined.cpp
)
set(PLUGIN_HEADERS
    src/core/plugins/plugin_manager.hpp
    src/core/plugins/visemu_bindings.hpp
    src/core/plugins/bindings/bindings_common.hpp
)

set_source_files_properties(${NANOBIND_BASE}/src/nb_combined.cpp PROPERTIES COMPILE_DEFINITIONS NB_BUILD)
add_library(visemu_plugins STATIC ${PLUGIN_SOURCES} ${PLUGIN_HEADERS})
get_filename_component(PYTHON_HOME_DIR "${Python_INCLUDE_DIRS}" DIRECTORY)
target_compile_definitions(visemu_plugins PUBLIC VISEMU_PYTHON_HOME=L"${PYTHON_HOME_DIR}")
target_include_directories(visemu_plugins PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${Python_INCLUDE_DIRS}
    ${NANOBIND_BASE}/include
    ${NANOBIND_BASE}/ext/robin_map/include
    ${NANOBIND_BASE}/src
)
target_link_libraries(visemu_plugins PUBLIC
    tremu_core
    visemu_nodes
    ${Python_LIBRARIES}
)

# Test unitario del interprete de Python embebido
add_executable(visemu_python_tests tests/python_embedded_tests.cpp)
target_include_directories(visemu_python_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${Python_INCLUDE_DIRS}
)
target_link_libraries(visemu_python_tests PRIVATE
    visemu_plugins
    ${Python_LIBRARIES}
)

# ==============================================================
# 5. Frontend GrÃ¡fico (SDL3 + OpenGL 3.3 + Dear ImGui)
# ==============================================================
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/sdl3 EXCLUDE_FROM_ALL)

set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/imgui)

set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

add_library(imgui STATIC ${IMGUI_SOURCES})
target_include_directories(imgui PUBLIC 
    ${IMGUI_DIR} 
    ${IMGUI_DIR}/backends
    ${CMAKE_CURRENT_SOURCE_DIR}/extern/sdl3/include
)
target_link_libraries(imgui PUBLIC SDL3::SDL3-static opengl32)
if (MSVC)
    target_compile_options(imgui PRIVATE /W3)
endif()

# imgui-node-editor (Visual node editor)
set(NODE_EDITOR_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/imgui-node-editor)
set(NODE_EDITOR_SOURCES
    ${NODE_EDITOR_DIR}/imgui_node_editor.cpp
    ${NODE_EDITOR_DIR}/imgui_node_editor_api.cpp
    ${NODE_EDITOR_DIR}/imgui_canvas.cpp
    ${NODE_EDITOR_DIR}/crude_json.cpp
)
add_library(imgui_node_editor STATIC ${NODE_EDITOR_SOURCES})
target_include_directories(imgui_node_editor PUBLIC
    ${NODE_EDITOR_DIR}
    ${IMGUI_DIR}
)
target_link_libraries(imgui_node_editor PUBLIC imgui)
if (MSVC)
    target_compile_options(imgui_node_editor PRIVATE /W3)
endif()

# AplicaciÃ³n GUI principal VisEmu
set(FRONTEND_SOURCES
    src/frontend/app.cpp
    src/frontend/player.cpp
    src/frontend/workshop.cpp
    src/frontend/main.cpp
    src/frontend/node_studio/node_studio_window.cpp
)
set(FRONTEND_HEADERS
    src/frontend/app.hpp
    src/frontend/aid_profile.hpp
    src/frontend/embedded_icon.hpp
    src/frontend/node_studio/node_studio_window.hpp
)
set(FRONTEND_RESOURCES "")
if (WIN32)
    set(FRONTEND_RESOURCES resources/visemu.rc)
endif()

add_executable(tremu_gui WIN32 ${FRONTEND_SOURCES} ${FRONTEND_HEADERS} ${FRONTEND_RESOURCES})
add_custom_target(visemu_workshop
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:tremu_gui>/workshop"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/logo-dark.svg"
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/visemu.ico"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/workshop/workshop.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/workshop/Workshop.qml"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/workshop/RuleDraft.qml"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/workshop/RuleBoard.qml"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/workshop/WorkshopButton.qml"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/core/plugins/vismod.py"
        "$<TARGET_FILE_DIR:tremu_gui>/workshop"
    VERBATIM
)
add_dependencies(tremu_gui visemu_workshop)
target_include_directories(tremu_gui PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/extern/sdl3/include
    ${CMAKE_CURRENT_SOURCE_DIR}/resources
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    ${NODE_EDITOR_DIR}
    ${Python_INCLUDE_DIRS}
)
target_link_libraries(tremu_gui PRIVATE
    visemu_nodes
    visemu_plugins
    tremu_core
    imgui
    imgui_node_editor
    SDL3::SDL3-static
    opengl32
    comdlg32
    ${Python_LIBRARIES}
)

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/fa-solid-900.ttf")
    add_custom_command(TARGET tremu_gui POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/fa-solid-900.ttf"
        $<TARGET_FILE_DIR:tremu_gui>
    )
endif()

add_custom_command(TARGET tremu_gui POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:tremu_gui>/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Ubuntu-R.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Ubuntu-M.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Ubuntu-B.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/UbuntuMono-R.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Ubuntu-LICENSE.txt"
        "$<TARGET_FILE_DIR:tremu_gui>/fonts"
)

if (WIN32)
    get_filename_component(PYTHON_RUNTIME_DIR "${Python_EXECUTABLE}" DIRECTORY)
    set(PYTHON_DLL "${PYTHON_RUNTIME_DIR}/python${Python_VERSION_MAJOR}${Python_VERSION_MINOR}.dll")
    if (EXISTS "${PYTHON_DLL}")
        foreach(target tremu_gui visemu_python_tests)
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PYTHON_DLL}" $<TARGET_FILE_DIR:${target}>)
        endforeach()
    endif()
endif()

add_executable(audio_timing_tests tests/audio_timing_tests.cpp)
target_link_libraries(audio_timing_tests PRIVATE tremu_core SDL3::SDL3-static)

enable_testing()
foreach(target tremu_tests tremu_accessibility_tests tremu_settings_tests node_unit_tests visemu_python_tests audio_timing_tests)
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" TIMEOUT 90)
endforeach()
set_tests_properties(tremu_settings_tests PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
add_test(NAME visemu_python_api COMMAND visemu_python_tests --api)
set_tests_properties(visemu_python_api PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" TIMEOUT 90)

add_test(NAME visemu_slot_write COMMAND visemu_python_tests --slot-write)
add_test(NAME visemu_slot_read COMMAND visemu_python_tests --slot-read)
set_tests_properties(visemu_slot_write visemu_slot_read PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    ENVIRONMENT "VISEMU_STATE_DIR=${CMAKE_CURRENT_BINARY_DIR}/test_states" TIMEOUT 90)
set_tests_properties(visemu_slot_write PROPERTIES FIXTURES_SETUP persistent_slot)
set_tests_properties(visemu_slot_read PROPERTIES FIXTURES_REQUIRED persistent_slot)

# Optional hardware diagnostics bundled with a local development checkout.
foreach(diagnostic cpu_instrs instr_timing mem_timing)
    set(rom "${CMAKE_CURRENT_SOURCE_DIR}/roms/retrio_test_roms/${diagnostic}/${diagnostic}.gb")
    if (EXISTS "${rom}")
        add_test(NAME rom_${diagnostic} COMMAND tremu_headless "${rom}" 300)
        set_tests_properties(rom_${diagnostic} PROPERTIES
            PASS_REGULAR_EXPRESSION "Passed" FAIL_REGULAR_EXPRESSION "Failed|Error:" TIMEOUT 90)
    endif()
endforeach()
