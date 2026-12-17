# The pinned CLAP wrapper only exposes the default bus layout. Build a
# patched copy so hosts can select the same mono/stereo layouts as VST3.
set(wrapper_dir "${clapext_SOURCE_DIR}/src/wrapper")
set(wrapper_copy "${CMAKE_BINARY_DIR}/clap-wrapper")
configure_file("${wrapper_dir}/clap-juce-mac.mm" "${wrapper_copy}/clap-juce-mac.mm" COPYONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${wrapper_dir}/clap-juce-wrapper.cpp" "${CMAKE_CURRENT_LIST_DIR}/clap-layouts.patch")
execute_process(COMMAND /usr/bin/patch -s -f -o - "${wrapper_dir}/clap-juce-wrapper.cpp"
    INPUT_FILE "${CMAKE_CURRENT_LIST_DIR}/clap-layouts.patch"
    OUTPUT_FILE "${wrapper_copy}/clap-juce-wrapper.cpp"
    COMMAND_ERROR_IS_FATAL ANY)
set_property(TARGET clap_juce_sources PROPERTY INTERFACE_SOURCES "${wrapper_copy}/clap-juce-mac.mm")

function(warf_plugin name code version)
    string(TOLOWER "${name}" device_id)
    set(identifier "com.warfarcana.${device_id}plus")
    juce_add_plugin(${name}
        VERSION "${version}"
        COMPANY_NAME Warf
        PRODUCT_NAME "${name}+"
        BUNDLE_ID "${identifier}.Vst3"
        PLUGIN_MANUFACTURER_CODE Warf
        PLUGIN_CODE "${code}"
        FORMATS VST3
        VST3_AUTO_MANIFEST FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_compile_features(${name} PUBLIC cxx_std_17)
    target_compile_definitions(${name} PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(${name} PRIVATE juce::juce_audio_processors
        PUBLIC juce::juce_recommended_config_flags)
    clap_juce_extensions_plugin(TARGET ${name} CLAP_ID "${identifier}"
        CLAP_FEATURES audio-effect ${ARGN})
    set_property(TARGET ${name}_CLAP PROPERTY MACOSX_BUNDLE_GUI_IDENTIFIER "${identifier}.Clap")
    foreach(format IN ITEMS CLAP VST3)
        set(target ${name}_${format})
        set_target_properties(${target} PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${name}")
        if(format STREQUAL "VST3")
            set_property(TARGET ${target} PROPERTY JUCE_PLUGIN_ARTEFACT_FILE "$<TARGET_BUNDLE_DIR:${target}>")
            juce_enable_vst3_manifest_step(${name})
        endif()
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${PROJECT_SOURCE_DIR}/Airwindows-LICENSE.txt"
                "$<TARGET_BUNDLE_DIR:${target}>/Contents/Resources/Airwindows-LICENSE.txt"
            COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:${target}>"
            VERBATIM)
    endforeach()
endfunction()
