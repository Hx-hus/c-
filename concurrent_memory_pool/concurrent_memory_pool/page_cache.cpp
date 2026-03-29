#define _CRT_SECURE_NO_WARNINGS 1 

#include"common.h"
#include"page_cache.h"

hx_hus::page_cache hx_hus::page_cache::_pinstance;

span* hx_hus::page_cache::new_span(size_t n)
{
	assert(n > 0); // 保证在有效范围内

	

	if (n >= NPAGES)
	{
		void* _memory = (void*)system_alloc(n);
		span* _span = span_pool.New();
		_span->page_id = (PageId)_memory >> PAGE_SHIFT;
		_span->n = n;

		page_to_span.set(_span->page_id, _span);

		return _span;

	}
	else
	{
		// 该桶内有数据直接弹出一个给central cache
		if (!hash_bucket[n].empty())
		{
			span* nspan = hash_bucket[n].pop_frone();
			// 建立id与span的映射，方便central cache回收小块内存时，查找对应的span
			for (PageId i = 0; i < nspan->n; ++i)
			{
				page_to_span.set(nspan->page_id + i, nspan);
			}
			return nspan;
		}

		// 走到这里相当于第n个桶内没有span，需要向下找非空的桶
		for (int i = n + 1; i < NPAGES; i++)
		{
			//找到非空桶，进行切分
			if (!hash_bucket[i].empty())
			{
				span* ispan = hash_bucket[i].pop_frone(); // 拿到非空桶
				span* nspan = span_pool.New();
				// 在ispan的头部切一个n页下来
				nspan->page_id = ispan->page_id;
				nspan->n = n;
				ispan->page_id += n; // 从头部切下来n页，页号变大
				ispan->n -= n; // 准备将ispan挂入到第i-n个桶
				hash_bucket[ispan->n].push_frone(ispan); // 将ispan挂入到对应的桶内
				//存储ispan的首尾页号，方便page span回收内存时候进行页的合并
				page_to_span.set(ispan->page_id, ispan);
				page_to_span.set(ispan->page_id + ispan->n - 1, ispan);
				// 建立id与span的映射，方便central cache回收小块内存时，查找对应的span
				for (PageId i = 0; i < nspan->n; ++i)
				{
					page_to_span.set(nspan->page_id + i, nspan);
				}

				return nspan;
			}

	}

	}

	// 走到这里说明整个从n号桶开始都是空桶，现在需要像堆申请空间，申请一块128页的span
	span* big_span = new span;
	void* ptr = system_alloc(NPAGES - 1);
	big_span->page_id = (PageId)ptr >> PAGE_SHIFT; // 将其转换成页号
	big_span->n = NPAGES - 1;
	hash_bucket[big_span->n].push_frone(big_span); // 将其插入到桶中
		
	return new_span(n);
}

span* hx_hus::page_cache::map_object_to_span(void* obj)
{
	PageId id = (PageId)obj >> PAGE_SHIFT; // 推理得到页号

	//std::unique_lock<std::mutex> lock(mtx);
	//auto temp = page_to_span.find(id);
	//if (temp != page_to_span.end())
	//{
	//	return temp->second;
	//}
	//else
	//{
	//	// 没找到说明出错了  出错了肯定也是需要返回值的
	//	assert(false);
	//	return nullptr;
	//}
	auto ret = (span*)page_to_span.get(id);
	assert(ret != nullptr);
	return ret;
}

void  hx_hus::page_cache::release_span_to_page(span* _span)
{
	// 先判断是否是从page_cache中拿到的页，如果是直接从堆拿到的，则直接释放
	if (_span->n >= NPAGES)
	{
		void* ptr = (void*)(_span->page_id << PAGE_SHIFT);
		system_free(ptr);
		span_pool.Delete(_span);
		return;
	}


	// 查找span前后的页，尝试进行合并，从而解决外碎片的问题
	// 向前合并
	while (1)
	{
		PageId id = _span->page_id - 1;
		auto temp = (span*)page_to_span.get(id);
		// 当出现这三种情况表明，span无法进行合并
		if (temp == nullptr|| temp->is_use || temp->n + _span->n >= NPAGES )
		{
			break;
		}
		span* prev = temp;
		// 合并
		_span->page_id = prev->page_id;
		_span->n += prev->n;
		//合并后将其释放
		hash_bucket[prev->n].erase(prev);
		span_pool.Delete(prev);
	}

	// 向后合并
	while (1)
	{
		PageId id = _span->page_id + _span->n ;
		auto temp = (span*)page_to_span.get(id);
		// 当出现这三种情况表明，span无法进行合并
		if (temp == nullptr || temp->is_use || temp->n + _span->n >= NPAGES)
		{
			break;
		}
		span* next = temp;
		// 合并
		_span->n += next->n;
		//合并后将其释放
		hash_bucket[next->n].erase(next);
		span_pool.Delete(next);
	}

	// 合并完结束挂进桶中
	hash_bucket[_span->n].push_frone(_span);

	// 将其修改为可被别人合并的状态，并且映射进哈希表中，方便别人合并
	_span->is_use = false;
	page_to_span.set(_span->page_id, _span);
	page_to_span.set(_span->page_id + _span->n - 1, _span);
}