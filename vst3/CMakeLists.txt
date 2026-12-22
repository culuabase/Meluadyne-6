cmake_minimum_required(VERSION 3.22)
project(MeLuadyne VERSION 1.2.6)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Versioned folder & plugin naming so multiple versions never overwrite or collide in Cubase
set(MELUADYNE_VERSION_TAG "v${PROJECT_VERSION}")
set(MELUADYNE_PRODUCT_NAME "MeLuadyne_${MELUADYNE_VERSION_TAG}")

# JUCE 7.0.12 (supports offline -DJUCE_DIR=/path/to/JUCE or FetchContent for GitHub Actions)
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 7.0.12
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# Celemony ARA_SDK 2.2.0 (required for Cubase ARA2 Extension like Melodyne!)
if(DEFINED ARA_SDK_DIR AND EXISTS "${ARA_SDK_DIR}/ARA_Library")
    juce_set_ara_sdk_path("${ARA_SDK_DIR}")
else()
    if(POLICY CMP0169)
        cmake_policy(SET CMP0169 OLD)
    endif()
    include(FetchContent)
    FetchContent_Declare(
        ARA_SDK
        GIT_REPOSITORY https://github.com/Celemony/ARA_SDK.git
        GIT_TAG releases/2.2.0
        GIT_SHALLOW TRUE
    )
    FetchContent_GetProperties(ARA_SDK)
    if(NOT ara_sdk_POPULATED)
        FetchContent_Populate(ARA_SDK)
    endif()
    juce_set_ara_sdk_path("${ara_sdk_SOURCE_DIR}")
endif()

juce_add_plugin(MeLuadyne
    COMPANY_NAME "LocalAudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE LocA
    PLUGIN_CODE ML27
    FORMATS VST3
    VST3_CATEGORIES Fx PitchShift Vocal
    PRODUCT_NAME "${MELUADYNE_PRODUCT_NAME}"
    BUNDLE_ID "com.localaudio.meluadyne.v126"
    IS_ARA_EFFECT TRUE
    ARA_ANALYSIS_TYPES kARAContentTypeNotes kARAContentTypeTempoEntries kARAContentTypeBarSignatures kARAContentTypeKeySignatures
    ARA_TRANSFORMATION_FLAGS kARAPlaybackTransformationTimestretch kARAPlaybackTransformationTimestretchReflectingTempo
)

juce_generate_juce_header(MeLuadyne)

target_sources(MeLuadyne
    PRIVATE
        Source/PitchEngine.h
        Source/PitchEngine.cpp
        Source/AraDocument.h
        Source/AraDocument.cpp
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
)

target_compile_definitions(MeLuadyne
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_compile_options(MeLuadyne
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/utf-8>
)

target_link_libraries(MeLuadyne
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
