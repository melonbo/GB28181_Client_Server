cmake_minimum_required(VERSION 3.10)
project(GB28181 CXX C)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 默认 Debug/Release 由使用者通过 -DCMAKE_BUILD_TYPE 指定
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# 允许运行期从仓库内的 eXosip2/osip2 共享库目录加载 .so
# 注意：预编译库实际位于 GB28181Client/GB28181Client/ 目录下
set(GB_LIB_DIR ${CMAKE_SOURCE_DIR}/GB28181Client/GB28181Client)
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

set(SOURCES
    src/main.cpp
    src/util.cpp

    GB28181Server/src/GB28181Server/GB28181Server.cpp
    GB28181Server/src/AppConfig.cpp
    GB28181Server/src/MD5/MD5.cpp
    GB28181Server/src/MD5/HTTPDigest.cpp
    GB28181Server/src/Mutex/Mutex.cpp
    GB28181Server/src/Mutex/Cond.cpp
    GB28181Server/src/Device/CameraDevice.cpp
    GB28181Server/src/Device/VideoChannel.cpp
    GB28181Server/src/EventHandle/AppEventHandle.cpp

    GB28181Client/src/pugixml.cpp
)

add_executable(GB28181 ${SOURCES})

target_include_directories(GB28181 PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/GB28181Server/src
    ${CMAKE_SOURCE_DIR}/GB28181Client/src
    ${CMAKE_SOURCE_DIR}/GB28181Client/include
)

# eXosip2 / osip2 / osipparser2 使用仓库自带的 Linux 共享库。
# 注意：这里直接链接带完整版本号的真实 .so 文件，而不用 -leXosip2 这种
# 形式 —— 共享目录(hgfs)丢失了软链接，libosip2.so / libosip2.so.12 变成了
# 内容为文件名的 18 字节文本，用 -l 方式会让 ld 报 "file format not
# recognized / syntax error"。
set(EXOSIP_LIB ${GB_LIB_DIR}/libeXosip2.so.12.0.0)
set(OSIP_LIB   ${GB_LIB_DIR}/libosip2.so.12.0.0)
set(PARSER_LIB ${GB_LIB_DIR}/libosipparser2.so.12.0.0)

foreach(_lib ${EXOSIP_LIB} ${OSIP_LIB} ${PARSER_LIB})
    if(NOT EXISTS ${_lib})
        message(FATAL_ERROR "找不到预编译库：${_lib}")
    endif()
endforeach()

target_link_libraries(GB28181 PRIVATE
    ${EXOSIP_LIB}
    ${PARSER_LIB}
    ${OSIP_LIB}
    pthread
)

# 将 GB28181Client 加入 RPATH，便于直接运行构建产物
set_target_properties(GB28181 PROPERTIES
    BUILD_RPATH "${GB_LIB_DIR}"
)
