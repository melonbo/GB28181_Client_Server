#pragma once
#ifndef __NALUPROVIDER_H__
#define __NALUPROVIDER_H__
#include "Nalu.h"
#include <vector>


class NaluProvider {

private :

	std::vector<Nalu*>* nalu_vector;


	//CRITICAL_SECTION lock;

public:
	NaluProvider(std::vector<Nalu*>* nalu_vector);
	bool get_nalu(int index, Nalu* target);
};

#endif