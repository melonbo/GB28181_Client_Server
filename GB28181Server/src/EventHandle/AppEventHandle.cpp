#include "AppEventHandle.h"

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "util.h"

AppEventHandle::AppEventHandle()
{
}

void AppEventHandle::onDeviceRegisted(const CameraDevice &device)
{
    printf("[App] device registered: id=%s ip=%s port=%d\n",
           device.DeviceID.c_str(), device.IPAddress.c_str(), device.Port);
}

void AppEventHandle::onDeviceUpdate(const CameraDevice &device)
{
    printf("[App] device updated: id=%s channels=%d\n",
           device.DeviceID.c_str(), (int)device.channelList.size());
}

void AppEventHandle::onReceiveMessage(const char *deviceID, const MessageType &type, const char *msgBody)
{
    printf("[App] msg from %s type=%d\n", deviceID ? deviceID : "(null)", (int)type);
    (void)msgBody;
}

void AppEventHandle::onClientMessage(const char *deviceID, const char* content)
{
    printf("[App] client msg from %s\n", deviceID ? deviceID : "(null)");
    (void)content;
}

void AppEventHandle::onParentParam(char *sip_id, char *ip_addr, int *ip_port)
{
    if (sip_id)  strncpy(sip_id,  conf.server_sip.c_str(),  64);
    if (ip_addr) strncpy(ip_addr, conf.server_ip.c_str(),   64);
    if (ip_port) *ip_port = conf.server_port;
}

bool AppEventHandle::isDeviceOnline(const char* deviceID)
{
    int index = get_ipc_index(deviceID);
    if (index >= 0 && index < IPC_NUM)
        return ipc_list[index].Status == 1;
    return false;
}
