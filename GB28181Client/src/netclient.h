#ifndef __NETCLIENT_H__
#define __NETCLIENT_H__
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <unistd.h>

class NetClient {
    int _create_client_status = -1;
    int _socket_fd;
    bool _is_tcp;
    bool first_send = true;
public:
    NetClient(bool is_tcp){
        this->_is_tcp = is_tcp;
    }    


    int bind(const char * ip,int port);
    int bind(const char * ip,int port , const char * connect_ip,int connect_port);
    void send_packet(const char * target_ip, int target_port, const char * data, int data_length);
    void release();

};

#endif
