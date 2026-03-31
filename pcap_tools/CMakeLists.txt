cmake_minimum_required(VERSION 3.5)
project(pcap_tools)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)
set(CMAKE_CXX_FLAGS "-fPIC")

link_directories(/usr/local/mdc_sdk_llvm/dp_gea/mdc_cross_compiler/sysroot/usr/local/lib)

link_directories(${CMAKE_SOURCE_DIR}/libs)

include_directories(
        ${CMAKE_SOURCE_DIR}/pcapplusplus/Common++/header
        ${CMAKE_SOURCE_DIR}/pcapplusplus/Packet++/header
        ${CMAKE_SOURCE_DIR}/pcapplusplus/Pcap++/header
        ${CMAKE_SOURCE_DIR}/pcapplusplus/3rdParty/EndianPortable/include
        ${CMAKE_SOURCE_DIR}/pcapplusplus/3rdParty/hash-library
        ${CMAKE_SOURCE_DIR}/pcapplusplus/3rdParty/LightPcapNg/LightPcapNg/include
)

#add_executable(eq-ip_defrag_util ip_defrag_util/ip_defrag_util.cpp)
#target_link_libraries(eq-ip_defrag_util pthread pcapplusplus)

add_executable(eq-udpreplay udp_replay/udp_replay.cpp)
target_link_libraries(eq-udpreplay pthread pcapplusplus)

#add_executable(eq-debug_diag debug_diag/debug_diag.cpp)
#target_link_libraries(eq-debug_diag pthread pcapplusplus)

#add_executable(eq-live_traffic live_traffic/main.cpp)
#target_link_libraries(eq-live_traffic pthread pcapplusplus)

#IF(PF_RING_TRAFFIC)
#    add_executable(eq-pf_ring pf_ring_filter_traffic/main.cpp)
#    target_link_libraries(eq-pf_ring pthread pcapplusplus libpfring.a dl)
#ENDIF(PF_RING_TRAFFIC)

add_executable(mytest mytest/mytest.cpp)
target_link_libraries(mytest pthread pcap)


