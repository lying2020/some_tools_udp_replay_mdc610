cmake_minimum_required(VERSION 3.5)
project(Pcap++ LANGUAGES CXX)

set(CMAKE_CXX_FLAGS "-std=c++14 -O0 -g3 -fmessage-length=0 -fPIC -fPIE -pie  -fstack-protector-all -Wtrampolines")

option(PF_RING_TRAFFIC "build with pf_ring filter traffic" OFF)
IF(PF_RING_TRAFFIC)
    message(STATUS "use pf_ring")
    add_definitions(-DUSE_PF_RING)
ENDIF(PF_RING_TRAFFIC)

link_directories(${MDC_SYSROOT}/lib/aarch64-linux-gnu)
link_directories(${MDC_SYSROOT}/usr/lib/aarch64-linux-gnu/lapack)
link_directories(${MDC_SYSROOT}/usr/lib/aarch64-linux-gnu/blas)

add_subdirectory(${CMAKE_SOURCE_DIR}/pcapplusplus)
add_subdirectory(${CMAKE_SOURCE_DIR}/pcap_tools)


