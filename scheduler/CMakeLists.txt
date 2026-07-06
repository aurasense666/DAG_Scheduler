add_library(scheduler INTERFACE)
target_include_directories(scheduler INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_features(scheduler INTERFACE cxx_std_20)

add_subdirectory(tests)
