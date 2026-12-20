# Copyright © 2017 Vincent Lachenal
# This work is free. You can redistribute it and/or modify it under the
# terms of the Do What The Fuck You Want To Public License, Version 2,
# as published by Sam Hocevar. See the COPYING file for more details.
cmake_minimum_required(VERSION 3.25)
project(webservices-bench-client-cpp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(WSBENCH_CLIENT_BUILD_TESTS "Build unit tests" ON)

include(GNUInstallDirs)

# Dependencies +
# AnCH framework (cmake --install of anch-framework, CMAKE_PREFIX_PATH=<prefix> when not installed in a system directory)
find_package(Anch 0.4 REQUIRED)
foreach(target anch::rest-client anch::rest-curl anch::rest-thrift anch::codec-json anch::codec-protobuf anch::cli anch::conf anch::log)
  if(NOT TARGET ${target})
    message(FATAL_ERROR "${target} is missing: AnCH framework has to be built with REST client (curl, Thrift, Protocol Buffers) support")
  endif()
endforeach()
find_package(Protobuf CONFIG REQUIRED)
find_package(Thrift CONFIG REQUIRED)
find_package(Boost CONFIG REQUIRED)
find_program(THRIFT_COMPILER thrift REQUIRED)
# Dependencies -

# Generated sources +
set(GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${GEN_DIR})

# Thrift: thrift/customer.thrift (services processors are used by unit tests mock server) ; templates option: clients
# instantiated on the concrete protocol of anch-rest-thrift call it without virtual call per value
set(THRIFT_SOURCES ${GEN_DIR}/customer_types.cpp ${GEN_DIR}/CustomerService.cpp ${GEN_DIR}/StatsService.cpp)
add_custom_command(
  OUTPUT ${THRIFT_SOURCES}
  BYPRODUCTS ${GEN_DIR}/customer_types.h ${GEN_DIR}/CustomerService.h ${GEN_DIR}/StatsService.h
    ${GEN_DIR}/customer_types.tcc ${GEN_DIR}/CustomerService.tcc ${GEN_DIR}/StatsService.tcc
  COMMAND ${THRIFT_COMPILER} --gen cpp:no_skeleton,templates -out ${GEN_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/thrift/customer.thrift
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/thrift/customer.thrift
  COMMENT "Generate Thrift sources")

# Generated code is compiled without the project warnings
add_library(wsbench-client-api STATIC ${THRIFT_SOURCES} protobuf/customer.proto)
target_include_directories(wsbench-client-api SYSTEM PUBLIC ${GEN_DIR})
target_link_libraries(wsbench-client-api PUBLIC thrift::thrift Boost::headers protobuf::libprotobuf)
protobuf_generate(TARGET wsbench-client-api LANGUAGE cpp
  IMPORT_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/protobuf PROTOC_OUT_DIR ${GEN_DIR})
# Generated sources -

# Client library +
add_library(wsbench-client STATIC
  src/wsbench/client/dataset.cpp
  src/wsbench/client/protobufClient.cpp
  src/wsbench/client/restClient.cpp
  src/wsbench/client/settings.cpp
  src/wsbench/client/testSuite.cpp
  src/wsbench/client/thriftClient.cpp)
target_include_directories(wsbench-client PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/inc)
target_link_libraries(wsbench-client PUBLIC
  wsbench-client-api
  anch::rest-client anch::rest-curl anch::rest-thrift anch::codec-json anch::codec-protobuf anch::codec-thrift
  anch::conf anch::log anch::date anch::utils)
target_compile_options(wsbench-client PUBLIC -Wall -Wextra -Werror -Wconversion -Wsign-conversion -Wshadow -Wnon-virtual-dtor -pedantic)
# Client library -

# Executable +
add_executable(wsbench-client-cpp src/main.cpp)
target_link_libraries(wsbench-client-cpp PRIVATE wsbench-client anch::cli)
set_target_properties(wsbench-client-cpp PROPERTIES INSTALL_RPATH_USE_LINK_PATH ON)

configure_file(conf/wsbench-client.ini ${CMAKE_CURRENT_BINARY_DIR}/wsbench-client.ini COPYONLY)
configure_file(data/data_set.json ${CMAKE_CURRENT_BINARY_DIR}/data_set.json COPYONLY)
configure_file(launch.sh ${CMAKE_CURRENT_BINARY_DIR}/launch.sh COPYONLY)

install(TARGETS wsbench-client-cpp RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES conf/wsbench-client.ini DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/wsbench-client)
install(FILES data/data_set.json DESTINATION ${CMAKE_INSTALL_DATADIR}/wsbench-client)
install(PROGRAMS launch.sh DESTINATION ${CMAKE_INSTALL_BINDIR} RENAME wsbench-client-launch.sh)
# Executable -

# Tests +
if(WSBENCH_CLIENT_BUILD_TESTS)
  if(NOT TARGET anch::ut OR NOT TARGET anch::rest-server)
    message(FATAL_ERROR "anch::ut and anch::rest-server are needed by unit tests (WSBENCH_CLIENT_BUILD_TESTS=OFF to skip them)")
  endif()
  enable_testing()
  add_subdirectory(test)
endif()
# Tests -
