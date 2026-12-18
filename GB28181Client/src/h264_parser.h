#pragma once
//
//  h264_parser.h
//  H264_Parser
//
//  Created by Ternence on 2019/3/22.
//  Copyright © 2019 Ternence. All rights reserved.
//

#ifndef __H264_PARSER_H__
#define __H264_PARSER_H__

#include <stdio.h>
#include "NaluType.h"
int simplest_h264_parser(const char *url,void(*out_nalu)(char * buffer,int size, NaluType type));
//int simplest_h264_parser(const char *url);

#endif /* h264_parser_h */
