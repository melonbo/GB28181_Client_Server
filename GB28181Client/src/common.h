#ifndef __COMMON_H__
#define __COMMON_H__
#include <iostream>
#include <eXosip2/eXosip.h>
#include <netinet/in.h>
#include <pthread.h>
#include <unistd.h>
#include "device.h"
#include "gb28181_header_maker.h"
#include "LoadH264.h"
#include "NaluProvider.h"
#include <vector>
#include <sstream>


struct config
{
    int server_port;
    int local_port;
    int camera_count;
    int register_protcal;

    std::string server_sip;
    std::string server_ip;

    std::string password;
    std::string sip_realm;

    std::string local_sip;
    std::string local_ip_in;
    std::string local_ip_out;

    std::string camera_ip[32];
    std::string camera_sip[32];
};


typedef config Config;

extern Config conf;

#endif
