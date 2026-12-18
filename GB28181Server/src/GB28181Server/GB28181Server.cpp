#include "GB28181Server.h"
#include "pugixml.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <iostream>
using namespace std;
//MD5
#include "MD5/HTTPDigest.h"
#include <sys/types.h>
#include <sys/socket.h>
#include "AppConfig.h"
#include "EventHandle/EventHandle.h"
#include "util.h"
#include "config.h"

extern char ipc_list_id[16][20];
extern char ipc_list_ip[16][20];

#if defined(WIN32)
    #include <winsock2.h>
    #include <windows.h>
#else
    #include <pthread.h>
#endif

#if _MSC_VER
#define snprintf _snprintf   //snprintf 找不到标识符
#endif

#define APP_LOG printf

extern char *table_client;
extern char *table_server;
extern t_ipc_info ipc_list[IPC_NUM];
char *GB_NONCE = (char *)"6fe9ba44a76be22a";

GB28181Server::GB28181Server()
{
#ifdef WIN32
    WSADATA dat;
    WSAStartup(MAKEWORD(2, 2), &dat);
#endif // WIN32
    db_item_index = 0;
    mIsStop = false;
    mIsThreadRunning = false;

    mGB28181ServerEventHandle = nullptr;

    AppConfig::gGB28181Server = this;
    for(int i=0; i<16; i++)
    {
        strcpy(session_id[i].sip_id, conf.camera_sip[i].data());
    }
}

void GB28181Server::setLocalIp(const char *ip, const int &port)
{
    strcpy(LOCAL_IP, ip);
    LOCAL_PORT = port;
}

void GB28181Server::setGBServerInfo(const char *sipId, const char *passwd, const char *realm)
{
    strcpy(SERVER_SIP_ID, sipId);
    strcpy(GB_PASSWORD, passwd);
    strcpy(GB_REALM, realm);
}

void GB28181Server::setParentServerInfo(char *sip, char* ip, int port)
{
    strcpy(PARENT_SERVER_SIP_ID, sip);
    strcpy(PARENT_SERVER_IP, ip);
    PARENT_SERVER_PORT = port;
}

void GB28181Server::start()
{
    mIsStop = false;

    //启动新的线程实现读取视频文件
    std::thread([&](GB28181Server *pointer)
    {
        pointer->run();

    }, this).detach();

//    mRtpReciever->start(); //启动rtp监听线程

}

void GB28181Server::stop()
{
    mIsStop = true;
    while(mIsThreadRunning)
    {
        Sleep(100);
    }
}

void GB28181Server::stopRtpReceiver(int id)
{
    // 媒体接收链路已移除，保留空实现以兼容调用方
    (void)id;
}

///设备注册成功
void GB28181Server::deviceRegisted(const CameraDevice &device)
{
    if (mGB28181ServerEventHandle != nullptr)
    {
        mGB28181ServerEventHandle->onDeviceRegisted(device);
    }
}

///设备更新，catalog请求返回的设备信息更新
void GB28181Server::deviceUpdate(const CameraDevice &device)
{
    if (mGB28181ServerEventHandle != nullptr)
    {
        mGB28181ServerEventHandle->onDeviceUpdate(device);
    }
}

///接收到消息
void GB28181Server::receiveMessage(const char *deviceID, const MessageType &type, const char *msgBody)
{
    if (mGB28181ServerEventHandle != nullptr)
    {
        mGB28181ServerEventHandle->onReceiveMessage(deviceID, type, msgBody);
    }
}

void GB28181Server::run()
{
    int RtpSSRC = 0;

    int iReturnCode = 0;

    //初始化跟踪信息
    TRACE_INITIALIZE(6, NULL);

    //初始化eXosip和osip栈
    eCtx = eXosip_malloc();
    iReturnCode = eXosip_init(eCtx);
    if (iReturnCode != OSIP_SUCCESS)
    {
        APP_LOG("Can't initialize eXosip!");
        exit(1);
    }
    else
    {
        APP_LOG("eXosip_init successfully!\n");
    }

    //打开一个UDP socket 接收信号
#define IPPROTO_UDP 17
    iReturnCode = eXosip_listen_addr(eCtx, IPPROTO_UDP, NULL, LOCAL_PORT, AF_INET, 0);
    APP_LOG("SOCK_DGRAM=%d\n", IPPROTO_UDP);
    if (iReturnCode != OSIP_SUCCESS)
    {
        APP_LOG("eXosip_listen_addr error, %d!", iReturnCode);
        exit(1);
    }

    // 向上级域发起注册（不带鉴权，收到 401 后在事件循环中带鉴权重发）
    eXosip_register(eCtx, 3600, false);

    mIsThreadRunning = true;

    //与相机进行消息交换的主线程
    //监听并回复摄像机消息
    while (!mIsStop)
    {
        eXosip_event_t *je = NULL;
        //处理事件
        je = eXosip_event_wait(eCtx, 0, 4);
        if (je == NULL)
        {
            osip_usleep(100000);
            continue;
        }

        cout << "\n\n*************GB28181Server***************" << endl;

        int socketFd = eXosip_event_geteventsocket(eCtx);

        char remoteIpAddr[1024] = {0};
        int remotePort = 0;
        // 原实现调用库源码里打过补丁的 eXosip_event_getUdpSocket()，
        // 仓库自带的 libeXosip2 不含该符号，这里改用标准 osip API
        // 从请求的 Via 头取对端地址作为兜底。
        if (je->request != NULL)
        {
            osip_via_t *via = NULL;
            osip_message_get_via(je->request, 0, &via);
            if (via != NULL)
            {
                char *via_host = osip_via_get_host(via);
                char *via_port = osip_via_get_port(via);
                if (via_host != NULL)
                {
                    strncpy(remoteIpAddr, via_host, sizeof(remoteIpAddr) - 1);
                }
                if (via_port != NULL)
                {
                    remotePort = atoi(via_port);
                }
            }
        }
        if (remotePort == 0)
        {
            remotePort = 5060;
        }

        switch (je->type)
        {
            case EXOSIP_REGISTRATION_SUCCESS:
            {
                APP_LOG("register success from %s, method %s\n", je->request->from->url->host, je->request->sip_method);

                _register_success = true;
                std::thread([&](GB28181Server *pthis){
                    pthis->heartbeat_task(pthis->eCtx, pthis->hostDeviceInfo);
                }, this).detach();

                break;
            }
            case EXOSIP_REGISTRATION_FAILURE:
            {
                if((NULL != je->response)&&(401 == je->response->status_code))
                {
                    APP_LOG("register failure, retry with authorization, status code %d\n", je->response->status_code);
                    eXosip_lock(eCtx);
                    eXosip_automatic_action(eCtx);
                    eXosip_unlock(eCtx);
                    eXosip_register(eCtx, 3600, true);
                }

                break;
            }
            case EXOSIP_MESSAGE_NEW:				//新消息到来
            {
                APP_LOG("new msg method:%s, from %s\n", je->request->sip_method, je->request->from->url->username);

                //处理注册消息
                if ( MSG_IS_REGISTER(je->request) )
                {
                    printf("MSG_IS_REGISTER\n");
                    //提取出各个字段值,进行 MD5 计算
                    osip_authorization_t * Sdest = NULL;
                    osip_message_get_authorization(je->request,0,&Sdest);

                    if ( Sdest == NULL )
                    {   ///注册信息中不带鉴权信息，则返回401 Unauthorized（无权限）响应
                        printf("Sdest == NULL\n");
                        Register401Unauthorized(eCtx,je);
                    }
                    else
                    {
                        printf("Sdest: %s\n", Sdest);
                        char *pcMethod = je->request->sip_method;
                        char *pAlgorithm = NULL;

                        if (Sdest->algorithm != NULL)
                        {
                            pAlgorithm = osip_strdup_without_quote(Sdest->algorithm);
                        }
                        char *pUsername = NULL;
                        if ( Sdest->username != NULL )
                        {
                            pUsername = osip_strdup_without_quote(Sdest->username);
                        }
                        char *pRealm = NULL;
                        if ( Sdest->realm != NULL )
                        {
                            pRealm = osip_strdup_without_quote(Sdest->realm);
                        }
                        char *pNonce = NULL;
                        if ( Sdest->nonce != NULL )
                        {
                            pNonce = osip_strdup_without_quote(Sdest->nonce);
                        }
                        char *pNonce_count = NULL;
                        if ( Sdest->nonce_count != NULL)
                        {
                            pNonce_count = osip_strdup_without_quote(Sdest->nonce_count);
                        }

                        char *pUri = NULL;
                        if ( Sdest->uri != NULL )
                        {
                            pUri = osip_strdup_without_quote(Sdest->uri);
                        }

                        ///客户端请求的response内容
                        char *request_response = NULL;
                        if ( Sdest->response != NULL )
                        {
                            request_response = osip_strdup_without_quote(Sdest->response);
                        }

                        receiveMessage(pUsername, MessageType_Register, NULL);

                        if (pAlgorithm == NULL
                                || pUsername == NULL
                                || pRealm == NULL
                                || pNonce == NULL)
                        {
                            RegisterFailed(eCtx,je); //认证失败
                            printf("register, auth failed, %s\n", je->request->from->url->username);
                            if(pAlgorithm == NULL) printf("pAlgorithm == NULL\n");
                            if(pAlgorithm == NULL) printf("pUsername == NULL\n");
                            if(pAlgorithm == NULL) printf("pRealm == NULL\n");
                            if(pAlgorithm == NULL) printf("pNonce == NULL\n");
                        }
                        else
                        {
                            printf("parameters check pass\n");
                            ///1.计算出response
                            ///2.与客户端请求过来的response做比较，如果一样，则通过注册，回复200.否则回复401失败
                            //需要去掉两端多余的引号
                            HASHHEX HA1={0};
                            DigestCalcHA1(pAlgorithm,pUsername,pRealm,GB_PASSWORD,pNonce,
                                          pNonce_count, HA1);

                            HASHHEX Response={0};
                            HASHHEX HA2={0};
                            //在下面这个函数里面，已经计算了 H(A2),所以不需要自己计算 H(A2)
                            DigestCalcResponse(HA1,pNonce,pNonce_count,Sdest->cnonce,Sdest->message_qop,0,
                                               pcMethod,pUri,HA2,Response);

                            printf("compare, HASHHEXLEN=%d, request_response: %s, Response: %s\n", HASHHEXLEN, request_response, Response);
                            if ( memcmp(request_response, Response, HASHHEXLEN) == 0 )
                            {
                                //发送注册成功的消息
                                RegisterSuccess(eCtx, je);

                                osip_via_t * s_via = NULL;
                                osip_message_get_via(je->request,0,&s_via);
                                char * ip = osip_via_get_host(s_via);
                                char* port = osip_via_get_port(s_via);

                                CameraDevice node;
                                node.DeviceID = pUsername;
                                node.IPAddress = ip;
                                node.Port = atoi(port);
                                node.RtpSSRC = ++RtpSSRC;
                                mDeviceList.push_back(node);

                                deviceRegisted(node);
                                int index = get_ipc_index((const char*)pUsername);
                                // get_ipc_index 未找到时返回 -1，原来的 if(index) 会误判为真
                                // 而写 ipc_list[-1]（越界）；索引 0 时又会被漏掉
                                if(index >= 0)
                                {
                                    ipc_list[index].Status = 1;
                                    ipc_list[index].CID = je->cid;
                                    ipc_list[index].DID = je->did;
                                }

                                APP_LOG("Ip = %s %s \n", ip, port);
                                APP_LOG("Camera Register Success!! userName=%s pUri=%s pcMethod=%s Response=%s\n",
                                        pUsername, pUri, pcMethod, Response);
                                printf("==================== server cid=%d did=%d\n", je->cid, je->did);

                                SendQueryCatalog(eCtx, node);
                            }
                            else  //认证失败
                            {
                                RegisterFailed(eCtx,je);

                                APP_LOG("Camera Register Failed!! userName=%s pUri=%s \n",
                                        pUsername, pUri);

                            }

                            if (pAlgorithm != NULL)
                                osip_free(pAlgorithm);
                            if (pUsername != NULL)
                                osip_free(pUsername);
                            if (pRealm != NULL)
                                osip_free(pRealm);
                            if (pNonce != NULL)
                                osip_free(pNonce);
                            if (pNonce_count != NULL)
                                osip_free(pNonce_count);
                            if (pUri != NULL)
                                osip_free(pUri);
                        }

                    }
                }
                else if (MSG_IS_MESSAGE(je->request))
                {
                    osip_body_t *body = NULL;
                    osip_message_get_body(je->request, 0, &body);
                    printf("MSG_IS_MESSAGE,body==\n%s\n", body->body);

                    pugi::xml_document document;
                    document.load(body->body);
                    pugi::xml_node root_node = document.first_child();
                    pugi::xml_node device_id_node = root_node.child("DeviceID");
                    std::string device_id = device_id_node.child_value();

                    if (body != NULL)
                    {
                        pugi::xml_document document;
                        if (!document.load(body->body)){
                            cout <<"load request as xml error" << endl;
                            return;
                        }
                        pugi::xml_node root_node = document.first_child();
                        if (!root_node){
                            cout <<"root node not found" << endl;
                            return;
                        }

                        pugi::xml_node CmdTypeNode = root_node.child("CmdType");
                        std::string CmdType = CmdTypeNode.child_value();

                        if(CmdTypeNode != NULL)
                        {
                            osip_via_t * s_via = NULL;
                            osip_message_get_via(je->request,0,&s_via);
                            char* via_ip = osip_via_get_host(s_via);

                            pugi::xml_node DeviceIDNode = root_node.child("DeviceID");
                            bool isDeviceExist = false;
                            std::string DeviceID;

                            if(DeviceIDNode != NULL)
                            {
                                DeviceID = DeviceIDNode.child_value();

                                std::list<CameraDevice>::iterator iter;

                                for(iter = mDeviceList.begin(); iter != mDeviceList.end() ;iter++)
                                {
                                    CameraDevice node = *iter;
                                    if (node.DeviceID.compare(DeviceID) == 0 && node.IPAddress.compare(via_ip) == 0)
                                    {
                                        isDeviceExist = true;
                                        break;
                                    }
                                }
                            }



                            ///心跳包
                            if ( 0 == strcmp(CmdType.c_str(), "Keepalive"))
                            {
                                receiveMessage(DeviceID.c_str(), MessageType_KeepAlive, body->body);
                                printf("keep alive %s\n", DeviceID.c_str());

                                if(mGB28181ServerEventHandle->isDeviceOnline(DeviceID.c_str()))
                                {
                                    Response200(eCtx, je);
                                }
                                else
                                {
                                    Response403(eCtx, je);
                                    printf("device %s not registed, send 403.\n", DeviceID.c_str());
                                }

                                int index = get_ipc_index(DeviceID.c_str());
                                // 同上：必须判 >= 0，避免 -1 越界写
                                if(index >= 0)
                                {
                                    ipc_list[index].Status = 1;
                                    ipc_list[index].CID = je->cid;
                                    ipc_list[index].DID = je->did;
                                }

//                                if (isDeviceExist)
//                                {
//                                    if(mGB28181ServerEventHandle->isDeviceOnline(DeviceID.c_str()))
//                                    {
//                                        Response200(eCtx, je);
//                                    }
//                                    else
//                                    {
//                                        Response403(eCtx, je);
//                                        printf("device %s not registed, send 403\n", DeviceID.c_str());
//                                    }
//                                }
//                                else
//                                {
//                                    Response403(eCtx, je); //设备没有记录，则答复403，让设备重新发起注册
//                                }
                            }
                            else if ( 0 == strcmp(CmdType.c_str(), "Catalog"))
                            {
                                Response200(eCtx, je);


//                                mGB28181ServerEventHandle->onClientMessage(je->request->req_uri->username, body->body);

                                if(DeviceIDNode != NULL)
                                {
                                    receiveMessage(DeviceID.c_str(), MessageType_Catalog, body->body);
                                }

                                pugi::xml_node SumNumNode = root_node.child("SumNum");
                                int SumNum = 0;
                                if(SumNumNode != NULL)
                                {
                                    std::string device_sum_num = SumNumNode.child_value();
                                    SumNum = atoi(device_sum_num.c_str());
                                    printf("SumNum = %s\n", device_sum_num.c_str());
                                }

                                pugi::xml_node DeviceListNode = root_node.child("DeviceList");

                                if(DeviceListNode != NULL)
                                {
                                    int count = DeviceListNode.attribute("Num").as_uint();
                                    printf("DeviceList Num = %d\n", count);

                                    for(int i=0; i<count; i++)
                                    {
                                        pugi::xml_node ItemNode = DeviceListNode.child("Item");
                                        pugi::xml_node DeviceNameNode = ItemNode.child("Name");
                                        pugi::xml_node DeviceIDNode = ItemNode.child("DeviceID");
                                        pugi::xml_node ParentIDNode = ItemNode.child("ParentID");
                                        pugi::xml_node IPAddressNode = ItemNode.child("IPAddress");
                                        pugi::xml_node PortNode = ItemNode.child("Port");
                                        pugi::xml_node StatusNode = ItemNode.child("Status");

                                        pugi::xml_node ManufacturerNode = ItemNode.child("Manufacturer");
                                        pugi::xml_node ModelNode = ItemNode.child("Model");
                                        pugi::xml_node OwnerNode = ItemNode.child("Owner");
                                        pugi::xml_node CivilCodeNode = ItemNode.child("CivilCode");
                                        pugi::xml_node AddressNode = ItemNode.child("Address");
                                        pugi::xml_node ParentalNode = ItemNode.child("Parental");
                                        pugi::xml_node RegisterWayNode = ItemNode.child("RegisterWay");
                                        pugi::xml_node SecrecyNode = ItemNode.child("Secrecy");
                                        pugi::xml_node SafetyWayNode = ItemNode.child("SafetyWay");

                                        std::string DeviceName = DeviceNameNode.child_value();
                                        std::string DeviceID = DeviceIDNode.child_value();
                                        std::string ParentID = ParentIDNode.child_value();
                                        std::string IPAddress = IPAddressNode.child_value();
                                        std::string Port = PortNode.child_value();
                                        std::string Status = StatusNode.child_value();

                                        std::string Manufacturer = ManufacturerNode.child_value();
                                        std::string Model = ModelNode.child_value();
                                        std::string Owner = OwnerNode.child_value();
                                        std::string CivilCode = CivilCodeNode.child_value();
                                        std::string Address = AddressNode.child_value();
                                        std::string Parental = ParentalNode.child_value();
                                        std::string RegisterWay = RegisterWayNode.child_value();
                                        std::string Secrecy = SecrecyNode.child_value();
                                        std::string SafetyWay = SafetyWayNode.child_value();

                                        if(DeviceID.empty())
                                            continue;

                                        printf("m_db->insertRow\n");
                                        //m_db->insertRow(table_server, QStringList() << "ItemName" << "DeviceID" << "Name" << "Manufacturer" << "Model" << "Owner" << "CivilCode" << "Address" << "Parental" << "ParentID" << "RegisterWay" << "Secrecy" << "SafetyWay" << "Status" << "IPAddress" << "Port" << "CID" << "DID",
                                        //QList<QVariant>() << QString("%1-%2").arg(ParentID).arg(DeviceID) << DeviceID << DeviceName << Manufacturer << Model << Owner << CivilCode << Address << Parental << ParentID << RegisterWay << Secrecy << SafetyWay << Status << IPAddress << Port << je->cid << je->did);

                                        APP_LOG("Recv Catalog DeviceInfo is:\n"
                                                "DeviceName=%s, DeviceID=%s, ParentID=%s, IPAddress=%s, Port=%s, Status=%s\n",
                                                DeviceName.c_str(), DeviceID.c_str(), ParentID.c_str(), IPAddress.c_str(), Port.c_str(), Status.c_str());

                                        std::list<CameraDevice> deviceListTmp;

                                        std::list<CameraDevice>::iterator iter;
                                        printf("mDeviceList size %d\n", mDeviceList.size());
                                        for(iter = mDeviceList.begin(); iter != mDeviceList.end() ;iter++)
                                        {
                                            printf("mDeviceList.begin()\n");
                                            CameraDevice deviceNode = *iter;

                                            if (deviceNode.DeviceID.compare(ParentID) == 0 /*&& deviceNode.IPAddress.compare(ip) == 0*/)
                                            {
                                                bool isExist = false;

                                                std::list<VideoChannel*>::iterator iter;
                                                for(iter = deviceNode.channelList.begin(); iter != deviceNode.channelList.end() ;iter++)
                                                {
                                                    VideoChannel* cameraNode = *iter;
                                                    APP_LOG("deviceNode.DeviceID=%s, DeviceID=%s, cameraNode->IPAddress=%s, via_ip\n",
                                                            deviceNode.DeviceID.c_str(), DeviceID, cameraNode->IPAddress.c_str(), via_ip);
                                                    if (cameraNode->DeviceID.compare(DeviceID) == 0 && cameraNode->IPAddress.compare(via_ip) == 0)
                                                    {
                                                        isExist = true;
                                                        break;
                                                    }
                                                }

                                                if (!isExist)
                                                {
                                                    VideoChannel* item = new VideoChannel();
                                                    item->RtpSSRC = ++RtpSSRC;
                                                    item->DeviceName = DeviceName;
                                                    item->DeviceID = DeviceID;
                                                    item->ParentID = ParentID;
                                                    printf("DeviceName=%s, DeviceID=%s, ParentID=%s\n", DeviceName, DeviceID, ParentID);
                                                    if (!IPAddress.empty())
                                                    {
                                                        item->IPAddress = IPAddress;
                                                        printf("IPAddress=%s\n", IPAddress);
                                                    }
                                                    else
                                                    {
                                                        item->IPAddress = remoteIpAddr;
                                                    }
                                                    if (!Port.empty())
                                                    {
                                                        item->Port = atoi(Port.c_str());
                                                    }
                                                    else
                                                    {
                                                        item->Port = remotePort;
                                                    }

                                                    item->Status = Status;

                                                    if (mDeviceVideoChannelMap.find(item->RtpSSRC) != mDeviceVideoChannelMap.end())
                                                    {
                                                        mDeviceVideoChannelMap.erase(item->RtpSSRC);
                                                    }

                                                    mDeviceVideoChannelMap.insert(std::make_pair(item->RtpSSRC, item));

                                                    deviceNode.channelList.push_back(item);

                                                    //item->start(); //启动解码h264的线程

                                                }

                                                deviceUpdate(deviceNode);
//                                                    break; //不要退出，把剩下的设备也加入新的列表
                                                printf("device isExist=%d\n", isExist);

                                            }
                                            else
                                            {

                                            }
                                            printf("mDeviceList.end() 1 time\n");

                                            deviceListTmp.push_back(deviceNode);
                                        }

                                        mDeviceList = deviceListTmp;
                                    }
                                }
                                printf("parse end ...\n");
                            }
                            else if ( 0 == strcmp(CmdType.c_str(), "DeviceInfo"))
                            {
                                Response200(eCtx, je);

                                mGB28181ServerEventHandle->onClientMessage(je->request->req_uri->username, body->body);

                                if(DeviceIDNode != NULL)
                                {
                                    receiveMessage(DeviceID.c_str(), MessageType_DeviceInfo, body->body);
                                }
                            }
                            else if ( 0 == strcmp(CmdType.c_str(), "DeviceStatus"))
                            {
                                Response200(eCtx, je);

                                mGB28181ServerEventHandle->onClientMessage(je->request->req_uri->username, body->body);

                                pugi::xml_node DeviceIDNode = root_node.child("DeviceID");

                                if(DeviceIDNode != NULL)
                                {
                                    std::string DeviceID = DeviceIDNode.value();

                                    receiveMessage(DeviceID.c_str(), MessageType_DeviceStatus, body->body);
                                }
                            }
                            else if ( 0 == strcmp(CmdType.c_str(), "ConfigDownload"))
                            {
                                Response200(eCtx, je);

                                mGB28181ServerEventHandle->onClientMessage(je->request->req_uri->username, body->body);

                                pugi::xml_node DeviceIDNode = root_node.child("DeviceID");

                                if(DeviceIDNode != NULL)
                                {
                                    std::string DeviceID = DeviceIDNode.value();
                                    pugi::xml_node DeviceBasicParamNode = DeviceIDNode.child("BasicParam");
                                    pugi::xml_node DeviceVideoParamNode = DeviceIDNode.child("VideoParamOpt");
                                    if(DeviceBasicParamNode != NULL)
                                    {
                                        receiveMessage(DeviceID.c_str(), MessageType_ConfigBasicParam, body->body);
                                    }
                                    else if(DeviceVideoParamNode != NULL)
                                    {
                                        receiveMessage(DeviceID.c_str(), MessageType_ConfigVideoParam, body->body);
                                    }
                                }

                            }
                            else if ( 0 == strcmp(CmdType.c_str(), "DeviceConfig"))
                            {
                                Response200(eCtx, je);

                                mGB28181ServerEventHandle->onClientMessage(je->request->req_uri->username, body->body);

                                pugi::xml_node DeviceIDNode = root_node.child("DeviceID");

                                if(DeviceIDNode != NULL)
                                {
                                    std::string DeviceID = DeviceIDNode.value();

                                    receiveMessage(DeviceID.c_str(), MessageType_DeviceStatus, body->body);
                                }
                            }
                            else if ( 0 == strcmp(CmdType.c_str(), "DeviceControl")){
                                Response200(eCtx, je);

                                mGB28181ServerEventHandle->onClientMessage(je->request->req_uri->username, body->body);

                                pugi::xml_node DeviceIDNode = root_node.child("DeviceID");
                                std::string DeviceID = DeviceIDNode.value();

                                pugi::xml_node GuardCmdNode = root_node.child("GuardCmd");
                                std::string GuardCmd = GuardCmdNode.value();

                                printf("receive response DeviceControl GuardCmd %s from %s\n", GuardCmd.c_str(), DeviceID.c_str());


                                if(DeviceIDNode != NULL)
                                {
                                    receiveMessage(DeviceID.c_str(), MessageType_DeviceStatus, body->body);
                                }
                            }
                            else if ( 0 == strcmp(CmdType.c_str(), "Alarm")){
                                pugi::xml_node DeviceIDNode = root_node.child("DeviceID");
                                std::string DeviceID = DeviceIDNode.value();
                                pugi::xml_node cmd_node = root_node.child("CmdType");
                                std::string cmd = cmd_node.child_value();
                                printf("server receive notify subscribe cmd type is %s\n", cmd.c_str());

                                pugi::xml_node SN_node = root_node.child("SN");
                                std::string SN = SN_node.child_value();
                                printf("subscribe alarm sn=%s\n", SN.c_str());

                                pugi::xml_node AlarmPriority_node = root_node.child("AlarmPriority");
                                std::string AlarmPriority = AlarmPriority_node.child_value();

                                pugi::xml_node AlarmMethod_node = root_node.child("AlarmMethod");
                                std::string AlarmMethod = AlarmMethod_node.child_value();

                                pugi::xml_node AlarmTime_node = root_node.child("AlarmTime");
                                std::string AlarmTime = AlarmTime_node.child_value();

                                printf("AlarmPriority=%s, AlarmMethod=%s, AlarmTime=%s\n", AlarmPriority.c_str(), AlarmMethod.c_str(), AlarmTime.c_str());
                                printf("Alarm condition, m_StartAlarmPriority=%s, m_EndAlarmPriority=%s, m_AlarmMethod=%s, m_StartTime=%s, m_EndTime=%s\n",
                                       m_StartAlarmPriority.c_str(), m_EndAlarmPriority.c_str(),
                                       m_AlarmMethod.c_str(), m_StartTime.c_str(), m_EndTime.c_str());

                                root_node.remove_child(DeviceIDNode);
                                pugi::xml_node DeviceIDNode_new = root_node.insert_child_after("DeviceID", SN_node);
                                DeviceIDNode_new.append_child(pugi::node_pcdata).set_value(je->request->from->url->username);

                                document.print(std::cout);


/*
                                if(AlarmPriority < m_StartAlarmPriority)
                                    return;
                                if(AlarmPriority > m_EndAlarmPriority)
                                    return;
//                                if(AlarmMethod != m_AlarmMethod)
//                                    return;
                                if(AlarmTime <= m_StartTime)
                                    return;
                                if(AlarmTime >= m_EndTime)
                                    return;
*/
                                if(DeviceIDNode != NULL)
                                {
                                    mGB28181ServerEventHandle->onClientMessage(je->request->req_uri->username, body->body);
                                    receiveMessage(DeviceID.c_str(), MessageType_DeviceStatus, body->body);
                                }
                            }
                        }
                    }
                    else
                    {
                        // APP_ERR("get body failed");
                    }
                }
                else if (strncmp(je->request->sip_method, "BYE", 4) != 0)
                {
                    Response200(eCtx, je);
                    APP_LOG("msg BYE\n");
                }

                break;
            }
            case EXOSIP_MESSAGE_ANSWERED:			//查询
            {
                APP_LOG("msg EXOSIP_MESSAGE_ANSWERED\n");

                osip_body_t *body = NULL;
                osip_message_get_body(je->request, 0, &body);
                if (body != NULL)
                {
                    APP_LOG("msg body is:\n%s\n", body->body);
                }

                Response200(eCtx, je);

                break;
            }
            case EXOSIP_CALL_ANSWERED:
            {
                APP_LOG("recv EXOSIP_CALL_ANSWERED %d %d %d %d %d\n",je->request,je->response,je->ack,je->cid,je->did);
                printf("999999999999999  cid=%d, did=%d\n", je->cid, je->did);
                call_cid = je->cid;
                call_did = je->did;

                for(int i=0; i<16; i++)
                {
                    if(strcmp(session_id[i].sip_id, je->request->to->url->username)==0)
                    {
                        session_id[i].cid = je->cid;
                        session_id[i].did = je->did;
                    }
                }

                osip_body_t *body = NULL;
                osip_message_get_body(je->request, 0, &body);
                if (body != NULL)
                {
                    APP_LOG("msg body is:\n%s\n", body->body);
                }

                osip_contact_t *contact = NULL;
                osip_message_get_contact(je->request, 0, &contact);

                receiveMessage(contact->url->username, MessageType_CallAnswer, body->body);

                setCallFinished(je->cid);

                ResponseCallAck(eCtx, je);
                break;
            }
            case EXOSIP_CALL_PROCEEDING:
            {
                APP_LOG("recv EXOSIP_CALL_PROCEEDING\n");
                Response200(eCtx, je);
                break;
            }
            case EXOSIP_CALL_REQUESTFAILURE:
            {
                APP_LOG("recv EXOSIP_CALL_REQUESTFAILURE\n");

                osip_body_t *body = NULL;
                osip_message_get_body(je->request, 0, &body);
                if (body != NULL)
                {
                    APP_LOG("msg body is:\n%s\n", body->body);
                }

                osip_contact_t *contact = NULL;
                osip_message_get_contact(je->request, 0, &contact);

                receiveMessage(contact->url->username, MessageType_CallFailed, body->body);

                Response200(eCtx, je);
                break;
            }
            case EXOSIP_CALL_MESSAGE_ANSWERED:
            {
                APP_LOG("recv EXOSIP_CALL_MESSAGE_ANSWERED\n");
//                Response200(eCtx, je);
                break;
            }
            case EXOSIP_CALL_RELEASED:         //请求视频流回复成功
            {
                APP_LOG("recv EXOSIP_CALL_RELEASED %d %d %d %d %d\n",je->request,je->response,je->ack,je->cid,je->did);
                Response200(eCtx, je);
                break;
            }
            case EXOSIP_CALL_CLOSED:
                APP_LOG("recv EXOSIP_CALL_CLOSED\n");
                Response200(eCtx, je);
                break;
            case EXOSIP_CALL_MESSAGE_NEW:
                APP_LOG("recv EXOSIP_CALL_MESSAGE_NEW\n");
                Response200(eCtx, je);
                break;
            default:
                APP_LOG("##test,%s:%d, unsupport type:%d\n", __FILE__, __LINE__, je->type);
                Response200(eCtx, je);
                break;
        }
        eXosip_event_free(je);
    }

    eXosip_quit(eCtx);
    osip_free(eCtx);
    eCtx = NULL;

    APP_LOG("Finished!\n");

    mIsThreadRunning = false;
}

void GB28181Server::Register401Unauthorized(struct eXosip_t * peCtx,eXosip_event_t *je)
{
    ///返回401 Unauthorized（无权限）响应,表明要求对UAC进行用户认证，并且通过WWW-Authenticate字段携带UAS支持的认证方式，产生本次认证的nonce
    int iReturnCode = 0;
    osip_message_t * pSRegister = NULL;

    osip_www_authenticate_t * header = NULL;
    osip_www_authenticate_init(&header);

    if (header == NULL) return;

    osip_www_authenticate_set_auth_type (header,osip_strdup("Digest"));
    osip_www_authenticate_set_realm(header,osip_enquote(GB_REALM));
    osip_www_authenticate_set_nonce(header,osip_enquote(GB_NONCE));

    char *pDest = NULL;
    osip_www_authenticate_to_str(header,&pDest);

    if (pDest == NULL) return;

    iReturnCode = eXosip_message_build_answer (peCtx,je->tid,401,&pSRegister);
    if ( iReturnCode == 0 && pSRegister != NULL )
    {
        osip_message_set_www_authenticate(pSRegister,pDest);
        osip_message_set_content_type(pSRegister,"Application/MANSCDP+xml");
        eXosip_lock(peCtx);
        eXosip_message_send_answer (peCtx,je->tid,401,pSRegister);
        eXosip_unlock(peCtx);
    }

    osip_www_authenticate_free(header);
    osip_free(pDest);
}

void GB28181Server::RegisterSuccess(struct eXosip_t * peCtx,eXosip_event_t *je)
{
    int iReturnCode = 0 ;
    osip_message_t * pSRegister = NULL;
    iReturnCode = eXosip_message_build_answer (peCtx,je->tid,200,&pSRegister);

    char timeCh[32] = {0};

#if defined(WIN32)
    SYSTEMTIME sys;
    GetLocalTime( &sys );

    sprintf(timeCh,"%d-%02d-%02dT%02d:%02d:%02d.%03d",
            sys.wYear, sys.wMonth, sys.wDay, sys.wHour, sys.wMinute, sys.wSecond, sys.wMilliseconds);

#else
    struct timeval    tv;
    struct timezone tz;

    struct tm         *p;

    gettimeofday(&tv, &tz);
    p = localtime(&tv.tv_sec);


    sprintf(timeCh,"%d-%02d-%02dT%02d:%02d:%02d.%03d",
            1900+p->tm_year, 1+p->tm_mon, p->tm_mday, p->tm_hour, p->tm_min, p->tm_sec, tv.tv_usec/1000);
    printf("send timestamp %s, seconds %d, call from %s, time zone %d/%d\n", timeCh, tv.tv_sec, je->request->from->url->username, tz.tz_minuteswest, tz.tz_dsttime);
#endif

//    osip_message_set_topheader (pSRegister, "date", "2018-04-25T21:42:40.075");
    osip_message_set_topheader (pSRegister, "date", timeCh);

    if ( iReturnCode == 0 && pSRegister != NULL )
    {
        eXosip_lock(peCtx);
        eXosip_message_send_answer (peCtx,je->tid,200,pSRegister);
        eXosip_unlock(peCtx);
    }
}

void GB28181Server::RegisterFailed(struct eXosip_t * peCtx,eXosip_event_t *je)
{
    int iReturnCode = 0 ;
    osip_message_t * pSRegister = NULL;
    iReturnCode = eXosip_message_build_answer (peCtx,je->tid, 401, &pSRegister);
    if ( iReturnCode == 0 && pSRegister != NULL )
    {
        eXosip_lock(peCtx);
        eXosip_message_send_answer (peCtx,je->tid,401, pSRegister);
        eXosip_unlock(peCtx);
    }
}

void GB28181Server::Response(struct eXosip_t * peCtx,eXosip_event_t *je, int value)
{
    int iReturnCode = 0 ;
    osip_message_t * pSRegister = NULL;
    iReturnCode = eXosip_message_build_answer (peCtx,je->tid, value, &pSRegister);

    if ( iReturnCode == 0 && pSRegister != NULL )
    {
        eXosip_lock(peCtx);
        eXosip_message_send_answer (peCtx,je->tid,value,pSRegister);
        eXosip_unlock(peCtx);
    }
}

//答复403
void GB28181Server::Response403(struct eXosip_t * peCtx,eXosip_event_t *je)
{
    Response(peCtx, je, 403);
}

void GB28181Server::Response200(struct eXosip_t * peCtx,eXosip_event_t *je)
{
    Response(peCtx, je, 200);
}

//答复相机开始发视频
void GB28181Server::ResponseCallAck(struct eXosip_t * peCtx, eXosip_event_t *je)
{
    osip_message_t *ack = NULL;
    eXosip_call_build_ack(eCtx, je->did, &ack);

    eXosip_lock(eCtx);
    eXosip_call_send_ack(eCtx, je->did, ack);
    eXosip_unlock(eCtx);
}

void GB28181Server::doSendBye(CameraDevice &device)
{
    eXosip_call_terminate (eCtx, call_cid, call_did);
//    SendBye(eCtx, device);
}

void GB28181Server::doSendBye(char *device_id)
{
    if(device_id)
    {
        for(int i=0; i<16; i++)
        {
            if(strcmp(session_id[i].sip_id, device_id)==0)
            {
//                SendBye(eCtx, i);
                eXosip_call_terminate (eCtx, session_id[i].cid, session_id[i].did);
                printf("send bye to %s, cid %d, did %d\n", session_id[i].sip_id, session_id[i].cid, session_id[i].did);
            }
        }
    }
}

void GB28181Server::doSendCatalog(const CameraDevice &device)
{
    SendQueryCatalog(eCtx, device);
}

void GB28181Server::doSendDeviceInfo(const CameraDevice &device)
{
    SendQueryDeviceInfo(eCtx, device);
}

void GB28181Server::doSendDeviceStatus(const CameraDevice &device)
{
    SendQueryDeviceStatus(eCtx, device);
}

void GB28181Server::doSendDeviceConfigBasic(const CameraDevice &device)
{
    SendQueryDeviceConfigBasic(eCtx, device);
}

void GB28181Server::doSendDeviceConfigVideo(const CameraDevice &device)
{
    SendQueryDeviceConfigVideo(eCtx, device);
}

void GB28181Server::doSendRecordInfo(const CameraDevice &device)
{
    SendQueryRecordInfo(eCtx, device);
}

void GB28181Server::doSendInvitePlay(const VideoChannel *channelNode)
{
    SendInvitePlay(eCtx, channelNode);
}

void GB28181Server::doSendInvitePlay(const CameraDevice &device)
{
    SendInvitePlay(eCtx, device);
}

void GB28181Server::doSendFinishPlay(const VideoChannel *channelNode)
{
    setCallFinished(((VideoChannel *)channelNode)->getCallId());
}

void GB28181Server::doSendParentMessage(CameraDevice &device, const char *msgBody)
{
    SendParentMessage(eCtx, device, msgBody);
}

void GB28181Server::doSendParentMessage(const char *deviceID, const char *msgBody)
{
    SendParentMessage(eCtx, deviceID, msgBody);
}

void GB28181Server::doSendParentCatalog(CameraDevice &device)
{
    char buf[512] = { 0 };

    const char *deviceId = device.DeviceID.c_str();

    // 直接拼接 Catalog Query XML（原实现依赖 mxml，现移除该外部依赖）
    snprintf(buf, sizeof(buf),
             "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
             "<Query><CmdType>Catalog</CmdType><SN>%d</SN><DeviceID>%s</DeviceID></Query>",
             SN++, deviceId);

    SendParentMessage(eCtx, device, buf);
}

void GB28181Server::heartbeat_task(struct eXosip_t *peCtx, HostDevice deviceNode)
{
    while(_register_success)
    {
        fprintf(stderr,"Keepalive\n");

        const char *deviceId = PARENT_SERVER_SIP_ID;
        const char *platformSipId = PARENT_SERVER_SIP_ID;

        const char *platformIpAddr= PARENT_SERVER_IP;
        int platformSipPort = PARENT_SERVER_PORT;

        const char *localSipId = SERVER_SIP_ID;
        const char *localIpAddr= LOCAL_IP;

        char buf[512] = { 0 };
        char dest_call[256], source_call[256];

        // 直接拼接 Keepalive Notify XML（原实现依赖 mxml，现移除该外部依赖）
        snprintf(buf, sizeof(buf),
                 "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
                 "<Notify><CmdType>Keepalive</CmdType><SN>%d</SN><DeviceID>%s</DeviceID>"
                 "<Status>OK</Status><Info>client</Info></Notify>",
                 SN_C++, deviceId);

        osip_message_t *message = NULL;
        snprintf(dest_call, 256, "sip:%s@%s:%d", platformSipId, platformIpAddr, platformSipPort);
        snprintf(source_call, 256, "sip:%s@%s:%d", localSipId, localIpAddr, LOCAL_PORT);
        int ret = eXosip_message_build_request(peCtx, &message, "MESSAGE", dest_call, source_call, NULL);
        if (ret == 0 && message != NULL)
        {
            osip_message_set_body(message, buf, strlen(buf));
            osip_message_set_content_type(message, "Application/MANSCDP");
            eXosip_lock(peCtx);
            eXosip_message_send_request(peCtx, message);
            eXosip_unlock(peCtx);
            APP_LOG("send xml:%s, dest_call:%s, source_call:%s, ok", buf, dest_call, source_call);
        }
        else
        {
            APP_LOG("eXosip_message_build_request failed!\n");
        }

        std::this_thread::sleep_for(std::chrono::seconds(20));
    }
}

void GB28181Server::start_sip_client(eXosip_t *eCtx, int expires)
{
    eXosip_register(eCtx, expires, false);
}

int GB28181Server::eXosip_register(eXosip_t *context,int expires, bool authon)  /*expires/注册消息过期时间，单位为秒*/
{
    int ret = 0;
    eXosip_event_t *je  = NULL;
    osip_message_t *reg = NULL;
    char from[100];/*sip:主叫用户名@被叫IP地址*/
    char proxy[100];/*sip:被叫IP地址:被叫IP端口*/
    const char *localSipId = SERVER_SIP_ID;
    const char *localIpAddr= LOCAL_IP;

    memset(from, 0, 100);
    memset(proxy, 0, 100);
    snprintf(from, sizeof(from),"sip:%s@%s:%d",  localSipId, GB_REALM, LOCAL_PORT);
    snprintf(proxy,sizeof(proxy), "sip:%s@%s:%d", PARENT_SERVER_IP, PARENT_SERVER_IP, PARENT_SERVER_PORT);


    if(authon)
    {
        eXosip_lock(context);
        APP_LOG("add authentication info");
        eXosip_clear_authentication_info(context);/*清除认证信息*/
        eXosip_add_authentication_info(context,localSipId, localSipId, GB_PASSWORD, "MD5", NULL)  ;/*添加主叫用户的认证信息*/
//        eXosip_register_build_register(context,je->rid, expires, &reg);
//        ret = eXosip_register_send_register(context,je->rid, reg);
        if(0 != ret)
        {
            APP_LOG("eXosip_register_send_register authorization error!\r\n");
            system("pause");return -1;
        }
        eXosip_unlock(context);

        return 0;
    }

    /*发送不带认证信息的注册请求*/
    eXosip_masquerade_contact (context, "3402000000", LOCAL_PORT);
    eXosip_set_user_agent (context, "eXosip");

    eXosip_lock(context);

    g_register_id = eXosip_register_build_initial_register(context,from, proxy, NULL, expires, &reg);

    if(0 > g_register_id)
    {
        eXosip_unlock(context);
        APP_LOG("eXosip_register_build_initial_register error!\r\n");
        system("pause");return -1;
    }
    APP_LOG("eXosip_register_build_initial_register success!\r\n");

    ret = eXosip_register_send_register(context,g_register_id, reg);
    eXosip_unlock(context);

    if(0 != ret)
    {
        APP_LOG("eXosip_register_send_register no authorization error!\r\n");
        system("pause");return -1;
    }
    APP_LOG("eXosip_register_send_register no authorization success!\r\n");

    APP_LOG("g_register_id=%d\r\n", g_register_id);

    return 0;
}

//发送请求catalog信息
int GB28181Server::SendQueryCatalog(struct eXosip_t *peCtx, CameraDevice deviceNode)
{
    fprintf(stderr,"sendQueryCatalog\n");

    int ret;

    const char *deviceId = deviceNode.DeviceID.c_str();
    const char *deviceIpAddr = deviceNode.IPAddress.c_str();
    const int  devicePort = deviceNode.Port;

    const char *platformSipId = SERVER_SIP_ID;
    const char *platformIpAddr= deviceNode.IPAddress.c_str();
    int platformSipPort = deviceNode.Port;

    const char *localSipId = SERVER_SIP_ID;
    const char *localIpAddr= LOCAL_IP;

    char buf[512] = { 0 };
    char dest_call[256], source_call[256];

    // 直接拼接 Catalog Query XML（原实现依赖 mxml，现移除该外部依赖）
    snprintf(buf, sizeof(buf),
             "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
             "<Query><CmdType>Catalog</CmdType><SN>%d</SN><DeviceID>%s</DeviceID></Query>",
             SN++, deviceId);

    osip_message_t *message = NULL;
    snprintf(dest_call, 256, "sip:%s@%s:%d", deviceId, deviceIpAddr, devicePort);
    snprintf(source_call, 256, "sip:%s@%s:%d", platformSipId, platformIpAddr, platformSipPort);
    ret = eXosip_message_build_request(peCtx, &message, "MESSAGE", dest_call, source_call, NULL);
    if (ret == 0 && message != NULL)
    {
        osip_message_set_body(message, buf, strlen(buf));
        osip_message_set_content_type(message, "Application/MANSCDP");
        eXosip_lock(peCtx);
        eXosip_message_send_request(peCtx, message);
        eXosip_unlock(peCtx);
        APP_LOG("send xml:%s, dest_call:%s, source_call:%s, ok", buf, dest_call, source_call);
    }
    else
    {
        APP_LOG("eXosip_message_build_request failed!\n");
    }

    return 0;
}

//发送请求device info信息
int GB28181Server::SendQueryDeviceInfo(struct eXosip_t *peCtx, CameraDevice deviceNode)
{
    fprintf(stderr,"sendQueryDeviceInfo\n");

    char sn[32] = {0};
    int ret;

    const char *deviceId = deviceNode.DeviceID.c_str();
    const char *deviceIpAddr = deviceNode.IPAddress.c_str();
    const int  devicePort = deviceNode.Port;

    const char *platformSipId = SERVER_SIP_ID;
    const char *platformIpAddr= deviceNode.IPAddress.c_str();
    int platformSipPort = deviceNode.Port;

    const char *localSipId = SERVER_SIP_ID;
    const char *localIpAddr= LOCAL_IP;

    char buf[512] = { 0 };
    char dest_call[256], source_call[256];

    // 直接拼接 DeviceInfo Query XML（原实现依赖 mxml，现移除该外部依赖）
    snprintf(buf, sizeof(buf),
             "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
             "<Query><CmdType>DeviceInfo</CmdType><SN>%d</SN><DeviceID>%s</DeviceID></Query>",
             SN++, deviceId);

    osip_message_t *message = NULL;
    snprintf(dest_call, 256, "sip:%s@%s:%d", deviceId, deviceIpAddr, devicePort);
    snprintf(source_call, 256, "sip:%s@%s:%d", platformSipId, platformIpAddr, platformSipPort);
    ret = eXosip_message_build_request(peCtx, &message, "MESSAGE", dest_call, source_call, NULL);
    if (ret == 0 && message != NULL)
    {
        osip_message_set_body(message, buf, strlen(buf));
        osip_message_set_content_type(message, "Application/MANSCDP");
        eXosip_lock(peCtx);
        eXosip_message_send_request(peCtx, message);
        eXosip_unlock(peCtx);
        APP_LOG("send xml:%s, dest_call:%s, source_call:%s, ok", buf, dest_call, source_call);
    }
    else
    {
        APP_LOG("eXosip_message_build_request failed!\n");
    }

    return 0;
}

//发送请求device status信息
int GB28181Server::SendQueryDeviceStatus(struct eXosip_t *peCtx, CameraDevice deviceNode)
{
    fprintf(stderr,"sendQueryDeviceStatus\n");

    char sn[32] = {0};
    int ret;

    const char *deviceId = deviceNode.DeviceID.c_str();
    const char *deviceIpAddr = deviceNode.IPAddress.c_str();
    const int  devicePort = deviceNode.Port;

    const char *platformSipId = SERVER_SIP_ID;
    const char *platformIpAddr= deviceNode.IPAddress.c_str();
    int platformSipPort = deviceNode.Port;

    const char *localSipId = SERVER_SIP_ID;
    const char *localIpAddr= LOCAL_IP;

    char buf[512] = { 0 };
    char dest_call[256], source_call[256];

    // 直接拼接 DeviceStatus Query XML（原实现依赖 mxml，现移除该外部依赖）
    snprintf(buf, sizeof(buf),
             "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
             "<Query><CmdType>DeviceStatus</CmdType><SN>%d</SN><DeviceID>%s</DeviceID></Query>",
             SN++, deviceId);

    osip_message_t *message = NULL;
    snprintf(dest_call, 256, "sip:%s@%s:%d", deviceId, deviceIpAddr, devicePort);
    snprintf(source_call, 256, "sip:%s@%s:%d", platformSipId, platformIpAddr, platformSipPort);
    ret = eXosip_message_build_request(peCtx, &message, "MESSAGE", dest_call, source_call, NULL);
    if (ret == 0 && message != NULL)
    {
        osip_message_set_body(message, buf, strlen(buf));
        osip_message_set_content_type(message, "Application/MANSCDP");
        eXosip_lock(peCtx);
        eXosip_message_send_request(peCtx, message);
        eXosip_unlock(peCtx);
        APP_LOG("send xml:%s, dest_call:%s, source_call:%s, ok", buf, dest_call, source_call);
    }
    else
    {
        APP_LOG("eXosip_message_build_request failed!\n");
    }

    return 0;
}

//发送请求device config basic信息
int GB28181Server::SendQueryDeviceConfigBasic(struct eXosip_t *peCtx, CameraDevice deviceNode)
{
    fprintf(stderr,"sendQueryDeviceConfigBasic\n");

    char sn[32] = {0};
    int ret;

    const char *deviceId = deviceNode.DeviceID.c_str();
    const char *deviceIpAddr = deviceNode.IPAddress.c_str();
    const int  devicePort = deviceNode.Port;

    const char *platformSipId = SERVER_SIP_ID;
    const char *platformIpAddr= deviceNode.IPAddress.c_str();
    int platformSipPort = deviceNode.Port;

    const char *localSipId = SERVER_SIP_ID;
    const char *localIpAddr= LOCAL_IP;

    char buf[512] = { 0 };
    char dest_call[256], source_call[256];

    // 直接拼接 ConfigDownload(BasicParam) Query XML（原实现依赖 mxml，现移除该外部依赖）
    snprintf(buf, sizeof(buf),
             "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
             "<Query><CmdType>ConfigDownload</CmdType><SN>%d</SN><DeviceID>%s</DeviceID>"
             "<ConfigType>BasicParam</ConfigType></Query>",
             SN++, deviceId);

    osip_message_t *message = NULL;
    snprintf(dest_call, 256, "sip:%s@%s:%d", deviceId, deviceIpAddr, devicePort);
    snprintf(source_call, 256, "sip:%s@%s:%d", platformSipId, platformIpAddr, platformSipPort);
    ret = eXosip_message_build_request(peCtx, &message, "MESSAGE", dest_call, source_call, NULL);
    if (ret == 0 && message != NULL)
    {
        osip_message_set_body(message, buf, strlen(buf));
        osip_message_set_content_type(message, "Application/MANSCDP");
        eXosip_lock(peCtx);
        eXosip_message_send_request(peCtx, message);
        eXosip_unlock(peCtx);
        APP_LOG("send xml:%s, dest_call:%s, source_call:%s, ok", buf, dest_call, source_call);
    }
    else
    {
        APP_LOG("eXosip_message_build_request failed!\n");
    }

    return 0;
}

//发送请求device config video信息
int GB28181Server::SendQueryDeviceConfigVideo(struct eXosip_t *peCtx, CameraDevice deviceNode)
{
    fprintf(stderr,"sendQueryDeviceConfigVideo\n");

    char sn[32] = {0};
    int ret;

    const char *deviceId = deviceNode.DeviceID.c_str();
    const char *deviceIpAddr = deviceNode.IPAddress.c_str();
    const int  devicePort = deviceNode.Port;

    const char *platformSipId = SERVER_SIP_ID;
    const char *platformIpAddr= deviceNode.IPAddress.c_str();
    int platformSipPort = deviceNode.Port;

    const char *localSipId = SERVER_SIP_ID;
    const char *localIpAddr= LOCAL_IP;

    char buf[512] = { 0 };
    char dest_call[256], source_call[256];

    // 直接拼接 ConfigDownload(VideoParamOpt) Query XML（原实现依赖 mxml，现移除该外部依赖）
    snprintf(buf, sizeof(buf),
             "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
             "<Query><CmdType>ConfigDownload</CmdType><SN>%d</SN><DeviceID>%s</DeviceID>"
             "<ConfigType>VideoParamOpt</ConfigType></Query>",
             SN++, deviceId);

    osip_message_t *message = NULL;
    snprintf(dest_call, 256, "sip:%s@%s:%d", deviceId, deviceIpAddr, devicePort);
    snprintf(source_call, 256, "sip:%s@%s:%d", platformSipId, platformIpAddr, platformSipPort);
    ret = eXosip_message_build_request(peCtx, &message, "MESSAGE", dest_call, source_call, NULL);
    if (ret == 0 && message != NULL)
    {
        osip_message_set_body(message, buf, strlen(buf));
        osip_message_set_content_type(message, "Application/MANSCDP");
        eXosip_lock(peCtx);
        eXosip_message_send_request(peCtx, message);
        eXosip_unlock(peCtx);
        APP_LOG("send xml:%s, dest_call:%s, source_call:%s, ok", buf, dest_call, source_call);
    }
    else
    {
        APP_LOG("eXosip_message_build_request failed!\n");
    }

    return 0;
}

//发送请求record info信息
int GB28181Server::SendQueryRecordInfo(struct eXosip_t *peCtx, CameraDevice deviceNode)
{
    fprintf(stderr,"sendQueryDeviceConfigVideo\n");

    char sn[32] = {0};
    int ret;

    const char *deviceId = deviceNode.DeviceID.c_str();
    const char *deviceIpAddr = deviceNode.IPAddress.c_str();
    const int  devicePort = deviceNode.Port;

    const char *platformSipId = SERVER_SIP_ID;
    const char *platformIpAddr= deviceNode.IPAddress.c_str();
    int platformSipPort = deviceNode.Port;

    const char *localSipId = SERVER_SIP_ID;
    const char *localIpAddr= LOCAL_IP;

    char buf[512] = { 0 };
    char dest_call[256], source_call[256];

    // 直接拼接 RecordInfo Query XML（原实现依赖 mxml，现移除该外部依赖）
    snprintf(buf, sizeof(buf),
             "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
             "<Query><CmdType>RecordInfo</CmdType><SN>%d</SN><DeviceID>%s</DeviceID>"
             "<StartTime>20210401</StartTime><EndTime>20210402</EndTime></Query>",
             SN++, deviceId);

    osip_message_t *message = NULL;
    snprintf(dest_call, 256, "sip:%s@%s:%d", deviceId, deviceIpAddr, devicePort);
    snprintf(source_call, 256, "sip:%s@%s:%d", platformSipId, platformIpAddr, platformSipPort);
    ret = eXosip_message_build_request(peCtx, &message, "MESSAGE", dest_call, source_call, NULL);
    if (ret == 0 && message != NULL)
    {
        osip_message_set_body(message, buf, strlen(buf));
        osip_message_set_content_type(message, "Application/MANSCDP");
        eXosip_lock(peCtx);
        eXosip_message_send_request(peCtx, message);
        eXosip_unlock(peCtx);
        APP_LOG("send xml:%s, dest_call:%s, source_call:%s, ok", buf, dest_call, source_call);
    }
    else
    {
        APP_LOG("eXosip_message_build_request failed!\n");
    }

    return 0;
}

//请求视频信息，SDP信息
int GB28181Server::SendInvitePlay(struct eXosip_t *peCtx, const VideoChannel *channelNode)
{
    const char *playSipId = channelNode->DeviceID.c_str();
    int rtp_recv_port = MEDIASERVER_RTP_PORT;

    char dest_call[256] = {0};
    char source_call[256] = {0};
    char route[256] = {0};
    char subject[128] = {0};

    osip_message_t *invite = NULL;
    int ret;

    const char *platformIpAddr= channelNode->IPAddress.c_str();
    int platformSipPort = channelNode->Port;

    char *localSipId = SERVER_SIP_ID;
    char *localIpAddr= LOCAL_IP;


    snprintf(dest_call, 256, "sip:%s@%s:%d", playSipId, platformIpAddr, platformSipPort);
    snprintf(source_call, 256, "sip:%s@%s", localSipId, localIpAddr);
    snprintf(route, 256, "sip:%s@%s:%d", playSipId, platformIpAddr, platformSipPort);
    snprintf(subject, 128, "%s:0,%s:0", playSipId, localSipId);

    ret = eXosip_call_build_initial_invite(peCtx, &invite, dest_call, source_call, route, subject);

    if (ret != 0)
    {
        fprintf(stderr,"eXosip_call_build_initial_invite failed, %s,%s,%s\n", dest_call, source_call, subject);
        return -1;
    }
    printf("call invite, %s,%s,%s\n", dest_call, source_call, subject);

    osip_via_t *via = NULL;
    osip_message_get_via(invite, 0, &via);

    int mRtpSSRC = channelNode->RtpSSRC;
    char ssrcStr[32]={0};
    sprintf(ssrcStr,"0%d",mRtpSSRC+100000000);

    //sdp
    char body[500];
    int bodyLen = snprintf(body, 500,
        "v=0\r\n"
        "o=%s 0 0 IN IP4 %s\r\n"
        "s=Play\r\n"
        "c=IN IP4 %s\r\n"
        "t=0 0\r\n"
        "m=video %d RTP/AVP 96 97 98\r\n"
        "a=rtpmap:96 PS/90000\r\n"
        "a=rtpmap:97 MPEG4/90000\r\n"
        "a=rtpmap:98 H264/90000\r\n"
        "a=recvonly\r\n"
        "y=%s\r\n",
//        localSipId, localIpAddr, "10.255.177.103", 6000, ssrcStr);//test
    localSipId, localIpAddr, localIpAddr, rtp_recv_port, ssrcStr);//ok

    osip_message_set_body(invite, body, bodyLen);
    osip_message_set_content_type(invite, "APPLICATION/SDP");
    eXosip_lock(peCtx);
    int call_id = eXosip_call_send_initial_invite(peCtx, invite);
    eXosip_unlock(peCtx);

    fprintf(stderr,"send invite %s \n call_id=%d\n", body, call_id);

    ((VideoChannel *)channelNode)->setCallId(call_id);

    // 媒体接收链路已移除：仅发送 INVITE/SDP，不实际接收 RTP 流

    return call_id;
}

int GB28181Server::SendInvitePlay(struct eXosip_t *peCtx, CameraDevice deviceNode)
{
    const char *playSipId = deviceNode.DeviceID.c_str();
    int rtp_recv_port = MEDIASERVER_RTP_PORT;

    char dest_call[256] = {0};
    char source_call[256] = {0};
    char route[256] = {0};
    char subject[128] = {0};

    osip_message_t *invite = NULL;
    int ret;

    const char *platformIpAddr= deviceNode.IPAddress.c_str();
    int platformSipPort = deviceNode.Port;

    char *localSipId = SERVER_SIP_ID;
    char *localIpAddr= LOCAL_IP;


    snprintf(dest_call, 256, "sip:%s@%s:%d", playSipId, platformIpAddr, platformSipPort);
    snprintf(source_call, 256, "sip:%s@%s", localSipId, localIpAddr);
    snprintf(route, 256, "sip:%s@%s:%d", playSipId, platformIpAddr, platformSipPort);
    snprintf(subject, 128, "%s:0,%s:0", playSipId, localSipId);

    ret = eXosip_call_build_initial_invite(peCtx, &invite, dest_call, source_call, route, subject);

    if (ret != 0)
    {
        fprintf(stderr,"eXosip_call_build_initial_invite failed, %s,%s,%s\n", dest_call, source_call, subject);
        return -1;
    }
    printf("call invite, %s,%s,%s\n", dest_call, source_call, subject);

    osip_via_t *via = NULL;
    osip_message_get_via(invite, 0, &via);

    int mRtpSSRC = deviceNode.RtpSSRC;
    char ssrcStr[32]={0};
    sprintf(ssrcStr,"0%d",mRtpSSRC+100000000);

    //sdp
    char body[500];
    int bodyLen = snprintf(body, 500,
        "v=0\r\n"
        "o=%s 0 0 IN IP4 %s\r\n"
        "s=Play\r\n"
        "c=IN IP4 %s\r\n"
        "t=0 0\r\n"
        "m=video %d RTP/AVP 96 97 98\r\n"
        "a=rtpmap:96 PS/90000\r\n"
        "a=rtpmap:97 MPEG4/90000\r\n"
        "a=rtpmap:98 H264/90000\r\n"
        "a=recvonly\r\n"
        "y=%s\r\n",
//        localSipId, "172.16.42.229", "172.16.42.229", 6000, ssrcStr);//test
    localSipId, localIpAddr, localIpAddr, rtp_recv_port, ssrcStr);//ok

    osip_message_set_body(invite, body, bodyLen);
    osip_message_set_content_type(invite, "APPLICATION/SDP");
    eXosip_lock(peCtx);
    int call_id = eXosip_call_send_initial_invite(peCtx, invite);
    eXosip_unlock(peCtx);

    fprintf(stderr,"send invite %s \n call_id=%d\n", body, call_id);

    deviceNode.setCallId(call_id);

    return call_id;
}


int GB28181Server::SendBye(struct eXosip_t *peCtx, int index)
{
    int ret;
    char dest_call[256], source_call[256];


printf("111111111111111111122222222222222222222 \n");
    osip_message_t *message = NULL;
//    snprintf(dest_call, 256, "sip:%s@%s:%d", deviceId, deviceIpAddr, devicePort);
    snprintf(dest_call, 256, "sip:%s@%s:%d", conf.camera_sip[index], conf.camera_ip[index], conf.local_port);
    snprintf(source_call, 256, "sip:%s@%s:%d", SERVER_SIP_ID, LOCAL_IP, LOCAL_PORT);
    printf("%s\n%s\n", source_call, dest_call);
    ret = eXosip_message_build_request(peCtx, &message, "BYE", dest_call, source_call, NULL);
    if (ret == 0 && message != NULL)
    {
        eXosip_lock(peCtx);
        eXosip_message_send_request(peCtx, message);
        eXosip_unlock(peCtx);
    }
    else
    {
        APP_LOG("eXosip_message_build_request failed!\n");
    }

    return 0;
}

int GB28181Server::SendBye(struct eXosip_t *peCtx, CameraDevice deviceNode)
{
    int ret;
    char dest_call[256], source_call[256];

    const char *deviceId = deviceNode.DeviceID.c_str();
    const char *deviceIpAddr = deviceNode.IPAddress.c_str();
    const int  devicePort = deviceNode.Port;

    const char *platformSipId = SERVER_SIP_ID;
    const char *platformIpAddr= deviceNode.IPAddress.c_str();
    int platformSipPort = deviceNode.Port;

    const char *localSipId = SERVER_SIP_ID;
    const char *localIpAddr= LOCAL_IP;

    printf("111111111111111111122222222222222222222 \n");
    osip_message_t *message = NULL;
    snprintf(dest_call, 256, "sip:%s@%s:%d", deviceId, deviceIpAddr, devicePort);
//    snprintf(dest_call, 256, "sip:%s@%s:%d", "9430021320165", "10.255.174.165", 5060);
    snprintf(source_call, 256, "sip:%s@%s:%d", SERVER_SIP_ID, LOCAL_IP, LOCAL_PORT);
    ret = eXosip_message_build_request(peCtx, &message, "BYE", dest_call, source_call, NULL);
    if (ret == 0 && message != NULL)
    {
        eXosip_lock(peCtx);
        eXosip_message_send_request(peCtx, message);
        eXosip_unlock(peCtx);
    }
    else
    {
        APP_LOG("eXosip_message_build_request failed!\n");
    }



    return 0;
}

///设置发送invite请求结束
bool GB28181Server::setCallFinished(int callId)
{
    bool isSucceed = false;

    for(CameraDevice &deviceNode : mDeviceList)
    {
        for(VideoChannel* channelNode : deviceNode.channelList)
        {
            printf("=================== server set call finish %d %d\n", channelNode->getCallId(), callId);
            if (channelNode->getCallId() == callId)
            {
                channelNode->setCallId(-1);
                isSucceed = true;
//                break;
            }
        }
        if (deviceNode.getCallId() == callId)
        {
            deviceNode.setCallId(-1);
            isSucceed = true;
//                break;
        }

    }

    return isSucceed;
}

VideoChannel* GB28181Server::getVideoChannel(int ssrc)
{
    VideoChannel* channel = nullptr;

    if (mDeviceVideoChannelMap.find(ssrc) != mDeviceVideoChannelMap.end())
    {
        channel = mDeviceVideoChannelMap[ssrc];
    }

    return channel;
}

int GB28181Server::SendParentMessage(eXosip_t *peCtx, CameraDevice deviceNode, const char *msgBody)
{
    const char *deviceSipId = deviceNode.DeviceID.c_str();

    const char *deviceIpAddr= deviceNode.IPAddress.c_str();
    int deviceSipPort = deviceNode.Port;

    char parent_sip_id[100], parent_ip_addr[100];
    int parent_ip_port;
    mGB28181ServerEventHandle->onParentParam(parent_sip_id, parent_ip_addr, &parent_ip_port);

    const char *localSipId = SERVER_SIP_ID;
    const char *localIpAddr= LOCAL_IP;

    char dest_call[256], source_call[256];
    osip_message_t *message = NULL;
    int ret;
    snprintf(dest_call, 256, "sip:%s@%s:%d", deviceSipId, deviceIpAddr, deviceSipPort);
    snprintf(source_call, 256, "sip:%s@%s:%d", parent_sip_id, parent_ip_addr, parent_ip_port);
    ret = eXosip_message_build_request(peCtx, &message, "MESSAGE", dest_call, source_call, NULL);
    if (ret == 0 && message != NULL)
    {
        osip_message_set_body(message, msgBody, strlen(msgBody));
        osip_message_set_content_type(message, "Application/MANSCDP");
        eXosip_lock(peCtx);
        eXosip_message_send_request(peCtx, message);
        eXosip_unlock(peCtx);
        APP_LOG("\nsend parent xml:\n%s \ndest_call:%s, source_call:%s, ok\n", msgBody, dest_call, source_call);
    }
    else
    {
        APP_LOG("eXosip_message_build_request failed!\n");
    }
}

int GB28181Server::SendParentMessage(eXosip_t *peCtx, const char* deviceId, const char *msgBody)
{
    printf("SendParentMessage out to ipc\n");
    std::string deviceSipId = deviceId;
    int ipc_index = get_ipc_index((char*)deviceId);

    if(ipc_index < 0)
        return 0;

    std::string deviceIpAddr= ipc_list[ipc_index].IPAddress;
    int deviceSipPort = ipc_list[ipc_index].Port;

    char dest_call[256], source_call[256];
    osip_message_t *message = NULL;
    int ret;
    snprintf(dest_call, 256, "sip:%s@%s:%d", deviceSipId.c_str(), deviceIpAddr.c_str(), deviceSipPort);
    snprintf(source_call, 256, "sip:%s@%s:%d", SERVER_SIP_ID, LOCAL_IP, LOCAL_PORT);


    ret = eXosip_message_build_request(peCtx, &message, "MESSAGE", dest_call, source_call, NULL);
    if (ret == 0 && message != NULL)
    {
        osip_message_set_body(message, msgBody, strlen(msgBody));
        osip_message_set_content_type(message, "Application/MANSCDP");
        eXosip_lock(peCtx);
        eXosip_message_send_request(peCtx, message);
        eXosip_unlock(peCtx);
        APP_LOG("\nsend parent xml:\n%s \ndest_call:%s, source_call:%s, ok\n", msgBody, dest_call, source_call);
    }
    else
    {
        APP_LOG("eXosip_message_build_request failed!\n");
    }
}
