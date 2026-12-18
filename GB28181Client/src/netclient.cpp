#include "netclient.h"


int NetClient::bind(const char * ip,int port){
    return bind(ip,port,"",0);
}


int NetClient::bind(const char * ip,int port , const char * connect_ip,int connect_port ){
    _socket_fd = socket(AF_INET, _is_tcp ? SOCK_STREAM:SOCK_DGRAM, _is_tcp ? IPPROTO_TCP : IPPROTO_UDP);
    sockaddr_in bind_address;
    bind_address.sin_family = AF_INET;
    bind_address.sin_port = htons(port);
    bind_address.sin_addr.s_addr = inet_addr(ip);
    _create_client_status = ::bind(_socket_fd, (sockaddr*)&bind_address, sizeof(bind_address));
    if (0 != _create_client_status){
        std::cout << "net client bind error! " << _create_client_status << ", " << ip << ":" <<port << ", connect " << connect_ip << ":" << connect_port << std::endl;
        return _create_client_status;
    }

    if(!_is_tcp){
        return _create_client_status;
    }

    sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(connect_port);
    server_addr.sin_addr.s_addr = inet_addr(connect_ip);

    if (connect(_socket_fd,(sockaddr *)&server_addr,sizeof(server_addr)) < 0){
        std::cout << "net client connect error, ip : "  << connect_ip << "  port : "  <<connect_port << std::endl;
        close(_socket_fd);
        return -1;
    }

    return 0;
}


void NetClient::release(){
    if (0 == _create_client_status){
        close(_socket_fd);
    }
    _create_client_status = -1;
}



void NetClient::send_packet(const char * target_ip,int target_port,const char * data,int data_length){
    int ret = 0;
    int count = 0;
    if (!_is_tcp){
        sockaddr_in sin;
        sin.sin_family = AF_INET;
        sin.sin_port = htons(target_port);
        sin.sin_addr.s_addr = inet_addr(target_ip);
        if(first_send){
            first_send = false;
            printf("send data to %s:%d\n", target_ip, target_port);
        }
        //int ret = sendto(_socket_fd,data,data_length,0,(sockaddr *)&sin,sizeof(sin));
//        printf("=============== send %d byte to %s:%d\n", data_length, target_ip, target_port);
        while(1){
            ret = sendto(_socket_fd,data,data_length,0,(sockaddr *)&sin,sizeof(sin));
            if(-1 == ret)
            {
                count += 1;
                // mprintf("send to %s:%d, times %d\n", target_ip, target_port, count);
                printf("send to %s:%d, errno %d, times %d\n", target_ip, target_port, errno, count);
                usleep(100);
                if(count==3)
                {
                    count = 0;
                    break;
                }
            }
            else
            {
                break;
            }

            //printf("=============== send %d byte to %s:%d\n", data_length, target_ip, target_port);

        }
    }else{
        send(_socket_fd, data, data_length,0);
    }
}
