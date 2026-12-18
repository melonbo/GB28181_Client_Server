#include "util.h"
#include <fcntl.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <pthread.h>
#include <string.h>
#include <errno.h>
#include <time.h>

extern t_ipc_info ipc_list[IPC_NUM];


int get_local_ip(const char *eth_inf, char *ip)
{
    int sd;
    struct sockaddr_in sin;
    struct ifreq ifr;
#define IP_SIZE 	16

    sd = socket(AF_INET, SOCK_DGRAM, 0);
    if (-1 == sd)
    {
        printf("socket error: %s\n", strerror(errno));
        return -1;
    }

    strncpy(ifr.ifr_name, eth_inf, IFNAMSIZ);
    ifr.ifr_name[IFNAMSIZ - 1] = 0;

    // if error: No such device
    if (ioctl(sd, SIOCGIFADDR, &ifr) < 0)
    {
        printf("ioctl error: %s\n", strerror(errno));
        close(sd);
        return -1;
    }

    memcpy(&sin, &ifr.ifr_addr, sizeof(sin));
    snprintf(ip, IP_SIZE, "%s", inet_ntoa(sin.sin_addr));
    printf("get local ip %s %s\n", eth_inf, ip);

    close(sd);
    return 0;
}

void to_utc(int seconds)
{
    time_t t = (time_t)seconds;
    struct tm *tm_info = localtime(&t);
    char buf[32] = {0};
    if (tm_info)
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", tm_info);
    printf("%s\n", buf);
}

int get_ipc_index(const char* sip_id)
{
    for(int i=0; i<IPC_NUM; i++)
    {
        if(strcmp(ipc_list[i].DeviceID, sip_id) == 0)
            return i;
    }
    return -1;
}

int get_ipc_online_num()
{
    int num = 0;
    for(int i=0; i<IPC_NUM; i++)
    {
        if(ipc_list[i].Status)
            num++;
    }
    return num;
}
