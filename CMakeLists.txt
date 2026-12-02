cmake_minimum_required(VERSION 3.31...4.5)

project(RRCP-client VERSION 0.2.0.2 LANGUAGES CXX C)

# ---- add dependencies ----

find_package(Threads)

set(BOOST_INCLUDE_LIBRARIES algorithm asio beast signals2)

# see too: https://cmake.org/cmake/help/latest/module/FindBoost.html
set(Boost_DEBUG ON)
find_package(Boost CONFIG) # XXX COMPONENTS ${BOOST_INCLUDE_LIBRARIES} HINTS $ENV{HOME}/.local)
if(Boost_FOUND)
    set(BOOST_LIBRARIES Boost::headers)
else()
    include(cmake/CPM.cmake)

    set(BOOST_LIBRARIES ${BOOST_INCLUDE_LIBRARIES})
    list(TRANSFORM BOOST_LIBRARIES PREPEND Boost::)

    if(NOT TARGET Boost::headers)
        #
        # build only the requested Boost components
        #
        cpmaddpackage(
          NAME boost-cmake
          VERSION 1.92.0.3
          GIT_TAG v1.92.0-rc3
          GITHUB_REPOSITORY ClausKlein/boost-cmake
          EXCLUDE_FROM_ALL NO
          SYSTEM YES
        )
    endif()
endif()

include(FetchContent)

FetchContent_Declare(
    cxxopts
    GIT_REPOSITORY https://github.com/jarro2783/cxxopts
    GIT_TAG v3.3.1
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM
    FIND_PACKAGE_ARGS 3.3.1 HINTS $ENV{HOME}/.local
)

FetchContent_Declare(
    fmt
    GIT_TAG 12.2.1
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM
    FIND_PACKAGE_ARGS 12.2.1 NAMES fmt HINTS $ENV{HOME}/.local
)

FetchContent_Declare(
    poco
    GIT_TAG poco-1.15.4-release
    GIT_SHALLOW ON
    GIT_REPOSITORY https://github.com/pocoproject/poco.git
    EXCLUDE_FROM_ALL
    SYSTEM
)

FetchContent_MakeAvailable(fmt cxxopts)

# ---- default settings ----

if(DEFINED ENV{CI})
    message(STATUS "Running inside a CI environment")
else()
    message(STATUS "Running locally")

    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        if(APPLE)
            execute_process(
                OUTPUT_VARIABLE LLVM_PREFIX
                COMMAND brew --prefix llvm
                COMMAND_ECHO STDOUT
            )
            string(STRIP ${LLVM_PREFIX} LLVM_PREFIX)
        elseif(LINUX)
            set(LLVM_PREFIX $ENV{LLVM_ROOT})
        endif()

        add_compile_options(-fexperimental-library)
        add_link_options(-L${LLVM_PREFIX}/lib/c++ -lc++experimental)
    endif()
endif()

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- code coverage ----

option(BUILD_TESTING "Build ctest" ${PROJECT_IS_TOP_LEVEL})
option(BUILD_EXAMPLES "Compile examples too" OFF)
option(
    ENABLE_TEST_COVERAGE
    "Compile with test-coverage flags"
    ${PROJECT_IS_TOP_LEVEL}
)
if(UNIX AND ENABLE_TEST_COVERAGE AND CMAKE_BUILD_TYPE STREQUAL Debug)
    message(WARNING "ENABLE_TEST_COVERAGE is set!")
    add_compile_options(-O0 -g -fprofile-arcs -ftest-coverage)
    add_link_options(-fprofile-arcs -ftest-coverage)
    # FIXME: add_compile_definitions(TARGET_CODE_COVERAGE)
endif()

# ---- ctest ----

enable_testing()

function(do_test target arg result)
    if(BUILD_TESTING)
        add_test(NAME ${target}${arg} COMMAND ${target} ${arg})
        set_tests_properties(
            ${target}${arg}
            PROPERTIES PASS_REGULAR_EXPRESSION ${result}
        )
    endif()
endfunction()

# ---- echo server needed for tests ----

add_executable(async_tcp_echo_server examples/async_tcp_echo_server.cpp)
target_link_libraries(
    async_tcp_echo_server
    PUBLIC Threads::Threads ${BOOST_LIBRARIES}
)
do_test(async_tcp_echo_server "" port)

# ---- rrcp class sources and helpers as a library ----

set(CMAKE_VERIFY_INTERFACE_HEADER_SETS ${PROJECT_IS_TOP_LEVEL})

find_program(
    PYTHON_EXECUTABLE
    NAMES python3 python
    REQUIRED
    HINTS $ENV{VIRTUAL_ENV}/bin
)

add_library(rrcp.helper STATIC)
add_library(rrcp::helper ALIAS rrcp.helper)
target_sources(
    rrcp.helper
    PRIVATE rrcp_helper.cpp
    PUBLIC
        FILE_SET HEADERS #
            BASE_DIRS include
            FILES
                include/rrcp/async_rrcp_client.hpp
                include/rrcp/async_rrcp_client_threadsafe.hpp
                include/rrcp/rrcp_helper.hpp
                include/rrcp/rrcp_message.hpp
)
target_link_libraries(
    rrcp.helper
    PUBLIC Threads::Threads ${BOOST_LIBRARIES} fmt::fmt-header-only
)

include(infra/cmake/beman-install-library.cmake)
beman_install_library(rrcp.helper TARGETS rrcp.helper NAMESPACE rrcp DEPENDENCIES Threads Boost fmt)
include(cmake/AddUninstallTarget.cmake)

# ---- simple rrcp client class usage examples ----

add_executable(async_future_client examples/async_future_client.cpp)
target_link_libraries(async_future_client PRIVATE rrcp::helper)
do_test(async_future_client --help Usage)
add_test(
    NAME async_future_client-test
    COMMAND
        ${PYTHON_EXECUTABLE} #
        ${CMAKE_CURRENT_SOURCE_DIR}/run_test.py #
        --client $<TARGET_FILE:async_future_client> #
        --server $<TARGET_FILE:async_tcp_echo_server>
)
add_test(
    NAME async_future_client-test-no_server
    COMMAND
        ${PYTHON_EXECUTABLE} #
        ${CMAKE_CURRENT_SOURCE_DIR}/run_test.py #
        --client $<TARGET_FILE:async_future_client> #
        --timeout 9
)

add_executable(async_tcp_echo_client examples/async_tcp_echo_client.cpp)
target_link_libraries(async_tcp_echo_client PRIVATE rrcp::helper)
do_test(async_tcp_echo_client --help Usage)
add_test(
    NAME async_tcp_echo_client-test
    COMMAND
        ${PYTHON_EXECUTABLE} #
        ${CMAKE_CURRENT_SOURCE_DIR}/run_test.py #
        --client $<TARGET_FILE:async_tcp_echo_client> #
        --server $<TARGET_FILE:async_tcp_echo_server> #
        --input ${CMAKE_CURRENT_SOURCE_DIR}/rrcp.txt #
)
add_test(
    NAME async_tcp_echo_client-test-no_server
    COMMAND
        ${PYTHON_EXECUTABLE} #
        ${CMAKE_CURRENT_SOURCE_DIR}/run_test.py #
        --client $<TARGET_FILE:async_tcp_echo_client> #
        --timeout 9
)

if(BUILD_EXAMPLES AND NOT ENABLE_TEST_COVERAGE)
    add_executable(
        blocking_tcp_echo_client
        examples/blocking_tcp_echo_client.cpp
    )
    target_link_libraries(blocking_tcp_echo_client PRIVATE rrcp::helper)
    do_test(blocking_tcp_echo_client --help Usage)

    add_executable(rrcp_client examples/rrcp_client.cpp)
    target_link_libraries(rrcp_client PRIVATE rrcp::helper)
    do_test(rrcp_client --help Usage)

    add_executable(timer examples/timer.cpp)
    target_link_libraries(
        timer
        PUBLIC Threads::Threads ${BOOST_LIBRARIES} fmt::fmt-header-only
    )
    add_test(NAME timer COMMAND timer)
endif()

# ---- theadsafe rrcp client class usage examples main  ----

add_executable(rrcp_async_tcp_client_threadsafe rrcp_async_tcp_client.cpp)
target_link_libraries(
    rrcp_async_tcp_client_threadsafe
    PRIVATE rrcp::helper cxxopts::cxxopts
)
do_test(rrcp_async_tcp_client_threadsafe --help Usage)
add_test(
    NAME rrcp_async_tcp_client_threadsafe-test-no_server
    COMMAND
        ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/run_test.py #
        --client $<TARGET_FILE:rrcp_async_tcp_client_threadsafe> #
        --timeout 9
)
add_test(
    NAME rrcp_async_tcp_client_threadsafe-test
    COMMAND
        ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/run_test.py #
        --client $<TARGET_FILE:rrcp_async_tcp_client_threadsafe> #
        --server $<TARGET_FILE:async_tcp_echo_server> #
        --input ${CMAKE_CURRENT_SOURCE_DIR}/rrcp.txt #
)

add_executable(rrcp_async_tcp_client rrcp_async_tcp_client.cpp)
target_link_libraries(
    rrcp_async_tcp_client
    PRIVATE rrcp::helper cxxopts::cxxopts
)
target_compile_definitions(rrcp_async_tcp_client PRIVATE USE_SIMPLE_RRCP_CLIENT)
do_test(rrcp_async_tcp_client --help Usage)
add_test(
    NAME rrcp_async_tcp_client-test-no_server
    COMMAND
        ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/run_test.py #
        --client $<TARGET_FILE:rrcp_async_tcp_client> #
        --timeout 9
)
add_test(
    NAME rrcp_async_tcp_client-test
    COMMAND
        ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/run_test.py #
        --client $<TARGET_FILE:rrcp_async_tcp_client> #
        --server $<TARGET_FILE:async_tcp_echo_server> #
        --input ${CMAKE_CURRENT_SOURCE_DIR}/rrcp.txt #
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

if(APPLE AND BUILD_EXAMPLES)
    FetchContent_MakeAvailable(poco)
    add_subdirectory(examples)
endif()
