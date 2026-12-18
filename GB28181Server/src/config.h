#ifndef GB_CONFIG_H
#define GB_CONFIG_H

#include <string>
#include <iostream>

// 独立的配置结构体，替代原先对 GB28181Client/src/common.h 的依赖。
// 数值在 main.cpp 的 configParamaters() 中硬编码填充。
struct config
{
    int server_port;
    int local_port;
    int camera_count;
    int register_protcal;

    std::string server_sip;   // 上级域 SIP ID（本级向其注册）
    std::string server_ip;    // 上级域 IP

    std::string password;     // 注册鉴权密码
    std::string sip_realm;    // 本级域 realm

    std::string local_sip;    // 本级（子平台）SIP ID
    std::string local_ip_in;  // 内网 IP（面向下游摄像机）
    std::string local_ip_out; // 外网 IP（写在 SDP/Via 中）

    std::string camera_ip[32];
    std::string camera_sip[32];
};

typedef config Config;

extern Config conf;

// RTP 收流起始端口（原定义在 GB28181Client/src/device.cpp，
// 该文件已移出构建，这里保留声明供 SendInvitePlay 组包使用）
extern int MEDIASERVER_RTP_PORT;

#endif // GB_CONFIG_H
