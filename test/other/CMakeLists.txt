cmake_minimum_required(VERSION 3.10)

project(systemc_communication_examples LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

function(add_systemc_example target source)
    add_executable(${target} "${CMAKE_CURRENT_LIST_DIR}/${source}")
    target_include_directories(${target} PRIVATE
        "${REPO_ROOT}/include"
        "${REPO_ROOT}/include/systemc"
    )
    target_link_libraries(${target} PRIVATE
        debug "${REPO_ROOT}/libs/systemc/libsystemc_debug.a"
        optimized "${REPO_ROOT}/libs/systemc/libsystemc.a"
        pthread
    )
endfunction()

add_systemc_example(tlm_test tlm_test.cpp)
add_systemc_example(sc_fifo_test sc_fifo_test.cpp)
