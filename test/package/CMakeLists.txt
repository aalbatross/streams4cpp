# A project that uses streams4cpp, either installed or as a part of its own build:
#   cmake -S test/package -B build -DCMAKE_PREFIX_PATH=<where it is installed>
#   cmake -S test/package -B build -DSTREAMS4CPP_SOURCE_DIR=<this repository>
cmake_minimum_required(VERSION 3.25)
project(streams4cpp_package_test CXX)

set(STREAMS4CPP_SOURCE_DIR "" CACHE PATH "Sources of streams4cpp, empty to use the installed library")
if (STREAMS4CPP_SOURCE_DIR)
    include(FetchContent)
    FetchContent_Declare(streams4cpp SOURCE_DIR ${STREAMS4CPP_SOURCE_DIR})
    FetchContent_MakeAvailable(streams4cpp)
else ()
    find_package(streams4cpp 0.2 REQUIRED)
endif ()

enable_testing()

# every header has to compile on its own
if (STREAMS4CPP_SOURCE_DIR)
    set(HEADER_DIR ${STREAMS4CPP_SOURCE_DIR})
else ()
    get_target_property(HEADER_DIR streams4cpp::streams4cpp INTERFACE_INCLUDE_DIRECTORIES)
endif ()
file(GLOB_RECURSE HEADERS RELATIVE ${HEADER_DIR} ${HEADER_DIR}/aalbatross/*.h)
if (NOT HEADERS)
    message(FATAL_ERROR "No headers found in ${HEADER_DIR}")
endif ()
set(ALL_HEADERS "")
foreach (HEADER ${HEADERS})
    string(MAKE_C_IDENTIFIER ${HEADER} NAME)
    file(CONFIGURE OUTPUT ${NAME}.cpp CONTENT "#include \"${HEADER}\"\n")
    list(APPEND HEADER_FILES ${CMAKE_CURRENT_BINARY_DIR}/${NAME}.cpp)
    string(APPEND ALL_HEADERS "#include \"${HEADER}\"\n")
endforeach ()

# and together with all others, in more than one file
file(CONFIGURE OUTPUT all_headers.h CONTENT "${ALL_HEADERS}")
add_executable(package_test main.cpp other.cpp ${HEADER_FILES})
target_include_directories(package_test PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(package_test PRIVATE streams4cpp::streams4cpp)
add_test(NAME package_test COMMAND package_test)
