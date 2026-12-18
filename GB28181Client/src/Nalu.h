#pragma once
#ifndef __NALU_H__
#define __NALU_H__
#include "NaluType.h"
#include <memory.h>
#include <sys/time.h>

class Nalu {
public:
    char * packet = nullptr;
	int length;
	NaluType type;
    int frame_index;
    unsigned long long pts;
    struct timeval timestamp;

	~Nalu() {
        if (packet != nullptr) {
			delete packet;
			packet = nullptr;
		}
	}
};

#endif
