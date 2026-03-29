#pragma once

#include"common.h"
#include"free_list.h"

namespace hx_hus {
	
	//高并发内存池第一层 thread cache
	class thread_cache
	{
	public:
		void* alloc(size_t size);//thread_cache层申请内存接口定义，参数为申请内存大小
		void dealloc(void* ptr, size_t size);//thread_cache层回收内存接口定义，参数为内存指针和大小

		void* fetch_from_central_cache(size_t index, size_t size); //从central cache中获取内存

		void list_to_long(free_list&, size_t size); // 释放内存,将小块内存换给central cache

	private:
		free_list hash_bucket[NFREELISTS]; // 存放内存的哈希桶，每一个桶里挂的是自由链表
	};


	//TLS thread cache 实现无锁的手段
	static _declspec(thread) thread_cache* pTLS_thread_cache = nullptr;
}
