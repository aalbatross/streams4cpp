set(NAME streams4cpp.b)

add_executable(${NAME}
    benchmark_collectors.b.cpp)

include(${CMAKE_BINARY_DIR}/benchmark-config.cmake)
include_directories(${benchmark_INCLUDE_DIRS})
target_link_libraries(${NAME} PUBLIC streams4cpp benchmark::benchmark benchmark::benchmark_main)

# loops and C++20 ranges next to streams4cpp, without the ranges where the compiler does not have them
add_executable(streams4cpp.compare.b benchmark_comparison.b.cpp)
set_target_properties(streams4cpp.compare.b PROPERTIES CXX_STANDARD 20)
target_link_libraries(streams4cpp.compare.b PUBLIC streams4cpp benchmark::benchmark benchmark::benchmark_main)

# parallel streams with different numbers of threads
add_executable(streams4cpp.parallel.b benchmark_parallel.b.cpp)
target_link_libraries(streams4cpp.parallel.b PUBLIC streams4cpp benchmark::benchmark benchmark::benchmark_main)

# threads started by hand next to parallel streams, and OpenMP if there is any
add_executable(streams4cpp.compare.parallel.b benchmark_comparison_parallel.b.cpp)
target_link_libraries(streams4cpp.compare.parallel.b PUBLIC streams4cpp benchmark::benchmark benchmark::benchmark_main)
find_package(OpenMP QUIET COMPONENTS CXX)
if (OpenMP_CXX_FOUND)
    target_link_libraries(streams4cpp.compare.parallel.b PUBLIC OpenMP::OpenMP_CXX)
endif ()
