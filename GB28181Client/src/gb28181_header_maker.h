#pragma once
#ifndef __GB28181_HEADER_MAKER_H__
#define __GB28181_HEADER_MAKER_H__

#include "bits.h"

#define PS_HDR_LEN  14
#define SYS_HDR_LEN 18
#define PSM_HDR_LEN 24
#define PES_HDR_LEN 19
#define RTP_HDR_LEN 12

#define RTP_PKT_END 1
#define RTP_PKT_APPENDING 0

#define TS_HDR_LEN 4
#define TS_PKG_LEN 188

#define Program_map_PID 0x0003    //pmt节目pid，也会关联到pat表
#define Elementary_PID 0x00E0    //pes流类型对应的pid,也会关联到pmt表

/*
// 每条流的详情
typedef struct
{
    uint8_t type;			// [I]媒体类型
    uint8_t stream_id;		// [O]实体流ID（与PES头部id相同）
    int es_pid;				// [O]实体流的PID
    int continuity_counter;	// [O] TS包头部的连续计数器, 外部需要维护这个计数值, 必须每次传入上次传出的计数值
} TsStreamSpec;

// 每个节目的详情
#define MAX_STREAM_NUM		(4)

typedef struct
{
    int stream_num;			// [I]这个节目包含的流个数
    int key_stream_id;		// {I]基准流编号
    int pmt_pid;			// [O]这个节目对应的PMT表的PID（TS解码用）
    int mux_rate;			// [O]这个节目的码率，单位为50字节每秒(PS编码用)
    TsStreamSpec stream[MAX_STREAM_NUM];
} TsProgramSpec;

#define MAX_PROGRAM_NUM		(1)
typedef struct
{
    int program_num;		// [I]这个TS流包含的节目个数，对于PS该值只能为1
    int pat_pmt_counter;	// [O]PAT、PMT计数器
    TsProgramSpec prog[MAX_PROGRAM_NUM];
} TsProgramInfo;

typedef struct
{
    char program_number_high8;
    char program_number_low8;
    char program_map_PID_high5: 5,
         reserved: 3;
    char program_map_PID_low8;
} __attribute__((packed))
pat_map_array;

// PAT
typedef struct
{
    char table_id;
    char section_length_high4: 4,
         reserved1: 2,
         zero: 1,
         section_syntax_indicator: 1;
    char section_length_low8;
    char transport_stream_id_high8;
    char transport_stream_id_low8;
    char current_next_indicator: 1,
         version_number: 5,
         reserved2: 2;
    char section_number;
    char last_section_number;
} __attribute__((packed))
pat_section;

// PMT
typedef struct
{
    char table_id;
    char section_length_high4: 4,
         reserved1: 2,
         zero: 1,
         section_syntax_indicator: 1;
    char section_length_low8;
    char program_number_high8;
    char program_number_low8;
    char current_next_indicator: 1,
         version_number: 5,
         reserved2: 2;
    char section_number;
    char last_section_number;
    char PCR_PID_high5: 5,
         reserved3: 3;
    char PCR_PID_low8;
    char program_info_length_high4: 4,
         reserved4: 4;
    char program_info_length_low8;
} __attribute__((packed))
pmt_section;

typedef struct
{
    char stream_type;
    char elementary_PID_high5: 5,
         reserved1: 3;
    char elementary_PID_low8;
    char ES_info_length_high4: 4,
         reserved2: 4;
    char ES_info_length_low8;
} __attribute__((packed))
pmt_stream_array;

// TS pure header
typedef struct
{
    char sync_byte;
    char PID_high5: 5,
         transport_priority: 1,
         payload_unit_start_indicator: 1,
         transport_error_indicator: 1;
    char PID_low8;
    char continuity_counter: 4,
         adaptation_field_control: 2,
         transport_scrambling_control: 2;
} __attribute__((packed))
ts_pure_header;

// TS adaptation flags
typedef struct
{
    char adaptation_field_extension_flag: 1,
         transport_private_data_flag: 1,
         splicing_point_flag: 1,
         OPCR_flag: 1,
         PCR_flag: 1,
         elementary_stream_priority_indicator: 1,
         random_access_indicator: 1,
         discontinuity_indicator: 1;
} __attribute__((packed))
ts_adaptation_flags;

// TS header
typedef struct
{
    ts_pure_header head;
    unsigned char adaptation_field_length;
    ts_adaptation_flags flags;
} __attribute__((packed))
ts_header;

typedef void (*SEGCALLBACK)(uint8_t *buf, int len, void *ctx);

// 实体流帧信息
typedef struct
{
    int program_number; // 节目编号，就是TsProgramInfo中prog数组下标，对于PS该值只能为0
    int stream_number;	// 流编号，就是TsProgramSpec中stream数组下标
    uint8_t *frame;		// 帧数据
    int length;			// 帧长度
    int is_key;			// 当前帧TS流化时是否带PAT和PMT
    uint64_t pts;		// 时间戳, 90kHz
    int ps_pes_length;	// 需要切分成PES的长度，该参数只对PS有效，最大不能超过MAX_PES_LENGTH
    SEGCALLBACK segcb;	// 对于PS，当生成一段数据（头部或PES）回调，不用可设为NULL
    void *ctx;			// 回调上下文
} TEsFrame;
*/

/***
 *@remark:   ps头的封装,里面的具体数据的填写已经占位，可以参考标准
 *@param :   pData  [in] 填充ps头数据的地址
 *           s64Src [in] 时间戳
 *@return:   0 success, others failed
*/
int gb28181_make_ps_header(char *pData, int64_t s64Scr);



/***
 *@remark:   sys头的封装,里面的具体数据的填写已经占位，可以参考标准
 *@param :   pData  [in] 填充ps头数据的地址
 *@return:   0 success, others failed
*/
int gb28181_make_sys_header(char *pData, int audioCnt);

/***
 *@remark:   psm头的封装,里面的具体数据的填写已经占位，可以参考标准
 *@param :   pData  [in] 填充ps头数据的地址
 *@return:   0 success, others failed
*/
int gb28181_make_psm_header(char *pData);

/***
 *@remark:   pes头的封装,里面的具体数据的填写已经占位，可以参考标准
 *@param :   pData      [in] 填充ps头数据的地址
 *           stream_id  [in] 码流类型
 *           paylaod_len[in] 负载长度
 *           pts        [in] 时间戳
 *           dts        [in]
 *@return:   0 success, others failed
*/
int gb28181_make_pes_header(char *pData, int stream_id, int payload_len, int64_t pts, int64_t dts);

/**
 * RTP头封装
 * @param pData buffer地址
 * @param seqNum 序号
 * @param timestamp 时间戳
 * @param ssrc 标识
 * @return
 */
int gb28181_make_rtp_header(char *pData, int seqNum, int64_t timestamp, int ssrc, int isEnd, int pt);

//// 将一帧生成若干TS包, 返回生成的字节数
//int gen_pes_ts_packets(TEsFrame *frame, char *dest, int maxlen, TsProgramInfo *pi);

//// 确定PES中的stream_id
//uint8_t lts_pes_stream_id(int type, int program_number, int stream_number);


#endif
