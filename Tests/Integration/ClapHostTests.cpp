// Loads the BUILT "ZYGOTE REVERB.clap" in a minimal CLAP host: identity, ports, parameters, processing,
// parameter events, state. Plain CLAP headers, no JUCE on this side.
#include <catch2/catch_test_macros.hpp>

#include <clap/clap.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>

#if ! defined (ZYGOTE_CLAP_PATH) || ! defined (ZYGOTE_VERSION)
 #error "ZYGOTE_CLAP_PATH must point to the built .clap file"
#endif

namespace
{
struct Library
{
    Library()
    {
        handle = LoadLibraryA (ZYGOTE_CLAP_PATH);
        if (handle != nullptr)
            entry = reinterpret_cast<const clap_plugin_entry_t*> (GetProcAddress (handle, "clap_entry"));
        if (entry != nullptr && ! entry->init (ZYGOTE_CLAP_PATH))
            entry = nullptr;
    }
    ~Library()
    {
        if (entry != nullptr)
            entry->deinit(); // (the module stays loaded until the process ends, as in most hosts)
    }

    HMODULE handle = nullptr;
    const clap_plugin_entry_t* entry = nullptr;
};

const clap_host_t* host()
{
    static const clap_host_t h = [] {
        clap_host_t x {};
        x.clap_version = CLAP_VERSION;
        x.name = "ZYGOTE test host";
        x.vendor = "ZygoteCode";
        x.url = "";
        x.version = "1.0";
        x.get_extension = [] (const clap_host_t*, const char*) -> const void* { return nullptr; };
        x.request_restart = [] (const clap_host_t*) {};
        x.request_process = [] (const clap_host_t*) {};
        x.request_callback = [] (const clap_host_t*) {};
        return x;
    }();
    return &h;
}

struct Instance
{
    explicit Instance (const clap_plugin_factory_t& factory, const char* id) : plugin (factory.create_plugin (&factory, host(), id))
    {
        if (plugin != nullptr && ! plugin->init (plugin))
            plugin = nullptr;
    }
    ~Instance()
    {
        if (plugin != nullptr)
            plugin->destroy (plugin);
    }
    template <typename T>
    const T* extension (const char* id) const
    {
        return static_cast<const T*> (plugin->get_extension (plugin, id));
    }

    const clap_plugin_t* plugin = nullptr;
};

/** Input events of one block: at most one parameter change at its start. */
struct Events
{
    clap_event_param_value_t change {};
    bool any = false;
    clap_input_events_t in { this, [] (const clap_input_events_t* list) -> std::uint32_t { return static_cast<const Events*> (list->ctx)->any ? 1u : 0u; },
                             [] (const clap_input_events_t* list, std::uint32_t) -> const clap_event_header_t* {
                                 return &static_cast<const Events*> (list->ctx)->change.header;
                             } };
    clap_output_events_t out { nullptr, [] (const clap_output_events_t*, const clap_event_header_t*) { return true; } };

    void set (clap_id id, void* cookie, double value)
    {
        change = {};
        change.header = { sizeof (change), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0 };
        change.param_id = id;
        change.cookie = cookie;
        change.note_id = change.port_index = change.channel = change.key = -1;
        change.value = value;
        any = true;
    }
};
} // namespace

TEST_CASE ("The built CLAP plug-in loads, processes audio, follows events and restores its state in a CLAP host", "[clap]")
{
    const Library library;
    REQUIRE (library.handle != nullptr);
    REQUIRE (library.entry != nullptr);
    const auto* factory = static_cast<const clap_plugin_factory_t*> (library.entry->get_factory (CLAP_PLUGIN_FACTORY_ID));
    REQUIRE (factory != nullptr);
    REQUIRE (factory->get_plugin_count (factory) == 1);
    const auto* about = factory->get_plugin_descriptor (factory, 0);
    REQUIRE (about != nullptr);
    CHECK (std::string (about->id) == "com.zygotecode.zygote-reverb");
    CHECK (std::string (about->name) == "ZYGOTE REVERB");
    CHECK (std::string (about->version) == ZYGOTE_VERSION);
    bool isReverb = false;
    for (const char* const* f = about->features; f != nullptr && *f != nullptr; ++f)
        isReverb = isReverb || std::string (*f) == CLAP_PLUGIN_FEATURE_REVERB;
    CHECK (isReverb);

    Instance a (*factory, about->id);
    REQUIRE (a.plugin != nullptr);
    const auto* ports = a.extension<clap_plugin_audio_ports_t> (CLAP_EXT_AUDIO_PORTS);
    const auto* params = a.extension<clap_plugin_params_t> (CLAP_EXT_PARAMS);
    const auto* state = a.extension<clap_plugin_state_t> (CLAP_EXT_STATE);
    REQUIRE (ports != nullptr);
    REQUIRE (params != nullptr);
    REQUIRE (state != nullptr);
    CHECK (ports->count (a.plugin, true) == 2); // main input and sidechain
    CHECK (ports->count (a.plugin, false) == 1);
    if (const auto* latency = a.extension<clap_plugin_latency_t> (CLAP_EXT_LATENCY))
        CHECK (latency->get (a.plugin) == 0);
    CHECK (params->count (a.plugin) >= 600);
    clap_param_info_t decay {};
    for (std::uint32_t i = 0; i < params->count (a.plugin); ++i)
        if (clap_param_info_t info {}; params->get_info (a.plugin, i, &info) && std::string (info.name) == "Decay")
            decay = info;
    REQUIRE (std::string (decay.name) == "Decay");

    constexpr std::uint32_t kBlock = 512;
    REQUIRE (a.plugin->activate (a.plugin, 48000.0, 1, kBlock));
    REQUIRE (a.plugin->start_processing (a.plugin));
    std::vector<std::vector<float>> data (6, std::vector<float> (kBlock)); // main in, sidechain, out
    float* pointers[6];
    for (int c = 0; c < 6; ++c)
        pointers[c] = data[(std::size_t) c].data();
    clap_audio_buffer_t in[2] {}, out {};
    in[0] = { pointers, nullptr, 2, 0, 0 };
    in[1] = { pointers + 2, nullptr, 2, 0, 0 };
    out = { pointers + 4, nullptr, 2, 0, 0 };
    Events events;
    std::uint32_t seed = 1;
    double after = 0.0;
    bool finite = true, processed = true;
    for (int b = 0; b < 140; ++b)
    {
        for (int c = 0; c < 2; ++c)
            for (auto& v : data[(std::size_t) c])
            {
                seed = seed * 1664525u + 1013904223u;
                v = b < 4 ? 0.3f * ((float) (seed >> 8) / 8388608.0f - 1.0f) : 0.0f;
            }
        events.any = false;
        if (b == 2)
            events.set (decay.id, decay.cookie, 0.8 * decay.max_value + 0.2 * decay.min_value);
        clap_process_t p {};
        p.steady_time = (std::int64_t) b * kBlock;
        p.frames_count = kBlock;
        p.audio_inputs = in;
        p.audio_outputs = &out;
        p.audio_inputs_count = 2;
        p.audio_outputs_count = 1;
        p.in_events = &events.in;
        p.out_events = &events.out;
        processed = processed && a.plugin->process (a.plugin, &p) != CLAP_PROCESS_ERROR;
        for (int c = 4; c < 6; ++c)
            for (float v : data[(std::size_t) c])
            {
                finite = finite && std::isfinite (v);
                if (b > 70)
                    after += (double) v * v;
            }
    }
    CHECK (processed);
    CHECK (finite);
    CHECK (after > 1.0e-6); // the tail rings on after the burst
    a.plugin->stop_processing (a.plugin);
    a.plugin->deactivate (a.plugin);
    double set = 0.0;
    REQUIRE (params->get_value (a.plugin, decay.id, &set));
    CHECK (std::abs (set - (0.8 * decay.max_value + 0.2 * decay.min_value)) < 1.0e-3 * (decay.max_value - decay.min_value));

    // State: saved from one instance, loaded into another.
    std::vector<std::uint8_t> bytes;
    clap_ostream_t writer { &bytes, [] (const clap_ostream_t* s, const void* buffer, std::uint64_t size) -> std::int64_t {
                               auto& to = *static_cast<std::vector<std::uint8_t>*> (s->ctx);
                               const auto* from = static_cast<const std::uint8_t*> (buffer);
                               to.insert (to.end(), from, from + size);
                               return (std::int64_t) size;
                           } };
    REQUIRE (state->save (a.plugin, &writer));
    REQUIRE (bytes.size() > 1000);
    Instance b (*factory, about->id);
    REQUIRE (b.plugin != nullptr);
    struct Reader
    {
        const std::vector<std::uint8_t>* from;
        std::size_t at;
    } source { &bytes, 0 };
    clap_istream_t reader { &source, [] (const clap_istream_t* s, void* buffer, std::uint64_t size) -> std::int64_t {
                               auto& r = *static_cast<Reader*> (s->ctx);
                               const auto n = std::min<std::size_t> ((std::size_t) size, r.from->size() - r.at);
                               std::memcpy (buffer, r.from->data() + r.at, n);
                               r.at += n;
                               return (std::int64_t) n;
                           } };
    REQUIRE (b.extension<clap_plugin_state_t> (CLAP_EXT_STATE)->load (b.plugin, &reader));
    double restored = 0.0;
    REQUIRE (b.extension<clap_plugin_params_t> (CLAP_EXT_PARAMS)->get_value (b.plugin, decay.id, &restored));
    CHECK (std::abs (restored - set) < 1.0e-3 * (decay.max_value - decay.min_value));
}
