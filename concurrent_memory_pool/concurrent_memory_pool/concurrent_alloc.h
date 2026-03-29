#pragma once

#include"common.h"
#include"thread_cache.h"
#include"central_cache.h"
#include"page_cache.h"
#include"fix_len_memory_pool.h"

namespace hx_hus {
	static void* concurrent_alloc(size_t size)
	{
		// 当申请的内存大于前两层缓存内的最大内存的时候，直接找page cache要
		// 当大于page cache内存储的最大内存的时候，在new_span中进行处理，直接找堆要
		if (size > MAX_BYTES)
		{
			size_t align = size_class::round_up(size); // 对齐一下，方便后续
			size_t n = align >> PAGE_SHIFT; // 转换为页号，调用new_span申请

			page_cache::get_instance()->get_mutex().lock();
			span* _span = page_cache::get_instance()->new_span(n);
			_span->obj_size = size;
			page_cache::get_instance()->get_mutex().unlock();

			void* ptr = (void*)(_span->page_id << PAGE_SHIFT);
			return ptr;
		}
		else
		{
			//通过TLS使每个线程都有自己的内存池
			if (pTLS_thread_cache == nullptr)
			{
				static memory_pool<thread_cache> thread_cache_pool;
				pTLS_thread_cache = thread_cache_pool.New();
			}
			 
			return pTLS_thread_cache->alloc(size);
		}

	}

	static void concurrent_free(void* ptr)
	{
		span* _span = page_cache::get_instance()->map_object_to_span(ptr); // 拿到ptr对应的span
		size_t size = _span->obj_size;
		if (size > MAX_BYTES)
		{
			page_cache::get_instance()->get_mutex().lock();
			page_cache::get_instance()->release_span_to_page(_span);
			page_cache::get_instance()->get_mutex().unlock();
		}
		else
		{
			assert(pTLS_thread_cache);
			pTLS_thread_cache->dealloc(ptr, size);
		}

	}
}