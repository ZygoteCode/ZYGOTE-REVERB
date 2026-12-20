include(Catch)

# ------------------------------------------------------------------------------
#  DSP tests: unit, stability and regression tests of the JUCE-independent library
# ------------------------------------------------------------------------------
add_executable(zygote_reverb_tests
    Support/AllocationCounter.cpp
    Unit/FoundationTests.cpp
    Unit/FdnTests.cpp
    Unit/ReflectionTests.cpp
    Unit/TimeEffectsTests.cpp
    Unit/EngineTests.cpp
    Unit/ParameterTests.cpp
)
target_include_directories(zygote_reverb_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(zygote_reverb_tests PRIVATE zygote_reverb_dsp Catch2::Catch2WithMain)
zygote_apply_compiler_options(zygote_reverb_tests)
set_target_properties(zygote_reverb_tests PROPERTIES FOLDER "ZYGOTE/Tests")
catch_discover_tests(zygote_reverb_tests DISCOVERY_MODE PRE_TEST)
