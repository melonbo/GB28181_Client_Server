#ifndef SIP_MESSAGE_PROCESSOR_H
#define SIP_MESSAGE_PROCESSOR_H

#include <stdio.h>
#include <string>
#include <list>
#include <map>
#include <thread>
extern "C"{
#include "eXosip2/eXosip.h"
}

#include "types.h"
#include "Device/CameraDevice.h"

class SipMessageEventHandler;

class SipMessageProcessor
{
public:
    SipMessageProcessor();

    /**
     * @brief setEventHandle 设置回调函数
     * @param handle
     */
    void setEventHandle(const SipMessageEventHandler *handle){mEventHandler = (SipMessageEventHandler *)handle;}

    /**
     * @brief setLocalIp 设置本地IP（此IP用于与相机交互时，写在source里面的IP）
     * @param ip
     * @param port
     */
    void setLocalIp(const char *ip, const int &port);

    /**
     * @brief setLocalDomainInfo 设置本级域信息（本级 SIP 编号 / 鉴权密码 / realm）
     * @param sipId    [in] 本级 SIP 编号
     * @param passwd   [in] 注册鉴权密码
     * @param realm    [in] SIP 摘要鉴权域
     */
    void setLocalDomainInfo(const char *sipId, const char *passwd, const char *realm);
    void setParentServerInfo(char *sip, char* ip, int port);

    void start();
    void stop();
    void stopRtpReceiver(int id);
    void doSendCatalog(const CameraDevice &device);
    void doSendDeviceInfo(const CameraDevice &device);
    void doSendDeviceStatus(const CameraDevice &device);
    void doSendRecordInfo(const CameraDevice &device);
    void doSendDeviceConfigBasic(const CameraDevice &device);
    void doSendDeviceConfigVideo(const CameraDevice &device);
    void doSendInvitePlay(const VideoChannel *channelNode);
    void doSendInvitePlay(const CameraDevice &device);
    void doSendFinishPlay(const VideoChannel *channelNode);
    void doSendParentMessage(CameraDevice &device, const char *msgBody);
    void doSendParentMessage(const char *device, const char *msgBody);
    void doSendParentCatalog(CameraDevice &device);
    void doSendBye(CameraDevice &device);
    void doSendBye(char *device_id);

    struct{
        char sip_id[20];
        int cid;
        int did;
    }session_id[16];

    std::list<CameraDevice> getDeviceList(){return mDeviceList;}

    ///根据ssrc查找对应的videoChannel
    VideoChannel* getVideoChannel(int ssrc);

    std::string m_StartAlarmPriority;
    std::string m_EndAlarmPriority;
    std::string m_AlarmMethod, m_StartTime, m_EndTime;
    void setAlarmPriority(std::string sa, std::string ea, std::string am, std::string st, std::string et){
        m_StartAlarmPriority=sa;m_EndAlarmPriority=ea;m_AlarmMethod=am;m_StartTime=st;m_EndTime=et;
    }

protected:
    void run(); //线程执行函数

private:
    char PARENT_SERVER_SIP_ID[256];
    char PARENT_SERVER_IP[256];
    int  PARENT_SERVER_PORT;

    char LOCAL_SIP_ID[256];
    char LOCAL_PASSWORD[36];
    char LOCAL_REALM[36];

    char LOCAL_IP[36];
    int LOCAL_PORT;
    int db_item_index;

    int g_register_id;

    int SN = 1;
    int SN_C = 1;
    struct eXosip_t *eCtx;

    int call_cid;
    int call_did;

    bool mIsStop;          //是否收到停止命令
    bool mIsThreadRunning; //现在是否在运行

    std::map<int, VideoChannel*>  mDeviceVideoChannelMap; //rtp invite的ssrc和ChannelNode的映射表
    std::list<CameraDevice> mDeviceList; //设备列表

    void Register401Unauthorized(struct eXosip_t * peCtx, eXosip_event_t *je);
    void RegisterSuccess(struct eXosip_t * peCtx,eXosip_event_t *je);
    void RegisterFailed(struct eXosip_t * peCtx,eXosip_event_t *je);

    void Response(struct eXosip_t * peCtx,eXosip_event_t *je, int value); //答复相机的命令
    void Response403(struct eXosip_t * peCtx,eXosip_event_t *je); //答复403
    void Response200(struct eXosip_t * peCtx,eXosip_event_t *je); //答复200OK

    void ResponseCallAck(struct eXosip_t * peCtx, eXosip_event_t *je);

    int SendQueryCatalog(struct eXosip_t *peCtx , CameraDevice deviceNode); //请求设备目录
    int SendQueryDeviceInfo(struct eXosip_t *peCtx, CameraDevice deviceNode);
    int SendQueryDeviceStatus(struct eXosip_t *peCtx, CameraDevice deviceNode);
    int SendQueryDeviceConfigBasic(struct eXosip_t *peCtx, CameraDevice deviceNode);
    int SendQueryDeviceConfigVideo(struct eXosip_t *peCtx, CameraDevice deviceNode);
    int SendQueryRecordInfo(struct eXosip_t *peCtx, CameraDevice deviceNode);
    int SendParentMessage(struct eXosip_t *peCtx, CameraDevice deviceNode, const char *msgBody);
    int SendParentMessage(eXosip_t *peCtx, const char* deviceId, const char *msgBody);
    void GetParentParam(char* sip_id, char* ip_addr, int *ip_port);

    int eXosip_register(eXosip_t *context,int expires, bool authon);  /*expires/注册消息过期时间，单位为秒*/
    void start_sip_client(struct eXosip_t *eCtx, int expires);
    void heartbeat_task(struct eXosip_t *peCtx, HostDevice deviceNode);

    bool _register_success = false;
    struct HostDevice hostDeviceInfo;

    //请求视频信息，SDP信息
    int SendInvitePlay(struct eXosip_t *peCtx, const VideoChannel *channelNode);
    int SendInvitePlay(struct eXosip_t *peCtx, CameraDevice deviceNode);

    ///设置invite请求结束
    bool setCallFinished(int callId);

    int SendBye(struct eXosip_t *peCtx, CameraDevice deviceNode);
    int SendBye(struct eXosip_t *peCtx, int index);

    ///用于输出到界面上的回调函数
private:
    SipMessageEventHandler *mEventHandler; //回调函数 用于传递信息给界面

    void deviceRegisted(const CameraDevice &device); //设备注册成功
    void deviceUpdate(const CameraDevice &device);   //设备更新，catalog请求返回的设备信息更新
    void receiveMessage(const char *deviceID, const MessageType &type, const char *msgBody);  //接收到消息

};

#endif // SIP_MESSAGE_PROCESSOR_H
