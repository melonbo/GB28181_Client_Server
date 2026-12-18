#ifndef PLAYBACK_H
#define PLAYBACK_H

#include <stdint.h>
#include <string.h>
#include <iostream>
#include <Nalu.h>
#include <QList>
#include "util.h"
#include <mutex>
#define TS_PACKET_SIZE 188
#define MTU 1500

extern "C"{
    #include <libavformat/avformat.h>
}

struct NALUINFO{
    uint8_t *nalu_start;
    int nalu_head_len;
    int nalu_len;//inclue start code
};

class PlayBack
{
public:
    PlayBack();
    ~PlayBack();

public:
    void start();
    void stop(){mFinished = true;}
    int open(char* url);
    void seeks(int64_t num);
    void set_seeks(int64_t num){seek_num=num;}
    void seek_late(int64_t num);
    int open_codec_context(int *stream_idx, AVCodecContext **dec_ctx, AVFormatContext *fmt_ctx, enum AVMediaType type);
    int decode_packet(int *got_frame, int cached);
    bool get_nalu(Nalu* target);
    void setFileName(char* path){strcpy(file_url, path); printf("set playback file name %s\n", file_url);}
    int getNaluNum(uint8_t* buf, int len);
    uint8_t* getNaluInfo(uint8_t* buf, int len, struct NALUINFO *nalu);
    int getNaluHeadLen(uint8_t* buf);
    uint8_t* getNaluEnd(uint8_t* buf, int len);
    int removeNaluSei(uint8_t *buf, int len, uint8_t *dst, int *nalu_type);
    int getRecordInfor(char *file, int64_t* duration, int64_t* offtime);
    Nalu mNalu;
    bool getFrame;
    bool mFinished = false;
    char file_url[1024];
    int naluPosArray[10][2];
    struct NALUINFO nalu_info[10];
    bool isRunning;
    int64_t time_stamp_start;
    int trans_file = 0;
    bool isPlayEndFile = false;
    std::mutex mutext_nalu;

    AVFormatContext *fmt_ctx = NULL;
    AVCodecContext *video_dec_ctx = NULL, *audio_dec_ctx;
    int width, height;
    enum AVPixelFormat pix_fmt;
    AVStream *video_stream = NULL, *audio_stream = NULL;
    const char *src_filename = NULL;
    const char *video_dst_filename = NULL;
    const char *audio_dst_filename = NULL;
    FILE *video_dst_file = NULL;
    FILE *audio_dst_file = NULL;

    uint8_t *video_dst_data[4] = {NULL};
    int      video_dst_linesize[4];
    int video_dst_bufsize;

    int video_stream_idx = -1, audio_stream_idx = -1;
    AVFrame *frame = NULL;
    AVPacket pkt;
    int video_frame_count = 0;
    int audio_frame_count = 0;
    int refcount = 0;
    char buf[MTU];
    unsigned int count = 0;

    int video_num;
    int seek_later = 0;
    int seek_file_index = 0;
    int seek_pos_later = 0;
    int64_t seek_num = 0;

    void setVideoList(QList <t_record_info> tmp_list);
    int getIndexVideoList(char *name);
    int getIndexVideoBySeek(int num);


protected:
    bool mIsStop;
    bool mIsThreadRunning;
    void run();
};

#endif // PLAYBACK_H
