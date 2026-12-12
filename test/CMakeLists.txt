# Copyright © 2017 Vincent Lachenal
# This work is free. You can redistribute it and/or modify it under the
# terms of the Do What The Fuck You Want To Public License, Version 2,
# as published by Sam Hocevar. See the COPYING file for more details.
add_executable(wsbench-client-test testClient.cpp)
target_link_libraries(wsbench-client-test PRIVATE wsbench-client anch::rest-server anch::ut)
configure_file(data_set_test.json ${CMAKE_CURRENT_BINARY_DIR}/data_set_test.json COPYONLY)
configure_file(${PROJECT_SOURCE_DIR}/conf/wsbench-client.ini ${CMAKE_CURRENT_BINARY_DIR}/wsbench-client.ini COPYONLY)

# Each protocol test suite is run against a mock server (anch::rest::Api) through an in-memory transport
foreach(test dataset settings rest protobuf thrift http-errors transport-errors)
  add_test(NAME wsbench-client-${test} COMMAND wsbench-client-test -t ${test} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endforeach()
