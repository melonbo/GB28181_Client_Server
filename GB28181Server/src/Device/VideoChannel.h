#ifndef VIDEOCHANNEL_H
#define VIDEOCHANNEL_H

#include <stdint.h>
#include <stdio.h>
#include <string>

// 轻量视频通道描述。
// 原实现继承 DataListThread 并使用 ffmpeg 解码 RTP/PS 流；
// 在"仅信令"的精简版本中，媒体解码链路已整体移除，
// 此处仅保留 INVITE/目录信令处理需要引用的字段。
class VideoChannel
{
public:
    VideoChannel();
    ~VideoChannel();

    void setCallId(int callId){mCallId = callId;}
    int getCallId(){return mCallId;}

public:
    int RtpSSRC; //rtp身份标志，用于invite请求，用来区分多个rtp流。
    std::string DeviceName;
    std::string DeviceID;
    std::string ParentID;
    std::string IPAddress;
    int Port;
    std::string Status;

private:
    int mCallId; //发送invite的call id, 此id不为-1 说明正在发送invite请求
};

#endif // VIDEOCHANNEL_H
