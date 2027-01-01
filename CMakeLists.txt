cmake_minimum_required(VERSION 3.25)
project(streams4cpp VERSION 0.2.6 LANGUAGES CXX)

include(CMakePackageConfigHelpers)
include(GNUInstallDirs)

# only the library is needed when it is part of another project
option(STREAMS4CPP_BUILD_TESTS "Build the tests, needs conan" ${PROJECT_IS_TOP_LEVEL})
option(STREAMS4CPP_BUILD_BENCHMARKS "Build the benchmarks, needs conan" ${PROJECT_IS_TOP_LEVEL})
option(BUILD_DOC "Build documentation" ${PROJECT_IS_TOP_LEVEL})

add_library(${PROJECT_NAME} INTERFACE
        aalbatross/utils/iterators/generators.h
        aalbatross/utils/iterators/iterator.h
        aalbatross/utils/iterators/listiterator.h
        aalbatross/utils/iterators/listiterator_view.h
        aalbatross/utils/streams/stream.h
        aalbatross/utils/utils.h
        aalbatross/utils/collection/streamablevector.h
        aalbatross/utils/collection/streamablecollection.h
        aalbatross/utils/collection/streamableset.h
        aalbatross/utils/collection/streamablemap.h
        aalbatross/utils/collection/streamablelist.h
        aalbatross/utils/collection/streamabledeque.h
        aalbatross/utils/collection/streamableunorderedset.h
        aalbatross/utils/collection/streamableunorderedmap.h
        aalbatross/utils/streams/collectors.h
        aalbatross/utils/streams/collector.h
        aalbatross/utils/streams/grouptable.h
        aalbatross/utils/streams/parallelsort.h
        aalbatross/utils/streams/processor.h
        aalbatross/utils/streams/sortedvalues.h
        aalbatross/utils/streams/threadpool.h
        aalbatross/utils/streams/ub_stream.h )

target_compile_features(${PROJECT_NAME} INTERFACE cxx_std_17)
target_include_directories(${PROJECT_NAME} INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
add_library(streams4cpp::streams4cpp ALIAS ${PROJECT_NAME})

# parallel streams
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
target_link_libraries(${PROJECT_NAME} INTERFACE Threads::Threads)

# find_package(streams4cpp) for the installed library
set(PACKAGE_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/streams4cpp)
configure_package_config_file(cmake/streams4cppConfig.cmake.in ${PROJECT_BINARY_DIR}/package/streams4cppConfig.cmake
        INSTALL_DESTINATION ${PACKAGE_DIR})
write_basic_package_version_file(${PROJECT_BINARY_DIR}/package/streams4cppConfigVersion.cmake
        COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
install(DIRECTORY aalbatross DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(TARGETS ${PROJECT_NAME} EXPORT streams4cppTargets)
install(EXPORT streams4cppTargets NAMESPACE streams4cpp:: DESTINATION ${PACKAGE_DIR})
install(FILES ${PROJECT_BINARY_DIR}/package/streams4cppConfig.cmake
        ${PROJECT_BINARY_DIR}/package/streams4cppConfigVersion.cmake DESTINATION ${PACKAGE_DIR})

if (BUILD_DOC)
    # check if Doxygen is installed
    find_package(Doxygen)
    if (DOXYGEN_FOUND)
        # set input file
        set(DOXYGEN_IN ${CMAKE_SOURCE_DIR}/doc/config/Doxyfile)
        message("Doxygen build started")

        # note the option ALL which allows to build the docs together with the application
        add_custom_target(doc_doxygen ALL
                COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYGEN_IN}
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                COMMENT "Generating API documentation with Doxygen"
                VERBATIM)
    else (DOXYGEN_FOUND)
        message("Doxygen need to be installed to generate the doxygen documentation")
    endif (DOXYGEN_FOUND)
endif ()

if (STREAMS4CPP_BUILD_TESTS OR STREAMS4CPP_BUILD_BENCHMARKS)
    set(CMAKE_CXX_STANDARD 17)

    if(NOT EXISTS "${CMAKE_BINARY_DIR}/conan.cmake")
      message(STATUS "Downloading conan.cmake from https://github.com/conan-io/cmake-conan")
      file(DOWNLOAD "https://raw.githubusercontent.com/conan-io/cmake-conan/0.18.1/conan.cmake"
                    "${CMAKE_BINARY_DIR}/conan.cmake"
                    TLS_VERIFY ON)
    endif()

    include(${CMAKE_BINARY_DIR}/conan.cmake)
    conan_cmake_autodetect(settings)

    conan_cmake_install(PATH_OR_REFERENCE ${CMAKE_CURRENT_SOURCE_DIR}
                        BUILD missing
                        OUTPUT_FOLDER ${CMAKE_BINARY_DIR}
                        REMOTE conancenter
                        SETTINGS ${settings})

    # conan writes the package files used by find_package to its output folder
    list(PREPEND CMAKE_PREFIX_PATH ${CMAKE_BINARY_DIR})

    file(GLOB_RECURSE ALL_SOURCE_FILES ${PROJECT_SOURCE_DIR}/aalbatross/utils/*.h)
    file(GLOB ALL_TEST_FILES ${PROJECT_SOURCE_DIR}/test/*.cpp)
    set(ALL_SOURCES ${ALL_SOURCE_FILES} ${ALL_TEST_FILES})


    find_program(
            CLANG_FORMAT_EXE
            NAMES clang-format
    )
    if (CLANG_FORMAT_EXE)
        message(STATUS "clang-format found: ${CLANG_FORMAT_EXE}")
        add_custom_target(
            clangformat ALL
            COMMAND clang-format
            --style=file
            --Werror
            --dry-run
            --verbose
            ${ALL_SOURCES}
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            COMMENT "Running CLang Format"
        )
    else ()
        message(STATUS "clang-format not found.")
    endif ()

    find_program(
            CLANG_TIDY_EXE
            NAMES clang-tidy
    )
    if (CLANG_TIDY_EXE)
        message(STATUS "clang-tidy found: ${CLANG_TIDY_EXE}")
        set(DO_CLANG_TIDY
                "${CLANG_TIDY_EXE}"
                )
        set(CMAKE_CXX_CLANG_TIDY "${DO_CLANG_TIDY}")
    else ()
        message(STATUS "clang-tidy not found.")
    endif ()
endif ()

if (STREAMS4CPP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif ()
if (STREAMS4CPP_BUILD_BENCHMARKS)
    # Configure with -DCMAKE_BUILD_TYPE=Release, which optimizes with -O3 for GCC and Clang. All published results were measured
    # that way. Without a build type the compiler does not optimize at all, and the results say nothing about real programs.
    add_subdirectory(benchmark)
endif ()
