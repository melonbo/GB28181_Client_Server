// GB28181 精简版控制台入口
// 功能：(1) 接收下游摄像机 REGISTER；(2) 本级作为下级向上级域注册并保持在线。
// 已移除：Qt 界面、YAML/config.yml、DBManager、媒体（RTP/ffmpeg）链路。
// 配置全部硬编码于 configParamaters()。

#include "GB28181Server/GB28181Server.h"
#include "config.h"
#include "util.h"
#include "EventHandle/AppEventHandle.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <unistd.h>

// ===== 全局定义（GB28181Server 通过 extern 引用）=====
Config conf;

// RTP 收流起始端口（仅信令模式下供 SendInvitePlay 组包使用）
int MEDIASERVER_RTP_PORT = 10000;

char *table_client = "table_client";
char *table_server = "table_server";
char *table_record = "table_record";

t_ipc_info ipc_list[16];

// 下游摄像机 SIP ID / IP 列表（占位值，按现场替换）
char ipc_list_id[16][20] = {
    "9430671320201", "9430671320202", "9430671320001", "9430671320003",
    "9430671320021", "9430671320023", "9430671320041", "9430671320043",
    "9430671320061", "9430671320063", "9430671320081", "9430671320083",
    "9430671320101", "9430671320103", "9430671320211", "9430671320213"
};

char ipc_list_ip[16][20] = {
    "172.16.41.201", "172.16.41.203", "172.16.41.1",   "172.16.41.3",
    "172.16.41.21",  "172.16.41.23",  "172.16.41.41",  "172.16.41.43",
    "172.16.41.61",  "172.16.41.63",  "172.16.41.81",  "172.16.41.83",
    "172.16.41.101", "172.16.41.103", "172.16.41.211", "172.16.41.213"
};

// ===== 硬编码配置（简洁占位值，按实际环境替换）=====
void configParamaters()
{
    conf.local_port     = 5060;                 // 本级 SIP 监听端口
    conf.server_port    = 5060;                 // 上级 SIP 端口

    conf.camera_count   = 16;
    conf.register_protcal = 1;

    conf.local_sip      = "34020000002000000001"; // 本级（子平台）SIP ID
    conf.sip_realm      = "3402000000";           // 本级域 realm
    conf.password       = "12345678";             // 注册鉴权密码

    conf.server_sip     = "34020000001000000001"; // 上级域 SIP ID
    conf.server_ip      = "127.0.0.1";            // 上级域 IP

    conf.local_ip_in    = "127.0.0.1";            // 内网 IP（面向下游摄像机）
    conf.local_ip_out   = "127.0.0.1";            // 外网 IP（写入 Via/SDP）

    for (int i = 0; i < conf.camera_count; i++)
    {
        conf.camera_ip[i]  = ipc_list_ip[i];
        conf.camera_sip[i] = ipc_list_id[i];
    }
}

void showConf()
{
    printf("==== GB28181 config ====\n");
    printf("local_sip   = %s\n", conf.local_sip.c_str());
    printf("sip_realm   = %s\n", conf.sip_realm.c_str());
    printf("local_port  = %d\n", conf.local_port);
    printf("local_ip_in = %s\n", conf.local_ip_in.c_str());
    printf("local_ip_out= %s\n", conf.local_ip_out.c_str());
    printf("server_sip  = %s\n", conf.server_sip.c_str());
    printf("server_ip   = %s\n", conf.server_ip.c_str());
    printf("server_port = %d\n", conf.server_port);
    printf("camera_count= %d\n", conf.camera_count);
    printf("========================\n");
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    configParamaters();
    showConf();

    // 初始化下游 IPC 状态表（供 get_ipc_index / isDeviceOnline 使用）
    for (int i = 0; i < 16; i++)
    {
        strcpy(ipc_list[i].DeviceID, conf.camera_sip[i].data());
        strcpy(ipc_list[i].Name, conf.camera_sip[i].data());
        strcpy(ipc_list[i].Manufacturer, "HikVision");
        strcpy(ipc_list[i].IPAddress, conf.camera_ip[i].data());
        ipc_list[i].Port = conf.local_port;
        ipc_list[i].Status = 0;
    }

    // 上级信息需要可修改的 char 缓冲区（setParentServerInfo 形参为非 const char*）
    char parent_sip[64]  = {0};
    char parent_ip[64]   = {0};
    strncpy(parent_sip, conf.server_sip.c_str(), sizeof(parent_sip) - 1);
    strncpy(parent_ip,  conf.server_ip.c_str(),  sizeof(parent_ip)  - 1);

    GB28181Server server;
    AppEventHandle handle;

    server.setEventHandle(&handle);
    server.setGBServerInfo(conf.local_sip.c_str(), conf.password.c_str(), conf.sip_realm.c_str());
    server.setParentServerInfo(parent_sip, parent_ip, conf.server_port);
    server.setLocalIp(conf.local_ip_out.c_str(), conf.local_port);

    server.start();

    printf("GB28181 server started, running...\n");

    // 保持进程存活
    while (true)
    {
        sleep(1);
    }

    server.stop();
    return 0;
}
