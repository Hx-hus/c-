#pragma once

#include"common.h"

namespace hx_hus
{

	// 自由链表，用于存储碎片内存
	class free_list
	{
	public:
		//自由链表头插
		void push(void* ptr)
		{
			assert(ptr);
			next_ptr(ptr) = _FreeList;
			_FreeList = ptr;
			++_size;
		}
		//自由链表头删，并且返回头部存储的地址
		void* pop()
		{
			assert(_FreeList);

			void* ptr = _FreeList;
			_FreeList = next_ptr(ptr);
			--_size;

			return ptr;
		}
		//插入范围链表
		void push_range(void*& strat, void*& end, size_t n)
		{
			assert(strat);
			next_ptr(end) = _FreeList;
			_FreeList = strat;
			_size += n;

		}
		//删除范围链表
		void pop_range(void*& strat, void*& end, size_t n)
		{
			assert(n <= _size);
			strat = end = _FreeList;
			// 走到剩下最后一个节点，将链表摘下
			for (size_t i = 0; i < n - 1; ++i)
			{
				end = next_ptr(end);
			}
			_FreeList = next_ptr(end);
			next_ptr(end) = nullptr;
			_size -= n;
		}

		
		bool empty()
		{
			bool temp = _FreeList == nullptr;
			return temp;
		}
		size_t& get_max_size()
		{
			return max_size;
		}
		// 获取自由链表中小内存的个数
		size_t size()
		{
			return _size;
		}
	private:
		void* _FreeList = nullptr; //自由链表
		size_t max_size = 1; // 实现慢增长申请
		size_t _size =  0; // 记录当前自由链表里面有多少
	};
}