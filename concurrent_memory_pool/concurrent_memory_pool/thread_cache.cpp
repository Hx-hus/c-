#define _CRT_SECURE_NO_WARNINGS 1 

#include"thread_cache.h"
#include"central_cache.h"


void* hx_hus::thread_cache::fetch_from_central_cache(size_t index, size_t size)
{
	//慢调节算法，避免thread cache一次性在central cache拿太多，导致资源浪费
	size_t batch_num = min(hash_bucket[index].get_max_size(), size_class::num_move_size(size)); 
	// 慢调节，这个桶访问的越多，说明需要的资源越多，可以逐步放开对其拿走资源的上限，但是上限还是512
	if (batch_num == hash_bucket[index].get_max_size())
		hash_bucket[index].get_max_size() += 1; 

	//从central cache拿内存
	void* strat = nullptr, *end = nullptr;
	size_t actual_num = central_cache::get_instance()->fetch_from_range_obj(strat, end, batch_num, size);
	assert(actual_num >= 1); // 至少从central cache中拿到一个
	
	if (actual_num == 1)
	{
		assert(strat == end); // 如果只拿到了一个，strat和end应该是相等的
		return strat;
	}
	else // 如果拿到多个，将第一个返回，其他挂入thread cache中
	{
		hash_bucket[index].push_range(next_ptr(strat), end, actual_num - 1);
		return strat;
	}
	
}

void* hx_hus::thread_cache::alloc(size_t size)
{
	assert(size <= MAX_BYTES);
	size_t align_memory = size_class::round_up(size);//获取对齐后的内存
	size_t index = size_class::index(size);//获取当前内存所在的桶位置
	if (!hash_bucket[index].empty()) // 桶内如果有直接从桶内拿
	{
		return hash_bucket[index].pop();
	}
	else // 桶内没有，从central cache 拿
	{
		return fetch_from_central_cache(index, align_memory); //没有返回值  
	}
}

void hx_hus::thread_cache::dealloc(void* ptr, size_t size)
{
	assert(ptr);
	assert(size <= MAX_BYTES);

	//获取哈希桶映射位置，将使用结束的内存插入到自由链表中
	size_t index = size_class::index(size);
	hash_bucket[index].push(ptr);

	// 当前thread cache小内存太多的时候，将小内存还给central cache (链表长度大于一次批量申请的内存时候)
	if (hash_bucket[index].size() > hash_bucket[index].get_max_size())
	{
		list_to_long(hash_bucket[index], size);
	}
}

void hx_hus::thread_cache::list_to_long(free_list& list, size_t size)
{
	void* strat = nullptr;
	void* end = nullptr;
	list.pop_range(strat, end, list.get_max_size());

	central_cache::get_instance()->release_list_to_spans(strat, size);
}

