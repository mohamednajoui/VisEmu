#include "frontend/app.hpp"
#include "core/plugins/plugin_manager.hpp"
#include <nanobind/nanobind.h>
#include <nanobind/stl/string.h>
#include <utility>
#include <stdexcept>

namespace tremu::frontend {
namespace nb = nanobind;
using core::Button;

bool App::store_aid(Button button, const Aid& aid, bool show_pad) {
    auto& saved = m_profile.aids[static_cast<size_t>(button)];
    const auto previous = saved;
    const bool previous_pad = m_profile.show_pad;
    saved = aid;
    m_profile.show_pad = show_pad;
    if (!save_aids()) {
        saved = previous;
        m_profile.show_pad = previous_pad;
        return false;
    }
    m_profile.apply(m_accessibility_pipeline, button);
    m_preview = m_accessibility_pipeline;
    m_preview.release_inputs();
    return true;
}

namespace {
accessibility::ButtonConfig rule(int index, bool latch, bool repeat, float rate, float dwell, int other) {
    if (index < 0 || index >= 8 || !(rate >= 1 && rate <= 30) || !(dwell >= 0 && dwell <= 2) ||
        (other != -1 && !compatible_pair(index, other))) {
        throw nb::value_error("Combinación de botones o tiempo no válido.");
    }
    accessibility::ButtonConfig cfg{latch, repeat, rate, dwell};
    if (other != -1) cfg.companion = static_cast<Button>(other);
    return cfg;
}

nb::list describe(const AidProfile& profile) {
    nb::list rows;
    for (const auto& [button, name] : accessibility::buttons) {
        const auto i = static_cast<size_t>(button);
        const auto& aid = profile.aids[i];
        const auto& cfg = aid.config;
        nb::dict row;
        row["id"] = i;
        row["name"] = nb::str(name);
        row["saved"] = configured(cfg);
        row["enabled"] = aid.enabled;
        row["latch"] = cfg.latch_mode;
        row["repeat"] = cfg.auto_fire;
        row["rate"] = cfg.auto_fire_rate_hz;
        row["dwell"] = cfg.dwell_time_sec;
        row["other"] = cfg.companion ? static_cast<int>(*cfg.companion) : -1;
        nb::list partners;
        for (const auto& item : accessibility::buttons) {
            const int candidate = static_cast<int>(item.button);
            if (compatible_pair(i, candidate)) partners.append(candidate);
        }
        row["partners"] = partners;
        rows.append(row);
    }
    return rows;
}

nb::object load_module(const char* name, const char* filename) {
    nb::dict modules = nb::module_::import_("sys").attr("modules");
    if (modules.contains(name)) return modules[name];
    const char* base = SDL_GetBasePath();
    if (!base) throw std::runtime_error("No se encontró la carpeta de VisEmu.");
    auto util = nb::module_::import_("importlib.util");
    auto spec = util.attr("spec_from_file_location")(name, std::string(base) + "workshop/" + filename);
    auto module = util.attr("module_from_spec")(spec);
    spec.attr("loader").attr("exec_module")(module);
    modules[name] = module;
    return module;
}

nb::object mod_registry(const std::string& profile) {
    auto module = load_module("_visemu_mods", "vismod.py");
    if (!nb::hasattr(module, "registry")) {
        if (profile.empty()) throw std::runtime_error("No hay carpeta de preferencias para los módulos.");
        auto subscribe = nb::cpp_function([](nb::callable callback) {
            return visemu::plugins::PluginManager::instance().register_frame_callback(
                [callback]() { callback(); }, true);
        });
        module.attr("registry") = module.attr("Registry")(
            std::string(SDL_GetBasePath()) + "mods", profile, nb::module_::import_("visemu"), subscribe);
    }
    return module.attr("registry");
}
} // namespace

void App::set_mod_session(bool running) {
    if (!Py_IsInitialized()) return;
    nb::gil_scoped_acquire gil;
    try {
        if (!running && !nb::dict(nb::module_::import_("sys").attr("modules")).contains("_visemu_mods")) return;
        mod_registry(m_aids_path).attr("session")(running);
    } catch (const std::exception& error) {
        visemu::plugins::PluginManager::instance().log(std::string("Error de módulos: ") + error.what());
        add_toast("Consulta el registro de Python.", "Error de módulos");
    }
}

void App::run_workshop() {
    const auto request = std::exchange(m_workshop, Workshop::Closed);
    const auto origin = m_page;
    if (origin == Page::Game) navigate(Page::Aids);
    m_preview.release_inputs();
    std::string result;
    if (Py_IsInitialized()) {
        nb::gil_scoped_acquire gil;
        try {
            auto module = load_module("_visemu_workshop", "workshop.py");
            auto registry = mod_registry(m_aids_path);
            auto store = nb::cpp_function([this](int i, bool latch, bool repeat, float rate, float dwell,
                                                 int other, bool enabled, bool show_pad) {
                const auto cfg = rule(i, latch, repeat, rate, dwell, other);
                return store_aid(static_cast<Button>(i), {cfg, enabled && configured(cfg)}, show_pad);
            });
            auto configure = nb::cpp_function([input = &m_preview](int i, bool latch, bool repeat,
                                                                   float rate, float dwell, int other) {
                const auto cfg = rule(i, latch, repeat, rate, dwell, other);
                input->release_inputs();
                input->get_config(static_cast<Button>(i)) = cfg;
            });
            auto sample = nb::cpp_function([input = &m_preview](int i, bool pressed, bool hover, float seconds) {
                if (i < 0 || i >= 8) throw nb::value_error("Botón no válido.");
                const auto button = static_cast<Button>(i);
                input->set_raw_input(button, pressed, accessibility::InputSource::Pointer);
                input->set_hover_state(button, hover);
                input->update(seconds);
                const auto other = input->get_config(button).companion;
                return nb::make_tuple(input->is_button_pressed(button), input->is_latched(button),
                                      input->get_dwell_progress(button), other && input->is_button_pressed(*other));
            });
            const int edit = request == Workshop::Edit ? static_cast<int>(m_edit_button) : -1;
            SDL_HideWindow(m_window);
            result = nb::cast<std::string>(module.attr("open_workshop")(
                describe(m_profile), request == Workshop::Manage, edit, m_core->has_cartridge(),
                m_profile.show_pad, store, configure, sample, registry));
        } catch (const std::exception& error) {
            visemu::plugins::PluginManager::instance().log(error.what());
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Taller de ayudas: %s", error.what());
        }
    }
    SDL_ShowWindow(m_window);
    SDL_RaiseWindow(m_window);
    SDL_FlushEvent(SDL_EVENT_WINDOW_FOCUS_LOST);
    SDL_GL_MakeCurrent(m_window, m_gl_context);
    m_preview = m_accessibility_pipeline;
    m_preview.release_inputs();
    if (result.empty()) {
        add_toast("No se pudo abrir el taller de Qt. Revisa PyQt6.", "Editor básico");
        if (request == Workshop::Manage) navigate(Page::Aids);
        else edit_aid(m_edit_button);
        return;
    }
    if (result == "pad") navigate(Page::Aids);
    else if (result == "play") navigate(m_core->has_cartridge() ? Page::Game : Page::Library);
    else if (result == "nodes") m_show_node_studio = true;
    else if (result == "python") m_show_python_plugins = true;
    else navigate(origin);
}
} // namespace tremu::frontend
