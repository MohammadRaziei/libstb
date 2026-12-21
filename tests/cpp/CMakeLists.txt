file(GLOB LIBSTB_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp)

# The core sources are compiled into the test executable (like ctoon's tests do with ctoon.c)
# instead of linking libstb::libstb: the --coverage flags below then reach their object files,
# and the shipped library target stays untouched. libstb_apply_core_build_settings() gives
# them the same flags stb_core is built with.
add_executable(test_stb_cpp
    ${LIBSTB_CORE_SOURCES}
    ${LIBSTB_TEST_SOURCES}
    ${LIBSTB_TEST_SOURCE_DIR}/utest/utest_main.cxx
)
libstb_apply_core_build_settings(test_stb_cpp)
# Tests use the public API only: the vendored stb headers are on the include path just because
# the core sources are compiled in here, and no test includes them.
target_include_directories(test_stb_cpp PRIVATE ${PROJECT_SOURCE_DIR}/include ${LIBSTB_TEST_SOURCE_DIR})
# One exception to "public API only": test_gsub.cpp tests the GSUB engine itself with hand-made
# tables, so it includes the internal headers under src/ ("font/shaper/gsub.hpp"); the include
# path to src/ comes from libstb_apply_core_build_settings.
# The tests write Persian and Arabic text as "\u0633" in narrow string literals and expect UTF-8 bytes.
# MSVC would convert them to the ANSI code page (1252: every such letter becomes '?'); /utf-8 makes it
# keep UTF-8 (warning C4566 is this problem).
target_compile_options(test_stb_cpp PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
# Synthetic font with solid-rectangle glyphs (tests/data/make_test_font.py).
# The sample pictures and fonts of data/ (test_sample_data.cpp).
target_compile_definitions(test_stb_cpp PRIVATE
    LIBSTB_TEST_DATA_DIR="${LIBSTB_TEST_SOURCE_DIR}/data"
    LIBSTB_DATA_DIR="${PROJECT_SOURCE_DIR}/data")
find_package(Threads REQUIRED)
target_link_libraries(test_stb_cpp PRIVATE Threads::Threads)

# The OpenCV bridge (ADR-0007) is tested only where OpenCV is found.
find_package(OpenCV QUIET COMPONENTS core)
if(OpenCV_FOUND)
    target_include_directories(test_stb_cpp SYSTEM PRIVATE ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(test_stb_cpp PRIVATE ${OpenCV_LIBS})
else()
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/test_interop_opencv.cpp
        PROPERTIES HEADER_FILE_ONLY ON)
endif()

# The Eigen bridge (ADR-0007), likewise.
find_package(Eigen3 QUIET NO_MODULE)
if(Eigen3_FOUND)
    target_link_libraries(test_stb_cpp PRIVATE Eigen3::Eigen)
else()
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/test_interop_eigen.cpp
        PROPERTIES HEADER_FILE_ONLY ON)
endif()

add_test(NAME test_stb_cpp COMMAND $<TARGET_FILE:test_stb_cpp>)

add_custom_target(stb_test_cpp
    COMMAND ${CMAKE_COMMAND} -E echo "-- Running c++ tests..."
    COMMAND $<TARGET_FILE:test_stb_cpp>
    WORKING_DIRECTORY ${LIBSTB_TEST_BINARY_DIR}
)
add_dependencies(stb_test_cpp test_stb_cpp)
add_dependencies(stb_test stb_test_cpp)

# ── Benchmark of the premultiply conversions ─────────────────────────────────
# Not a test: bench_premultiply.cpp does not match the test_*.cpp glob, and the target is left out
# of "all". It links the shipped library (stb_core), so it measures what users get:
#   cmake --build <build dir> --target stb_bench_premultiply
add_executable(bench_stb_premultiply EXCLUDE_FROM_ALL ${CMAKE_CURRENT_SOURCE_DIR}/bench_premultiply.cpp)
target_link_libraries(bench_stb_premultiply PRIVATE stb_core)
add_custom_target(stb_bench_premultiply
    COMMAND $<TARGET_FILE:bench_stb_premultiply>
    DEPENDS bench_stb_premultiply
    USES_TERMINAL
)

# ── Benchmark of composite_row ───────────────────────────────────────────────
add_executable(bench_stb_composite_row EXCLUDE_FROM_ALL ${CMAKE_CURRENT_SOURCE_DIR}/bench_composite_row.cpp)
target_link_libraries(bench_stb_composite_row PRIVATE stb_core)
add_custom_target(stb_bench_composite_row
    COMMAND $<TARGET_FILE:bench_stb_composite_row>
    DEPENDS bench_stb_composite_row
    USES_TERMINAL
)

# ── Coverage (lcov + genhtml) ─────────────────────────────────────────────────
# The test executable above is also the coverage one: with lcov and genhtml available it is
# built with coverage instrumentation (-O0 so lines map 1:1), and stb_coverage_cpp runs it.
if(LCOV_EXECUTABLE AND GENHTML_EXECUTABLE)
    # -fprofile-update=atomic: several tests run threads (concurrent_*), and with the default
    # non-atomic counters two threads can race on one counter; geninfo then fails with
    # "Unexpected negative count".
    target_compile_options(test_stb_cpp PRIVATE -O0 -g --coverage -fprofile-update=atomic)
    target_link_options(test_stb_cpp PRIVATE --coverage)
    # LTO (from apply_optimization_flags) would blur the line counters
    set_target_properties(test_stb_cpp PROPERTIES
        INTERPROCEDURAL_OPTIMIZATION_RELEASE FALSE
        INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO FALSE)

    add_custom_target(stb_coverage_cpp
        COMMAND ${CMAKE_COMMAND} -E remove_directory ${LIBSTB_COVERAGE_CPP_BINARY_DIR}/html
        COMMAND ${CMAKE_COMMAND} -E make_directory ${LIBSTB_COVERAGE_CPP_BINARY_DIR}/html

        COMMAND ${CMAKE_COMMAND} -E echo "-- Running c++ tests with coverage..."
        COMMAND ${LCOV_EXECUTABLE} --zerocounters --directory ${CMAKE_CURRENT_BINARY_DIR}
        COMMAND $<TARGET_FILE:test_stb_cpp>

        COMMAND ${CMAKE_COMMAND} -E echo "-- Capturing coverage..."
        COMMAND ${LCOV_EXECUTABLE}
                --capture
                --base-directory ${PROJECT_SOURCE_DIR}
                --directory ${CMAKE_CURRENT_BINARY_DIR}
                --exclude "*/tests/*"
                --no-external
                --rc function_coverage=1
                --output-file ${LIBSTB_COVERAGE_CPP_BINARY_DIR}/coverage_temp.lcov
        COMMAND ${CMAKE_COMMAND} -E echo "Filtering libstb source files..."
        COMMAND ${LCOV_EXECUTABLE}
                --extract
                ${LIBSTB_COVERAGE_CPP_BINARY_DIR}/coverage_temp.lcov
                "*/src/util/*" "*/src/image/*" "*/src/codec/*" "*/src/zlib/*" "*/src/font/*" "*/src/draw/*" "*/include/stb/*"
                --output-file ${LIBSTB_COVERAGE_CPP_BINARY_DIR}/coverage.lcov
        COMMAND ${CMAKE_COMMAND} -E remove ${LIBSTB_COVERAGE_CPP_BINARY_DIR}/coverage_temp.lcov

        COMMAND ${CMAKE_COMMAND} -E echo "-- Generating HTML report..."
        COMMAND ${GENHTML_EXECUTABLE} --quiet
                ${LIBSTB_COVERAGE_CPP_BINARY_DIR}/coverage.lcov
                --output-directory ${LIBSTB_COVERAGE_CPP_BINARY_DIR}/html
                --prefix ${PROJECT_SOURCE_DIR}
                --title "libstb C++ Coverage"
                --css-file ${LIBSTB_TEST_SOURCE_DIR}/genhtml.css
                --dark-mode
        COMMAND ${CMAKE_COMMAND} -E echo "-- HTML entry point created here: ${LIBSTB_COVERAGE_CPP_BINARY_DIR}/html/index.html"

        COMMAND ${CMAKE_COMMAND} -E echo "-- Fixing paths to relative..."
        COMMAND ${CMAKE_COMMAND}
                -DCOV_FILE=${LIBSTB_COVERAGE_CPP_BINARY_DIR}/coverage.lcov
                -DSOURCE_PATH=${PROJECT_SOURCE_DIR}/
                -P ${PROJECT_SOURCE_DIR}/cmake/FixLCovPaths.cmake
        COMMAND ${CMAKE_COMMAND} -E echo "-- Coverage summary:"
        # --summary rather than --list: with lcov 2.0 the per-file table of --list shows wrong rates
        COMMAND ${LCOV_EXECUTABLE} --summary ${LIBSTB_COVERAGE_CPP_BINARY_DIR}/coverage.lcov

        WORKING_DIRECTORY ${LIBSTB_TEST_BINARY_DIR}
        USES_TERMINAL
    )
    add_dependencies(stb_coverage_cpp test_stb_cpp)
    add_dependencies(stb_coverage stb_coverage_cpp)

    file(MAKE_DIRECTORY ${LIBSTB_COVERAGE_CPP_BINARY_DIR})

    add_custom_command(TARGET stb_coverage_cpp POST_BUILD
        COMMAND ${CMAKE_COMMAND}
                -DIFRAME_SRC="html/index.html"
                -DSECTION_TITLE="C++%20Core"
                -DLOGO_SVG="${PROJECT_SOURCE_DIR}/docs/images/libstb-sq.svg"
                -DPROJECT_NAME="${PROJECT_NAME}"
                -DOUTPUT_DIR="${LIBSTB_COVERAGE_CPP_BINARY_DIR}"
                -P "${PROJECT_SOURCE_DIR}/cmake/GenerateIframe.cmake"
        COMMENT "Generating iframe wrapper for C++ coverage report"
        WORKING_DIRECTORY ${LIBSTB_TEST_SOURCE_DIR}
    )
else()
    message(WARNING "LCOV or GENHTML executables not found: C++ coverage targets will be skipped "
                    "(e.g. 'sudo apt install lcov' on Linux).")
endif()
