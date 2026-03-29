#define _CRT_SECURE_NO_WARNINGS 1 

#include"common.h"
#include"central_cache.h"
#include"page_cache.h"

hx_hus::central_cache hx_hus::central_cache::_instance;

span* hx_hus::central_cache::get_one_span(span_list& list, size_t size)
{
	assert(size <= MAX_BYTES);
	// 查看当前span是否有资源
	span* it = list.begin();
	while (it != list.end())
	{
		if (it->free_list != nullptr)
		{
			return it;
		}
		it = it->next;
	}
		
	// 先把central cache的锁释放掉，防止有thread cache释放内存会回来，造成堵塞
	list.get_mutex().unlock();

	// 当前span无资源，往下找page cache要
	page_cache::get_instance()->get_mutex().lock(); // 使用page cache上锁，防止冲突
	span* _span = page_cache::get_instance()->new_span(size_class::num_move_page(size)); // num_move_page 获取要多少页
	_span->is_use = true; // 表明当前span被使用，不参与合并
	_span->obj_size = size; // 将内存大小保存起来
	page_cache::get_instance()->get_mutex().unlock(); // 使用page cache上锁，防止冲突

	// 切内存的时候，其他线程访问不到没挂入桶的span，所以不需要加锁
	char* strat = (char*)(_span->page_id << PAGE_SHIFT);//通过页号计算出页的起始地址
	size_t byte = _span->n << PAGE_SHIFT; // 通过页数获得到大块内存多大
	char* end = strat + byte; // 找到申请空间的尾部

	//把大块内存切成所使用大小，使用自由链表连接起来
	_span->free_list = strat; // 先切一块下来，方便尾插
	void* tail = _span->free_list;
	strat += size; // strat始终指向后一个，方便尾插

	while (strat+size < end)
	{
		next_ptr(tail) = strat;
		tail = strat;
		strat += size;
	}

	next_ptr(tail) = nullptr;

	char* n1 = (char*)_span->free_list;
	char* n2 = (char*)next_ptr(n1);
	while (n2)
	{
		// n1    n2
		if (n1 + size > n2)
		{
			int a;
		}
		n1 = n2;
		n2 = (char*)next_ptr(n2);
	}



	list.push_frone(_span);
	list.get_mutex().lock(); // 挂到桶里之后锁住，防止冲突

	return _span;

}

size_t hx_hus::central_cache::fetch_from_range_obj(void*& strat, void*& end, size_t fetch_num, size_t size)
{
	size_t index = size_class::index(size); //获取到你要的是哪个桶的
	hash_bucket[index].get_mutex().lock(); // 该桶被申请时上锁，防止线程冲突

	span* _span = get_instance()->get_one_span(hash_bucket[index], size);
	assert(_span); // 确保拿到非空页
	assert(_span->free_list); // 存储的自由链表非空

	strat = end = _span ->free_list;
	size_t i = 0, actual_num = 1; // actual_num为实际申请个数

	while (i < fetch_num - 1 && next_ptr(end) != nullptr)
	{
		end = next_ptr(end);
		++i;
		++actual_num;
	}

	//将strat到end截取出来
	_span->free_list = next_ptr(end); 
	next_ptr(end) = nullptr;
	_span->use_count += actual_num; // 记录拿了多少

	hash_bucket[index].get_mutex().unlock(); // 解锁

	return actual_num;

	//hash_bucket[index].get_mutex().unlock(); // 解锁
}

void  hx_hus::central_cache::release_list_to_spans(void* start, size_t size)
{
	size_t index = size_class::index(size);
	hash_bucket[index].get_mutex().lock(); // 上桶锁，避免冲突

	while (start)
	{
		void* next = next_ptr(start);
		

		span* _span = page_cache::get_instance()->map_object_to_span(start);

		//头插
		next_ptr(start) = _span->free_list;
		_span->free_list = start;
		start = next;
		--(_span->use_count);
		// 说明span切分的所有小块内存都回来了
		// 归还给page cache
		if (_span->use_count == 0)
		{
			// 将这块span移出桶
			hash_bucket[index].erase(_span);
			_span->free_list = nullptr;
			_span->next = nullptr;
			_span->prev = nullptr;

			// 这个桶内的span释放回去，其他线程访问不到，解锁，避免其他锁进行等待
			hash_bucket[index].get_mutex().unlock();

			page_cache::get_instance()->get_mutex().lock();
			page_cache::get_instance()->release_span_to_page(_span);
			page_cache::get_instance()->get_mutex().unlock();

			// 释放结束 上锁
			hash_bucket[index].get_mutex().lock();
		}
	}

	hash_bucket[index].get_mutex().unlock(); 
}