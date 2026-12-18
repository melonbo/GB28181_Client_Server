#ifndef CAMERADEVICE_H
#define CAMERADEVICE_H

#include <stdint.h>
#include <stdio.h>
#include <list>

#include "VideoChannel.h"

///设备数据，通过注册请求获取到的信息
struct CameraDevice
{
    int RtpSSRC; //rtp身份标志，用于invite请求，用来区分多个rtp流。
    std::string DeviceName;
    std::string DeviceID;
    std::string IPAddress;
    std::string Status;
    int Port;
    int mCallId;

    std::list<VideoChannel*> channelList; //一个通道对应一路视频流，一个相机可以有多个通道

    bool operator == (CameraDevice node)//重载运算符函数的具体实现
    {
        bool isSame = false;

        if ((node.DeviceID.compare(this->DeviceID) == 0) && (node.IPAddress.compare(this->IPAddress) == 0))
        {
            isSame = true;
        }

        return isSame;
    }
    void setCallId(int callId){mCallId = callId;}
    int getCallId(){return mCallId;}
};

struct HostDevice
{
    std::string DeviceID;
    std::string IPAddress;
    int Port;
};

#endif // CAMERADEVICE_H
