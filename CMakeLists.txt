cmake_minimum_required(VERSION 3.22)
project(ResonatorNext VERSION 1.0.0 LANGUAGES C CXX)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG e929d107f59a7d14d826236bbe66fcc4ee46fdc8)
FetchContent_Declare(clap_juce_extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG cacbc07d54a86f35c2c4430ab37cdb57b6b746da)
FetchContent_MakeAvailable(JUCE clap_juce_extensions)

# The pinned CLAP wrapper only advertises the default bus layout.
# Patch a build-local copy, leaving shared FetchContent sources untouched.
find_package(Git REQUIRED)
set(wrapper_dir "${CMAKE_CURRENT_BINARY_DIR}/clap-wrapper")
set(ports_patch "${CMAKE_CURRENT_SOURCE_DIR}/clap-ports.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ports_patch}")
get_target_property(wrapper_source clap_juce_sources INTERFACE_SOURCES)
get_filename_component(wrapper_name "${wrapper_source}" NAME)
configure_file("${wrapper_source}" "${wrapper_dir}/${wrapper_name}" COPYONLY)
configure_file("${clap_juce_extensions_SOURCE_DIR}/src/wrapper/clap-juce-wrapper.cpp"
               "${wrapper_dir}/clap-juce-wrapper.cpp" COPYONLY)
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}"
                        "${GIT_EXECUTABLE}" apply "${ports_patch}"
                WORKING_DIRECTORY "${wrapper_dir}" COMMAND_ERROR_IS_FATAL ANY)
set_property(TARGET clap_juce_sources PROPERTY INTERFACE_SOURCES "${wrapper_dir}/${wrapper_name}")

set(resonate_source references/aquanode-plugins/effects/resonate/src)
set(resonator_id "com.warfarcana.resonator-next")
juce_add_plugin(ResonatorNext
    COMPANY_NAME "Warf"
    BUNDLE_ID "${resonator_id}.Vst3"
    PLUGIN_MANUFACTURER_CODE Warf
    PLUGIN_CODE Rsnx
    PRODUCT_NAME "Resonator Next"
    NEEDS_MIDI_INPUT TRUE
    FORMATS VST3)
juce_generate_juce_header(ResonatorNext)
target_sources(ResonatorNext PRIVATE
    ${resonate_source}/PluginEditor.cpp
    ${resonate_source}/PluginProcessor.cpp)
target_compile_features(ResonatorNext PRIVATE cxx_std_17)
target_compile_definitions(ResonatorNext PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)
target_link_libraries(ResonatorNext PRIVATE juce::juce_audio_utils juce::juce_dsp)

clap_juce_extensions_plugin(TARGET ResonatorNext
    CLAP_ID "${resonator_id}"
    CLAP_FEATURES audio-effect resonator)
if(APPLE)
    set_target_properties(ResonatorNext_CLAP PROPERTIES
        MACOSX_BUNDLE_GUI_IDENTIFIER "${resonator_id}.Clap")
endif()

option(RESONATOR_BUILD_TESTS "Build offline DSP regression tests" OFF)
if(RESONATOR_BUILD_TESTS)
    enable_testing()
    add_executable(ResonatorDspTests tests/DspRegression.cpp)
    target_compile_features(ResonatorDspTests PRIVATE cxx_std_17)
    target_link_libraries(ResonatorDspTests PRIVATE ResonatorNext)
    target_include_directories(ResonatorDspTests PRIVATE
        $<TARGET_PROPERTY:ResonatorNext,INCLUDE_DIRECTORIES>)
    add_test(NAME DspRegression COMMAND ResonatorDspTests)
endif()
