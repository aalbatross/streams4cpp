set(NAME streams4cpp.t)

set(TEST_FILES
        test_listiterator.t.cpp
        test_listiterator_view.t.cpp
        test_stream.t.cpp
        test_parallel_stream.t.cpp
        test_scollection.t.cpp
        test_collector.t.cpp
        test_streamcollector.t.cpp
        test_ub_stream.t.cpp
        test_combining_streams.t.cpp
        test_typed_pipelines.t.cpp
        test_filtered_reductions.t.cpp
        test_validation.t.cpp)

find_package(GTest CONFIG REQUIRED)
include_directories(${GTest_INCLUDE_DIR})

add_executable(${NAME} ${TEST_FILES})
target_link_libraries(${NAME} PUBLIC streams4cpp GTest::gmock GTest::gtest GTest::gtest_main)

add_test(
        NAME streams4cpp.t
        COMMAND streams4cpp.t
)

# the library requires C++17, but has to work with newer standards too
add_executable(streams4cpp.cxx20.t ${TEST_FILES})
set_target_properties(streams4cpp.cxx20.t PROPERTIES CXX_STANDARD 20)
target_link_libraries(streams4cpp.cxx20.t PUBLIC streams4cpp GTest::gmock GTest::gtest GTest::gtest_main)

add_test(
        NAME streams4cpp.cxx20.t
        COMMAND streams4cpp.cxx20.t
)
