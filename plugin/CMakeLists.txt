set(PERDE_VST3_MANIFEST TRUE)
if(CMAKE_CROSSCOMPILING)
  set(PERDE_VST3_MANIFEST FALSE)   # the manifest helper would have to run the Windows DLL
endif()

juce_add_plugin(Perde
  COMPANY_NAME "Perde Audio"
  COMPANY_WEBSITE ""
  BUNDLE_ID com.perdeaudio.perde
  PLUGIN_MANUFACTURER_CODE Prde
  PLUGIN_CODE Prd1
  PRODUCT_NAME "Perde"
  VERSION ${PROJECT_VERSION}
  FORMATS VST3 Standalone
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Fx "Pitch Shift"
  VST3_AUTO_MANIFEST ${PERDE_VST3_MANIFEST})

file(GLOB_RECURSE PERDE_PLUGIN_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp)
target_sources(Perde PRIVATE ${PERDE_PLUGIN_SOURCES})
target_include_directories(Perde PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(Perde PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_STRICT_REFCOUNTEDPOINTER=1)
if(MSVC)
  target_compile_options(Perde PRIVATE /utf-8)
endif()
target_link_libraries(Perde
  PRIVATE
    perde_core
    juce::juce_audio_utils
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(PERDE_BUILD_TESTS)
  add_executable(perde_plugin_tests ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_plugin.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../tests/support/SignalGen.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../tests/support/Analysis.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../tests/support/AllocTrap.cpp)
  # JUCE module headers only (the module code is already compiled into the Perde shared-code library)
  target_include_directories(perde_plugin_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../tests ${juce_SOURCE_DIR}/modules)
  target_link_libraries(perde_plugin_tests PRIVATE Perde perde_core Catch2::Catch2WithMain)
  if(MSVC)
    target_compile_options(perde_plugin_tests PRIVATE /utf-8)
  endif()
  add_test(NAME perde_plugin_tests COMMAND perde_plugin_tests)
endif()

if(PERDE_BUILD_TOOLS AND NOT CMAKE_CROSSCOMPILING)
  add_executable(perde_screenshot ${CMAKE_CURRENT_SOURCE_DIR}/../tools/screenshot/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../tests/support/SignalGen.cpp)
  target_include_directories(perde_screenshot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../tests ${juce_SOURCE_DIR}/modules)
  target_link_libraries(perde_screenshot PRIVATE Perde perde_core)
endif()
