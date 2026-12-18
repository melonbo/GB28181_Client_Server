#pragma once
#ifndef __LOADH264_H__
#define __LOADH264_H__
#include <vector>
#include "Nalu.h"
#include <memory.h>
#include <stdlib.h>
extern std::vector<Nalu*> nalu_vector;

int load(const char *path);

#endif