# zygote_reverb_dsp: every piece of signal processing lives here, independent of JUCE and of any GUI.
# The plugin, the offline tools and the tests all link this one library.

add_library(zygote_reverb_dsp STATIC
    Core/DspInfo.cpp
    Core/Fft.cpp
    Convolution/ConvolutionKernel.cpp
    Convolution/ConvolutionEngine.cpp
    Convolution/IrTools.cpp
    Convolution/SyntheticIr.cpp
    Convolution/ConvolutionNode.cpp
    Eq/EqBand.cpp
    Eq/ParametricEq.cpp
    Eq/GraphicEq.cpp
    Dynamics/SmartControls.cpp
    Analysis/TailAnalysis.cpp
    Reverb/FDN/FeedbackDelayNetwork.cpp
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

target_include_directories(zygote_reverb_dsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(zygote_reverb_dsp PUBLIC cxx_std_20)
zygote_apply_compiler_options(zygote_reverb_dsp)
set_target_properties(zygote_reverb_dsp PROPERTIES FOLDER "ZYGOTE")
