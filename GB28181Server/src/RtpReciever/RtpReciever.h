#ifndef RTPRECEIVER_H
#define RTPRECEIVER_H

#include <stdint.h>
#include <string.h>
#include <iostream>

extern int MEDIASERVER_RTP_PORT;

class GB28181ServerEventHandle;
class RtpReciever
{
public:
    RtpReciever();
    ~RtpReciever();

public:
    void start();
    void stop(bool isWait = false);
    void setDecode(bool flag){mIsDecode = flag;}
    void setTransact(bool flag){mIsTransact = flag;}
    GB28181ServerEventHandle *mGB28181ServerEventHandle;
    void setEventHandle(const GB28181ServerEventHandle *handle){mGB28181ServerEventHandle = (GB28181ServerEventHandle *)handle;}

    bool mIsThreadRunning;
    bool mIsStop;

protected:
    bool mIsDecode;//是否在本地解码显示
    bool mIsTransact;
    void run();

public:
    /**
     * @brief GetH264FromPs   rtp解析h264视频信息
     * @param buffer          输入rtp数据（国标的ps封装）
     * @param length          长度
     * @param h264Buffer      输出的h264数据
     * @param h264length_out
     * @return
     */
    static int GetH264FromPs(char* buffer, int length, char *h264Buffer, int *h264length_out);
    void setParent(char*parent){m_parent = parent;}
    char* m_parent;

};

#endif // RTPRECEIVER_H
