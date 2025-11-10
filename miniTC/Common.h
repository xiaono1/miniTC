#pragma once
#include <cassert>
#include <iostream>
#include <thread>
#include <mutex>
#include <unordered_map>
#include <vector>

using std::vector;
using std::cout;
using std::endl;

static const size_t FREE_LIST_NUM = 208;  //ThreadCache和CentralCache中的哈希桶数量
static const size_t MAX_BYTES = 256 * 1024; //ThreadCache最多一次申请256KB，超过直接找PageCache
static const size_t PAGE_NUM = 129; //一个span里最多129页
static const size_t PAGE_SHIFT = 13; //一页8KB即2^13

#ifdef _WIN32
	#include <Windows.h>
#else
	//linux
#endif

//systemcall for heap memory
inline static void* SystemAlloc(size_t kpage) {
#ifdef _WIN32
	void* ptr = VirtualAlloc(0, kpage << PAGE_SHIFT, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#else
	//linux  brk()  mmap()
#endif
	if (ptr == nullptr) {
		throw std::bad_alloc();
	}
	return ptr;
}


inline static void SystemFree(void* ptr) {
#ifdef _WIN32
	VirtualFree(ptr, 0, MEM_RELEASE);
#else
	//linux sbrk() unmmap()
#endif
}

//工具函数，用于在freelist上移动
static void*& ObjNext(void* obj) {
	return *(void**)obj;
}

class FreeList {
public:
	//获取当前桶内的空间块数
	size_t Size() {
		return _size;
	}


	//删掉桶中前n个块，并且把删除的空间作为输出型参数返回
	void PopRange(void*& start, void*& end, size_t n) {
		assert(n <= _size);

		start = end = _freeList;

		for (size_t i = 0; i < n - 1; ++i) {
			end = ObjNext(end);
		}

		_freeList = ObjNext(end);
		ObjNext(end) = nullptr;
		_size -= n;
	}
	
	//向自由链表中头插n块空间
	void PushRange(void* start, void* end, size_t n) {
		ObjNext(end) = _freeList;
		_freeList = start;
		_size += n;
	}

	bool Empty() {
		return _freeList == nullptr;
	}

	void Push(void* obj) {
		assert(obj);

		ObjNext(obj) = _freeList;
		_freeList = obj;

		++_size;
	}

	void* Pop() {
		assert(_freeList);

		void* obj = _freeList;
		_freeList = ObjNext(_freeList);
		--_size;
		
		return obj;
	}

	size_t& MaxSize() {
		return _maxSize;
	}


private:
	void* _freeList = nullptr;
	size_t _maxSize = 1; //用于向CentralCache申请内存的慢开始调节算法 
	size_t _size = 0; //记录当前链表的空间块数
};


struct Span {
public:
	size_t _pageID = 0; //页号
	size_t _n = 0; //当前span管理的页的数量
	size_t _objSize = 0; //span管理页被切分的块的大小

	void* _freeList = nullptr; // 每个span下面挂的小块空间的头节点
	size_t use_count = 0; // 当前span已经分配出去的块空间个数

	Span* _prev = nullptr; // 前一个节点
	Span* _next = nullptr; // 后一个节点

	bool _isUse = false; // 判断当前span是在cc中还是pc中
};


//用于管理span的数据结构
class SpanList {
public:
	SpanList() {
		_head = new Span;
		//双向循环
		_head->_next = _head;
		_head->_prev = _head;
	}

	void Erase(Span* pos) {
		assert(pos);
		assert(pos != _head);

		Span* prev = pos->_prev;
		Span* next = pos->_next;

		prev->_next = next;
		next->_prev = prev;
	}

	void Insert(Span* pos, Span* ptr) {
		assert(pos);
		assert(ptr);

		Span* prev = pos->_prev;

		prev->_next = ptr;
		ptr->_prev = prev;

		ptr->_next = pos;
		pos->_prev = ptr;
	}

	//删除第一个span
	Span* PopFront() {
		Span* front = _head->_next;
		Erase(front);
		return front;
	}

	bool Empty() {
		return _head == _head->_next;
	}

	void PushFront(Span* span) {
		Insert(_head->_next, span);
	}

	Span* Begin() {
		return _head->_next;
	}

	Span* End() {
		return _head;
	}

private:
	Span* _head; //哨兵节点 dummy节点  

public:
	std::mutex _mtx; //每一个CentralCache中的哈希桶都要有一个互斥锁
};