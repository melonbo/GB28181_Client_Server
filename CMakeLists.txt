cmake_minimum_required(VERSION 3.10)
project(GB28181 CXX C)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(GB_LIB_DIR ${CMAKE_SOURCE_DIR}/third_party/lib)
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

set(SOURCES
    src/main.cpp
    src/util.cpp
    src/AppConfig.cpp
    src/SipMessageProcessor.cpp
    src/Device/CameraDevice.cpp
    src/Device/VideoChannel.cpp
    src/EventHandle/AppEventHandle.cpp
    src/MD5/MD5.cpp
    src/MD5/HTTPDigest.cpp
    src/Mutex/Mutex.cpp
    src/Mutex/Cond.cpp

    third_party/pugixml/pugixml.cpp
)

add_executable(GB28181 ${SOURCES})

target_include_directories(GB28181 PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/third_party/include
    ${CMAKE_SOURCE_DIR}/third_party/pugixml
)

set(EXOSIP_LIB ${GB_LIB_DIR}/libeXosip2.so.12.0.0)
set(OSIP_LIB   ${GB_LIB_DIR}/libosip2.so.12.0.0)
set(PARSER_LIB ${GB_LIB_DIR}/libosipparser2.so.12.0.0)

foreach(_lib ${EXOSIP_LIB} ${OSIP_LIB} ${PARSER_LIB})
    if(NOT EXISTS ${_lib})
        message(FATAL_ERROR "找不到预编译库：${_lib}")
    endif()
endforeach()

# libosip2 的符号只被 libeXosip2 间接调用，本程序没有直接引用。
# GCC 默认的 --as-needed 会因此把它从 DT_NEEDED 中剔除，使其退化为间接依赖；
# 而 BUILD_RPATH 生成的是 DT_RUNPATH，RUNPATH 对间接依赖无效，
# 运行期就会报 libosip2.so.12 => not found。
# 故双管齐下：强制保留为直接依赖 + 改用可传递的 DT_RPATH。
target_link_libraries(GB28181 PRIVATE
    -Wl,--no-as-needed
    ${EXOSIP_LIB}
    ${PARSER_LIB}
    ${OSIP_LIB}
    pthread
)

set_target_properties(GB28181 PROPERTIES
    BUILD_RPATH "${GB_LIB_DIR}"
    LINK_FLAGS "-Wl,--disable-new-dtags"
)
