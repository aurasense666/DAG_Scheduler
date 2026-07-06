include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(scheduler_test scheduler_test.cpp)
target_link_libraries(scheduler_test
    PRIVATE
        scheduler
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(scheduler_test)
