# zygote_reverb_ui_snapshot: renders the editor off-screen to a PNG (UI review without a host).
if (ZYGOTE_BUILD_PLUGIN)
    add_executable(zygote_reverb_ui_snapshot UISnapshot/Main.cpp)
    target_link_libraries(zygote_reverb_ui_snapshot PRIVATE zygote_reverb_plugin_shared)
    set_target_properties(zygote_reverb_ui_snapshot PROPERTIES FOLDER "ZYGOTE")

    # zygote_reverb_bench: offline VST3 host for like-for-like measurements against other plug-ins.
    add_executable(zygote_reverb_bench BenchHost/Main.cpp)
    target_compile_definitions(zygote_reverb_bench PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(zygote_reverb_bench PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
    set_target_properties(zygote_reverb_bench PROPERTIES FOLDER "ZYGOTE")
endif()

# zygote_reverb_paramdoc: prints docs/PARAMETERS.md from the parameter specification.
add_executable(zygote_reverb_paramdoc ParamDoc/Main.cpp)
target_link_libraries(zygote_reverb_paramdoc PRIVATE zygote_reverb_dsp)
zygote_apply_compiler_options(zygote_reverb_paramdoc)
set_target_properties(zygote_reverb_paramdoc PROPERTIES FOLDER "ZYGOTE")

# zygote_reverb_render: offline renderer for the Python measurement harness (Research/Python).
add_executable(zygote_reverb_render RenderTool/Main.cpp)
target_link_libraries(zygote_reverb_render PRIVATE zygote_reverb_dsp)
zygote_apply_compiler_options(zygote_reverb_render)
set_target_properties(zygote_reverb_render PROPERTIES FOLDER "ZYGOTE")

# zygote_reverb_space: what "Take the space" reads from recordings, for the measurements.
add_executable(zygote_reverb_space SpaceTool/Main.cpp)
target_link_libraries(zygote_reverb_space PRIVATE zygote_reverb_dsp)
zygote_apply_compiler_options(zygote_reverb_space)
set_target_properties(zygote_reverb_space PROPERTIES FOLDER "ZYGOTE")

# zygote_reverb_advise: what the assistant proposes for recordings, for the measurements.
add_executable(zygote_reverb_advise AdvisorTool/Main.cpp)
target_link_libraries(zygote_reverb_advise PRIVATE zygote_reverb_dsp)
zygote_apply_compiler_options(zygote_reverb_advise)
set_target_properties(zygote_reverb_advise PROPERTIES FOLDER "ZYGOTE")

# zygote_reverb_perf: CPU cost of the engine.
add_executable(zygote_reverb_perf PerfTool/Main.cpp)
target_link_libraries(zygote_reverb_perf PRIVATE zygote_reverb_dsp)
zygote_apply_compiler_options(zygote_reverb_perf)
set_target_properties(zygote_reverb_perf PROPERTIES FOLDER "ZYGOTE")
