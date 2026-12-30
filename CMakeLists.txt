cmake_minimum_required(VERSION 3.22)
project(VebVerb VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Runtime estatico: el plugin no necesita instalar Visual C++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(VebVerb
    COMPANY_NAME "prodgreenfriendly"
    PLUGIN_MANUFACTURER_CODE Pgfr
    PLUGIN_CODE Vebv
    FORMATS VST3
    PRODUCT_NAME "VebVerb"
    VST3_CATEGORIES Fx Reverb
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(VebVerb PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)

target_compile_definitions(VebVerb PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

# Imagen de fondo: fondo.jpg en la raiz del proyecto
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/fondo.jpg")
    juce_add_binary_data(VebVerbAssets SOURCES fondo.jpg)
    set_target_properties(VebVerbAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
    target_link_libraries(VebVerb PRIVATE VebVerbAssets)
    target_compile_definitions(VebVerb PRIVATE VEBVERB_HAS_BACKGROUND=1)
else()
    message(WARNING "Falta fondo.jpg: el plugin se compila sin la imagen de fondo")
endif()

target_link_libraries(VebVerb
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(VEBVERB_TESTS "Compilar las pruebas" OFF)
if(VEBVERB_TESTS)
    add_executable(VebVerbTest Tests/Test.cpp)
    target_link_libraries(VebVerbTest PRIVATE VebVerb)
    target_include_directories(VebVerbTest PRIVATE Source $<TARGET_PROPERTY:VebVerb,INCLUDE_DIRECTORIES>)
    target_compile_definitions(VebVerbTest PRIVATE $<TARGET_PROPERTY:VebVerb,COMPILE_DEFINITIONS>)
endif()
