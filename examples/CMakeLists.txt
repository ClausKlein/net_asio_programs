cmake_minimum_required(VERSION 3.30...4.5)

project(Base64-examples VERSION 0.1.1 LANGUAGES CXX)

find_package(Threads)

if(NOT TARGET Poco::Foundation)
    find_package(Poco 1.15.4 EXACT COMPONENTS Foundation REQUIRED)
endif()

if(NOT TARGET Boost::headers)
    find_package(Boost)
endif()

if(NOT TARGET fmt::fmt-header-only)
    find_package(fmt 12.2.2 EXACT REQUIRED HINTS $ENV{HOME}/.local)
endif()

enable_testing()

add_executable(base64decode base64decode.cpp)
target_link_libraries(base64decode PUBLIC Poco::Foundation)

add_executable(base64encode base64encode.cpp)
target_link_libraries(base64encode PUBLIC Poco::Foundation)

if(UNIX)
    add_test(
        NAME base64-test
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/test.sh
        WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
    )
endif()

do_test(base64decode --help input)
do_test(base64encode --help input)

if(ENABLE_TEST_COVERAGE)
    return()
endif()

if(APPLE)
    add_executable(blocking_tcp_echo_client blocking_tcp_echo_client.cpp)
    target_link_libraries(blocking_tcp_echo_client PRIVATE rrcp::helper)
    do_test(blocking_tcp_echo_client --help Usage)

    add_executable(rrcp_client rrcp_client.cpp)
    target_link_libraries(rrcp_client PRIVATE rrcp::helper)
    do_test(rrcp_client --help Usage)

    add_executable(async_tcp_client_v20 async_tcp_client_v20.cpp)
    target_link_libraries(
        async_tcp_client_v20
        PUBLIC Boost::headers fmt::fmt-header-only
    )
    do_test(async_tcp_client_v20 --help Usage)

    add_executable(async_tcp_client async_tcp_client.cpp)
    target_link_libraries(
        async_tcp_client
        PUBLIC Boost::headers fmt::fmt-header-only
    )
    do_test(async_tcp_client --help Usage)

    add_executable(blocking_tcp_echo_server blocking_tcp_echo_server.cpp)
    target_link_libraries(
        blocking_tcp_echo_server
        PUBLIC Threads::Threads Boost::headers
    )
    # TODO(CK): do_test(blocking_tcp_echo_server port Usage)
endif()

if(TARGET fmt::fmt-module AND TARGET Boost::headers)
    add_executable(timer timer.cpp)
    target_link_libraries(
        timer
        PUBLIC Threads::Threads Boost::headers fmt::fmt-module
    )
    add_test(NAME timer COMMAND timer)
endif()
