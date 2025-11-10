#pragma once
#include "Common.h"

class CentralCache {
public:
	//饿汉单例
	static CentralCache* GetInstance() {
		return &_sInst;
	}
	
	//cc从自己的SpanList对应的桶中为tc提供其所需的块空间
	size_t FetchRangeObj(void*& start, void*& end, size_t batchNum, size_t size);
	/*start和end表示cc提供的空间的开始和结尾闭区间，输出型参数
		batchNum表示表示tc需要的空间块数
		size表示tc需要的单块空间的大小
		返回值是cc实际提供的空间块数*/  
	
	//获取一个管理空间不为空的span
	Span* GetOneSpan(SpanList& list, size_t size);

	//将tc还回来的多块空间放到span中
	void ReleaseListToSpans(void* start, size_t size);

private:
	CentralCache();
	CentralCache(const CentralCache& copy) = delete;
	CentralCache& operator=(const CentralCache& copy) = delete;

private:
	SpanList _spanLists[FREE_LIST_NUM];
	static CentralCache _sInst;
};