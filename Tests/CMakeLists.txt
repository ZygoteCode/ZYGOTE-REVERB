include(Catch)

# ------------------------------------------------------------------------------
#  DSP tests: unit, stability and regression tests of the JUCE-independent library
# ------------------------------------------------------------------------------
add_executable(zygote_reverb_tests
    Support/AllocationCounter.cpp
    Unit/FoundationTests.cpp
    Unit/KernelTests.cpp
    Unit/FdnTests.cpp
    Unit/FdnStructureTests.cpp
    Unit/ReflectionTests.cpp
    Unit/TimeEffectsTests.cpp
    Unit/EngineTests.cpp
    Unit/ParameterTests.cpp
    Unit/ConvolutionTests.cpp
    Unit/IrToolsTests.cpp
    Unit/IrDesignTests.cpp
    Unit/ConvolutionNodeTests.cpp
    Unit/EqTests.cpp
    Unit/SmartTests.cpp
    Unit/TailAnalysisTests.cpp
    Unit/TailEstimateTests.cpp
    Unit/DecayToolsTests.cpp
    Unit/SmoothChangeTests.cpp
    Unit/CharacterTests.cpp
    Unit/RobustnessTests.cpp
)
target_include_directories(zygote_reverb_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(zygote_reverb_tests PRIVATE zygote_reverb_dsp Catch2::Catch2WithMain)
zygote_apply_compiler_options(zygote_reverb_tests)
set_target_properties(zygote_reverb_tests PROPERTIES FOLDER "ZYGOTE/Tests")
catch_discover_tests(zygote_reverb_tests DISCOVERY_MODE PRE_TEST)

# ------------------------------------------------------------------------------
#  Plugin integration tests (JUCE side) and real VST3 hosting of the built bundle
# ------------------------------------------------------------------------------
if (ZYGOTE_BUILD_PLUGIN)
    add_executable(zygote_reverb_plugin_tests Integration/PluginTests.cpp)
    target_link_libraries(zygote_reverb_plugin_tests PRIVATE zygote_reverb_plugin_shared Catch2::Catch2WithMain)
    set_target_properties(zygote_reverb_plugin_tests PROPERTIES FOLDER "ZYGOTE/Tests")
    catch_discover_tests(zygote_reverb_plugin_tests DISCOVERY_MODE PRE_TEST)

    add_executable(zygote_reverb_vst3_host_tests Integration/Vst3HostTests.cpp)
    target_compile_definitions(zygote_reverb_vst3_host_tests PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=0
        ZYGOTE_VST3_PATH="${CMAKE_BINARY_DIR}/Source/ZygoteReverb_artefacts/$<CONFIG>/VST3/ZYGOTE REVERB.vst3")
    target_link_libraries(zygote_reverb_vst3_host_tests PRIVATE
        juce::juce_audio_processors juce::juce_recommended_config_flags Catch2::Catch2WithMain)
    add_dependencies(zygote_reverb_vst3_host_tests ZygoteReverb_VST3)
    set_target_properties(zygote_reverb_vst3_host_tests PROPERTIES FOLDER "ZYGOTE/Tests")
    catch_discover_tests(zygote_reverb_vst3_host_tests DISCOVERY_MODE PRE_TEST)
endif()
