cmake_minimum_required(VERSION 3.22)
project(NuReel VERSION 1.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE location (same pattern as NuVerb/NuMic): beside the project, else the
# shared dev-tree checkout. Override: -DJUCE_DIR=...
set(_NUREEL_DEFAULT_JUCE "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE")
if(NOT EXISTS "${_NUREEL_DEFAULT_JUCE}/CMakeLists.txt")
    set(_NUREEL_DEFAULT_JUCE "/home/hatch/workspace/pro-tools-plugin-src/JUCE")
endif()
set(JUCE_DIR "${_NUREEL_DEFAULT_JUCE}" CACHE PATH "Path to JUCE")
add_subdirectory(${JUCE_DIR} JUCE)

set(NUREEL_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NUREEL_FORMATS AU)
endif()

set(NUREEL_VST3_MANIFEST_ARG "")
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME)
    set(NUREEL_VST3_MANIFEST_ARG VST3_AUTO_MANIFEST FALSE)
endif()

juce_add_plugin(NuReel
    ${NUREEL_VST3_MANIFEST_ARG}
    VERSION 1.0.1
    COMPANY_NAME "NuWorld Inc"
    COMPANY_WEBSITE ""
    PLUGIN_MANUFACTURER_CODE NuWo
    PLUGIN_CODE NuRl
    FORMATS ${NUREEL_FORMATS}
    PRODUCT_NAME "NuReel"
    DESCRIPTION "2-inch reel-to-reel tape character for vocals: saturation, head bump, wow/flutter and hiss"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx;Distortion")

juce_generate_juce_header(NuReel)

# Accepted v4 face art (Sonny, Dec 9 2026) embedded into the plugin. The
# editor seats the art full-face and puts real working controls over the
# transport row and the bottom strip; see Source/PluginEditor.cpp.
# The reel_* PNGs are layers extracted from that same v4 art (per reel:
# tape pack / flange with punched windows / static hub), so the reels can
# genuinely rotate while keeping the approved photoreal v4 look.
juce_add_binary_data(NuReelAssets SOURCES
    Assets/face_nureel.png
    Assets/reel_pack_left.png
    Assets/reel_flange_left.png
    Assets/reel_hub_left.png
    Assets/reel_pack_right.png
    Assets/reel_flange_right.png
    Assets/reel_hub_right.png)

target_sources(NuReel PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(NuReel PRIVATE Source)

if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(NuReel PRIVATE -include cstring)
endif()

target_compile_definitions(NuReel PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(NuReel PRIVATE
    NuReelAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Duke's bench harness.
juce_add_console_app(NuReelTest PRODUCT_NAME "NuReelTest")
juce_generate_juce_header(NuReelTest)
target_sources(NuReelTest PRIVATE Tests/TestMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuReelTest PRIVATE Source)
target_compile_definitions(NuReelTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuReelTest PRIVATE
    NuReelAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# Editor snapshot tool for Nia's face check.
juce_add_console_app(NuReelShot PRODUCT_NAME "NuReelShot")
juce_generate_juce_header(NuReelShot)
target_sources(NuReelShot PRIVATE Tests/EditorShot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuReelShot PRIVATE Source)
target_compile_definitions(NuReelShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuReelShot PRIVATE
    NuReelAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# Offline WAV renderer for level-matched A/B prep on the test vocal.
juce_add_console_app(NuReelRender PRODUCT_NAME "NuReelRender")
juce_generate_juce_header(NuReelRender)
target_sources(NuReelRender PRIVATE Tests/RenderMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuReelRender PRIVATE Source)
target_compile_definitions(NuReelRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuReelRender PRIVATE
    NuReelAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)
