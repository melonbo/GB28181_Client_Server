#ifndef STREAMBRIDGE_H
#define STREAMBRIDGE_H
#include <thread>
#include "netclient.h"
#include "NaluProvider.h"
#include "GB28181Server/src/RtpReciever/RtpReciever.h"
#include "tsMuxer/include/litets.h"
#include "gb28181_header_maker.h"
#include "playback.h"
#include <chrono>
#include <QList>
#include "util.h"

#define TIME_25_FRAME 40
typedef struct {

    unsigned char sync_byte:8;
    unsigned char transport_error_indicator:1;
    unsigned char payload_unit_start_indicator:1;
    unsigned char transport_priority:1;
    unsigned short pid:13;
    unsigned char transport_scrambling_control:2;
    unsigned char adaptation_field_control:2;
    unsigned char continuity_counter:4;

}Ts_header;

typedef struct{
    char sip_src[100];
    char sip_dst[100];
    char* rtpReceiver;

}tagStreamTransLink;

typedef struct {

    unsigned char flag;
    unsigned char stream_id;
    unsigned short packet_length;
    unsigned char flag_priority;
    unsigned char flag_pts;
    unsigned char flag_dts;
    unsigned char data_length;
    unsigned char pts[5];
    unsigned char dts[5];

}Pes_header;

static int start_port = 40000;
static int SN_MAX = 99999999;
static int sn;
static int get_port(){
    start_port++;
    return start_port;
}

static int get_sn(){
    if (sn >= SN_MAX){
        sn=0;
    }
    sn++;
    return sn;
}


class streamBridge
{
public:
    streamBridge();
    void start();
    void stop();
    void setParent(char*parent){m_parent=parent;}
    void setParameters(char* call_target, char* target_ip, uint target_port, char *local_ip, uint16_t listen_port ,uint16_t local_port, int stream_type, int invite_type_s)
    {
        strcpy(m_call_target, call_target);
        strcpy(_target_ip, target_ip);
        _target_port = target_port;
        strcpy(_local_ip, local_ip);
        _listen_port = listen_port;
        _local_port = local_port;
        stream_type_out = stream_type;
        invite_type = invite_type_s;
    }
    void build_net_client();
    void start_rtp_receiver();
    void stop_rtp_receiver();
    void sendRtpPacket(const char* rtp_packet, int rtp_packet_length);
    void pushRecordStream();
    void push_task();
    void setCallTarget(char* call_target){strcpy(m_call_target, call_target);}
    void setContact(char* target_ip, uint target_port){strcpy(_target_ip, target_ip);_target_port = target_port;}
    void setRecordName(char *name){strcpy(_record_name, name);/*strcpy(m_call_target, name);*/}
    void setInviteType(int stream_type, int invite_type_s){stream_type_out = stream_type;invite_type = invite_type_s;}
    void setRtpListonPort(uint16_t listen_port){_listen_port = listen_port;}
    void setLocalIP(char *local_ip, uint16_t local_port){strcpy(_local_ip, local_ip);_local_port = local_port;}
    void setTimeInterval(float val);
    void setCallID(char* call_id_number, char* call_id_host){strcpy(m_call_id_number, call_id_number); strcpy(m_call_id_host, call_id_host);}
    bool packetRtp(int index, long pts, int *rtp_seq, char *frame);
    void packetPes(Nalu *nalu, int* index, long pts, char* frame);
    void packetTs(char* frame_src ,char* frame_dst, Ts_header *p, int adapt);
    int write_ts_header(Ts_header *p, char* frame);
    int write_pes_header(Pes_header *pes, char* frame);
    void stopPlayback();
    void setPause(bool flag){_is_pause=flag;}
    void setPlaybackTime(int time_offset, int time_long){time_offset_download=time_offset;time_long_download=time_long;}
    void setSSRC(uint32_t ssrc){_ssrc = ssrc;}
    void seek(bool direction, int num);
    void setVideoList(QList <t_record_info> tmp_list);
    int getIndexVideoList(char *name);

    int video_list_num;
    QList <t_record_info> video_list;
    Nalu *nalu;
    char _record_name[256];
    char *m_parent;
    char m_call_target[200];
    char m_to_ip[20];
    uint m_to_port;
    uint m_in_port;//rtp listen port
    int invite_type;
    char m_call_id_number[100];
    char m_call_id_host[100];
    float playback_scale = 1;
    bool is_release_ready = false;

    std::shared_ptr<std::thread> _rtp_receiver_thread;
    std::shared_ptr<std::thread> _push_stream_thread;
    std::shared_ptr<std::thread> _sip_process_thread;
    std::shared_ptr<std::thread> _hearbeat_thread;

    PlayBack* _nalu_playback = NULL;
    NetClient * _net_client = NULL;
    static int NetClientPortBase;
    NaluProvider* _nalu_provider = NULL;
    std::string _deviceId;
    std::string _videoChannelId;
    std::string _server_sip_id;
    std::string  _server_sip_realm;
    std::string _server_ip;
    std::string _password;
    char _local_ip[32];
    uint16_t _server_port;
    uint32_t _ssrc;
    uint16_t _local_port;
    bool _is_tcp = false;
    bool _tcp_register = false;
    bool _is_pushing = false;
    bool _is_runnging = false;
    char _target_ip[100];
    bool _is_logout = false;
    bool _is_pause = true;
    bool _notify_catalog = false;
    bool _notify_alarm = false;

    uint16_t _target_port;
    uint16_t _listen_port;
    int32_t _callId = -1;
    int32_t _dialogId = -1;
    int32_t _register_id = -1;

    RtpReciever *mRtpReciever; //接收rtp流的线程

    bool mIsStop;          //是否收到停止命令
    bool mIsThreadRunning; //现在是否在运行

    int time_long_download;
    int time_offset_download;
    int stream_type_out = 1;//1=ps, 2=ts
    TsProgramInfo g_prog_info;
    TEsFrame es;
    TDemux g_demux;
    int rtp_seq_ts=0;
    char payload_type;
    std::string StartAlarmPriority;
    std::string EndAlarmPriority;
    std::string AlarmMethod, StartTime, EndTime;

    int time_interval = TIME_25_FRAME;
};

#endif // STREAMBRIDGE_H
