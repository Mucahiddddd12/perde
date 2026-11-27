add_library(perde_wavio STATIC wav/WavIO.cpp)
target_include_directories(perde_wavio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/wav)

add_executable(perde-render render/main.cpp)
target_link_libraries(perde-render PRIVATE perde_core perde_wavio)
