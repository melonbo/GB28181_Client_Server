#ifndef EVENTHANDLE_H
#define EVENTHANDLE_H

#include "types.h"

#include "Device/CameraDevice.h"

// 精简后的事件回调接口：仅保留信令处理（注册/消息/在线查询）所需的方法，
// 已移除视频/ RTP/ 播放相关的媒体回调。
class GB28181ServerEventHandle
{
public:
    virtual void onDeviceRegisted(const CameraDevice &device) = 0; //设备注册成功
    virtual void onDeviceUpdate(const CameraDevice &device) = 0;   //设备更新，catalog请求返回的设备信息更新
    virtual void onReceiveMessage(const char *deviceID, const MessageType &type, const char *msgBody) = 0;  //接收到设备消息
    virtual void onClientMessage(const char *deviceID, const char* content) = 0; //接收到下级消息
    virtual void onParentParam(char *sip_id, char *ip_addr, int *ip_port) = 0;//获取上级域SIP ID,IP,PORT
    virtual bool isDeviceOnline(const char* deviceID) = 0;
};

#endif // EVENTHANDLE_H
