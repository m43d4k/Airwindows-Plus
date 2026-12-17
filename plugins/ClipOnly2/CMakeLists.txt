warf_plugin(ClipOnly2 Wco2 0.1.0 distortion mono stereo)
target_sources(ClipOnly2 PRIVATE src/Processor.cpp src/Editor.cpp)

if(BUILD_TESTING)
    add_executable(ClipOnly2_tests tests/ProcessorTest.cpp)
    target_link_libraries(ClipOnly2_tests PRIVATE ClipOnly2)
    target_include_directories(ClipOnly2_tests PRIVATE src ${JUCE_MODULES_DIR})
    add_test(NAME ClipOnly2.processor COMMAND ClipOnly2_tests)
endif()
