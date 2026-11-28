// Python (pybind11) bindings for the libprojectM C ABI.
//
// This module wraps the opaque projectm_handle in a Python class and forwards
// calls to the projectM-4 C API. It does not create or own an OpenGL context:
// the caller must make a current GL context before constructing ProjectM().

#include <pybind11/pybind11.h>
#include <pybind11/numpy.h>
#include <pybind11/stl.h>

#include <string>
#include <vector>
#include <stdexcept>

#include "projectM-4/projectM.h"

namespace py = pybind11;

namespace
{
    /// Copy a string returned by the C API and release it with projectm_free_string().
    std::string TakeCString(char* str)
    {
        std::string out = str ? str : "";
        projectm_free_string(str);
        return out;
    }

    /// Infer channel count: explicit arg wins, otherwise 2-D arrays are stereo,
    /// 1-D arrays are mono.
    int InferChannels(const py::array& samples, int channels)
    {
        if (channels != 0)
        {
            return channels;
        }
        return samples.ndim() == 2 ? static_cast<int>(samples.shape(1)) : 1;
    }
}

class PyProjectM
{
public:
    PyProjectM()
    {
        handle_ = projectm_create();
        if (!handle_)
        {
            throw std::runtime_error(
                "projectm_create() failed: an OpenGL context must be current and "
                "usable before constructing ProjectM.");
        }
    }

    ~PyProjectM()
    {
        Close();
    }

    PyProjectM(const PyProjectM&) = delete;
    PyProjectM& operator=(const PyProjectM&) = delete;

    void Close()
    {
        if (handle_)
        {
            projectm_destroy(handle_);
            handle_ = nullptr;
        }
    }

    // ---- Audio -------------------------------------------------------------

    void AddPcmFloat(const py::array_t<float, py::array::c_style | py::array::forcecast>& samples,
                     int channels)
    {
        auto buf = samples.request();
        auto ch = static_cast<projectm_channels>(InferChannels(samples, channels));
        auto count = static_cast<unsigned int>(buf.shape[0]);
        projectm_pcm_add_float(handle_, static_cast<const float*>(buf.ptr), count, ch);
    }

    void AddPcmInt16(const py::array_t<int16_t, py::array::c_style | py::array::forcecast>& samples,
                     int channels)
    {
        auto buf = samples.request();
        auto ch = static_cast<projectm_channels>(InferChannels(samples, channels));
        auto count = static_cast<unsigned int>(buf.shape[0]);
        projectm_pcm_add_int16(handle_, static_cast<const int16_t*>(buf.ptr), count, ch);
    }

    void AddPcmUint8(const py::array_t<uint8_t, py::array::c_style | py::array::forcecast>& samples,
                     int channels)
    {
        auto buf = samples.request();
        auto ch = static_cast<projectm_channels>(InferChannels(samples, channels));
        auto count = static_cast<unsigned int>(buf.shape[0]);
        projectm_pcm_add_uint8(handle_, static_cast<const uint8_t*>(buf.ptr), count, ch);
    }

    // ---- Presets -----------------------------------------------------------

    void LoadPresetFile(const std::string& filename, bool smooth_transition)
    {
        projectm_load_preset_file(handle_, filename.c_str(), smooth_transition);
    }

    void LoadPresetData(const std::string& data, bool smooth_transition)
    {
        projectm_load_preset_data(handle_, data.c_str(), smooth_transition);
    }

    void ResetTextures()
    {
        projectm_reset_textures(handle_);
    }

    void WriteDebugImage(const std::string& output_file)
    {
        projectm_write_debug_image_on_next_frame(handle_, output_file.c_str());
    }

    void SetTextureSearchPaths(const std::vector<std::string>& paths)
    {
        std::vector<const char*> raw;
        raw.reserve(paths.size());
        for (const auto& p : paths)
        {
            raw.push_back(p.c_str());
        }
        projectm_set_texture_search_paths(handle_, raw.data(), raw.size());
    }

    // ---- Rendering ---------------------------------------------------------

    void RenderFrame()
    {
        projectm_opengl_render_frame(handle_);
    }

    void RenderFrameFbo(uint32_t framebuffer_object_id)
    {
        projectm_opengl_render_frame_fbo(handle_, framebuffer_object_id);
    }

    void BurnTexture(uint32_t texture, int left, int top, int width, int height)
    {
        projectm_opengl_burn_texture(handle_, texture, left, top, width, height);
    }

    // ---- Timing ------------------------------------------------------------

    void SetFrameTime(double seconds)
    {
        projectm_set_frame_time(handle_, seconds);
    }

    double LastFrameTime() const
    {
        return projectm_get_last_frame_time(handle_);
    }

    // ---- Parameters: beat / cuts / preset ---------------------------------

    void SetBeatSensitivity(float value) { projectm_set_beat_sensitivity(handle_, value); }
    float BeatSensitivity() const { return projectm_get_beat_sensitivity(handle_); }

    void SetHardCutDuration(double seconds) { projectm_set_hard_cut_duration(handle_, seconds); }
    double HardCutDuration() const { return projectm_get_hard_cut_duration(handle_); }

    void SetHardCutEnabled(bool enabled) { projectm_set_hard_cut_enabled(handle_, enabled); }
    bool HardCutEnabled() const { return projectm_get_hard_cut_enabled(handle_); }

    void SetHardCutSensitivity(float value) { projectm_set_hard_cut_sensitivity(handle_, value); }
    float HardCutSensitivity() const { return projectm_get_hard_cut_sensitivity(handle_); }

    void SetSoftCutDuration(double seconds) { projectm_set_soft_cut_duration(handle_, seconds); }
    double SoftCutDuration() const { return projectm_get_soft_cut_duration(handle_); }

    void SetPresetDuration(double seconds) { projectm_set_preset_duration(handle_, seconds); }
    double PresetDuration() const { return projectm_get_preset_duration(handle_); }

    void SetPresetLocked(bool lock) { projectm_set_preset_locked(handle_, lock); }
    bool PresetLocked() const { return projectm_get_preset_locked(handle_); }

    void SetPresetStartClean(bool enabled) { projectm_set_preset_start_clean(handle_, enabled); }
    bool PresetStartClean() const { return projectm_get_preset_start_clean(handle_); }

    void SetEasterEgg(float value) { projectm_set_easter_egg(handle_, value); }
    float EasterEgg() const { return projectm_get_easter_egg(handle_); }

    void SetAspectCorrection(bool enabled) { projectm_set_aspect_correction(handle_, enabled); }
    bool AspectCorrection() const { return projectm_get_aspect_correction(handle_); }

    // ---- Sizes / mesh ------------------------------------------------------

    void SetWindowSize(size_t width, size_t height)
    {
        projectm_set_window_size(handle_, width, height);
    }

    std::pair<size_t, size_t> WindowSize() const
    {
        size_t w = 0, h = 0;
        projectm_get_window_size(handle_, &w, &h);
        return {w, h};
    }

    void SetMeshSize(size_t width, size_t height)
    {
        projectm_set_mesh_size(handle_, width, height);
    }

    std::pair<size_t, size_t> MeshSize() const
    {
        size_t w = 0, h = 0;
        projectm_get_mesh_size(handle_, &w, &h);
        return {w, h};
    }

    void SetTexelOffset(float x, float y) { projectm_set_texel_offset(handle_, x, y); }

    std::pair<float, float> TexelOffset() const
    {
        float x = 0, y = 0;
        projectm_get_texel_offset(handle_, &x, &y);
        return {x, y};
    }

    void SetFps(int32_t fps) { projectm_set_fps(handle_, fps); }
    int32_t Fps() const { return projectm_get_fps(handle_); }

private:
    projectm_handle handle_ = nullptr;
};

PYBIND11_MODULE(_core, m)
{
    m.doc() = "pybind11 bindings for libprojectM 4.2.0 (Milkdrop reimplementation).";

    // Channel constants
    m.attr("MONO") = static_cast<int>(PROJECTM_MONO);
    m.attr("STEREO") = static_cast<int>(PROJECTM_STEREO);

    // Log level constants
    m.attr("LOG_NOTSET") = static_cast<int>(PROJECTM_LOG_LEVEL_NOTSET);
    m.attr("LOG_TRACE") = static_cast<int>(PROJECTM_LOG_LEVEL_TRACE);
    m.attr("LOG_DEBUG") = static_cast<int>(PROJECTM_LOG_LEVEL_DEBUG);
    m.attr("LOG_INFO") = static_cast<int>(PROJECTM_LOG_LEVEL_INFO);
    m.attr("LOG_WARN") = static_cast<int>(PROJECTM_LOG_LEVEL_WARN);
    m.attr("LOG_ERROR") = static_cast<int>(PROJECTM_LOG_LEVEL_ERROR);
    m.attr("LOG_FATAL") = static_cast<int>(PROJECTM_LOG_LEVEL_FATAL);

    // Module-level version info (no instance required)
    m.def("version_string", []() { return TakeCString(projectm_get_version_string()); });
    m.def("vcs_version_string", []() { return TakeCString(projectm_get_vcs_version_string()); });
    m.def("version_components", []() {
        int major = 0, minor = 0, patch = 0;
        projectm_get_version_components(&major, &minor, &patch);
        return py::make_tuple(major, minor, patch);
    });

    // Global log level (instance-independent C API)
    m.def("set_log_level", [](int level, bool current_thread_only) {
        projectm_set_log_level(static_cast<projectm_log_level>(level), current_thread_only);
    }, py::arg("level"), py::arg("current_thread_only") = false);

    py::class_<PyProjectM>(m, "ProjectM")
        .def(py::init<>(), "Create a projectM instance. A current OpenGL context is required.")
        .def("close", &PyProjectM::Close, "Destroy the instance and release resources.")

        // Audio
        .def("add_pcm_float", &PyProjectM::AddPcmFloat,
             py::arg("samples"), py::arg("channels") = 0,
             "Feed 32-bit float PCM. 1-D array = mono, 2-D (frames x channels) = stereo. "
             "channels=0 auto-detects. Samples in [-1, 1].")
        .def("add_pcm_int16", &PyProjectM::AddPcmInt16,
             py::arg("samples"), py::arg("channels") = 0)
        .def("add_pcm_uint8", &PyProjectM::AddPcmUint8,
             py::arg("samples"), py::arg("channels") = 0)

        // Presets
        .def("load_preset_file", &PyProjectM::LoadPresetFile,
             py::arg("filename"), py::arg("smooth_transition") = true)
        .def("load_preset_data", &PyProjectM::LoadPresetData,
             py::arg("data"), py::arg("smooth_transition") = true)
        .def("reset_textures", &PyProjectM::ResetTextures)
        .def("write_debug_image", &PyProjectM::WriteDebugImage, py::arg("output_file"))
        .def("set_texture_search_paths", &PyProjectM::SetTextureSearchPaths, py::arg("paths"))

        // Rendering
        .def("render_frame", &PyProjectM::RenderFrame, "Render one frame to the current GL surface.")
        .def("render_frame_fbo", &PyProjectM::RenderFrameFbo, py::arg("framebuffer_object_id"))
        .def("burn_texture", &PyProjectM::BurnTexture,
             py::arg("texture"), py::arg("left"), py::arg("top"), py::arg("width"), py::arg("height"))

        // Timing
        .def("set_frame_time", &PyProjectM::SetFrameTime, py::arg("seconds_since_first_frame"))
        .def_property_readonly("last_frame_time", &PyProjectM::LastFrameTime)

        // Beat / cuts / preset
        .def_property("beat_sensitivity", &PyProjectM::BeatSensitivity, &PyProjectM::SetBeatSensitivity)
        .def_property("hard_cut_duration", &PyProjectM::HardCutDuration, &PyProjectM::SetHardCutDuration)
        .def_property("hard_cut_enabled", &PyProjectM::HardCutEnabled, &PyProjectM::SetHardCutEnabled)
        .def_property("hard_cut_sensitivity", &PyProjectM::HardCutSensitivity, &PyProjectM::SetHardCutSensitivity)
        .def_property("soft_cut_duration", &PyProjectM::SoftCutDuration, &PyProjectM::SetSoftCutDuration)
        .def_property("preset_duration", &PyProjectM::PresetDuration, &PyProjectM::SetPresetDuration)
        .def_property("preset_locked", &PyProjectM::PresetLocked, &PyProjectM::SetPresetLocked)
        .def_property("preset_start_clean", &PyProjectM::PresetStartClean, &PyProjectM::SetPresetStartClean)
        .def_property("easter_egg", &PyProjectM::EasterEgg, &PyProjectM::SetEasterEgg)
        .def_property("aspect_correction", &PyProjectM::AspectCorrection, &PyProjectM::SetAspectCorrection)

        // Sizes / mesh
        .def("set_window_size", &PyProjectM::SetWindowSize, py::arg("width"), py::arg("height"))
        .def_property_readonly("window_size", &PyProjectM::WindowSize)
        .def("set_mesh_size", &PyProjectM::SetMeshSize, py::arg("width"), py::arg("height"))
        .def_property_readonly("mesh_size", &PyProjectM::MeshSize)
        .def("set_texel_offset", &PyProjectM::SetTexelOffset, py::arg("x"), py::arg("y"))
        .def_property_readonly("texel_offset", &PyProjectM::TexelOffset)
        .def_property("fps", &PyProjectM::Fps, &PyProjectM::SetFps);
}
