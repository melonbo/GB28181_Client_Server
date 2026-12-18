#pragma once
#ifndef __MESSAGE_H__
#define __MESSAGE_H__
typedef enum {
	STATUS_TYPE,
	PULL_STREAM_PORT_TYPE,
	PULL_STREAM_PROTOCOL_TYPE,
} MESSAGE_TYPE;

struct Message {
	MESSAGE_TYPE type;
	const char * content;
};

#endif