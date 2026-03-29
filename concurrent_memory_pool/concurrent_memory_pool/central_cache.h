#pragma once

#include"common.h"

namespace hx_hus {

	//单例模式：饿汉模式
	class central_cache
	{
	public:
		static central_cache* get_instance()
		{
			return &_instance;
		}
		//从central cache获取一定数量的对象给thread cache,strat和end为输出型参数，为获取到缓存的起始地址和结束地址。
		// fetch_num为期望获取数量，size是获取大小
		//返回值为实际获取数量
		size_t fetch_from_range_obj(void*& strat, void*& end, size_t fetch_num, size_t size);

		//获取一个非空的span.list为获取的资源的自由链表，size为获取大小
		span* get_one_span(span_list& list, size_t size);

		// 将⼀定数量的对象释放到span跨度
		void release_list_to_spans(void* start, size_t size);
	
	private:
		span_list hash_bucket[NFREELISTS]; // 同thread cache结构，哈希桶，每个桶里面挂着自由链表
	
	private:
		central_cache()
		{
		
		}
		central_cache(const central_cache& obj) = delete;
		central_cache& operator=(const central_cache& obj) = delete;

		static central_cache _instance;
	};
}