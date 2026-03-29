#pragma once

#include<iostream>
#include<exception>
#include<vector>
#include<assert.h>
#include<mutex>
#include<algorithm>
#include<unordered_map>
#include<stdio.h>
#include<map>

using std::cout;
using std::endl;


#ifdef _WIN32
#include<windows.h>
#else
#include <unistd.h>
#endif

//一页的大小
#ifdef _WIN64
	typedef long long PageId;
#elif _WIN32
	typedef size_t PageId;
#endif



// ⼩于等于MAX_BYTES，就找thread cache申请
// ⼤于MAX_BYTES，就直接找page cache或者系统堆申请
static const size_t MAX_BYTES = 256 * 1024;
// thread cache 和 central cache⾃由链表哈希桶的表⼤⼩
static const size_t NFREELISTS = 208;
// page cache 管理span list哈希表⼤⼩
static const size_t NPAGES = 129; // 总共128个桶，采用绝对映射，0位置不放桶
// ⻚⼤⼩转换偏移, 即⼀⻚定义为2^13,也就是8K
static const size_t PAGE_SHIFT = 13;

//一页的大小
#ifdef _WIN64
	static const int bits = 64 - PAGE_SHIFT;
#elif _WIN32
	static const int bits = 32 - PAGE_SHIFT;
#endif

//获取下一个地址
inline void*& next_ptr(void* ptr)
{
	return *((void**)ptr);
}
//获取内存
inline static void* system_alloc(size_t kpage)
{
	#ifdef _WIN32
		void* ptr = VirtualAlloc(0, kpage << 13, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	#else
		// linux下brk mmap等
	#endif
		if (ptr == nullptr)
			throw std::bad_alloc();
		return ptr;
}
// 释放内存
inline static void system_free(void* ptr)
{
	#ifdef _WIN32
			VirtualFree(ptr, 0, MEM_RELEASE);
	#else
	// sbrk unmmap等
	#endif
}

class size_class
{
public:
	// 整体控制在最多10 % 左右的内碎⽚浪费
	// [1,128] 8byte对⻬ freelist[0,16)
	// [128+1,1024] 16byte对⻬ freelist[16,72)
	// [1024+1,8*1024] 128byte对⻬ freelist[72,128)
	// [8*1024+1,64*1024] 1024byte对⻬ freelist[128,184)
	// [64*1024+1,256*1024] 8*1024byte对⻬ freelist[184,208)
	//向上对齐内存
	static inline size_t _round_up(size_t byte, size_t align_num)
	{
		if (byte % align_num == 0)
			return byte;
		size_t temp = align_num - (byte % align_num); // 获得差对其数多少
		return byte + temp;
	}
	static inline size_t round_up(size_t byte)
	{
		if (byte <= 128)
			return _round_up(byte, 8);
		else if (byte <= 1024)
			return _round_up(byte, 16);
		else if (byte <= 8 * 1024)
			return _round_up(byte, 128);
		else if (byte <= 64 * 1024)
			return _round_up(byte, 1024);
		else if (byte <= 256 * 1024)
			return _round_up(byte, 8 * 1024);
		else
			return _round_up(byte, 1 << PAGE_SHIFT);
	}

	//获取桶相对位置
	static inline size_t _index(size_t byte, size_t align_num)
	{
		if (byte % align_num == 0)
			return byte / align_num - 1;
		else
			return byte / align_num;
	}
	//获取哈希桶绝对位置
	static inline size_t index(size_t byte)
	{
		assert(byte <= MAX_BYTES);
		static int _hash_bucket[4] = { 16, 56, 56, 56 };
		if (byte <= 128)
			return _index(byte, 8);
		else if (byte <= 1024)
			return _index(byte - 128, 16) + _hash_bucket[0];
		else if (byte <= 8 * 1024)
			return _index(byte - 1024, 128) + _hash_bucket[0] + _hash_bucket[1];
		else if (byte <= 64 * 1024)
			return _index(byte - 8 * 1024, 1024) + _hash_bucket[0] + _hash_bucket[1] + _hash_bucket[2];
		else if (byte <= 256 * 1024)
			return _index(byte - 64 * 1024, 1024) + _hash_bucket[0] + _hash_bucket[1] + _hash_bucket[2] + _hash_bucket[3];
		else
			assert(false);
	}

	//慢调节算法，约束thread cache从central cache获取内存的上限，约束区间[2,512]
	static size_t num_move_size(size_t size)
	{
		assert(size);

		size_t temp = MAX_BYTES / size;
		if (temp < 2)
			return 2;
		
		if (temp > 512)
			return 512;

		return temp;
	}

	// 计算⼀次向系统获取⼏个⻚
	static size_t num_move_page(size_t size)
	{
		size_t num = num_move_size(size);
	
		size_t npage = num * size;
		npage >>= PAGE_SHIFT; // 除页号大小，为8kb，即2^13次方
		if (npage == 0)
			npage = 1;
		return npage;
	}
};

//管理大块内存
struct span
{
	PageId page_id = 0; //起始页的页号
	size_t n = 0; // 页数

	span* next = nullptr; // 双向链表指向下一个的指针
	span* prev = nullptr; // 双向链表指向上一个的指针

	size_t use_count = 0; // 计算central cache 借给 thread cache内存的数量
	size_t obj_size = 0; // 切好对象的大小

	void* free_list = nullptr; // 挂在span下的自由链表，用于存储内存块

	bool is_use = false; // 是否被使用，被使用的不参与合并
};

// 带头双向循环span链表
class span_list
{
public:
	// 代替迭代器 头指针
	span_list()
	{
		_head = new span;
		_head->next = _head;
		_head->prev = _head;
	}
	span* begin()
	{
		return _head->next;
	}
	// 代替迭代器 尾指针
	span* end()
	{
		return _head;
	}
	// 插入，在pos位置之前插入，new_span为插入节点
	void insert(span* pos, span* new_span)
	{
		assert(pos);
		assert(new_span);

		span* prev = pos->prev;
		new_span->prev = prev;
		new_span->next = pos;
		prev->next = new_span;
		pos->prev = new_span;

	}
	//删除pos位置的节点
	void erase(span* pos)
	{
		assert(pos);
		assert(pos != _head); // 防止删掉头

		span* prev = pos->prev;
		span* next = pos->next;

		prev->next = next;
		next->prev = prev;
	}
	// 判断是否为空表
	bool empty()
	{
		return _head == _head->next;
	}
	//头插
	void push_frone(span* new_span)
	{
		insert(begin(), new_span);
	}
	// 获得头部位置的资源，将其弹出并且返回
	span* pop_frone()
	{
		span* strat = begin();
		erase(strat);
		return strat;
	}

	//锁的接口
	std::mutex& get_mutex()
	{
		return mtx;
	}

private:
	span* _head = nullptr; //头指针
	std::mutex mtx; //桶锁
};