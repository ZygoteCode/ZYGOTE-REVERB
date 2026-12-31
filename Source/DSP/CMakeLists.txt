# zygote_reverb_dsp: every piece of signal processing lives here, independent of JUCE and of any GUI.
# The plugin, the offline tools and the tests all link this one library.

add_library(zygote_reverb_dsp STATIC
    Core/CpuFeatures.cpp
    Core/DspInfo.cpp
    Core/Fft.cpp
    Core/VectorKernels.cpp
    Convolution/ConvolutionKernel.cpp
    Convolution/ConvolutionEngine.cpp
    Convolution/IrTools.cpp
    Convolution/SyntheticIr.cpp
    Character/VintageConverter.cpp
    Convolution/SpringIr.cpp
    Convolution/PhysicalIr.cpp
    Convolution/IrMorph.cpp
    Convolution/IrRecipe.cpp
    Convolution/ConvolutionNode.cpp
    Eq/EqBand.cpp
    Eq/ParametricEq.cpp
    Eq/GraphicEq.cpp
    Dynamics/SmartControls.cpp
    Analysis/TailAnalysis.cpp
    Analysis/TailEstimate.cpp
    Analysis/Advisor.cpp
    Analysis/Assistant.cpp
    Analysis/Rehearsal.cpp
    Analysis/TasteFinder.cpp
    Analysis/DecayFit.cpp
    Analysis/Space/SpaceSignal.cpp
    Analysis/Space/ArrivalFinder.cpp
    Analysis/Space/EchoFinder.cpp
    Analysis/Space/SweepFinder.cpp
    Analysis/Space/Ear.cpp
    Analysis/Space/EarWeights.cpp
    Analysis/Space/RoomFinder.cpp
    Analysis/Space/SpaceFinder.cpp
    Reverb/FDN/FdnKernel.cpp
    Reverb/FDN/FractionalInterpolator.cpp
    Reverb/FDN/DecayFilters.cpp
    Reverb/FDN/FdnDesign.cpp
    Reverb/FDN/FeedbackDelayNetwork.cpp
    Reverb/Ring/RingNetwork.cpp
    Reverb/Weave/WeaveSequence.cpp
    Reverb/Weave/WeaveTables.cpp
    Reverb/Weave/WeaveMotion.cpp
    Reverb/Weave/WeaveNetwork.cpp
    Reverb/LateNetwork.cpp
    Reverb/EarlyReflections/ImageSourceModel.cpp
    Reverb/EarlyReflections/EarlyReflections.cpp
    Delay/DelayEngine.cpp
    Delay/PingPongEngine.cpp
    Modulation/ChorusEngine.cpp
    Modulation/FlangerEngine.cpp
    Routing/InteractionMatrix.cpp
    Engine/ZusteEngine.cpp
    Engine/AlgorithmModels.cpp
    Engine/ParameterSpecs.cpp
    Engine/ParameterMapping.cpp
)

# Vector kernels compiled a second time for AVX2; chosen at run time (Core/CpuFeatures).
if (CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x86_64|x64")
    set(ZYGOTE_AVX2_SOURCES Reverb/FDN/FdnKernelAvx2.cpp Core/VectorKernelsAvx2.cpp)
    target_sources(zygote_reverb_dsp PRIVATE ${ZYGOTE_AVX2_SOURCES})
    if (MSVC)
        set_source_files_properties(${ZYGOTE_AVX2_SOURCES} PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
    else()
        set_source_files_properties(${ZYGOTE_AVX2_SOURCES} PROPERTIES COMPILE_OPTIONS "-mavx2")
    endif()
    target_compile_definitions(zygote_reverb_dsp PRIVATE ZYGOTE_HAS_AVX2_UNITS=1)
endif()

target_include_directories(zygote_reverb_dsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(zygote_reverb_dsp PUBLIC cxx_std_20)
zygote_apply_compiler_options(zygote_reverb_dsp)
set_target_properties(zygote_reverb_dsp PROPERTIES FOLDER "ZYGOTE")
