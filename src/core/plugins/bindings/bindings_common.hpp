#pragma once

#include "core/plugins/plugin_manager.hpp"
#include "core/settings/settings.hpp"
#include "core/nodes/node_debugger.hpp"

#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>
#include <nanobind/stl/optional.h>
#include <nanobind/stl/pair.h>

#include <algorithm>
#include <cctype>
#include <sstream>
#include <fstream>
#include <optional>

namespace nb = nanobind;

namespace visemu::plugins {

void bind_system(nb::module_ m);
void bind_ui(nb::module_ m);
void bind_settings(nb::module_ m);
void bind_cartridge(nb::module_ m);
void bind_memory(nb::module_ m);
void bind_cheats(nb::module_ m);
void bind_cpu(nb::module_ m);
void bind_timer(nb::module_ m);
void bind_ppu(nb::module_ m);
void bind_video(nb::module_ m);
void bind_drawing(nb::module_ m);
void bind_audio(nb::module_ m);
void bind_input(nb::module_ m);
void bind_debug(nb::module_ m);

tremu::core::Button parse_button_name(const std::string& name);

} // namespace visemu::plugins
