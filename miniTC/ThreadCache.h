#pragma once
#include "Common.h"

class ThreadCache {
public:
	//thread申请size大小的空间
	void* Allocate(size_t size);

	//回收大小为size的空间
	void Deallocate(void* obj, size_t size);

	//ThreadCache空间不够时，向CentralCache申请空间的接口
	void* FetchFromCentralCache(size_t index, size_t alignSize);

	//ThreadCache向CentralCache归还空间
	void ListTooLong(FreeList& list, size_t size);

private:
	FreeList _freeLists[FREE_LIST_NUM];
};


static thread_local ThreadCache* pTLSThreadCCache = nullptr;
