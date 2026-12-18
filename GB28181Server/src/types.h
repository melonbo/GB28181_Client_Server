#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>
#include <stdio.h>
#include <list>

enum MessageType
{
    MessageType_Register = 0,
    MessageType_KeepAlive,
    MessageType_Catalog,
    MessageType_DeviceInfo,
    MessageType_CallAnswer,
    MessageType_CallFailed,
    MessageType_DeviceStatus,
    MessageType_ConfigDownload,
    MessageType_ConfigBasicParam,
    MessageType_ConfigVideoParam
};


#endif // TYPES_H
