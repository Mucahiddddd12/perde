file(GLOB PERDE_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp)
file(GLOB PERDE_TEST_SUPPORT CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/support/*.cpp)
list(FILTER PERDE_TEST_SOURCES EXCLUDE REGEX "test_plugin\\.cpp$")

add_executable(perde_core_tests ${PERDE_TEST_SOURCES} ${PERDE_TEST_SUPPORT} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/wav/WavIO.cpp)
target_include_directories(perde_core_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(perde_core_tests PRIVATE perde_core Catch2::Catch2WithMain)

if(CMAKE_CROSSCOMPILING)
  add_test(NAME perde_core_tests COMMAND perde_core_tests)
else()
  include(Catch)
  catch_discover_tests(perde_core_tests)
endif()

add_executable(perde_bench bench_engine.cpp support/SignalGen.cpp)
target_include_directories(perde_bench PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(perde_bench PRIVATE perde_core)
add_test(NAME perde_bench COMMAND perde_bench)
