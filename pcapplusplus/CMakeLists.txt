cmake_minimum_required(VERSION 3.5)
project(pcapplusplus)

set(LIBRARY_OUTPUT_PATH ${CMAKE_SOURCE_DIR}/libs)

link_directories(${SYSROOT}/usr/local/lib)

include_directories(
        Pcap++/header
        Common++/header
        Packet++/header
        3rdParty/EndianPortable/include
        3rdParty/hash-library
        3rdParty/LightPcapNg/LightPcapNg/include
)
    
file(GLOB source_files
        "Common++/src/*.cpp"
        "Packet++/src/*.cpp"
        "Pcap++/src/*.cpp"
        "3rdParty/LightPcapNg/LightPcapNg/src/*.c"
        "3rdParty/hash-library/*.cpp"
    )

ADD_LIBRARY(${PROJECT_NAME} STATIC ${source_files})
TARGET_LINK_LIBRARIES(${PROJECT_NAME} INTERFACE pthread libpcap.a)

