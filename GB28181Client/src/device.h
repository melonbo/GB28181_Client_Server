#ifndef __DEVICE_H__
#define __DEVICE_H__
#include <iostream>
#include <eXosip2/eXosip.h>
#include <thread>
#include <chrono>
#include <string.h>
#include <netinet/in.h>
#include "pugixml.hpp"
#include "netclient.h"
#include "NaluProvider.h"
#include "gb28181_header_maker.h"
#include "LoadH264.h"
#include "playback.h"
#include "tsMuxer/include/litets.h"
#include "GB28181Client/src/streamBridge.h"

class GB28181ServerEventHandle;

#define BUFFER_SIZE 188
#define TS_STREAM_ID		(0x0010)
#define TS_PMT_ID_BASE		(0x1000)
#define BUF_SIZE (1<<20)
#define STREAM_CALL_NUM 1024


enum NOTIFY_EVENT_TYPE{
  DEVICE_STAT_ON=0,DEVICE_STAT_OFF,DEVICE_STAT_VLOST,DEVICE_STAT_DEFECT,DEVICE_STAT_ADD,DEVICE_STAT_DEL,DEVICE_STAT_UPDATE
};

class Device
{
public:
    Device(const char * device_id, const char * local_ip, int local_port,
           const char * server_sip_id, const char * server_ip, int server_port,const char * password,
           bool tcp_register,const char* realm);
    void setEventHandle(const GB28181ServerEventHandle *handle){mGB28181ClientEventHandle = (GB28181ServerEventHandle *)handle;}
    void start_sip_client(int local_port);
    void stop_sip_client();
    void test();
    void handler_message_device_to_parent(const char *deviceID, const char *content);
    void handler_message_device_to_parent_notify(const char *deviceID, const char *content);
    void handler_message_parent_to_device(const char *deviceID, const char *content);
    void getParentParam(char *sip_id, char *ip_addr, int *ip_port){
        strcpy(sip_id, _server_sip_id.c_str());
        strcpy(ip_addr, _server_ip.c_str());
        *ip_port = _server_port;
    }//获取上级域SIP ID,IP,PORT
    void sendRtpPacket(const char* rtp_packet, int rtp_packet_length);
    void setTarget(char *ip, int port){strcpy(_target_ip, ip);_target_port=port;}
    void setPause(bool flag){_is_pause = flag;}
    void send_notify_subscription_catalog_all();
    void send_notify_subscription_catalog(char* device_id, int stat);
    void send_notify_subscription_alarm(char* device_id, int stat);
    void send_notify_ipc_stat(char* device_id, int stat);
    void stopPlayback(char *call_id_number, char *call_id_host);


    streamBridge *m_stream_bridge[STREAM_CALL_NUM] = {0};
    streamBridge *createStreamBridge();
    streamBridge *getStreamBridge(char* id);
    void removeStreamBridge(char *id);
    void setStreamBridgeNull(char *id);


    ~Device(){
        std::cout << "析构函数被调用" << std::endl;
        _is_runnging = false;
        if (_hearbeat_thread){
            _hearbeat_thread->join();
        }

        if (_sip_process_thread){
            _sip_process_thread->join();
        }

        if(_sip_context != NULL){
            eXosip_quit(_sip_context);
            osip_free(_sip_context);
            _sip_context = NULL;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

private:
    void process_request();
    void send_response_ok(eXosip_event_t * evt);
    void send_response(eXosip_event_t * evt,osip_message_t * message);
    osip_message_t * create_request();
    osip_message_t * create_request_notify();
    osip_message_t * create_request_subscribe();
    osip_message_t * create_request(char *id, char *ip, char* port);
    void send_request(osip_message_t * request);
    void heartbeat_task();
    void register_client();
    void unregister();
    void handler_message_new(eXosip_event_t * evt);
    void handler_message_subscription(eXosip_event_t * evt);
    void handler_call_message_new(eXosip_event_t * evt);
    void handler_register(eXosip_event_t * evt, bool register_status);
    void handler_request_failure(eXosip_event_t * evt);

    void handler_call_ok(eXosip_event_t *evt);
    void handler_call_close(eXosip_event_t *evt);
    void handler_call_invite(eXosip_event_t *evt);
    void handler_call_catlog(eXosip_event_t * evt);
    int am_insubscription_answer(eXosip_t * evt, int tid, int did, int code);
    int am_insubscription_build_notify(eXosip_t * evt, int did, int subscription_status,
                                   int subscription_reason,
                                   osip_message_t ** notify);
    int am_insubscription_send_request(eXosip_t * evt, int did, osip_message_t * request);
    int presence_service_get_xml_document(char *buf, int buf_size, int ss_status,
                                      int online_status, char *contact_info);
    void send_response_subcription_ok(eXosip_event_t * evt);

public:
    bool _is_thread_stop = false;
    bool heartbeat_status;
    uint64_t playback_time_start = -1;

private:
	std::string _deviceId;
	std::string _videoChannelId;
    std::string _server_sip_id;
    std::string _client_sip_id;
	std::string  _server_sip_realm;
	std::string _server_ip;
	std::string _password;
	std::string  _local_ip;
    uint16_t _server_port;
    uint32_t _ssrc;
    uint16_t _local_port;
    eXosip_t * _sip_context = nullptr;
    char _record_name[256];
    int time_interval = TIME_25_FRAME;
    int invite_type = 0;//1 real time; 2 record;
    int notify_did = -1;
    char m_call_id_number[128];
    char m_call_id_host[128];
    char m_subject_id[128];
    int m_subject_channel;

    bool _is_tcp = false;
    bool _register_success = false;
    bool _register_start = false;
    bool _tcp_register = false;
    bool _is_pushing = false;
    bool _is_runnging = false;
    char _target_ip[100];
    bool _is_logout = false;
    bool _is_pause = true;
    bool _is_finish = false;
    bool _notify_catalog = false;
    bool _notify_alarm = false;


    uint16_t _target_port;
	uint16_t _listen_port;
	int32_t _callId = -1;
    int32_t _dialogId = -1;
	int32_t _register_id = -1;

    std::shared_ptr<std::thread> _push_stream_thread;
    std::shared_ptr<std::thread> _sip_process_thread;
    std::shared_ptr<std::thread> _hearbeat_thread;

    GB28181ServerEventHandle *mGB28181ClientEventHandle; //回调函数 用于传递信息给界面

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
    std::string sub_sn_catlog;
    std::string sub_sn_alarm;

    const char* from_tag;
    const char* to_tag;
    osip_generic_param_t *tag_from;
    osip_generic_param_t *tag_to;
    char* tag_from_value = NULL;
    char* tag_to_value = NULL;
};


class ExosipCtxLock {
public:
	ExosipCtxLock(eXosip_t* ctx) :_ctx(ctx) {
		eXosip_lock(_ctx);
		//InfoL << "ctx lock!";
	}

	~ExosipCtxLock() {
		eXosip_unlock(_ctx);
		//InfoL << "ctx unlock!";
	}
private:
	eXosip_t* _ctx;
};

#endif
