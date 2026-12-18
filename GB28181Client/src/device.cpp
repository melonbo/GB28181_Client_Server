#include "device.h"
#include <string>
#include <sstream>
using namespace std;
#include "EventHandle/EventHandle.h"
#include <QDebug>
#include <QDateTime>
#include <QList>
#include "util.h"
#include "common.h"

extern char *table_client;
extern char *table_server;
extern char *table_record;
extern QList <t_record_info> record_list;
extern t_ipc_info ipc_list[16];
extern mutex mutex_file_list;
extern int register_ipc_num;
int MEDIASERVER_RTP_PORT = 10000;
char ipc_device_id[16][20] = {"9430671320201",
                              "9430671320202",
                              "9430071320165",
                              "9430671320003",
                              "9430021320167",
                              "9430671320023",
                              "9430671320041",
                              "9430671320043",
                              "9430671320061",
                              "9430671320063",
                              "9430671320081",
                              "9430671320083",
                              "9430671320101",
                              "9430671320103",
                              "9430671320211",
                              "9430671320213"
                             };

FILE *fp;
Device::Device(const char * device_id, const char * local_ip, int local_port,
       const char * server_sip_id, const char * server_ip, int server_port,const char * password,
       bool tcp_register,const char* realm):
        _deviceId(device_id),
        _local_ip(local_ip),
        _local_port(local_port),
        _videoChannelId(device_id),
        _server_sip_id(server_sip_id),
        _server_ip(server_ip),
        _server_port(server_port),
        _password(password),
        _tcp_register(tcp_register),
        _server_sip_realm(realm)
        {
    memset(&g_prog_info, 0, sizeof(g_prog_info));
    g_prog_info.program_num = 1;
    g_prog_info.prog[0].stream_num = 1;
    g_prog_info.prog[0].stream[0].type = 0x1b;
    memset(&g_demux, 0, sizeof(g_demux));
    fp = fopen("ipc.ps.ts", "w");
}

void Device::heartbeat_task(){
    int time_out = 0;
    while(_register_success){
        stringstream ss;
        ss << "<?xml version=\"1.0\"?>\r\n";
		ss << "<Notify>\r\n";
		ss << "<CmdType>Keepalive</CmdType>\r\n";
		ss << "<SN>" << get_sn() << "</SN>\r\n";
		ss << "<DeviceID>" << _deviceId << "</DeviceID>\r\n";
		ss << "<Status>OK</Status>\r\n";
		ss << "</Notify>\r\n";

        osip_message_t * request = create_request();
        if (request == nullptr){
            break;
        }

        osip_message_set_content_type(request, "Application/MANSCDP+xml");
        osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));

        if(time_out==0)
            send_request(request);
        printf("device %s: send heartbeat\n", _deviceId.c_str());
        if(heartbeat_status) time_out++;
        if(time_out == 3)
        {
            printf("send heartbeat timeout, register again\n");
            stop_sip_client();
            mGB28181ClientEventHandle->register_again();
            break;
        }
        heartbeat_status = true;
        std::this_thread::sleep_for(std::chrono::seconds(15));
    }
}

void Device::stopPlayback(char *call_id_number, char *call_id_host)
{
    stringstream ss;
    ss << "<?xml version=\"1.0\"?>\r\n";
    ss << "<Notify>\r\n";
    ss << "<CmdType>MediaStatus</CmdType>\r\n";
    ss << "<SN>" << get_sn() << "</SN>\r\n";
    ss << "<DeviceID>" << _deviceId << "</DeviceID>\r\n";
    ss << "<NotifyType>121</NotifyType>\r\n";
    ss << "</Notify>\r\n";

    osip_message_t * request = create_request();
    if (request == nullptr){
        return;
    }


    if(tag_from_value)
    {
        printf("stop play back tag_from %p %p\n", tag_from, tag_from_value);
        uint addr = (uint)tag_from_value;

        if(addr > 0x10000 && addr != 0xffffffff)
        {
//            osip_from_set_tag(request->from, tag_from->gvalue);
            printf("stop play back tag_from value %s, len %d\n", tag_from_value, strlen(tag_from_value));

//            printf("from string %s\n", request->from->gen_params);
            // 更新 SIP 消息
            char* dest;
            osip_uri_to_str(request->from->url, &dest);
            std::string from_str = std::string(dest) + ";tag=" + tag_from_value;
            printf("from string: %s\n", from_str.c_str());
#define OSIP_HEADER_FROM "MESSAGE"
//            osip_message_set_header(request, OSIP_HEADER_FROM, from_str.c_str());
            osip_from_t* from_t_head;
            osip_from_init(&from_t_head);
            osip_from_set_url(from_t_head, request->from->url);
            osip_from_set_tag(from_t_head, tag_from_value);
            request->from = from_t_head;

//            osip_message_get_header();
//            osip_header_t* tag_t;
//                    osip_message_header_get_byname(request, "From", 0, &tag_t);
//                    printf("tag from: %s, %s\n", tag_t->hname, tag_t->hvalue);
        }
    }
    if(tag_to_value)
    {
        printf("stop play back tag_to %p %p\n", tag_to, tag_to_value);
        osip_to_set_tag(request->to, tag_to_value);
        printf("stop play back tag_to value %s, len %d\n", tag_to_value, strlen(tag_to_value));
    }

    osip_message_set_content_type(request, "Application/MANSCDP+xml");
    osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));
    char *call_id = (char*)malloc(128);
    if(0==strcmp(call_id_host, "host_defalut"))
        sprintf(call_id, "%s", call_id_number);
    else
        sprintf(call_id, "%s@%s", call_id_number, call_id_host);
    request->call_id->number = call_id;

    send_request(request);
    printf("send message play back end, call id %s@%s\n", call_id_number, call_id_host);
}

void Device::handler_message_device_to_parent(const char *deviceID, const char *content)
{
    osip_message_t * request = create_request();
    if (request == nullptr){
        return;
    }
    osip_message_set_content_type(request, "Application/MANSCDP+xml");
    osip_message_set_body(request,content,strlen(content));
    send_request(request);
}

void Device::handler_message_device_to_parent_notify(const char *deviceID, const char *content)
{
    osip_message_t * request = create_request_notify();
    if (request == nullptr){
        return;
    }
    osip_message_set_content_type(request, "Application/MANSCDP+xml");
    osip_message_set_body(request,content,strlen(content));
    send_request(request);
}

//notify on/off line

void Device::handler_message_parent_to_device(const char *deviceID, const char *content)
{
    mGB28181ClientEventHandle->onParentMessage(deviceID, content);
}

void Device::send_request(osip_message_t * request){
    ExosipCtxLock  lock(_sip_context);
    int ret = eXosip_message_send_request(_sip_context,request);
    osip_body_t *body;
    osip_message_get_body(request, 0, &body);

    printf(">>>>>>>>>>>>>>>>>>> send request, ret=%d \n %s\n", ret, body->body);
}

osip_message_t * Device::create_request_subscribe(){

    osip_message_t * request;

    char fromSip[256] = {0};
    char toSip[256] =  {0};

    if (!_is_runnging){
        return nullptr;
    }
    sprintf(fromSip,"<sip:%s@%s:%d>",_deviceId.c_str(),_local_ip.c_str(),_local_port);
    sprintf(toSip,"<sip:%s@%s:%d>",_client_sip_id.c_str(),_server_ip.c_str(),_server_port);

    int status = eXosip_message_build_request(_sip_context,&request,"SUBSCRIBE",toSip,fromSip,NULL);
    if (status != OSIP_SUCCESS){
        cout << "build request error" << endl;
    }
    return request;
}

osip_message_t * Device::create_request(){
   
    osip_message_t * request;
   
    char fromSip[256] = {0};
    char toSip[256] =  {0};

    if (!_is_runnging){
        return nullptr;
    }
    sprintf(fromSip,"<sip:%s@%s:%d>",_deviceId.c_str(),_local_ip.c_str(), _local_port);
    sprintf(toSip,"<sip:%s@%s:%d>",_server_sip_id.c_str(),_server_ip.c_str(),_server_port);


    printf("fromSip: %s\ntoSip: %s\n", fromSip, toSip);

    int status = eXosip_message_build_request(_sip_context,&request,"MESSAGE",toSip,fromSip,NULL);

    if (status != OSIP_SUCCESS){
        cout << "build request error" << endl;
    }
    return request;
}

osip_message_t * Device::create_request_notify(){

    osip_message_t * request;

    char fromSip[256] = {0};
    char toSip[256] =  {0};

    if (!_is_runnging){
        return nullptr;
    }
    sprintf(fromSip,"<sip:%s@%s:%d>",_deviceId.c_str(),_local_ip.c_str(), _local_port);
    sprintf(toSip,"<sip:%s@%s:%d>",_server_sip_id.c_str(),_server_ip.c_str(),_server_port);


    printf("fromSip: %s\ntoSip: %s\n", fromSip, toSip);

    int status = eXosip_message_build_request(_sip_context,&request,"NOTIFY",toSip,fromSip,NULL);

    if (status != OSIP_SUCCESS){
        cout << "build request error" << endl;
    }
    return request;
}

osip_message_t * Device::create_request(char *id, char *ip, char* port){

    osip_message_t * request;

    char fromSip[256] = {0};
    char toSip[256] =  {0};

    if (!_is_runnging){
        return nullptr;
    }
    sprintf(fromSip,"<sip:%s@%s:%d>",_deviceId.c_str(),_local_ip.c_str(),_local_port);
    sprintf(toSip,"<sip:%s@%s:%s>",id,ip,port);
//    sprintf(toSip,"<sip:%s@%s:%s>","9410014000012",ip,port);
    int status = eXosip_message_build_request(_sip_context,&request,"MESSAGE",toSip,fromSip,NULL);
    if (status != OSIP_SUCCESS){
        cout << "build request error" << endl;
    }

    return request;
}

void Device::send_response(eXosip_event_t * evt,osip_message_t * message){
    ExosipCtxLock lock(_sip_context);
    int ret = eXosip_message_send_answer(_sip_context,evt->tid,200,message);
    printf(">>>>>>>>>>>>>>>>>>>>>>>> send response %d\n", ret);
}

void Device::send_response_ok(eXosip_event_t * evt){
    osip_message_t * message = evt->request;
    int ret = eXosip_message_build_answer(_sip_context,evt->tid,200,&message);
    //OSIP_SUCCESS
    printf("build response ret=%d, tid=%d, cid=%d\n", ret, evt->tid,evt->cid);
    send_response(evt,message);
}

void Device::send_response_subcription_ok(eXosip_event_t * evt){
    int active_nid = 0;
    int active_did = 0;
    int active_ss_status = 0;
    int active_online_status = 0;
    int e;
    int ret;
    char buf[1000];
    osip_message_t *notify;

    memset(buf, '\0', sizeof(buf));
    active_online_status = EXOSIP_NOTIFY_AWAY;

    active_nid = evt->nid;
    active_did = evt->did;
    active_ss_status = EXOSIP_SUBCRSTATE_PENDING;
    active_online_status = EXOSIP_NOTIFY_PENDING;

    ret=am_insubscription_answer(_sip_context, evt->tid, evt->did, 200);
}

void Device::send_notify_subscription_catalog_all()
{
    int ret;
    osip_message_t *notify;
    int active_ss_status = EXOSIP_SUBCRSTATE_ACTIVE;
    char etype[10];

    strcpy(etype, "UPDATE");


    if(_notify_catalog)
    {
        ret = am_insubscription_build_notify(_sip_context, notify_did,
                                       active_ss_status,
                                       PROBATION, &notify);
        printf("build notify subscription catalog ret=%d, did=%d, type=%s\n", ret, notify_did, etype);
        if(ret < 0)
            return;

        int num = get_ipc_online_num();

        stringstream ss;
        ss << "<?xml version=\"1.0\"?>\r\n";
        ss << "<Notify>\r\n";
        ss << "<CmdType>Catalog</CmdType>\r\n";
        ss << "<SN>" << sub_sn_catlog.c_str() << "</SN>\r\n";
        ss << "<DeviceID>" << _deviceId << "</DeviceID>\r\n";
        ss << "<SumNum>" << num << "</SumNum>\r\n";

        ss << "<DeviceList Num=\"" << num << "\">\r\n";

        for(int i=0; i<IPC_NUM; i++)
        {
            if(ipc_list[i].Status)
            {
                ss << "<Item>\r\n";
                ss << "<DeviceID>" << ipc_list[i].DeviceID << "</DeviceID>\r\n";
                ss << "<Event>" << etype << "</Event>\r\n";
                ss << "<Name>" << "IPC" << "</Name>\r\n";
                ss << "</Item>\r\n";
            }
        }

        ss << "</DeviceList>\r\n";
        ss << "</Notify>\r\n";

        osip_message_set_content_type(notify, "Application/MANSCDP+xml");
        osip_message_set_body(notify,ss.str().c_str(),strlen(ss.str().c_str()));

        if (notify != NULL) {
            ret = am_insubscription_send_request(_sip_context, notify_did, notify);
            printf(">>>>>>>>>>>>>>>>>>>>> send notify subscription catalog %d\n", ret);
        }

    }

}


void Device::send_notify_subscription_catalog(char* device_id, int stat)
{
    int ret;
    osip_message_t *notify;
    int active_ss_status = EXOSIP_SUBCRSTATE_ACTIVE;
    char etype[10];

    if(stat==DEVICE_STAT_ON)
        strcpy(etype, "ON");
    if(stat==DEVICE_STAT_OFF)
        strcpy(etype, "OFF");

    printf("send notify subscripe %s, %d\n", device_id, stat);
    if(_notify_catalog)
    {
//        _notify_catalog = false;//推送后如果不再次订阅会推送失败，甚至段错误
        ret = am_insubscription_build_notify(_sip_context, notify_did,
                                       active_ss_status,
                                       PROBATION, &notify);
        printf("build notify subscription catalog ret=%d, did=%d, type=%s\n", ret, notify_did, etype);
        if(ret < 0)
            return;

        if(device_id)
        {
            stringstream ss;
            ss << "<?xml version=\"1.0\"?>\r\n";
            ss << "<Notify>\r\n";
            ss << "<CmdType>Catalog</CmdType>\r\n";
            ss << "<SN>" << sub_sn_catlog.c_str() << "</SN>\r\n";
            ss << "<DeviceID>" << _deviceId << "</DeviceID>\r\n";
            ss << "<SumNum>" << 1 << "</SumNum>\r\n";

            ss << "<DeviceList Num=\"1\">\r\n";
            ss << "<Item>\r\n";
            ss << "<DeviceID>" << device_id << "</DeviceID>\r\n";
            ss << "<Event>" << etype << "</Event>\r\n";
            ss << "<Name>" << "IPC" << "</Name>\r\n";
            ss << "</Item>\r\n";
            ss << "</DeviceList>\r\n";

            ss << "</Notify>\r\n";

            osip_message_set_content_type(notify, "Application/MANSCDP+xml");
            osip_message_set_body(notify,ss.str().c_str(),strlen(ss.str().c_str()));


        }
        if (notify != NULL) {
            ret = am_insubscription_send_request(_sip_context, notify_did, notify);
            printf(">>>>>>>>>>>>>>>>>>>>> send notify subscription catalog %d\n", ret);
        }

    }
    printf("send notify subscripe %s, %d, end\n", device_id, stat);
}

void Device::send_notify_ipc_stat(char *device_id, int stat)
{
    int ret;
    osip_message_t *notify;
    int active_ss_status = EXOSIP_SUBCRSTATE_ACTIVE;
    char etype[10];

    printf("send notify active %s, %d\n", device_id, stat);
    if(stat==DEVICE_STAT_ON)
        strcpy(etype, "ON");
    if(stat==DEVICE_STAT_OFF)
        strcpy(etype, "OFF");

    if(device_id)
    {
        stringstream ss;
        ss << "<?xml version=\"1.0\"?>\r\n";
        ss << "<Notify>\r\n";
        ss << "<CmdType>Catalog</CmdType>\r\n";
        ss << "<SN>" << sub_sn_catlog.c_str() << "</SN>\r\n";
        ss << "<DeviceID>" << _deviceId << "</DeviceID>\r\n";
        ss << "<SumNum>" << 1 << "</SumNum>\r\n";

        ss << "<DeviceList Num=\"1\">\r\n";
        ss << "<Item>\r\n";
        ss << "<DeviceID>" << device_id << "</DeviceID>\r\n";
        ss << "<Event>" << etype << "</Event>\r\n";
        ss << "<Name>" << "IPC" << "</Name>\r\n";
        ss << "</Item>\r\n";
        ss << "</DeviceList>\r\n";

        ss << "</Notify>\r\n";

        handler_message_device_to_parent_notify("", ss.str().c_str());
    }
    printf("send notify active %s, %d, end\n", device_id, stat);
}

void Device::send_notify_subscription_alarm(char* device_id, int stat)
{
    int ret;
    osip_message_t *notify;
    int active_ss_status = EXOSIP_SUBCRSTATE_PENDING;

    if(_notify_alarm)
    {
        ret = am_insubscription_build_notify(_sip_context, notify_did,
                                       active_ss_status,
                                       PROBATION, &notify);
        printf("build notify subscription alarm ret=%d, did=%d\n", ret, notify_did);

        if(device_id)
        {
            stringstream ss;
            ss << "<?xml version=\"1.0\"?>\r\n";
            ss << "<Notify>\r\n";
            ss << "<CmdType>Alarm</CmdType>\r\n";
            ss << "<SN>" << get_sn() << "</SN>\r\n";
            ss << "<DeviceID>" << _deviceId << "</DeviceID>\r\n";

            ss << "<DeviceID>" << device_id << "</DeviceID>\r\n";
            ss << "<AlarmPriority>4</AlarmPriority>\r\n";
            ss << "<AlarmMethod>2</AlarmMethod>\r\n";
            ss << "<AlarmTime>2021-08-04T16:23:32</AlarmTime>\r\n";
            ss << "<AlarmDescription>alarm discription</AlarmDescription>\r\n";
            ss << "<Info>\r\n";
            ss << "<AlarmType>1</AlarmType>\r\n";
            ss << "</Info>\r\n";

            ss << "</Notify>\r\n";

            osip_message_set_content_type(notify, "Application/MANSCDP+xml");
            osip_message_set_body(notify,ss.str().c_str(),strlen(ss.str().c_str()));


        }
        if (notify != NULL) {
            ret = am_insubscription_send_request(_sip_context, notify_did, notify);
            printf(">>>>>>>>>>>>>>>>>>>>>>>>>>> send notify subscription alarm %d\n", ret);
        }
    }

}


void Device::process_request(){
    eXosip_event_t * evt;
    printf("start client process request\n");
    while (_is_runnging)
    {
        evt = eXosip_event_wait(_sip_context,0,100);
        if (!_is_runnging){
            break;
        }
        if (evt == NULL){
            continue;
        }


        cout << "\n\n*************GB28181Client***************" << endl;
//        cout << "from.url.username = " << evt->request->from->url->username<< endl;
//        cout << "to.url.username = " << evt->request->to->url->username << endl;
//        cout << "req_uri.url.username = " << evt->request->req_uri->username << endl;

        osip_message_t* message = evt->request;
        int ret ;


        switch (evt->type)
        {

        case EXOSIP_REGISTRATION_SUCCESS:
            printf("parent server: register success\n");
            handler_register(evt,true);
            break;
        case EXOSIP_REGISTRATION_FAILURE:
            printf("parent server: register failture\n");
            handler_register(evt,false);
            break;
        case EXOSIP_MESSAGE_NEW:
            printf("parent server: message new\n");
            _client_sip_id = evt->request->from->url->username;
            handler_message_new(evt);
			break;
        case EXOSIP_CALL_ACK:
            printf("parent server: call ack\n");
            handler_call_ok(evt);
            break;
        case EXOSIP_CALL_CLOSED:
            printf("parent server: call closed\n");
            handler_call_close(evt);
            break;
        case EXOSIP_CALL_INVITE:
            _client_sip_id = evt->request->from->url->username;
            printf("parent server: call invite\n");
            handler_call_invite(evt);
            break;
        case EXOSIP_MESSAGE_ANSWERED:
            printf("Presence and Instant Messaging, announce a 200ok\n");
            heartbeat_status = false;
            break;
        case EXOSIP_MESSAGE_REQUESTFAILURE:
            printf("parent server: EXOSIP_MESSAGE_REQUESTFAILURE\n");
            handler_request_failure(evt);
            break;
        case EXOSIP_CALL_MESSAGE_NEW:
            _client_sip_id = evt->request->from->url->username;
            printf("parent server: EXOSIP_CALL_MESSAGE_NEW\n");
            handler_call_message_new(evt);
            break;
        case EXOSIP_IN_SUBSCRIPTION_NEW:
            _client_sip_id = evt->request->from->url->username;
            printf("parent server: EXOSIP_IN_SUBSCRIPTION_NEW\n");
            handler_message_subscription(evt);
            break;
        default:
            printf("parent server: message other\n");
            if(evt->textinfo)
            {
                printf("type: %d\n", evt->type);
                printf("%s\n", evt->textinfo);
            }
            break;
        }
        if (evt !=NULL){
            eXosip_event_free(evt);
            evt = NULL;
        }
    }
    printf("device stopped for some reason\n");
    _is_runnging = false;
    _is_finish = true;
}

int Device::am_insubscription_answer(eXosip_t * evt, int tid, int did, int code)
{
    osip_message_t *answer;
    int i;

    eXosip_lock(evt);
    i = eXosip_insubscription_build_answer(evt, tid, code, &answer);
    if (i != 0) {
        eXosip_unlock(evt);
        return i;
    }
    i = eXosip_insubscription_send_answer(evt, tid, code, answer);
    printf(">>>>>>>>>>>>>>>>>>>>> eXosip_insubscription_send_answer\n");
    if (i != 0) {
    }
    eXosip_unlock(evt);
    return i;
}

int Device::am_insubscription_build_notify(eXosip_t * evt, int did, int subscription_status,
                               int subscription_reason,
                               osip_message_t ** notify)
{
    int i;

    eXosip_lock(evt);
    i = eXosip_insubscription_build_notify(evt, did, subscription_status,
                                           subscription_reason, notify);
    eXosip_unlock(evt);
    return i;
}

int Device::am_insubscription_send_request(eXosip_t * evt, int did, osip_message_t * request)
{
    int i;

    eXosip_lock(evt);
    i = eXosip_insubscription_send_request(evt, did, request);
    printf(">>>>>>>>>>>>>>>>>>>>>>>>>> eXosip_insubscription_send_request, ret=%d\n", i);
    eXosip_unlock(evt);
    return i;
}

void Device::start_sip_client(int port){
    printf("start sip client on port %d\n", port);
    _local_port = port;
    _sip_context = eXosip_malloc();
    if (OSIP_SUCCESS != eXosip_init(_sip_context)){
        cout << "osip init error " << endl;
        return ;
    }

    if (OSIP_SUCCESS != eXosip_listen_addr(_sip_context,this->_tcp_register?IPPROTO_TCP:IPPROTO_UDP,NULL,port,AF_INET,0)){
        cout << "osip bind port error" << endl;
        return ;
    }

    _is_runnging = true;
    _sip_process_thread = std::make_shared<std::thread>(&Device::process_request,this);
    std::thread([&]{
        while(!_is_finish){
            if(!_register_start)
            {
                _register_start = true;
                if(register_ipc_num > 0)
//                if(1)
                    register_client();
                else{
                    printf("registered ipc num is %d, not register to platform, sleep 5\n", register_ipc_num);
                    sleep(5);
                }
            }
            sleep(1);
            _is_thread_stop = true;
        }
    }).detach();
}

void Device::register_client()
{
    char fromUri[128] = {0};
    char proxyUri[128] = {0};
    char contact[128] = {0};
    char local_ip[128] = {0};

    eXosip_guess_localip(_sip_context,AF_INET, local_ip,128);

    printf("local ip %s, id %s\n", _local_ip.c_str(), _deviceId.c_str());
    sprintf(fromUri,"sip:%s@%s",_deviceId.c_str(), _server_sip_realm.c_str());
    sprintf(contact,"sip:%s@%s:%d",_deviceId.c_str(), _local_ip.c_str(), _local_port);
    sprintf(proxyUri,"sip:%s@%s:%d",_server_sip_id.c_str(), _server_ip.c_str(), _server_port);
    osip_message_t * register_msg = nullptr;

    int register_id = eXosip_register_build_initial_register(_sip_context,fromUri,proxyUri,contact,600,&register_msg);
    if (register_msg == nullptr){
        cout << "osip build register message error" << endl;
        return;
    }

    _register_id = register_id;
    ExosipCtxLock lock(_sip_context);
    eXosip_add_authentication_info(_sip_context,_deviceId.c_str(),_deviceId.c_str(),_password.c_str(),"MD5",NULL);
    eXosip_register_send_register(_sip_context,register_id,register_msg);
    printf(">>>>>>>>>>>>>>>>>>>>>>> send register message to %s %s:%d ...\n%s\n", _server_sip_id.c_str(), _server_ip.c_str(), _server_port, register_msg->message);
}

void Device::unregister(){
    if(_register_success){
        _register_success = false;
        ExosipCtxLock lock(_sip_context);
        osip_message_t * reg = nullptr;
        int32_t res = -1;
        res = eXosip_register_build_register(_sip_context,_register_id,0,&reg);
        if (res != 0){
            cout << "unregister:osip build register error" << endl;
            return;
        }
        eXosip_register_send_register(_sip_context,_register_id,reg);
        _is_logout = true;
    }
}

void Device::stop_sip_client(){
    printf("stop device\n");
    unregister();
    std::this_thread::sleep_for(std::chrono::milliseconds(3*1000));
    _is_runnging = false;
}

void Device::handler_register(eXosip_event_t * evt,bool status){
    if (status){
        cout << "register success " << endl;
        if (_register_success) 
            return;

        strcpy(m_call_id_number, evt->request->call_id->number);
//        strcpy(m_call_id_host, evt->request->call_id->host);
        printf("_callId is %s@%s\n", m_call_id_number, m_call_id_host);


        _register_success = true;
        _register_id = evt->rid;
        _hearbeat_thread = std::make_shared<std::thread>(&Device::heartbeat_task,this);
        _hearbeat_thread->detach();
    //校时
        osip_message_t* response = evt->response;
        int pos;
        osip_header_t* osip_header = NULL;
        osip_message_get_header(response, 0, &osip_header);
        if(osip_header)
        {
            if(osip_header->hname)
            {
                if(strcmp(osip_header->hname, "date")==0)
                {
                    //2020-05-11T20:53:42.140
                    int year, month, day, hour, min, sec;
                    char tmp[100];
                    memset(tmp, 0, sizeof(tmp));

                    strncpy(tmp, &osip_header->hvalue[0], 4);
                    year = atoi(tmp);
                    memset(tmp, 0, sizeof(tmp));

                    strncpy(tmp, &osip_header->hvalue[5], 2);
                    month = atoi(tmp);
                    memset(tmp, 0, sizeof(tmp));

                    strncpy(tmp, &osip_header->hvalue[8], 2);
                    day = atoi(tmp);
                    memset(tmp, 0, sizeof(tmp));

                    strncpy(tmp, &osip_header->hvalue[11], 2);
                    hour = atoi(tmp);
                    memset(tmp, 0, sizeof(tmp));

                    strncpy(tmp, &osip_header->hvalue[14], 2);
                    min = atoi(tmp);
                    memset(tmp, 0, sizeof(tmp));

                    strncpy(tmp, &osip_header->hvalue[17], 2);
                    sec = atoi(tmp);
                    memset(tmp, 0, sizeof(tmp));

                    sprintf(tmp, "date -s \"%04d-%02d-%02d %02d:%02d:%02d\"\n", year, month, day, hour, min, sec);
                    printf("%s\n", tmp);
//                    system(tmp);
                }
            }
        }
    }else{
        _register_success = false;

        if (evt->response && (401 == evt->response->status_code)){
            cout << "status code 401, add auth info" << std::endl;
            osip_www_authenticate_t * www_auth_header;
            osip_message_get_www_authenticate(evt->response,0,&www_auth_header);
            osip_message_t* reg = NULL;
			int32_t res = -1;
            ExosipCtxLock lock(_sip_context);
            eXosip_clear_authentication_info(_sip_context);
//            if(www_auth_header->realm)
//            {
//                _server_sip_realm=www_auth_header->realm;
                std::string realm = www_auth_header->realm;
//            }
            res = eXosip_add_authentication_info(_sip_context,_deviceId.c_str(),
                                                 _deviceId.c_str(),_password.c_str(),
                                                 "MD5",realm.c_str());
            if (res != 0 ){
                cout << "status code 401 : osip add auth info error "<< endl;
                return;
            }

            int32_t expires = 3600;
//            if (_is_logout){
//                expires = 0;
//            }
            res = eXosip_register_build_register(_sip_context,evt->rid,expires,&reg);
            if (res != 0 ){
                cout << "status code 401 : osip build register error "<< endl;
                return;
            }


            res = eXosip_register_send_register(_sip_context,evt->rid,reg);
             if (res != 0 ){
                cout << "status code 401 : osip resend resgiter error "<< endl;
                return;
            }
            printf(">>>>>>>>>>>>>>>>>>>>> send register message 2nd ...\n%s\n", reg->message);
        }else{
            cout << "osip register error" << endl;
            _register_start = false;
        }
    }
}

void Device::handler_request_failure(eXosip_event_t * evt)
{
    if (evt->response)
    {
        if(403 == evt->response->status_code)
            register_client();
    }
    else
    {

    }
}

struct rtpOpt_t{
    char type[100];
    int cseq;
    float scale;
    int range;
    bool range_direct;
    int downloadspeed;
}rtp_opt;

void rtpParse(char* sdp)
{
    printf("parse sdp\n");
    QStringList strlist_01, strlist_02, strlist_03;
    QString sdp_str = sdp;
    memset(&rtp_opt, 0, sizeof(struct rtpOpt_t));
    strlist_01 = QString(sdp).split("\r\n");
    if(sdp_str.contains("PLAY"))
        strcpy(rtp_opt.type, "PLAY");
    else if(sdp_str.contains("PAUSE"))
        strcpy(rtp_opt.type, "PAUSE");

    rtp_opt.scale = 1;

    foreach (QString item, strlist_01) {
        if(item.contains("Scale"))
        {
            strlist_02 = item.split(":");
            rtp_opt.scale = QString(strlist_02.at(1)).toFloat();
            qDebug() << strlist_02.at(1) << rtp_opt.scale;
        }
        else if(item.contains("CSeq"))
        {
            strlist_02 = item.split(":");
            rtp_opt.cseq = QString(strlist_02.at(1)).toInt();
        }
        else if(item.contains("Range"))
        {
            if(item.contains("now"))
            {
                //play
            }
            else if(item.contains("npt"))
            {
                //tuofang
                strlist_02 = item.split("=");

                rtp_opt.range = QString(strlist_02.at(1)).left(QString(strlist_02.at(1)).length()-1).toInt();
                rtp_opt.range_direct=item.contains("-");
                printf("======= %s, num=%d\n", strlist_02.at(1).toLatin1().data(), rtp_opt.range);
            }
        }
        else if(item.contains("downloadspeed"))
        {
            strlist_02 = item.split(":");
            rtp_opt.downloadspeed = QString(strlist_02.at(1)).toInt();
            printf("download speed is %d\n", rtp_opt.downloadspeed);
        }
    }
    if(rtp_opt.scale==0)
        rtp_opt.scale = 1;


    if(rtp_opt.downloadspeed == 0)
        rtp_opt.downloadspeed = 2;

    printf("type is %s, cseq=%d, scale=%f, range %d, direct %d\n", rtp_opt.type, rtp_opt.cseq, rtp_opt.scale, rtp_opt.range, rtp_opt.range_direct);
}

void Device::handler_call_message_new(eXosip_event_t * evt){
    int ret;
    osip_message_t *response;
    strcpy(m_call_id_number,osip_call_id_get_number(evt->request->call_id));
    streamBridge* bridge = getStreamBridge(m_call_id_number);

    if (MSG_IS_INFO(evt->request) ) // 如果传输的是 INFO 方法
    {
        eXosip_lock(_sip_context);
        ret = eXosip_call_build_answer(_sip_context,evt->tid, 200, &response);

        if (ret == 0)
        {
            ret = eXosip_call_send_answer(_sip_context,evt->tid, 200, response);
            printf(">>>>>>>>>>>>>>>>>> eXosip_call_send_answer, ret=%d\n", ret);
        }

        eXosip_unlock(_sip_context);
        {
            osip_body_t *body;
            osip_message_get_body(evt->request, 0, &body);
            std::cout << "the body is " << body->body << std::endl;
        }

printf("1222222222222\n");
        osip_body_t *body;
        osip_message_get_body (evt->request, 0, &body);
        printf("parent call message body is \n%s\n", body->body);

        sdp_message_t * sdp;
        int res = sdp_message_parse(sdp, body->body);

printf("233333333333333333 \n");

        rtpParse(body->body);
        if(strcmp(rtp_opt.type, "PLAY")==0)
        {
            if(bridge)
            {

                bridge->setPause(false);
                bridge->setTimeInterval(rtp_opt.scale);

                if(rtp_opt.range>0)
                {
                    printf("type is %s, cseq=%d, scale=%f, range %d, direct %d\n", rtp_opt.type, rtp_opt.cseq, rtp_opt.scale, rtp_opt.range, rtp_opt.range_direct);
                    bridge->seek(rtp_opt.range_direct, rtp_opt.range);
                }
            }

        }
        else if(strcmp(rtp_opt.type, "PAUSE")==0)
        {
            if(bridge)
                bridge->setPause(true);
        }
        else
        {
            printf("\n");
        }
    }
    else if (MSG_IS_BYE(evt->request))
    {
        //send_response_ok(evt);
        printf("message is bye, from %s, invite type %d\n", evt->request->from->url->username, invite_type);
        if(invite_type==1)
        {
            printf("send message bye to ipc %s\n", evt->request->req_uri->username);
            mGB28181ClientEventHandle->onParentBye(evt->request->req_uri->username);
        }

        if(bridge)
        {
            bridge->stop();
            printf("set bridge null %s, %p\n", m_call_id_number, bridge);
            while(!bridge->is_release_ready)
                usleep(100);
            delete bridge;
            setStreamBridgeNull(m_call_id_number);
        }

    }
}

void Device::handler_message_subscription(eXosip_event_t *evt)
{
    if(MSG_IS_SUBSCRIBE(evt->request))
    {
        notify_did = evt->did;
        printf("notify did is %d\n", notify_did);
        osip_body_t * body = NULL;
        osip_message_get_body(evt->request,0,&body);
        if (body != NULL ){
            printf("<<<<<<<<<<<<<<<<<<<<<<<<<<<<< get subscription message new request\n%s\n",body->body);
        }

        send_response_subcription_ok(evt);

//        send_notify_subscription_catalog(0,0);
        pugi::xml_document document;
        if (!document.load(body->body)){
            cout <<"load request as xml error" << endl;
            return;
        }
        pugi::xml_node root_node = document.first_child();
        if (!root_node){
            cout <<"root node not found" << endl;
            return;
        }

        static char str_tmp[2048];
        strcpy(str_tmp, body->body);


        string root_name = root_node.name();
        if ("Query" == root_name){
            int device_num = mGB28181ClientEventHandle->onGetDeviceNodeNum();
            printf("onGetDeviceNodeNum = %d\n", device_num);
            pugi::xml_node cmd_node = root_node.child("CmdType");
            if (!cmd_node) {
                std::cout << "CmdType node get failed" << endl;
                return;
            }
            std::string cmd = cmd_node.child_value();

            if ("Catalog" == cmd){
                printf("subscribe type is catalog\n");
                pugi::xml_node sn_node = root_node.child("SN");
                sub_sn_catlog = sn_node.child_value();

                _notify_catalog = true;
//                mGB28181ClientEventHandle->setSubscribeSNCatlog(sub_sn);
                printf("cmd is catalog, sn=%s\n", sub_sn_catlog.c_str());
                send_notify_subscription_catalog_all();
//                pugi::xml_node deviceID_node = root_node.child("DeviceID");
//                if(deviceID_node)
//                {
//                    std::string deviceID = deviceID_node.child_value();
//                    if(deviceID != _deviceId)
//                    {
//                        qDebug() << "111111111 " << deviceID.c_str() << _deviceId.c_str() << body->body;

//                        mGB28181ClientEventHandle->onParentMessage(deviceID.c_str(), str_tmp);
//                        return;
//                    }
//                }

            }
            else if("Alarm" == cmd){
                printf("subscribe type is alarm\n");
                _notify_alarm = true;

                pugi::xml_node StartAlarmPriority_node = root_node.child("StartAlarmPriority");
                StartAlarmPriority = StartAlarmPriority_node.child_value();

                pugi::xml_node EndAlarmPriority_node = root_node.child("EndAlarmPriority");
                EndAlarmPriority = EndAlarmPriority_node.child_value();

                pugi::xml_node AlarmMethod_node = root_node.child("AlarmMethod");
                AlarmMethod = AlarmMethod_node.child_value();

                pugi::xml_node StartTime_node = root_node.child("StartTime");
                StartTime = StartTime_node.child_value();

                pugi::xml_node EndTime_node = root_node.child("EndTime");
                EndTime = EndTime_node.child_value();

                mGB28181ClientEventHandle->setAlarmPriority(StartAlarmPriority, EndAlarmPriority, AlarmMethod, StartTime, EndTime);

            }
        }
        else if ("Notify" == root_name){
            pugi::xml_node cmd_node = root_node.child("CmdType");
            std::string cmd = cmd_node.child_value();
            printf("device receive notify subscribe cmd type is %s\n", cmd.c_str());
            pugi::xml_node AlarmPriority_node = root_node.child("AlarmPriority");
            std::string AlarmPriority = AlarmPriority_node.child_value();

        }
    }
}

void Device::handler_message_new(eXosip_event_t * evt){
    send_response_ok(evt);

    if (MSG_IS_MESSAGE(evt->request)){
        
        osip_body_t * body = NULL;
        osip_message_get_body(evt->request,0,&body);
        if (body != NULL ){
            printf("<<<<<<<<<<<<<<<<<<<<<<<<<<<<< get message new request\n%s\n",body->body);
        }

        pugi::xml_document document;
        if (!document.load(body->body)){
            cout <<"load request as xml error" << endl;
            return;
        }
        pugi::xml_node root_node = document.first_child();
        if (!root_node){
            cout <<"root node not found" << endl;
            return;
        }

        static char str_tmp[2048];
        strcpy(str_tmp, body->body);


        string root_name = root_node.name();
        if ("Query" == root_name){
            int device_num = mGB28181ClientEventHandle->onGetDeviceNodeNum();
            printf("all onGetDeviceNodeNum = %d\n", device_num);
            pugi::xml_node cmd_node = root_node.child("CmdType");
            if (!cmd_node) {
				std::cout << "CmdType node get failed" << endl;
				return;
			}
            pugi::xml_node sn_node = root_node.child("SN");
			std::string cmd = cmd_node.child_value();
            if ("Catalog" == cmd){
                printf("cmd is catalog\n");
                pugi::xml_node deviceID_node = root_node.child("DeviceID");
                if(deviceID_node)
                {
                    std::string deviceID = deviceID_node.child_value();
                    if(deviceID != _deviceId)
                    {
                        qDebug() << "111111111 " << deviceID.c_str() << _deviceId.c_str() << body->body;

                        mGB28181ClientEventHandle->onParentMessage(deviceID.c_str(), str_tmp);
                        return;
                    }
                }


                int num = get_ipc_online_num();

                stringstream ss;
                stringstream ss_item;
                ss << "<?xml version=\"1.0\" ?>\n";
                ss << "<Response>\n";
                ss << "<CmdType>Catalog</CmdType>\n";
                ss << "<SN>" << sn_node.child_value() << "</SN>\n";
                ss << "<DeviceID>" << _deviceId << "</DeviceID>\n";
                ss << "<SumNum>" << num << "</SumNum>\n";

                for(int j=0; j<IPC_NUM; j++)
                {
                    if(ipc_list[j].Status)
                    {
                        ss_item << "<Item>\n";
                        ss_item << "<DeviceID>" << ipc_list[j].DeviceID << "</DeviceID>\n";
                        ss_item << "<Name>" << "camera-" << ipc_list[j].DeviceID << "</Name>\n";
                        ss_item << "<Info>\n";
                        ss_item << "<PTZType>" << 2 << "</PTZType>\n";
                        ss_item << "</Info>\n";
                        ss_item << "</Item>\n";
                    }
                }
                ss << "<DeviceList Num=\"" << num << "\">\n";
                ss << ss_item.str().c_str();
                ss << "</DeviceList>\n";
                ss << "</Response>\n";

                osip_message_t * request = create_request();
                if (request != NULL){
                    osip_message_set_content_type(request,"Application/MANSCDP+xml");
                    osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));
                    send_request(request);
                }

                printf("\nmessage response >>>\n %s\n", ss.str().c_str());
//                    mGB28181ClientEventHandle->onSendCatalogAllDevice();
            }else if ("DeviceInfo" == cmd){
                pugi::xml_node deviceID_node = root_node.child("DeviceID");
                if(deviceID_node)
                {
                    std::string deviceID = deviceID_node.child_value();
                    if(deviceID != _deviceId)
                    {
                        qDebug() << "111111111 " << deviceID.c_str() << _deviceId.c_str() << body->body;

                        mGB28181ClientEventHandle->onParentMessage(deviceID.c_str(), str_tmp);
                        return;
                    }
                }


                stringstream ss;
                ss << "<?xml version=\"1.0\" encoding=\"GB2312\"?>\r\n";
                ss << "<Response>\r\n";
                ss << "<CmdType>DeviceInfo</CmdType>\r\n";
                ss << "<SN>" << sn_node.child_value() << "</SN>\r\n";
                ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";
                ss << "<DeviceName>" << "NVR" << "</DeviceNameName>\r\n";
                ss << "<Result>" << "OK" << "</Result>\r\n";
                ss << "<Manufacturer>" << "WAYCOM" << "</Manufacturer>\r\n";
                ss << "<Model>" << "CSS-15" << "</Model>\r\n";
                ss << "<Firmware>" << "V1.0.0" << "</Firmware>\r\n";
                ss << "<DeviceIP>" << _local_ip.c_str() << "</DeviceIP>\r\n";
                ss << "</Response>\r\n";
                osip_message_t * request = create_request();
                if (request != NULL){
                    osip_message_set_content_type(request,"Application/MANSCDP+xml");
                    osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));
                    cout << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>> send device info\n" << ss.str().c_str() << endl;
                    send_request(request);
                }

            }else if ("DeviceStatus" == cmd){
                pugi::xml_node deviceID_node = root_node.child("DeviceID");
                if(deviceID_node)
                {
                    std::string deviceID = deviceID_node.child_value();
                    if(deviceID != _deviceId)
                    {
                        qDebug() << "111111111 " << deviceID.c_str() << _deviceId.c_str() << body->body;

                        mGB28181ClientEventHandle->onParentMessage(deviceID.c_str(), str_tmp);
                        return;
                    }
                }

                stringstream ss;
                pugi::xml_node statusType_node = root_node.child("StatusType");
                if(statusType_node)
                {
                    ss << "<?xml version=\"1.0\" encoding=\"GB2312\"?>\r\n";
                    ss << "<Response>\r\n";
                    ss << "<CmdType>DeviceStatus</CmdType>\r\n";
                    ss << "<SN>" << sn_node.child_value() << "</SN>\r\n";
                    ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";
                    ss << "<StatusType>" << "OfflineStatus" << "</StatusType>\r\n";
                    ss << "<SumNum>" << "16" << "</SumNum>\r\n";
                    ss << "<DeviceList Num=\"16\">\r\n";

                    for(int i=0; i<16; i++)
                    {
                        ss << "<Item>\r\n";
                        ss << "<DeviceID>" << conf.camera_sip[i].data() << "</DeviceID>\r\n";
                        if(mGB28181ClientEventHandle->isDeviceOnline(conf.camera_sip[i].data()))
                            ss << "<Online>" << "ONLINE" << "</Online>\r\n";
                        else
                            ss << "<Online>" << "OFFLINE" << "</Online>\r\n";
                        ss << "</Item>\r\n";
                    }

                    ss << "</DeviceList>\r\n";
                    ss << "</Response>\r\n";

                }
                else
                {
                    ss << "<?xml version=\"1.0\" encoding=\"GB2312\"?>\r\n";
                    ss << "<Response>\r\n";
                    ss << "<CmdType>DeviceStatus</CmdType>\r\n";
                    ss << "<SN>" << sn_node.child_value() << "</SN>\r\n";
                    ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";
                    ss << "<Result>" << "OK" << "</Result>\r\n";
                    ss << "<Online>" << "ONLINE" << "</Online>\r\n";
                    ss << "<Status>" << "OK" << "</Status>\r\n";
                    ss << "<DeviceTime>" << "2021-09-31T17:36:06" << "</DeviceTime>\r\n";
                    ss << "</Response>\r\n";

                }



                osip_message_t * request = create_request();
                if (request != NULL){
                    osip_message_set_content_type(request,"Application/MANSCDP+xml");
                    osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));
                    cout << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>> send device status\n" << ss.str().c_str() << endl;
                    send_request(request);
                }
            }else if ("RecordInfo" == cmd){
                pugi::xml_node node_start_time = root_node.child("StartTime");
                std::string time_start_str = node_start_time.child_value();
                pugi::xml_node node_end_time = root_node.child("EndTime");
                std::string time_end_str = node_end_time.child_value();
                pugi::xml_node device_node = root_node.child("DeviceID");
                std::string device_id = device_node.child_value();

                printf("cmd = record info, start %s, end %s\n", time_start_str.c_str(), time_end_str.c_str());

                QDateTime time_start_q = QDateTime::fromString(time_start_str.c_str(), "yyyy-MM-ddTHH:mm:ss");
                QDateTime time_end_q = QDateTime::fromString(time_end_str.c_str(), "yyyy-MM-ddTHH:mm:ss");

                printf("start: %s\n", time_start_q.toString().toLocal8Bit().data());
                printf("end: %s\n", time_end_q.toString().toLocal8Bit().data());


                uint64_t time_start_seconds_int = time_start_q.toMSecsSinceEpoch()/1000;
                uint64_t time_end_seconds_int = time_end_q.toMSecsSinceEpoch()/1000;

                playback_time_start = time_start_seconds_int;


                printf("condition start time: %s, %d\n", time_start_str.c_str(), time_start_seconds_int);
                printf("condition stop  time: %s, %d\n", time_end_str.c_str(), time_end_seconds_int);
                printf("condition sip id: %s\n", device_id.c_str());
                QList <t_record_info> list_tmp;
                mutex_file_list.lock();
                foreach (t_record_info info, record_list)
                {
                    if(0==strncmp(conf.camera_sip[info.channel-1].data(), device_id.c_str(), 13))
                    {
                        printf("%s %s %s\n", info.file_name, conf.camera_sip[info.channel-1].data(), device_id.c_str());
                        printf("%d, %d, %d\n", time_start_seconds_int, time_end_seconds_int, info.start_time);
                        printf("%d %d %d\n", info.start_time<time_end_seconds_int , info.start_time>=time_start_seconds_int , (0==strncmp(conf.camera_sip[info.channel-1].data(), device_id.c_str(), 13)));
                        printf("%d < %lld, %d >= %lld\n", info.start_time, time_end_seconds_int , info.start_time, time_start_seconds_int);
                    }

                    if(info.start_time<time_end_seconds_int && info.start_time>=time_start_seconds_int && (0==strncmp(conf.camera_sip[info.channel-1].data(), device_id.c_str(), 13)))
                    {
                        list_tmp.push_back(info);
                        printf("find a record, <start> 2a: %s\n", info.file_name);
                    }
                    else if(info.stop_time<time_end_seconds_int && info.stop_time>time_start_seconds_int && (0==strncmp(conf.camera_sip[info.channel-1].data(), device_id.c_str(), 13)))
                    {
                        list_tmp.push_back(info);
                        printf("find a record, <end> 2b: %s\n", info.file_name);
                    }
                    else if(info.start_time<time_start_seconds_int && info.stop_time>time_end_seconds_int && (0==strncmp(conf.camera_sip[info.channel-1].data(), device_id.c_str(), 13)))
                    {
                        list_tmp.push_back(info);
                        printf("find a record, >< 2c: %s\n", info.file_name);
                    }
                }
                mutex_file_list.unlock();


                printf("there are %d record\n", list_tmp.size());
                uint64_t time_start_seconds_record;
                uint64_t time_end_seconds_record;

                int count = list_tmp.size();
                printf("find %d record\n", count);
                if(count>0)
                    time_start_seconds_record = list_tmp.at(0).start_time;
                uint64_t time_download=time_end_seconds_int-time_start_seconds_record;
                printf("========== file start %ld, download start %ld, download end %ld\n", time_start_seconds_record, time_start_seconds_int, time_end_seconds_int);
                printf("record file download time long %lld\n", time_download);

                int item_num = 0;
                stringstream itemstream;
                stringstream ss;

                int items_one_time = 2;
                for(int i=0;i<(count+items_one_time-1)/items_one_time;i++)
                {
                    item_num = 0;
                    itemstream.str("");
                    ss.str("");
                    for(int j=0; j<items_one_time; j++)
                    {
                        if(items_one_time*i+j < count)
                        {
                            uint64_t record_start_time = list_tmp.at(items_one_time*i+j).start_time;
                            uint64_t record_end_time = list_tmp.at(items_one_time*i+j).stop_time;
                            string record_name = list_tmp.at(items_one_time*i+j).file_name;
                            uint64_t record_size = list_tmp.at(items_one_time*i+j).file_size;

                            itemstream << "<Item>\r\n";
                            itemstream << "<DeviceID>" << device_id.c_str() << "</DeviceID>\r\n";
                            //itemstream << "<Name>" << record_name.c_str() << "</Name>\r\n";
                            itemstream << "<FilePath>" << _deviceId.c_str() << "</FilePath>\r\n";
                            itemstream << "<Address> Address1 </Address>\r\n";
                            itemstream << "<StartTime>"<< QDateTime::fromTime_t(record_start_time).toString("yyyy-MM-ddThh:mm:ss").toUtf8().data() <<"</StartTime>\r\n";
                            itemstream << "<EndTime>"<< QDateTime::fromTime_t(record_end_time).toString("yyyy-MM-ddThh:mm:ss").toUtf8().data() <<"</EndTime>\r\n";
                            itemstream << "<Secrecy>0</Secrecy>\r\n";
                            itemstream << "<Type>time</Type>\r\n";
                            itemstream << "<FileSize>" << record_size << "</FileSize>";
                            itemstream << "</Item>\r\n";

                            item_num += 1;
                        }

                    }

                    ss << "<?xml version=\"1.0\" encoding=\"GB2312\"?>\r\n";
                    ss << "<Response>\r\n";
                    ss << "<CmdType>RecordInfo</CmdType>\r\n";
                    ss << "<SN>" << sn_node.child_value() << "</SN>\r\n";
                    ss << "<DeviceID>" << device_id.c_str() << "</DeviceID>\r\n";
                    //ss << "<Name>\"Media Server\"</Name>\r\n";
                    ss << "<SumNum>"<< count <<"</SumNum>\r\n";
                    ss << "<RecordList Num=\""<< item_num <<"\">";

                    ss << itemstream.str();

                    ss << "</RecordList>";
                    ss << "</Response>\r\n";

                    printf("send back Record Info : \n%s\n", ss.str().c_str());

                    string host = evt->request->from->url->username;
                    printf("record info from host %s\n", host.c_str());

                    osip_via_t *s_via = NULL;
                    osip_message_get_via(evt->request, 0, &s_via);
                    char *ip = osip_via_get_host(s_via);
                    char *port = osip_via_get_port(s_via);
                    printf("record qury server is %s, %s:%s\n", _server_sip_id.c_str(), ip, port);
//                    osip_message_t * request = create_request();
                    osip_message_t * request = create_request((char*)host.c_str(), ip, port);
//                    osip_message_t * request = create_request(evt->request->from->url->username, evt->request->from->url->host, evt->request->from->url->port);//old
//                    osip_message_t * request = create_request((char*)_client_sip_id.c_str(), (char*)_server_ip.c_str(), (char*)std::to_string(_server_port).c_str());
//                    osip_message_t * request = create_request(evt->request->from->url->username, evt->request->from->url->host, evt->request->from->url->port);
//                    osip_message_t * request = create_request((char*)_server_sip_id.c_str(), (char*)_server_ip.c_str(), (char*)std::to_string(_server_port).c_str());
                    if (request != NULL){


//                        char* id_tmp = (char*)malloc(20);
//                        memset(id_tmp, 0, 20);
//                        sprintf(id_tmp, _server_sip_id.c_str());
//                        request->req_uri->username = id_tmp;
                        osip_message_set_content_type(request,"Application/MANSCDP+xml");
                        osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));
                        send_request(request);
                    }
                    else
                    {
                        printf("create_request failed at send back record info\n");
                    }
                }

            }
            else if("Alarm" == cmd){
                stringstream ss;
                ss << "<?xml version=\"1.0\"?>\r\n";
                ss << "<Notify>\r\n";
                ss << "<CmdType>Alarm</CmdType>\r\n";
                ss << "<SN>" << get_sn() << "</SN>\r\n";
                ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";

                ss << "<DeviceID>" << "12345678" << "</DeviceID>\r\n";
                ss << "<AlarmPriority>4</AlarmPriority>\r\n";
                ss << "<AlarmMethod>2</AlarmMethod>\r\n";
                ss << "<AlarmTime>2009-12-04T16:23:32</AlarmTime>\r\n";
                ss << "<AlarmDescription>alarm discription</AlarmDescription>\r\n";
                ss << "<Info>\r\n";
                ss << "<AlarmType>1</AlarmType>\r\n";
                ss << "</Info>\r\n";

                ss << "</Notify>\r\n";

                osip_message_t * request = create_request();
                if (request != NULL){
                    osip_message_set_content_type(request,"Application/MANSCDP+xml");
                    osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));
                    cout << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>> send alarm subscription\n" << ss.str().c_str() << endl;
                    send_request(request);
                }
            }
            else if("AllSpanConfig" == cmd){
                stringstream ss;
                ss << "<?xml version=\"1.0\"?>\r\n";
                ss << "<Response>\r\n";
                ss << "<CmdType>ConfigDownload</CmdType>\r\n";
                ss << "<SN>" << get_sn() << "</SN>\r\n";
                ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";

                ss << "<SumNum>1</SumNum>\r\n";
                ss << "<AllSpanConfig Num=\"1\">\r\n";
                ss << "<Item>\r\n";
                ss << "<Name>Config1</Name>\r\n";
                ss << "<StartTime>2021-08-01T00:00:00</StartTime>\r\n";
                ss << "<EndTime>2035-12-31T12:00:00</EndTime>\r\n";
                ss << "<SpanStatus>ON </SpanStatus>\r\n";
                ss << "<StoreStatus>TRUE</StoreStatus>\r\n";
                ss << "<DeviceList Num=\"16\">\r\n";

                for(int i=0; i<16; i++)
                {
                    ss << "<Item>\r\n";
                    ss << "<DeviceID>" << conf.camera_sip[i].data() << "</DeviceID>\r\n";
                    ss << "<StreamName>Stream1</StreamName>\r\n";
                    ss << "<VideoFormat>2</VideoFormat>\r\n";
                    ss << "<AudioFormat>1</AudioFormat>\r\n";
                    ss << "<EncodingName>PS</EncodingName>\r\n";
                    ss << "<Resolution>6</Resolution>\r\n";
                    ss << "<FrameRate>25</FrameRate>\r\n";
                    ss << "<BitRateType>1</BitRateType>\r\n";
                    ss << "<VideoBitRate>8000</VideoBitRate>\r\n";
                    ss << "</Item>\r\n";
                }

                ss << "</DeviceList>\r\n";
                ss << "</Item>\r\n";

                ss << "</AllSpanConfig>\r\n";
                ss << "</Response>\r\n";

                osip_message_t * request = create_request();
                if (request != NULL){
                    osip_message_set_content_type(request,"Application/MANSCDP+xml");
                    osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));
                    cout << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>> send AllSpanConfig\n" << ss.str().c_str() << endl;
                    send_request(request);
                }
            }
            else if("SingleSpanConfig" == cmd){

                stringstream ss;
                ss << "<?xml version=\"1.0\"?>\r\n";
                ss << "<Response>\r\n";
                ss << "<CmdType>SingleSpanConfig</CmdType>\r\n";
                ss << "<SN>" << get_sn() << "</SN>\r\n";
                ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";
                ss << "<Result>OK</Result>\r\n";
                ss << "<SumNum>1</SumNum>\r\n";

                ss << "<SpanConfigList, Num=\"1\">\r\n";
                ss << "<Name>Config1</Name>\r\n";
                ss << "<StartTime>2021-08-01T00:00:00</StartTime>\r\n";
                ss << "<EndTime>2035-12-31T12:00:00</EndTime>\r\n";
                ss << "<SpanStatus>ON </SpanStatus>\r\n";
                ss << "<StoreStatus>TRUE</StoreStatus>\r\n";
                ss << "<DeviceList Num=\"16\">\r\n";

                for(int i=0; i<16; i++)
                {
                    ss << "<Item>\r\n";
                    ss << "<DeviceID>" << conf.camera_sip[i].data() << "</DeviceID>\r\n";
                    ss << "<StreamName>Stream1</StreamName>\r\n";
                    ss << "<VideoFormat>2</VideoFormat>\r\n";
                    ss << "<AudioFormat>1</AudioFormat>\r\n";
                    ss << "<EncodingName>PS</EncodingName>\r\n";
                    ss << "<Resolution>6</Resolution>\r\n";
                    ss << "<FrameRate>25</FrameRate>\r\n";
                    ss << "<BitRateType>1</BitRateType>\r\n";
                    ss << "<VideoBitRate>8000</VideoBitRate>\r\n";
                    ss << "</Item>\r\n";
                }

                ss << "</DeviceList>\r\n";
                ss << "</SpanConfigList>\r\n";
                ss << "</Response>\r\n";


                osip_message_t * request = create_request();
                if (request != NULL){
                    osip_message_set_content_type(request,"Application/MANSCDP+xml");
                    osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));
                    cout << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>> send SingleSpanConfig\n" << ss.str().c_str() << endl;
                    send_request(request);
                }
            }
            else if("ConfigDownload" == cmd){
                pugi::xml_node deviceID_node = root_node.child("DeviceID");
                pugi::xml_node ConfigType_node = root_node.child("ConfigType");
                std::string ConfigType_str = ConfigType_node.child_value();

                if(deviceID_node)
                {
                    std::string deviceID = deviceID_node.child_value();
                    if(deviceID != _deviceId)
                    {
                        qDebug() << "111111111 " << deviceID.c_str() << _deviceId.c_str() << body->body;

                        mGB28181ClientEventHandle->onParentMessage(deviceID.c_str(), str_tmp);
                        return;
                    }
                }


                stringstream ss;

                if(ConfigType_str == "BasicParam")
                {
                    ss << "<?xml version=\"1.0\" encoding=\"GB2312\"?>\r\n";
                    ss << "<Response>\r\n";
                    ss << "<CmdType>ConfigDownload</CmdType>\r\n";
                    ss << "<SN>" << sn_node.child_value() << "</SN>\r\n";
                    ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";
                    ss << "<Result>" << "OK" << "</Result>\r\n";

                    ss << "<BasicParam>\r\n";
                    ss << "<Name>NVR</Name>\r\n";
                    ss << "<SIPServerID>" << _server_sip_id.c_str() << "</SIPServerID>\r\n";
                    ss << "<SIPServerIP>" << _server_ip.c_str() << "</SIPServerIP>\r\n";
                    ss << "<SIPServerPort>" << _server_port << "</SIPServerPort>\r\n";
                    ss << "<DomainName>" << _server_sip_realm.c_str() << "</DomainName>\r\n";
                    ss << "<Expiration>3600</Expiration>\r\n";
                    ss << "<HeartBeatInterval>60</HeartBeatInterval>\r\n";
                    ss << "<HeartBeatCount>3</HeartBeatCount>\r\n";
                    ss << "<SIPServerID2>9910002001111</SIPServerID2>\r\n";
                    ss << "<SIPServerIP2>192.168.1.69</SIPServerIP2>\r\n";
                    ss << "<SIPServerPort2>5060</SIPServerPort2>\r\n";
                    ss << "<DomainName>" << _server_sip_realm.c_str() << "</DomainName>\r\n";
                    ss << "</BasicParam>\r\n";

                    ss << "</Response>\r\n";

                }
                else if(ConfigType_str == "VideoParamConfig")
                {
                    ss << "<?xml version=\"1.0\" encoding=\"GB2312\"?>\r\n";
                    ss << "<Response>\r\n";
                    ss << "<CmdType>ConfigDownload</CmdType>\r\n";
                    ss << "<SN>" << sn_node.child_value() << "</SN>\r\n";
                    ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";
                    ss << "<Result>" << "OK" << "</Result>\r\n";

                    ss << "<VideoParamConfig Num=\"1\">\r\n";
                    ss << "<Item>\r\n";
                    ss << "<StreamName>Stream1</StreamName>\r\n";
                    ss << "<VideoFormat>2</VideoFormat>\r\n";
                    ss << "<Resolution>5</Resolution>\r\n";
                    ss << "<FrameRate>25</FrameRate>\r\n";
                    ss << "<GOPSize>30</GOPSize>\r\n";
                    ss << "<BitRateType>1</BitRateType>\r\n";
                    ss << "<VideoBitRate>8000</VideoBitRate>\r\n";
                    ss << "<AutoMultiCast>FALSE</AutoMultiCast>\r\n";
                    ss << "<MultiCastIPAddress>225.10.12.12</MultiCastIPAddress>\r\n";
                    ss << "<MultiCastPort>60000</MultiCastPort>\r\n";
                    ss << "<MainStream>FALSE</MainStream>\r\n";
                    ss << "</Item>\r\n";
                    ss << "</VideoParamConfig>\r\n";
                    ss << "</Response>\r\n";
                }
                else if(ConfigType_str == "AllSpanConfig")
                {
                    ss << "<?xml version=\"1.0\"?>\r\n";
                    ss << "<Response>\r\n";
                    ss << "<CmdType>ConfigDownload</CmdType>\r\n";
                    ss << "<SN>" << get_sn() << "</SN>\r\n";
                    ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";

                    ss << "<SumNum>1</SumNum>\r\n";
                    ss << "<AllSpanConfig Num=\"1\">\r\n";
                    ss << "<Item>\r\n";
                    ss << "<Name>Config1</Name>\r\n";
                    ss << "<StartTime>2021-08-01T00:00:00</StartTime>\r\n";
                    ss << "<EndTime>2035-12-31T12:00:00</EndTime>\r\n";
                    ss << "<SpanStatus>ON </SpanStatus>\r\n";
                    ss << "<StoreStatus>TRUE</StoreStatus>\r\n";
                    ss << "<DeviceList Num=\"16\">\r\n";

                    for(int i=0; i<16; i++)
                    {
                        ss << "<Item>\r\n";
                        ss << "<DeviceID>" << conf.camera_sip[i].data() << "</DeviceID>\r\n";
                        ss << "<StreamName>Stream1</StreamName>\r\n";
                        ss << "<VideoFormat>2</VideoFormat>\r\n";
                        ss << "<AudioFormat>1</AudioFormat>\r\n";
                        ss << "<EncodingName>PS</EncodingName>\r\n";
                        ss << "<Resolution>6</Resolution>\r\n";
                        ss << "<FrameRate>25</FrameRate>\r\n";
                        ss << "<BitRateType>1</BitRateType>\r\n";
                        ss << "<VideoBitRate>8000</VideoBitRate>\r\n";
                        ss << "</Item>\r\n";
                    }

                    ss << "</DeviceList>\r\n";
                    ss << "</Item>\r\n";

                    ss << "</AllSpanConfig>\r\n";
                    ss << "</Response>\r\n";
                }
                else if(ConfigType_str == "SingleSpanConfig")
                {
                    ss << "<?xml version=\"1.0\"?>\r\n";
                    ss << "<Response>\r\n";
                    ss << "<CmdType>SingleSpanConfig</CmdType>\r\n";
                    ss << "<SN>" << get_sn() << "</SN>\r\n";
                    ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";
                    ss << "<Result>OK</Result>\r\n";
                    ss << "<SumNum>1</SumNum>\r\n";

                    ss << "<SpanConfigList, Num=\"1\">";
                    ss << "<Name>Config1</Name>\r\n";
                    ss << "<StartTime>2021-08-01T00:00:00</StartTime>\r\n";
                    ss << "<EndTime>2035-12-31T12:00:00</EndTime>\r\n";
                    ss << "<SpanStatus>ON </SpanStatus>\r\n";
                    ss << "<StoreStatus>TRUE</StoreStatus>\r\n";
                    ss << "<DeviceList Num=\"16\">\r\n";

                    for(int i=0; i<16; i++)
                    {
                        ss << "<Item>\r\n";
                        ss << "<DeviceID>" << conf.camera_sip[i].data() << "</DeviceID>\r\n";
                        ss << "<StreamName>Stream1</StreamName>\r\n";
                        ss << "<VideoFormat>2</VideoFormat>\r\n";
                        ss << "<AudioFormat>1</AudioFormat>\r\n";
                        ss << "<EncodingName>PS</EncodingName>\r\n";
                        ss << "<Resolution>6</Resolution>\r\n";
                        ss << "<FrameRate>25</FrameRate>\r\n";
                        ss << "<BitRateType>1</BitRateType>\r\n";
                        ss << "<VideoBitRate>8000</VideoBitRate>\r\n";
                        ss << "</Item>\r\n";
                    }

                    ss << "</DeviceList>\r\n";
                    ss << "</SpanConfigList>\r\n";
                    ss << "</Response>\r\n";
                }

                osip_message_t * request = create_request();
                if (request != NULL){
                    osip_message_set_content_type(request,"Application/MANSCDP+xml");
                    osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));
                    cout << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>> send ConfigDownload info\n" << ss.str().c_str() << endl;
                    send_request(request);
                }
            }

        }
        if ("Control" == root_name){
            int device_num = mGB28181ClientEventHandle->onGetDeviceNodeNum();
            printf("all onGetDeviceNodeNum = %d\n", device_num);
            pugi::xml_node cmd_node = root_node.child("CmdType");
            if (!cmd_node) {
                std::cout << "CmdType node get failed" << endl;
                return;
            }
            pugi::xml_node sn_node = root_node.child("SN");
            std::string cmd = cmd_node.child_value();

            if("DeviceConfig" == cmd){
                pugi::xml_node deviceID_node = root_node.child("DeviceID");
                if(deviceID_node)
                {
                    std::string deviceID = deviceID_node.child_value();
                    if(deviceID != _deviceId)
                    {
                        qDebug() << "111111111 " << deviceID.c_str() << _deviceId.c_str() << body->body;

                        mGB28181ClientEventHandle->onParentMessage(deviceID.c_str(), str_tmp);
                        return;
                    }
                }

                pugi::xml_node SIPServerID_node = root_node.child("SIPServerID");
                std::string SIPServerID = SIPServerID_node.child_value();

                pugi::xml_node SIPServerIP_node = root_node.child("SIPServerIP");
                std::string SIPServerIP = SIPServerIP_node.child_value();

                pugi::xml_node SIPServerPort_node = root_node.child("SIPServerPort");
                std::string SIPServerPort = SIPServerPort_node.child_value();

                pugi::xml_node DomainName_node = root_node.child("DomainName");
                std::string DomainName = DomainName_node.child_value();

                pugi::xml_node Expiration_node = root_node.child("Expiration");
                std::string Expiration = Expiration_node.child_value();

                pugi::xml_node HeartBeatInterval_node = root_node.child("HeartBeatInterval");
                std::string HeartBeatInterval = HeartBeatInterval_node.child_value();

                pugi::xml_node HeartBeatCount_node = root_node.child("HeartBeatCount");
                std::string HeartBeatCount = HeartBeatCount_node.child_value();


                stringstream ss;
                ss << "<?xml version=\"1.0\" encoding=\"GB2312\"?>\r\n";
                ss << "<Response>\r\n";
                ss << "<CmdType>ConfigDownload</CmdType>\r\n";
                ss << "<SN>" << sn_node.child_value() << "</SN>\r\n";
                ss << "<DeviceID>" << _deviceId.c_str() << "</DeviceID>\r\n";
                ss << "<Result>" << "OK" << "</Result>\r\n";
                ss << "</Response>\r\n";

                osip_message_t * request = create_request();
                if (request != NULL){
                    osip_message_set_content_type(request,"Application/MANSCDP+xml");
                    osip_message_set_body(request,ss.str().c_str(),strlen(ss.str().c_str()));
                    cout << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>> send DeviceConfig info\n" << ss.str().c_str() << endl;
                    send_request(request);
                }
            }
            else if("DeviceControl" == cmd){
                pugi::xml_node deviceID_node = root_node.child("DeviceID");
                if(deviceID_node)
                {
                    std::string deviceID = deviceID_node.child_value();
                    if(deviceID != _deviceId)
                    {
                        qDebug() << "111111111 " << deviceID.c_str() << _deviceId.c_str() << body->body;

                        mGB28181ClientEventHandle->onParentMessage(deviceID.c_str(), str_tmp);
                        return;
                    }
                }
            }

        }
    }
    else if (MSG_IS_BYE(evt->request)) {
        printf("<<<<<<<<<<<<<<<<<<<<<<<<<<<<< get message bye\n");
    }
    else{
        printf("message type is other\n");
    }
}

void Device::handler_call_ok(eXosip_event_t * evt){
    cout << "recv ack  start push stream" << endl;
//    printf("cid %d, did %d\n", evt->cid, evt->did);
//    _callId = evt->cid;
//    _dialogId = evt->did;
//    if(_net_client != nullptr){
//        _net_client->release();
//        delete _net_client;
//        _net_client  = nullptr;
//    } else{
//        build_net_client();
////        _push_stream_thread = std::make_shared<std::thread>(&Device::push_task, this);
////        _push_stream_thread->detach();
//    }
}

void Device::handler_call_close(eXosip_event_t * evt){
    _callId = -1;
	_dialogId = -1;
    printf("message is call close\n");

//    if(invite_type==1)
//        mGB28181ClientEventHandle->onParentBye(evt->request->req_uri->username);

//    usleep(100*1000);
//    strcpy(m_call_id_number,osip_call_id_get_number(evt->request->call_id));
//    streamBridge *bridge = getStreamBridge(m_call_id_number);
//    if(bridge)
//    {
//        bridge->stop();
//        printf("set bridge null %s, %p\n", m_call_id_number, bridge);
//        while(!bridge->is_release_ready)
//            usleep(100);
//        delete bridge;
//        setStreamBridgeNull(m_call_id_number);
//    }
}


void Device::handler_call_invite(eXosip_event_t * evt){
    cout << "call" << endl;
	//解析sdp
	osip_body_t* sdp_body = NULL;
    osip_header_t* subject_body = NULL;
    osip_message_get_subject(evt->request, 0, &subject_body);
	osip_message_get_body(evt->request, 0, &sdp_body);
	if (sdp_body != NULL) {
		printf("request >>> \n%s", sdp_body->body);
	}
	else {
		std::cout << "sdp error" << endl;
		return;
	}

//    osip_from_get_tag(evt->request->from, &tag_from);
//    osip_to_get_tag(evt->request->to, &tag_to);

    if(subject_body != NULL)
    {
        memcpy(m_subject_id, subject_body->hvalue, 13);
        printf("request subject body: %s, subject id: %s\n", subject_body->hvalue, m_subject_id);
        m_subject_channel = -1;
        for(int i=0; i<16; i++)
        {
            if(0 == strcmp(conf.camera_sip[i].data(), m_subject_id))
                m_subject_channel = i;
        }
    }

	sdp_message_t *sdp = NULL;

	if (OSIP_SUCCESS != sdp_message_init(&sdp)) {
		cout << "sdp_message_init failed" << endl;
		return;
	}

    int res = sdp_message_parse(sdp, sdp_body->body);
    res = 0;

	if (OSIP_SUCCESS != res) {
		cout << "sdp_message_parse failed , sdp errorno : " << res << endl;
		return;
	}


	sdp_connection_t* connect = eXosip_get_video_connection(sdp);
    sdp_media_t* media = eXosip_get_video_media(sdp);
    sdp_media_t* audio_sdp = eXosip_get_audio_media(sdp);
    sdp_media_t* video_sdp = eXosip_get_video_media(sdp);

    char *time_start_str = sdp_message_t_start_time_get(sdp, 0);
    char *time_end_str = sdp_message_t_stop_time_get(sdp, 0);
    char *device_id = sdp_message_u_uri_get(sdp);
    int time_start_int = atoi(time_start_str);
    int time_end_int = atoi(time_end_str);



    QDateTime dateTime;
    printf("find record start time: %s, %d\n", dateTime.fromTime_t(time_start_int).toString("yyyy-MM-dd hh:mm:ss[:zzz]").toLatin1().data(), time_start_int);
    printf("find record stop  time: %s, %d\n", dateTime.fromTime_t(time_end_int).toString("yyyy-MM-dd hh:mm:ss[:zzz]").toLatin1().data(), time_end_int);

    printf("condition sip id: %s\n", device_id);
    memset(_record_name, 0, 256);
    QList <t_record_info> list_tmp;

    if(time_start_int != 0)
    {
        mutex_file_list.lock();
        foreach (t_record_info info, record_list)
        {
            if(0==strncmp(conf.camera_sip[info.channel-1].data(), device_id, 13))
            {
                printf("%s %s %s\n", info.file_name, conf.camera_sip[info.channel-1].data(), device_id);
                printf("find_start:%d, find_stop:%d, file_start:%d, file_stop:%d, offset_start:%d\n", time_start_int, time_end_int, info.start_time, info.stop_time, info.start_time-time_start_int);
                printf("%d %d %d\n", info.start_time<time_end_int , info.start_time>=time_start_int , (0==strncmp(conf.camera_sip[info.channel-1].data(), device_id, 13)));
                printf("%s %s, %d\n", conf.camera_sip[info.channel-1].data(), device_id, info.channel-1);
            }
            //--------f.start---------
            if(info.start_time<time_end_int && info.start_time>=time_start_int && (0==strncmp(conf.camera_sip[info.channel-1].data(), device_id, 13)))
            {
                list_tmp.push_back(info);
                printf("find a record, a: %s\n", info.file_name);
            }
            //--------f.end---------
            else if(info.stop_time<=time_end_int && info.stop_time>time_start_int && (0==strncmp(conf.camera_sip[info.channel-1].data(), device_id, 13)))
            {
                list_tmp.push_back(info);
                printf("find a record, b: %s\n", info.file_name);
            }
            // f.start--------f.end
            else if(info.start_time<time_start_int && info.stop_time>time_end_int && (0==strncmp(conf.camera_sip[info.channel-1].data(), device_id, 13)))
            {
                list_tmp.push_back(info);
                printf("find a record, c: %s\n", info.file_name);
            }
        }
        mutex_file_list.unlock();

        if(list_tmp.size())
        {
            strcpy(_record_name, list_tmp.at(0).file_name);
            time_long_download = time_end_int-time_start_int;
            time_offset_download = time_start_int - list_tmp.at(0).start_time;
            if(time_offset_download < 0)
                time_offset_download = 0;
        }

    }


//    _target_ip = sdp->o_addr;
    strcpy(_target_ip, sdp->o_addr);
    _target_port = atoi(video_sdp->m_port);
	char* protocol = media->m_proto;
	_is_tcp = strstr(protocol, "TCP");


	int ssrc = 0;
	char  ssrc_c[40] = { 0 };
	char* ssrc_address = strstr(sdp_body->body, "y=");
	if (ssrc_address) {
		char* end_address = strstr(ssrc_address, "\r\n");
		size_t length = end_address - ssrc_address;
		memcpy(ssrc_c, ssrc_address + 2, length + 1);
		ssrc = std::atoi(ssrc_c);
		_ssrc = ssrc;
	}

	//发送200_ok
	_listen_port = get_port();
	char port[10];
	snprintf(port, 10, "%d", _listen_port);

	stringstream ss;

    try{
    ss << "v=0\r\n";
    ss << "o=" << sdp->o_username << " 0 0 IN IP4 " << sdp->o_addr << "\r\n";
    ss << "s=" << sdp->s_name << "\r\n";
    ss << "c=IN IP4 " << sdp->o_addr << "\r\n";
    ss << "t=" << time_start_str << " " << time_end_str << "\r\n";

	if (!_is_tcp) {
        ss << "m=video " << video_sdp->m_port << " TCP/RTP/AVP 96\r\n";
	}
	else {
        ss << "m=video " << video_sdp->m_port << " RTP/AVP 96\r\n";
	}

	ss << "a=sendonly\r\n";
	ss << "a=rtpmap:96 PS/90000\r\n";
	ss << "y=" << _ssrc << "\r\n";
	ss << "f=" << "\r\n";
    }catch(const std::exception& e){
        std::cout << "catch a error: " << e.what() << std::endl;
    }

    string sdp_str = ss.str();

	size_t size = sdp_str.size();

	osip_message_t* message = evt->request;
	int status = eXosip_call_build_answer(_sip_context, evt->tid, 200, &message);


	if (status != 0) {
		return;
	}

	osip_message_set_content_type(message, "APPLICATION/SDP");
	osip_message_set_body(message, sdp_str.c_str(), sdp_str.size());

	eXosip_call_send_answer(_sip_context, evt->tid, 200, message);
    printf(">>>>>>>>>>>>>>>>> eXosip_call_send_answer\n");

    osip_from_get_tag(message->from, &tag_from);
    osip_to_get_tag(message->to, &tag_to);
    tag_from_value = strdup(tag_from->gvalue);
    tag_to_value = strdup(tag_to->gvalue);
    printf("invite call send answer, tag from %s\n", tag_from->gvalue);
    printf("invite call send answer, tag to %s\n", tag_to->gvalue);

	std::cout << "reply sdp " << sdp_str.c_str() << endl;

    printf("sdp_body ========= \n%s\n", sdp_body->body);

    streamBridge* bridge;
    strcpy(m_call_id_number,osip_call_id_get_number(evt->request->call_id));
    if(getStreamBridge(m_call_id_number))
        return;

printf("================ %s\n", sdp->s_name);
//    mGB28181ClientEventHandle->onParentMessage(evt->request->req_uri->username, sdp_body->body);
    if(strcmp(sdp->s_name, "Play")==0)
    {
        printf("start play\n");
        invite_type = 1;
        stream_type_out = 1;

        memset(m_call_id_number,0,128);
        strcpy(m_call_id_number,osip_call_id_get_number(evt->request->call_id));

        if(evt->request->call_id->host)
            strcpy(m_call_id_host, osip_call_id_get_host(evt->request->call_id));
        else
            strcpy(m_call_id_host, "host_defalut");

        bool stat = mGB28181ClientEventHandle->isDeviceOnline(evt->request->req_uri->username);
        printf("device %s online status is %d\n", evt->request->req_uri->username, stat);

        if(!stat)
        {
            printf("stop play\n");
            return;
        }

        bridge = createStreamBridge();
        if(!bridge)
            return;

        printf("send invite message to parent, %s\n", evt->request->req_uri->username);
        mGB28181ClientEventHandle->onParentInvite(evt->request->req_uri->username);

        bridge->setCallTarget(evt->request->req_uri->username);
        bridge->setContact(_target_ip,_target_port);
        bridge->setInviteType(1,1);
        bridge->setLocalIP((char*)_local_ip.c_str(), _local_port);
        bridge->setCallID(m_call_id_number, m_call_id_host);
        bridge->setRtpListonPort(MEDIASERVER_RTP_PORT);
        bridge->start();
    }
    else if(strcmp(sdp->s_name, "PlayMulticast")==0)
    {
        printf("start PlayMulticast\n");
        invite_type = 1;
        stream_type_out = 2;

        bridge = createStreamBridge();
        if(!bridge)
            return;

        bridge->setCallTarget(evt->request->req_uri->username);
        bridge->setContact(_target_ip,_target_port);
        bridge->setInviteType(2,1);
        bridge->setLocalIP((char*)_local_ip.c_str(), _local_port);
        bridge->setRtpListonPort(MEDIASERVER_RTP_PORT);
        bridge->start();

        mGB28181ClientEventHandle->onParentInvite(evt->request->req_uri->username);
    }
    else if(strcmp(sdp->s_name, "Playback")==0)
    {
        printf("start playback\n");
        invite_type = 2;
        time_interval = TIME_25_FRAME;
//        pushRecordStream();

        if(strlen(_record_name) < 10)
        {
            printf("find no record, stop playback\n");
            return;
        }

        bridge = createStreamBridge();
        if(!bridge)
            return;

        memset(m_call_id_number,0,128);
        strcpy(m_call_id_number,osip_call_id_get_number(evt->request->call_id));

        if(evt->request->call_id->host)
            strcpy(m_call_id_host, osip_call_id_get_host(evt->request->call_id));
        else
            strcpy(m_call_id_host, "host_defalut");

        bridge->_nalu_playback->setVideoList(list_tmp);
        bridge->setCallTarget(evt->request->req_uri->username);
        bridge->setRecordName(_record_name);
        bridge->setContact(_target_ip,_target_port);
        bridge->setInviteType(1,2);
        bridge->setLocalIP((char*)_local_ip.c_str(), _local_port);
        bridge->setCallID(m_call_id_number, m_call_id_host);
        bridge->setPause(false);
        bridge->setPlaybackTime(time_offset_download, time_long_download);
        bridge->start();


        printf("Playback call id number: %s, host: %s\n",m_call_id_number, m_call_id_host);
        printf("_target_ip=%s ,_target_port=%d\n", _target_ip,_target_port);

    }
    else if(strcmp(sdp->s_name, "Download")==0)
    {
        printf("start download\n");
        invite_type = 3;

//        pushRecordStream();

        bridge = createStreamBridge();
        if(!bridge)
            return;

        rtpParse(sdp_body->body);

        memset(m_call_id_number,0,128);
        strcpy(m_call_id_number,osip_call_id_get_number(evt->request->call_id));

        if(evt->request->call_id->host)
            strcpy(m_call_id_host, osip_call_id_get_host(evt->request->call_id));
        else
            strcpy(m_call_id_host, "host_defalut");


        bridge->_nalu_playback->setVideoList(list_tmp);
        bridge->setCallTarget(evt->request->req_uri->username);
        bridge->setRecordName(_record_name);
        bridge->setContact(_target_ip,_target_port);
        bridge->setInviteType(1,3);
        bridge->setTimeInterval(rtp_opt.downloadspeed);
        bridge->setLocalIP((char*)_local_ip.c_str(), _local_port);
        bridge->setCallID(m_call_id_number, m_call_id_host);
        bridge->setPause(false);
        bridge->setPlaybackTime(time_offset_download, time_long_download);
        bridge->start();

//        pushRecordStream();
    }

//    mGB28181ClientEventHandle->onParentInvite("34020000001320041041");
    //judge request ipc or record
}

int Device::presence_service_get_xml_document(char *buf, int buf_size, int ss_status,
                                  int online_status, char *contact_info)
{
    char localip[128];

//    am_network_guess_ip(AF_INET, localip, 128);
    strcpy(localip, _local_ip.c_str());

    if (ss_status != EXOSIP_SUBCRSTATE_ACTIVE || contact_info == NULL || contact_info == '\0') {	/* mandatory! */
        return 0;				/* don't need a body? */
    }

    if (online_status == EXOSIP_NOTIFY_ONLINE) {
        snprintf(buf, buf_size, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\
<presence xmlns=\"urn:ietf:params:xml:ns:pidf\"\n\
          entity=\"%s\">\n\
<tuple id=\"sg89ae\">\n\
<status>\n\
<basic>open</basic>\n\
</status>\n\
<contact priority=\"0.8\">%s</contact>\n\
<note>online</note\n\
</tuple>\n\
</presence>", contact_info,
                 contact_info);
    } else if (online_status == EXOSIP_NOTIFY_BUSY) {
        snprintf(buf, buf_size, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\
<presence xmlns=\"urn:ietf:params:xml:ns:pidf\"\n\
          xmlns:es=\"urn:ietf:params:xml:ns:pidf:status:rpid-status\"\n\
          entity=\"%s\">\n\
<tuple id=\"sg89ae\">\n\
<status>\n\
<basic>open</basic>\n\
<es:activities>\n\
  <es:activity>busy</es:activity>\n\
</es:activities>\n\
</status>\n\
<contact priority=\"0.8\">%s</contact>\n\
<note>busy</note\n\
</tuple>\n\
</presence>", contact_info,
                 contact_info);
    } else if (online_status == EXOSIP_NOTIFY_BERIGHTBACK) {
        snprintf(buf, buf_size, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\
<presence xmlns=\"urn:ietf:params:xml:ns:pidf\"\n\
          xmlns:es=\"urn:ietf:params:xml:ns:pidf:status:rpid-status\"\n\
          entity=\"%s\">\n\
<tuple id=\"sg89ae\">\n\
<status>\n\
<basic>open</basic>\n\
<es:activities>\n\
  <es:activity>in-transit</es:activity>\n\
</es:activities>\n\
</status>\n\
<contact priority=\"0.8\">%s</contact>\n\
<note>be right back</note\n\
</tuple>\n\
</presence>", contact_info,
                 contact_info);
    } else if (online_status == EXOSIP_NOTIFY_AWAY) {
        snprintf(buf, buf_size, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\
<presence xmlns=\"urn:ietf:params:xml:ns:pidf\"\n\
          xmlns:es=\"urn:ietf:params:xml:ns:pidf:status:rpid-status\"\n\
          entity=\"%s\">\n\
<tuple id=\"sg89ae\">\n\
<status>\n\
<basic>open</basic>\n\
<es:activities>\n\
  <es:activity>away</es:activity>\n\
</es:activities>\n\
</status>\n\
<contact priority=\"0.8\">%s</contact>\n\
<note>away</note\n\
</tuple>\n\
</presence>", contact_info,
                 contact_info);
    } else if (online_status == EXOSIP_NOTIFY_ONTHEPHONE) {
        snprintf(buf, buf_size, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\
<presence xmlns=\"urn:ietf:params:xml:ns:pidf\"\n\
          xmlns:es=\"urn:ietf:params:xml:ns:pidf:status:rpid-status\"\n\
          entity=\"%s\">\n\
<tuple id=\"sg89ae\">\n\
<status>\n\
<basic>open</basic>\n\
<es:activities>\n\
  <es:activity>on-the-phone</es:activity>\n\
</es:activities>\n\
</status>\n\
<contact priority=\"0.8\">%s</contact>\n\
<note>on the phone</note\n\
</tuple>\n\
</presence>", contact_info,
                 contact_info);
    } else if (online_status == EXOSIP_NOTIFY_OUTTOLUNCH) {
        snprintf(buf, buf_size, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\
<presence xmlns=\"urn:ietf:params:xml:ns:pidf\"\n\
          xmlns:es=\"urn:ietf:params:xml:ns:pidf:status:rpid-status\"\n\
          entity=\"%s\">\n\
<tuple id=\"sg89ae\">\n\
<status>\n\
<basic>open</basic>\n\
<es:activities>\n\
  <es:activity>meal</es:activity>\n\
</es:activities>\n\
</status>\n\
<contact priority=\"0.8\">%s</contact>\n\
<note>out to lunch</note\n\
</tuple>\n\
</presence>", contact_info,
                 contact_info);
    } else {
        /* */
        snprintf(buf, buf_size, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\
<presence xmlns=\"urn:ietf:params:xml:ns:pidf\"\n\
xmlns:es=\"urn:ietf:params:xml:ns:pidf:status:rpid-status\"\n\
entity=\"%s\">\n%s", contact_info,
                 "<tuple id=\"sg89ae\">\n\
<status>\n\
<basic>closed</basic>\n\
<es:activities>\n\
  <es:activity>permanent-absence</e:activity>\n\
</es:activities>\n\
</status>\n\
</tuple>\n\
\n</presence>\n");
    }

    return 0;
}

/*
// 生成一个PAT的TS包
void Device::gen_pat_ts_packet(char *pkt, TsProgramInfo *pi)
{
    // TS流ID目前取固定值
    uint16_t PID = TS_STREAM_ID;

    // 计算PAT长度
    int pat_len = sizeof(pat_section) + pi->program_num * sizeof(pat_map_array) + 4;
    int pat_section_len = 5 + pi->program_num * sizeof(pat_map_array) + 4;

    // 生成TS头，找到PAT开始写的位置，PSI的TSPID为0
    int start_pos = gen_ts_packet_header(pkt, 0, pat_len + 1);

    char *pointer_field;
    pat_section *pat;
    pat_map_array *map;
    uint8_t *crc32ch;
    uint32_t crc32;
    int i;

    set_ts_header_counter(pkt, pi->pat_pmt_counter);
    // pointer_field
    pointer_field = (char *)&pkt[start_pos];
    start_pos += 1;
    *pointer_field = 0;

    // pat section
    pat = (pat_section *)&pkt[start_pos];
    start_pos += sizeof(pat_section);
    pat->table_id = 0x00;
    pat->section_syntax_indicator = 1;
    pat->zero = 0;
    pat->reserved1 = 3;
    pat->section_length_high4 = (uint8_t)(pat_section_len >> 8) & 0x0f;
    pat->section_length_low8 = (uint8_t)pat_section_len;
    pat->transport_stream_id_high8 = (uint8_t)(PID >> 8);
    pat->transport_stream_id_low8 = (uint8_t)PID;
    pat->reserved2 = 3;
    pat->version_number = 0;
    pat->current_next_indicator = 1;
    pat->section_number = 0x00;
    pat->last_section_number = 0x00;

    // pat program map arrays
    map = (pat_map_array *)&pkt[start_pos];
    start_pos += pi->program_num * sizeof(pat_map_array);
    for (i = 0; i < pi->program_num; i++)
    {
        int program_number = i + 1;
        // PMT-PID必须与后面的PMT中一致
        int pmt_id = get_ts_pmt_id(program_number);
        map[i].program_number_high8 = (uint8_t)(program_number >> 8);
        map[i].program_number_low8 = (uint8_t)program_number;
        map[i].reserved = 7;
        map[i].program_map_PID_high5 = (uint8_t)(pmt_id >> 8) & 0x1f;
        map[i].program_map_PID_low8 = (uint8_t)pmt_id;
    }

    // crc32
    crc32ch = (uint8_t *)&pkt[start_pos];
    start_pos += 4;
    crc32 = CRC_encode((uint8_t *)pat, pat_len - 4);
    crc32ch[0] = (uint8_t)(crc32 >> 24);
    crc32ch[1] = (uint8_t)(crc32 >> 16);
    crc32ch[2] = (uint8_t)(crc32 >> 8);
    crc32ch[3] = (uint8_t)crc32;
}

// 生成一个PMT的TS包
void Device::gen_pmt_ts_packet(char *pkt, int pno, TsProgramSpec *ps)
{
    // TS-PID取PMT-PID, 必须与PAT中的PMT-PID一致
    int program_number = pno + 1;
    uint16_t PID = get_ts_pmt_id(program_number);

    // 计算PMT长度
    int pmt_len = sizeof(pmt_section) + ps->stream_num * sizeof(pmt_stream_array) + 4;
    int pmt_section_len = 9 + ps->stream_num * sizeof(pmt_stream_array) + 4;

    // 生成TS头，找到PMT开始写的位置
    int start_pos = gen_ts_packet_header(pkt, PID, pmt_len + 1);

    char *pointer_field;
    pmt_section *pmt;
    pmt_stream_array *strm;
    uint8_t *crc32ch;
    uint32_t crc32;
    int i;
    uint16_t PCR_PID = get_ts_stream_id(pno, 0); // 默认基准流ID

    // 设定基准流ID
    if (0 <= ps->key_stream_id && ps->key_stream_id < ps->stream_num)
        PCR_PID = get_ts_stream_id(pno, ps->key_stream_id);

    // pointer_field
    pointer_field = (char *)&pkt[start_pos];
    start_pos += 1;
    *pointer_field = 0;

    // pmt section
    pmt = (pmt_section *)&pkt[start_pos];
    start_pos += sizeof(pmt_section);
    pmt->table_id = 0x02;
    pmt->section_syntax_indicator = 1;
    pmt->zero = 0;
    pmt->reserved1 = 3;
    pmt->section_length_high4 = (uint8_t)(pmt_section_len >> 8) & 0x0f;
    pmt->section_length_low8 = (uint8_t)pmt_section_len;
    pmt->program_number_high8 = (uint8_t)(program_number >> 8);
    pmt->program_number_low8 = (uint8_t)program_number;
    pmt->reserved2 = 3;
    pmt->version_number = 0;
    pmt->current_next_indicator = 1;
    pmt->section_number = 0x00;
    pmt->last_section_number = 0x00;
    pmt->reserved3 = 7;
    pmt->PCR_PID_high5 = (uint8_t)(PCR_PID >> 8) & 0x1f;
    pmt->PCR_PID_low8 = (uint8_t)PCR_PID;
    pmt->reserved4 = 15;
    pmt->program_info_length_high4 = 0;
    pmt->program_info_length_low8 = 0;

    // pmt program map arrays
    strm = (pmt_stream_array *)&pkt[start_pos];
    start_pos += ps->stream_num * sizeof(pmt_stream_array);
    for (i = 0; i < ps->stream_num; i++)
    {
        // 实体流PID必须与后面实体流的TS-PID相同
        uint16_t elementary_PID = get_ts_stream_id(pno, i);
        strm[i].stream_type = ps->stream[i].type;
        strm[i].reserved1 = 7;
        strm[i].elementary_PID_high5 = (uint8_t)(elementary_PID >> 8) & 0x1f;
        strm[i].elementary_PID_low8 = (uint8_t)elementary_PID;
        strm[i].reserved2 = 15;
        strm[i].ES_info_length_high4 = 0;
        strm[i].ES_info_length_low8 = 0;
    }

    // crc32
    crc32ch = (uint8_t *)&pkt[start_pos];
    start_pos += 4;
    crc32 = CRC_encode((uint8_t *)pmt, pmt_len - 4);
    crc32ch[0] = (uint8_t)(crc32 >> 24);
    crc32ch[1] = (uint8_t)(crc32 >> 16);
    crc32ch[2] = (uint8_t)(crc32 >> 8);
    crc32ch[3] = (uint8_t)crc32;
}

//设置TS的连续计数器
void Device::set_ts_header_counter(char* pkt, int counter)
{
    ts_header* header = (ts_header*)pkt;
    header->head.continuity_counter = counter & 0x0f;
}

// 生成一个标准的TS头部
// 目前的实现, 都带adaptation_field
int Device::gen_ts_packet_header(char *pkt, uint16_t PID, int payload_len)
{
    ts_header *header = (ts_header *)pkt;

    header->head.sync_byte = 0x47;
    header->head.transport_error_indicator = 0;
    header->head.payload_unit_start_indicator = 1;			// 默认含第一包
    header->head.transport_priority = 0;
    header->head.PID_high5 = (uint8_t)(PID >> 8) & 0x1f;
    header->head.PID_low8 = (uint8_t)PID;
    header->head.transport_scrambling_control = 0;
    header->head.adaptation_field_control = 3;				// 固定为3, 表示有自适应区和负载
    header->head.continuity_counter = 0;

    // 自适应区长度根据实际的负载长度调节, 使得填满188个字节
    header->adaptation_field_length = 188 - 4 - 1 - payload_len;

    header->flags.discontinuity_indicator = 0;
    header->flags.random_access_indicator = 0;
    header->flags.elementary_stream_priority_indicator = 0;
    header->flags.PCR_flag = 0;								// 默认无PCR, 后面使用时根据需要构造
    header->flags.OPCR_flag = 0;
    header->flags.splicing_point_flag = 0;
    header->flags.transport_private_data_flag = 0;
    header->flags.adaptation_field_extension_flag = 0;

    // padding
    memset(pkt + 6, 0xff, header->adaptation_field_length - 1);

    return 188 - payload_len;
}

// 确定唯一的PMT PID
uint16_t Device::get_ts_pmt_id(int program_number)
{
    return TS_PMT_ID_BASE + (uint16_t)program_number;
}

// CRC32
uint32_t Device::CRC_encode(uint8_t* data, int len)
{
#define CRC_poly_32 0x04c11db7

    int byte_count=0, bit_count=0;
    uint32_t CRC = 0xffffffff;

    while (byte_count < len)
    {
        if (((uint8_t)(CRC>>31)^(*data>>(7-bit_count++)&1)) != 0)
            CRC = CRC << 1^CRC_poly_32;
        else
            CRC = CRC << 1;

        if (bit_count > 7)
        {
            bit_count = 0;
            byte_count++;
            data++;
        }
    }

    return CRC;
}

// 确定唯一的媒体流PID
uint16_t Device::get_ts_stream_id(int program_number, int stream_number)
{
    return 0x0100 + program_number * MAX_STREAM_NUM + stream_number;
}

*/

streamBridge *Device::createStreamBridge()
{
    for(int i=0; i<STREAM_CALL_NUM; i++)
    {
        if(m_stream_bridge[i]==NULL)
        {
            m_stream_bridge[i] = new streamBridge();
            m_stream_bridge[i]->setParent((char*)this);
            m_stream_bridge[i]->setCallID("", "");
            printf("create bridge ok\n");
            return m_stream_bridge[i];
        }
    }
    printf("create bridge failed\n");
    return NULL;
}

streamBridge *Device::getStreamBridge(char *id)
{
    for(int i=0; i<STREAM_CALL_NUM; i++)
    {
        if(m_stream_bridge[i])
        {
            printf("stream bridge %d id %s, %p\n", i, m_stream_bridge[i]->m_call_id_number, m_stream_bridge[i]);
            if(strcmp(id, m_stream_bridge[i]->m_call_id_number)==0)
                return m_stream_bridge[i];
        }
    }
    return NULL;
}

void Device::removeStreamBridge(char *id)
{
    for(int i=0; i<STREAM_CALL_NUM; i++)
    {
        if(m_stream_bridge[i])
        {
            printf("stream bridge %d id %s, %p\n", i, m_stream_bridge[i]->m_call_id_number, m_stream_bridge[i]);
            if(strcmp(id, m_stream_bridge[i]->m_call_id_number)==0)
                delete m_stream_bridge[i];
        }
    }
}

void Device::setStreamBridgeNull(char *id)
{
    for(int i=0; i<STREAM_CALL_NUM; i++)
    {
        if(m_stream_bridge[i])
        {
            printf("stream bridge %d id %s, %p\n", i, m_stream_bridge[i]->m_call_id_number, m_stream_bridge[i]);
            if(strcmp(id, m_stream_bridge[i]->m_call_id_number)==0)
                m_stream_bridge[i] = NULL;
        }
    }
}
