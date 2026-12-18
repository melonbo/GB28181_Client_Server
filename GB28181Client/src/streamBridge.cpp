#include "streamBridge.h"
using namespace std;
#include <string>
#include <sstream>
#include "GB28181Client/src/device.h"
#include <sys/prctl.h>

FILE *fp2;
streamBridge::streamBridge()
{
    _ssrc = rand();
    fp2 = fopen("ipc2.ps", "w");
}

void streamBridge::start()
{
    build_net_client();

    if(invite_type==1)
    {
        _rtp_receiver_thread = std::make_shared<std::thread>(&streamBridge::start_rtp_receiver, this);
        _rtp_receiver_thread->detach();
//        start_rtp_receiver();
    }
    else
        pushRecordStream();
}

void streamBridge::stop()
{
    static int tic=0;
    try{
        printf("bridge %s stop, invite_type is %d\n", m_call_id_number, invite_type);
        if(invite_type == 1)
            stop_rtp_receiver();
        else
        {
            printf("release nalu playback mem %p\n", _nalu_playback);
            if(_nalu_playback)
            {
                _nalu_playback->stop();
                printf("wait nalu playback stop %p\n", _nalu_playback);
                while(_nalu_playback->isRunning)
                {
                    tic++;
                    if(tic==100)
                    {
                        _nalu_playback->isRunning = false;
                        tic = 0;
                    }
                    usleep(100);
                    printf("wait nalu playback stop\n");
                }
                printf("delete nalu playback 1, %p\n", _nalu_playback);
                usleep(1000);
                if(_nalu_playback)
                    delete _nalu_playback;
                _nalu_playback = NULL;
            }
            _is_pause = true;
            _is_pushing = false;
        }
        printf("_net_client release %p\n", _net_client);
        if(_net_client){
            _net_client->release();
            delete _net_client;
            _net_client = nullptr;
        }
    }
    catch (exception& e)
    {
        printf("steam bridge stop, error %s\n", e.what());
    }
}

void streamBridge::build_net_client()
{
    if(_net_client) return;
    _net_client = new NetClient(_is_tcp);
    printf("build_net_client, %p\n", _net_client);

    int status = _is_tcp ? _net_client->bind(_local_ip,_listen_port+10000,_target_ip,_target_port) :_net_client->bind(_local_ip,NetClientPortBase++);

    if ( 0 != status){
        printf("_net_client bind port %d failed\n", _local_port+10000);
        return;
    }
    _is_pushing = true;
}

void streamBridge::start_rtp_receiver()
{
    mRtpReciever = new RtpReciever();
    mRtpReciever->setParent((char*)this);
    mRtpReciever->start(); //启动rtp监听线程

//    while(1)
//    {
//        if(mRtpReciever)
//        {
//            if(mRtpReciever->mIsStop)
//            {
//                printf("mRtpReciever stop running\n");
//                if(_net_client){
//                    _net_client->release();
//                    delete _net_client;
//                    _net_client = nullptr;
//                }
//                break;
//            }
//        }
//        sleep(1);
//    }
//    mRtpReciever = NULL;
}

void streamBridge::stop_rtp_receiver()
{
    mRtpReciever->stop();
}

#define BUF_SIZE (1<<20)
//ipc stream
void streamBridge::sendRtpPacket(const char* rtp_packet, int rtp_packet_length)
{
    char frame[BUF_SIZE] = { 0 };
    static char context[BUF_SIZE];
    static int context_len = 0;
    uint8_t ps_start_code[4] = {0x00, 0x00, 0x01, 0xba};
    int len = 0;
    char *ps_header_start;
    char *cursor = NULL;
    char tmp[500];


    if(rtp_packet_length < 12)
        return;

    if (!_is_pause && _net_client) {
        if(stream_type_out==1)
        {
            //_net_client->send_packet("10.255.177.101", _target_port, rtp_packet, rtp_packet_length);
            _net_client->send_packet(_target_ip, _target_port, rtp_packet, rtp_packet_length);
        }
        else
        {
            ps_header_start = (char*)(rtp_packet+12);

            //parse
            if(memcmp(ps_header_start, ps_start_code, 3)!=0)
            {
                memcpy(&context[context_len], ps_header_start, rtp_packet_length-12);
                context_len += rtp_packet_length-12;
                return;
            }

            memcpy(tmp, rtp_packet, 500);
            for(int i=0; i<500; i++)
                printf("%02x ", (uint8_t)tmp[i]);
            printf("\n");

            cursor = context;
            while(context_len)
            {
                len = lts_ps_demux(&g_demux, (uint8_t*)cursor, context_len);
                if(len>0)
                    printf("[%d/%d] is_pes[%d] es_len = %d, pts = %lld\n",g_demux.program_no, g_demux.stream_no, g_demux.is_pes, g_demux.es_len, (long long)g_demux.pts);
                else
                    break;

                if(g_demux.is_pes)
                {
                    payload_type = ((uint8_t)cursor[3]==0xe0)?96:33;
                }
                cursor = cursor+len;
                context_len -= len;
            }

            context_len = 0;
            memcpy(context, ps_header_start, rtp_packet_length-12);
            context_len += rtp_packet_length-12;


            //pakcet
            if(len > 0)
            {
                if(g_demux.is_pes)
                {
                    es.program_number = 0;
                    es.stream_number = 0;
                    es.frame = g_demux.es_ptr;
                    es.length = g_demux.es_len;
                    es.is_key = (g_demux.es_len>20*1024);					// 这里简单处理，认为信息帧（非数据帧）为关键帧。
                    es.pts = g_demux.pts;
                    es.ps_pes_length = 8000;

                    int rets = lts_ts_stream(&es, (uint8_t *)frame, BUF_SIZE, &g_prog_info);
                    char* cursor = (char*)frame;

                    for(int i=0; i<(rets/TS_PKG_LEN); i++)
                    {
                        packetRtp(TS_PKG_LEN, es.pts, &rtp_seq_ts, cursor);

                        cursor += TS_PKG_LEN;
                    }

                }
            }

        }
    }
    else
    {
        printf("11111 %d %p\n", _is_pause, _net_client);
    }

}

void streamBridge::pushRecordStream()
{
    _push_stream_thread = std::make_shared<std::thread>(&streamBridge::push_task, this);
    _push_stream_thread->detach();
}


//for video record
void streamBridge::push_task()
{
    prctl(PR_SET_NAME,"streamBridge");
    int time_base = 90000;
    int fps = 25;
    int send_packet_interval = 1000 / fps;

    int interval = time_base / fps;
    long pts = 0;
    char frame[BUF_SIZE] = { 0 };
    int rtp_seq = 0;
    int frame_index = 0;

    nalu = new Nalu();
    nalu->packet = (char *)malloc(1024*1024);
    nalu->length = 1024 * 1024;

    Nalu *nalu_2 = new Nalu();
    nalu_2->packet = (char *)malloc(1024*1024);
    nalu_2->length = 1024 * 1024;
    int ic=0;

    extern std::vector<Nalu*> nalu_vector;
    if(strlen(_record_name)<10)
    {
        printf("record is null, return");
        return;
    }

    if(_nalu_playback == NULL)
        _nalu_playback = new PlayBack;
    _nalu_playback->setFileName(_record_name);
    printf("set playback video name %s\n", _record_name);

    _nalu_playback->start();
    payload_type = 1;
    struct timeval time_last = {0,0};
    struct timeval time_now;
    gettimeofday(&time_last, NULL);

    if(time_offset_download > 0)
    {
        printf("time_offset_download %d, seek\n", time_offset_download);
        seek(0, time_offset_download);
    }

    int count = 0;

    while (_is_pushing) {
        if (!_nalu_playback->mFinished) {
            if (!_is_pushing) {
                printf("stop pushinng \n");
                break;
            }
            if(_is_pause)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(38));
                continue;
            }
            if (!_nalu_playback->get_nalu(nalu)) {
                continue;
            }
//            bool ret = _nalu_provider->get_nalu(ic++, nalu_2);


            if(nalu->frame_index < time_offset_download*25)
            {
                printf("jump frame, frame index %d, offset frame %d, offset seconds %d\n", nalu->frame_index, time_offset_download*25, time_offset_download);
                continue;
            }

            if(nalu->frame_index > (time_offset_download+time_long_download)*25)
            {
                printf("arrive end, goto end\n");
                goto end;
            }

            if(nalu->type == NALU_TYPE_AUDIO)
            {

            }
            else
            {
                gettimeofday(&time_now, NULL);
                int64_t msec = (time_now.tv_sec-time_last.tv_sec)*1000+(time_now.tv_usec-time_last.tv_usec)/1000;
                //printf("frame %d, offtime %d, timelong %d, time_sleep %d, time_interval %d, msec %lld\n", nalu->frame_index, time_offset_download, time_long_download, time_interval-msec, time_interval, msec);

                if(msec < time_interval)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(time_interval-msec));
                }

                gettimeofday(&time_now, NULL);
                memcpy(&time_last, &time_now, sizeof(struct timeval));
            }


//            if(nalu->type == NALU_TYPE_AUDIO)
//                fwrite(nalu->packet, 1, nalu->length, fp2);
//            char file_01[100];
//            char file_02[100];
//            sprintf(file_01, "frame_qian/%04d.h264", nalu->frame_index);
//            sprintf(file_02, "frame_hou/%04d.ps", nalu->frame_index);
//            FILE *fp1 = fopen(file_01, "w");

//            fwrite(nalu->packet, 1, nalu->length, fp1);
//            fclose(fp1);

            int frame_len = 0;
            packetPes(nalu, &frame_len, pts, frame);

//            FILE* fp2 = fopen(file_02, "w");
            fwrite(frame, 1, frame_len, fp2);
//            fclose(fp2);

            if(count == 100){
                printf("packetPes pts=%ld, interval=%d, playback_scale=%f\n", pts, interval, playback_scale);
                count = 0;
            }


            if(stream_type_out == 1)
            {
                //组包rtp
//                fwrite(frame, 1, frame_len, fp2);
                if(nalu->type == NALU_TYPE_AUDIO){
                    payload_type = 96;
                    printf("payload is audio\n");
                    long pts_audio = pts;
                    if(!packetRtp(frame_len, pts_audio, &rtp_seq, frame))
                    {
                        printf("packe rtp, goto end\n");
                        goto end;
                    }
                }
                else
                {
                    payload_type = 96;
                    printf("payload is video\n");
                    if(!packetRtp(frame_len, pts, &rtp_seq, frame))
                    {
                        printf("packe rtp, goto end\n");
                        goto end;
                    }
                    pts += interval;
                }


            }
            else if(stream_type_out == 2)
            {
                es.program_number = 0;
                es.stream_number = 0;
                es.frame = (uint8_t *)nalu->packet;
                es.length = nalu->length;
                es.is_key = (nalu->type==NALU_TYPE_IDR);					// 这里简单处理，认为信息帧（非数据帧）为关键帧。
                es.pts = 3600L * frame_index;		// 示例中按帧率为25fps累计时间戳。正式使用应根据帧实际的时间戳填写。
                es.ps_pes_length = 8000;
                frame_index++;

                int rets = lts_ts_stream(&es, (uint8_t *)frame, BUF_SIZE, &g_prog_info);
                char* cursor = frame;

                for(int i=0; i<(rets/TS_PKG_LEN); i++)
                {
                    if(!packetRtp(TS_PKG_LEN, pts, &rtp_seq, cursor))
                    {
                        printf("packetRtp goto end\n");
                        goto end;
                    }

                    cursor += TS_PKG_LEN;
                }
            }


//            pts += interval/playback_scale;
            /*ULONGLONG end_time = GetTickCount64();
            ULONGLONG dis = end_time - start_time;
            if (dis < send_packet_interval) {
                std::this_thread::sleep_for(std::chrono::milliseconds(send_packet_interval -dis));
            }*/
            //std::this_thread::sleep_for(std::chrono::milliseconds(38));
        }
        else
        {
            _is_pushing = false;
            printf("11111111111111111111111 _nalu_playback->mFinished %d\n", _nalu_playback->mFinished);
        }
    }

end:
    printf("********************** steamBridge release start *********************\n");
    printf("_nalu_playback %p\n", _nalu_playback);
    if(_nalu_playback)
        printf("======= _is_pushing %d, _nalu_playback->mFinished %d\n", _is_pushing, _nalu_playback->mFinished);

    ((Device*)m_parent)->stopPlayback(m_call_id_number, m_call_id_host);

    try {
        stop();
        printf("delete nalu %p\n", nalu);
        if (nalu != nullptr) {
            if (nalu->packet) {
                delete nalu->packet;
                nalu->packet = nullptr;
            }

            delete nalu;
            nalu = nullptr;
        }
        _is_pushing = false;
        is_release_ready = true;
        printf("stop pushing 1\n");
    }
    catch (exception& e) {
        printf("catch runtime error. %s\n", e.what());
    }

    printf("########################### steamBridge release finished###########################\n");
    printf("======= _is_pushing %d\n",_is_pushing);
}

void streamBridge::packetPes(Nalu *nalu, int* index, long pts, char* frame)
{
    char ps_header[PS_HDR_LEN] = {0};
    char ps_system_header[SYS_HDR_LEN] = { 0 };
    char ps_map_header[PSM_HDR_LEN] = { 0 };
    char pes_header[PES_HDR_LEN] = { 0 };

    NaluType  type = nalu->type;
    int length = nalu->length;
    char *packet = nalu->packet;
//printf("send packet %d, type %d\n", rtp_seq, type);

    if(stream_type_out==1)
    {
        if (NALU_TYPE_IDR == type) {

            gb28181_make_ps_header(ps_header, pts);

            memcpy(frame,ps_header,PS_HDR_LEN);
            (*index) += PS_HDR_LEN;

            gb28181_make_sys_header(ps_system_header, 0x3f);

            memcpy(frame+ (*index), ps_system_header, SYS_HDR_LEN);
            (*index) += SYS_HDR_LEN;

            gb28181_make_psm_header(ps_map_header);

            memcpy(frame + (*index), ps_map_header, PSM_HDR_LEN);
            (*index) += PSM_HDR_LEN;

        }
        else {
            gb28181_make_ps_header(ps_header, pts);

            memcpy(frame, ps_header, PS_HDR_LEN);
            (*index) += PS_HDR_LEN;
        }
    }

    //封装pes
    if(nalu->type==NALU_TYPE_AUDIO)
        gb28181_make_pes_header(pes_header,0xc0, length,pts,pts);
    else
        gb28181_make_pes_header(pes_header,0xe0, length,pts,pts);

    memcpy(frame+(*index), pes_header, PES_HDR_LEN);
    (*index) += PES_HDR_LEN;


    memcpy(frame + (*index), packet, length);
    (*index) += length;
}

void streamBridge::packetTs(char* frame_src ,char* frame_dst, Ts_header *p, int adapt)
{
    char* cur = frame_dst;
    memcpy(cur, p, sizeof(Ts_header));
    cur += sizeof(Ts_header);
    memset(cur, 0xff, adapt);
    cur += adapt;
    memcpy(cur, frame_src, TS_PKG_LEN-TS_HDR_LEN-adapt);
}

int streamBridge::write_ts_header(Ts_header *p, char* frame)
{

}

int streamBridge::write_pes_header(Pes_header *pes, char* frame)
{

}

bool streamBridge::packetRtp(int index, long pts, int *rtp_seq, char *frame)
{
    fwrite(frame, 1, index, fp2);
    int single_packet_max_length = 1400;
    char rtp_header[RTP_HDR_LEN] = { 0 };
    int ssrc = _ssrc;
    char rtp_packet[RTP_HDR_LEN+1400*2] = { 0 };


    int rtp_packet_count = ((index - 1) / single_packet_max_length) + 1;

    for (int i = 0; i < rtp_packet_count; i++) {

        gb28181_make_rtp_header(rtp_header,*rtp_seq,pts,ssrc, i == (rtp_packet_count - 1), payload_type);

        int writed_count = single_packet_max_length;

        if ((i + 1)*single_packet_max_length > index) {
            writed_count = index - (i* single_packet_max_length);
        }
        //添加包长字节
        int rtp_start_index=0;

        unsigned short rtp_packet_length = RTP_HDR_LEN + writed_count;
        if (_is_tcp) {
            unsigned char  packt_length_ary[2];
            packt_length_ary[0] = (rtp_packet_length >> 8) & 0xff;
            packt_length_ary[1] = rtp_packet_length & 0xff;
            memcpy(rtp_packet, packt_length_ary, 2);
            rtp_start_index = 2;
        }
        memcpy(rtp_packet+ rtp_start_index,rtp_header,RTP_HDR_LEN);
        memcpy(rtp_packet+ +rtp_start_index + RTP_HDR_LEN,frame+ (i* single_packet_max_length), writed_count);
        if(*rtp_seq == 0xffff)
            *rtp_seq = 0;
        else
            (*rtp_seq)+=1;

        if (!_is_pause && _net_client) {
//            printf("666666666666666, type %d, rtp_seq %d, pts %d\n", stream_type_out, *rtp_seq, pts);
            _net_client->send_packet(_target_ip, _target_port, rtp_packet, rtp_start_index + rtp_packet_length);
//            _net_client->send_packet("10.255.174.157", 9000, rtp_packet, rtp_start_index + rtp_packet_length);
        }
        else {
            /*if (nalu != nullptr) {
                delete nalu;
                nalu = nullptr;
            }
            return;*/
            return false;
        }
    }
    return true;
}

void streamBridge::seek(bool direction, int num)
{
    printf("================ num %d\n", num);
    nalu->frame_index = num*25;
    //_nalu_playback->seeks(num);
    _nalu_playback->set_seeks(num);
}

void streamBridge::setVideoList(QList <t_record_info> tmp_list)
{
    video_list = tmp_list;
    video_list_num=tmp_list.size();
}

int streamBridge::getIndexVideoList(char *name)
{
    for(int i=0;i<video_list_num;i++)
    {
        if((char*)strcmp(video_list.at(i).file_name, name)==0)
            return i;
    }
    return -1;
}

void streamBridge::setTimeInterval(float val)
{
    time_interval = int(TIME_25_FRAME/val);

    if(invite_type == 3)
        playback_scale = 1;
    else
        playback_scale = val;

    printf("time_interval %d, invite_type %d, playback_scale %f, input val %f\n", time_interval, invite_type, playback_scale, val);

}
