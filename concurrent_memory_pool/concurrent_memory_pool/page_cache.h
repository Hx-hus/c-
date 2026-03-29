#pragma once

#include"common.h"
#include"fix_len_memory_pool.h"
#include"page_map.h"

namespace hx_hus {

	//单例模式：饿汉模式
	class page_cache
	{
	public:
		static page_cache* get_instance()
		{
			return &_pinstance;
		}

		std::mutex& get_mutex()
		{
			return mtx;
		}

		//获取一个n页的span
		span* new_span(size_t n);
		// 获取从对象到span的映射
		span* map_object_to_span(void* obj);
		// 释放空闲的span回到page cache， page cache进行合并，解决外碎片的问题
		void  release_span_to_page(span* _span);

	private:
		page_cache()
		{

		}
		
		page_cache(const page_cache& obj) = delete;
		page_cache& operator= (const page_cache& obj) = delete;

		span_list hash_bucket[NPAGES];
		std::mutex mtx; // 全局锁，只有这一把锁，桶锁会造成频繁线程启停
		//std::map<PageId, span*> page_to_span;
		//std::unordered_map<PageId, span*> page_to_span; // 用于映射页号和span之间的关系
		TCMalloc_PageMap1<bits> page_to_span; // 用于映射页号和span之间的关系
		memory_pool<span> span_pool; // 使用定长内存池脱离new

		static page_cache _pinstance;
	};
}