#ifndef UTIL_H
#define UTIL_H
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <iostream>

#define IPC_NUM 16

typedef struct{
    char file_name[100];
    int start_time;
    int stop_time;
    int file_size;
    int channel;
    int64_t duration;
    int64_t offset;
}t_record_info;

typedef struct{
    char ItemName[100];
    char DeviceID[100];
    char Name[100];
    char Manufacturer[100];
    char Model[100];
    char Owner[100];
    char CivilCode[100];
    char Address[100];
    char Parental[100];
    char ParentID[100];
    char RegisterWay[100];
    char Secrecy[100];
    char SafetyWay[100];
    char IPAddress[100];
    int Status;//0:offline, 1:online
    int Port;
    int CID;
    int DID;
}t_ipc_info;

extern t_ipc_info ipc_list[16];
int get_local_ip(const char *eth_inf, char *ip);
void to_utc(int seconds);
int get_ipc_index(const char* sip_id);
int get_ipc_online_num();


#endif // UTIL_H
