#ifndef APPEVENTHANDLE_H
#define APPEVENTHANDLE_H

#include "EventHandle/EventHandle.h"

// 控制台版本的回调实现：仅打印/返回基础状态，无 GUI 依赖。
class AppEventHandle : public GB28181ServerEventHandle
{
public:
    AppEventHandle();

    void onDeviceRegisted(const CameraDevice &device) override;
    void onDeviceUpdate(const CameraDevice &device) override;
    void onReceiveMessage(const char *deviceID, const MessageType &type, const char *msgBody) override;
    void onClientMessage(const char *deviceID, const char* content) override;
    void onParentParam(char *sip_id, char *ip_addr, int *ip_port) override;
    bool isDeviceOnline(const char* deviceID) override;
};

#endif // APPEVENTHANDLE_H
