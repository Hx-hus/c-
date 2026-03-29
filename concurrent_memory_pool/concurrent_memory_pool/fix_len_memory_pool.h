#pragma once

#include"common.h"

namespace hx_hus {

	//定长内存池
	template<class T>
	class memory_pool
	{
	public:
		size_t get_byte()
		{
			return _leftBytes;
		}
		T* New()
		{
			T* obj = nullptr;
			// 如果⾃由链表有对象，直接取⼀个
			if (_freeList)
			{
				obj = (T*)_freeList;
				_freeList = *((void**)_freeList);
			}
			else
			{
				if (_leftBytes < sizeof(T))
				{
					_leftBytes = 128 * 1024;
					_memory = (char*)system_alloc(_leftBytes >> PAGE_SHIFT);
					if (_memory == nullptr)
					{
						throw std::bad_alloc();
					}
				}
				obj = (T*)_memory;
				size_t objSize = sizeof(T) < sizeof(void*) ? sizeof(void*) : sizeof(T);
				_memory += objSize;
				_leftBytes -= objSize;
			}
			new(obj)T;
			return obj;
		}
		void Delete(T* _obj)
		{
			_obj->~T();
			*((void**)_obj) = _freeList;
			_freeList = _obj;

		}
	private:
		char* _memory = nullptr; // 大块内存
		void* _freeList = nullptr; // 存储碎片内存的自由链表
		int _leftBytes = 0; // 剩余内存
	};


	//struct TreeNode
	//{
	//	int _val;
	//	TreeNode* _left;
	//	TreeNode* _right;
	//	TreeNode()
	//		:_val(0)
	//		, _left(nullptr)
	//		, _right(nullptr)
	//	{}
	//};
	//static void TestObjectPool()
	//{
	//	// 申请释放的轮次
	//	const size_t Rounds = 3;
	//	// 每轮申请释放多少次
	//	const size_t N = 100000;
	//	size_t begin1 = clock();
	//	std::vector<TreeNode*> v1;
	//	v1.reserve(N);
	//	for (size_t j = 0; j < Rounds; ++j)
	//	{
	//		for (int i = 0; i < N; ++i)
	//		{
	//			v1.push_back(new TreeNode);
	//		}
	//		for (int i = 0; i < N; ++i)
	//		{
	//			delete v1[i];
	//		}
	//		v1.clear();
	//	}
	//	size_t end1 = clock();
	//	memory_pool<TreeNode> TNPool;
	//	size_t begin2 = clock();
	//	std::vector<TreeNode*> v2;
	//	v2.reserve(N);
	//	for (size_t j = 0; j < Rounds; ++j)
	//	{
	//		for (int i = 0; i < N; ++i)
	//		{
	//			v2.push_back(TNPool.New());
	//		}
	//		for (int i = 0; i < 100000; ++i)
	//		{
	//			TNPool.Delete(v2[i]);
	//		}
	//		v2.clear();
	//	}
	//	size_t end2 = clock();
	//	cout << "new cost time:" << end1 - begin1 << endl;
	//	cout << "object pool cost time:" << end2 - begin2 << endl;
	//}

};
