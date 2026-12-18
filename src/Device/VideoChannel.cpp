#include "VideoChannel.h"

VideoChannel::VideoChannel()
{
    Port = 0;
    RtpSSRC = 1;
    mCallId = -1;
}

VideoChannel::~VideoChannel()
{
}
