# ------------------------------------------------------------------------------
#  Shared plugin code
#  An INTERFACE library holding the processor, editor, parameter and preset sources, so that the
#  plugin target and the integration tests compile exactly the same code.
# ------------------------------------------------------------------------------
add_library(zygote_reverb_plugin_shared INTERFACE)

# Factory presets are embedded in the binary so the plugin never depends on installed files.
file(GLOB_RECURSE ZYGOTE_FACTORY_PRESET_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/Resources/Presets/Factory/*.json")
if (ZYGOTE_FACTORY_PRESET_FILES)
    juce_add_binary_data(zygote_reverb_factory_presets
        HEADER_NAME ZygoteFactoryPresets.h
        NAMESPACE ZygoteFactoryPresets
        SOURCES ${ZYGOTE_FACTORY_PRESET_FILES})
    set_target_properties(zygote_reverb_factory_presets PROPERTIES FOLDER "ZYGOTE")
    target_link_libraries(zygote_reverb_plugin_shared INTERFACE zygote_reverb_factory_presets)
endif()

target_sources(zygote_reverb_plugin_shared INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/Plugin/PluginProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Plugin/PluginEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Plugin/ParameterLayout.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Plugin/ConvolutionManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Plugin/TailAnalyzer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Plugin/EditHistory.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Plugin/SpaceTaker.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Plugin/AssistantSession.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Presets/PresetManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/ZygoteLookAndFeel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/Controls.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/Meters.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/PresetBar.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/PresetBrowser.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/SpectrumDisplay.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/ModulationPanel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/IrBrowser.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/RoutingGraphEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/AssistantPanel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/SpacePanel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/Displays.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/Panels.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/IrDisplay.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/ConvolutionPanel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/EqDisplay.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/EqPanel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/ShapePanel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/GUI/SmartPanel.cpp"
)

target_include_directories(zygote_reverb_plugin_shared INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")

target_compile_definitions(zygote_reverb_plugin_shared INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    ZYGOTE_VERSION_STRING="${PROJECT_VERSION}"
)

if (MSVC)
    target_compile_options(zygote_reverb_plugin_shared INTERFACE /wd4324) # alignas padding is intended
endif()

target_link_libraries(zygote_reverb_plugin_shared INTERFACE
    zygote_reverb_dsp
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

# ------------------------------------------------------------------------------
#  Plugin target
# ------------------------------------------------------------------------------
juce_add_plugin(ZygoteReverb
    COMPANY_NAME                "ZygoteCode"
    COMPANY_WEBSITE             "https://github.com/ZygoteCode/ZYGOTE-REVERB"
    BUNDLE_ID                   "com.zygotecode.zygotereverb"
    PLUGIN_MANUFACTURER_CODE    Zygt
    PLUGIN_CODE                 ZgRv
    PRODUCT_NAME                "ZYGOTE REVERB"
    PLUGIN_NAME                 "ZYGOTE REVERB"
    DESCRIPTION                 "Unified reverb, delay, ping-pong, chorus and flanger processor"
    VERSION                     "${PROJECT_VERSION}"
    FORMATS                     VST3 LV2 Standalone
    LV2URI                      "https://github.com/ZygoteCode/ZYGOTE-REVERB"
    VST3_CATEGORIES             Fx Reverb
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${ZYGOTE_COPY_PLUGIN}
    VST3_AUTO_MANIFEST          TRUE
)

target_link_libraries(ZygoteReverb PRIVATE zygote_reverb_plugin_shared)

# CLAP (v0.5): clap-juce-extensions (MIT), fetched into External/ by scripts/fetch_dependencies.ps1.
if (EXISTS "${ZYGOTE_CLAP_DIR}/CMakeLists.txt")
    add_subdirectory("${ZYGOTE_CLAP_DIR}" "${CMAKE_BINARY_DIR}/External/clap-juce-extensions" EXCLUDE_FROM_ALL)
    # Switches and lists with their real values (hosts show and automate steps); stereo only: the wrapper
    # offers no other layouts.
    clap_juce_extensions_plugin(TARGET ZygoteReverb
        CLAP_ID "com.zygotecode.zygote-reverb"
        CLAP_USE_JUCE_PARAMETER_RANGES DISCRETE
        CLAP_FEATURES audio-effect reverb delay chorus flanger multi-effects mixing stereo)
else()
    message(WARNING "clap-juce-extensions not found in ${ZYGOTE_CLAP_DIR}: no CLAP build. Run scripts/fetch_dependencies.ps1.")
endif()
set_target_properties(ZygoteReverb PROPERTIES FOLDER "ZYGOTE")
