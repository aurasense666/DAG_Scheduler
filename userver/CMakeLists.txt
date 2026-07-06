cmake_minimum_required(VERSION 3.20)

set(USERVER_FEATURE_POSTGRESQL OFF CACHE BOOL "" FORCE)
set(USERVER_FEATURE_MONGODB OFF CACHE BOOL "" FORCE)
set(USERVER_FEATURE_REDIS OFF CACHE BOOL "" FORCE)
set(USERVER_FEATURE_CLICKHOUSE OFF CACHE BOOL "" FORCE)
set(USERVER_FEATURE_GRPC OFF CACHE BOOL "" FORCE)
set(USERVER_FEATURE_RABBITMQ OFF CACHE BOOL "" FORCE)
set(USERVER_FEATURE_UTEST OFF CACHE BOOL "" FORCE)

add_subdirectory($ENV{HOME}/userver ${CMAKE_CURRENT_BINARY_DIR}/userver)

include(FetchContent)
FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
)
FetchContent_MakeAvailable(json)

add_executable(lab9_backend
    src/main.cpp
)

target_link_libraries(lab9_backend
    PRIVATE
        scheduler
        userver-core
        nlohmann_json::nlohmann_json
)
