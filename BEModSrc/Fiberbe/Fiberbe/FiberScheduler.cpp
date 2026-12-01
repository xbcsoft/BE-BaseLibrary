#include "FiberBase.h"
#pragma comment(lib, "winmm.lib")

using 协程句柄 = void*;
using 协程回调 = be::function<void(), sizeof(size_t)*2>;
using 协程等待信号回调 = void(*)(bool 已触发, LPVOID param);

namespace 协程调度器
{
enum 任务类型 {
	切换协程 = 0,
	异步回调 = 1,
	等待信号完成 = 2
};

struct 任务节点
{
	任务节点*        next = nullptr;
	任务类型         type;
	DWORD            wakeTick = 0; // 0表示立即执行，非0表示定时唤醒目标tick
	LONG             taskId = 0;   // 定时任务ID（用于取消）
	协程句柄         fiber = nullptr;
	协程回调         fn;

	void* operator new(size_t size);
	void operator delete(void* ptr);
};

struct 内核信号任务 : public 任务节点
{
	HANDLE           waitHandle = nullptr;
	LPVOID           param = nullptr;
};

协程句柄 mainFiber = nullptr;
}

// 最外层匿名命名空间：包含所有模块内部状态变量（内部链接，零全局符号污染）
namespace
{
using namespace 协程调度器;

HANDLE           g_taskNodeHeap;
DWORD            uiThreadId;
HANDLE           uiThreadHandle;
CRITICAL_SECTION cs;

// 单向任务链表队列（零额外堆分配、纯指针移动）
struct 任务队列链表
{
	任务节点* head = nullptr;
	任务节点* tail = nullptr;

	// 单节点追加到队尾 (O(1))
	void add(任务节点* node)
	{
		node->next = nullptr;
		if (tail) {
			tail->next = node;
			tail = node;
		} else {
			head = tail = node;
		}
	}

	// 队头弹出一个节点 (O(1))
	任务节点* deq()
	{
		任务节点* node = head;
		if (node) {
			head = node->next;
			if (!head) tail = nullptr;
		}
		return node;
	}
};

// 按到期时间升序排列的单向有序链表（零额外堆分配、0动态数组容器）
struct 任务有序链表
{
	任务节点* head = nullptr;

	// 按到期时间升序插入 (O(k))
	void add(任务节点* node)
	{
		node->next = nullptr;
		// 如果链表为空，或者新节点的唤醒时间早于表头（DWORD环绕安全）
		if (!head || (int)(node->wakeTick - head->wakeTick) < 0) {
			node->next = head;
			head = node;
			return;
		}
		任务节点* cur = head;
		while (cur->next && (int)(node->wakeTick - cur->next->wakeTick) >= 0) {
			cur = cur->next;
		}
		node->next = cur->next;
		cur->next = node;
	}

	// 弹出已到期的表头节点（若表头未到期立即返回 nullptr）
	任务节点* deq_expired(DWORD now)
	{
		if (head && (int)(head->wakeTick - now) <= 0) {
			任务节点* node = head;
			head = head->next;
			node->next = nullptr;
			return node;
		}
		return nullptr;
	}

	// 计算距离最近一个定时器到期还需等待的毫秒数 (O(1)，无需任何循环遍历)
	DWORD get_min(DWORD now) const
	{
		if (!head) return INFINITE;
		int diff = (int)(head->wakeTick - now);
		return diff <= 0 ? 0 : (DWORD)diff;
	}

	// 根据任务ID取消定时任务并脱链
	bool remove(LONG taskId)
	{
		任务节点* prev = nullptr;
		任务节点* cur = head;
		while (cur) {
			if (cur->taskId == taskId) {
				if (prev) prev->next = cur->next;
				else head = cur->next;
				delete cur;
				return true;
			}
			prev = cur;
			cur = cur->next;
		}
		return false;
	}
};

// 跨线程安全投递队列（MPSC，配合 cs 临界区锁保护）
任务队列链表      postQueue;
volatile LONG     wakePosted = 0; // 0:空闲/无唤醒排队；1:已发唤醒通知

// UI线程内部立即就绪队列（0锁、0额外堆分配、0扩容/缩容）
任务队列链表     readyQueue;

// UI线程内部定时任务有序链表（纯内存时间戳管理，按wakeTick升序，0内核Timer句柄，0动态数组容器）
任务有序链表     timerQueue;
volatile LONG    _nextTimerTaskId = 0;

// 待安全回收的已结束Fiber链表（单向侵入式链表，0额外分配）
be::Fiber*       cleanFibersHead = nullptr;
}

namespace 协程调度器
{
DWORD 调度处理并取下次等待毫秒();
int _消息循环(HWND* pModalHwnd)
{
	while ((!pModalHwnd || *pModalHwnd) && 处理事件()) {
		if (pModalHwnd && !*pModalHwnd) break;
		DWORD waitMs = 协程调度器::调度处理并取下次等待毫秒();
		if (pModalHwnd && !*pModalHwnd) break;
		if (waitMs) MsgWaitForMultipleObjectsEx(0, nullptr, waitMs,
			QS_ALLINPUT, MWMO_INPUTAVAILABLE | MWMO_ALERTABLE);
	}
	return 0;
}

static char _初始化()
{
	g_taskNodeHeap = HeapCreate(0, 64 * 1024, 0); // 独立任务节点堆
	InitializeCriticalSection(&cs);

	uiThreadId = GetCurrentThreadId();
	uiThreadHandle = OpenThread(THREAD_SET_CONTEXT, FALSE, uiThreadId);
	mainFiber = be::ConvertThreadToFiber();

	timeBeginPeriod(1); //开启1ms高精度时钟粒度

	BE_自定义消息循环 = _消息循环;
	return 0;
}static char _ = _初始化(); // 已在此进行全局自动初始化

void* 任务节点::operator new(size_t size) {
	return HeapAlloc(g_taskNodeHeap, 0, size);
}
void 任务节点::operator delete(void* ptr) {
	HeapFree(g_taskNodeHeap, 0, ptr);
}

void CALLBACK _ApcWakeProc(ULONG_PTR) {}

void 唤醒主线程()
{
	if (GetCurrentThreadId() != uiThreadId &&
		InterlockedCompareExchange(&wakePosted, 1, 0) == 0) {
		QueueUserAPC(_ApcWakeProc, uiThreadHandle, 0);
	}
}

LONG 投递节点(任务节点* node, DWORD delayMs)
{
	if (delayMs) {
		DWORD wake = timeGetTime() + delayMs;
		if (wake == 0) wake = 1;
		node->wakeTick = wake;
		node->taskId = InterlockedIncrement(&_nextTimerTaskId);
	} else {
		node->wakeTick = 0;
	}

	// ========== 1. 本线程投递极速通道（0锁、0跨线程链表、0投递APC唤醒） ==========
	if (GetCurrentThreadId() == uiThreadId) {
		if (delayMs) {
			timerQueue.add(node);
		} else {
			readyQueue.add(node);
		}
		return node->taskId;
	}

	// ========== 2. 跨线程投递（加锁挂入共享链表，并向UI线程投递APC唤醒） ==========
	EnterCriticalSection(&cs);
	postQueue.add(node);
	LeaveCriticalSection(&cs);

	// 唤醒UI主线程（如已是原子唤醒状态则无需再次投递APC，后续一路畅通无阻持续触发）
	if (InterlockedCompareExchange(&wakePosted, 1, 0) == 0) {
		QueueUserAPC(_ApcWakeProc, uiThreadHandle, 0);
	}
	return node->taskId;
}

bool 取消定时任务(LONG taskId)
{
	// 1. 若在UI主线程，先在本地定时器有序链表中极速查找（0锁）
	if (GetCurrentThreadId() == uiThreadId) {
		return timerQueue.remove(taskId);
	}

	// 2. 检查跨线程共享链表
	EnterCriticalSection(&cs);
	任务节点* prev = nullptr;
	任务节点* cur = postQueue.head;
	bool found = false;
	while (cur) {
		if (cur->wakeTick > 0 && cur->taskId == taskId) {
			if (prev) prev->next = cur->next;
			else postQueue.head = cur->next;
			if (postQueue.tail == cur) postQueue.tail = prev;
			delete cur;
			found = true;
			break;
		}
		prev = cur;
		cur = cur->next;
	}
	LeaveCriticalSection(&cs);
	return found;
}

void _提取跨线程队列()
{
	if (!postQueue.head) return;
	EnterCriticalSection(&cs);
	任务节点* list = postQueue.head;
	postQueue.head = postQueue.tail = nullptr;
	LeaveCriticalSection(&cs);

	while (list) {
		任务节点* next = list->next;
		if (list->wakeTick == 0) {
			readyQueue.add(list);
		} else {
			timerQueue.add(list);
		}
		list = next;
	}
}

void _执行单个节点(任务节点* node)
{
	switch (node->type) {
	case 任务类型::切换协程:
		be::SwitchToFiber(node->fiber);
		break;
	case 任务类型::异步回调:
		node->fn();
		break;
	case 任务类型::等待信号完成: {
		auto* task = (内核信号任务*)node;
		if (task->waitHandle) {
			UnregisterWait(task->waitHandle);
			task->waitHandle = nullptr;
		}
		if (task->fiber) {
			be::SwitchToFiber(task->fiber);
			return;
		}
		auto cb = *(协程等待信号回调*)&task->fn;
		if (cb) {
			cb(task->taskId != 0, task->param);
		}
		*(void**)&task->fn = nullptr;
		delete task;
		return;
	}
	}
	delete node;
}

void 登记已完成协程(协程句柄 hco)
{
	auto fb = (be::Fiber*)hco;
	if (!fb) return;
	fb->nextPool = cleanFibersHead;
	cleanFibersHead = fb;
}

DWORD 调度处理并取下次等待毫秒()
{
	InterlockedExchange(&wakePosted, 0);

	while (true) {
		_提取跨线程队列();

		// 检查并弹出所有已到期的定时任务追加到就绪队列（表头未到期则立即跳出循环）
		DWORD now = timeGetTime();
		while (任务节点* node = timerQueue.deq_expired(now)) {
			readyQueue.add(node);
		}

		// 从就绪链表中弹出一个就绪节点执行
		if (任务节点* node = readyQueue.deq()) {
			_执行单个节点(node);
		} else {
			break;
		}
	}

	// 已回到主协程，立即安全回收所有已执行完毕的子协程栈内存
	while (cleanFibersHead) {
		be::Fiber* next = cleanFibersHead->nextPool;
		be::DeleteFiber(cleanFibersHead);
		cleanFibersHead = next;
	}

	// 直接获取最近一个定时任务的剩余等待时间~O(1)开销
	return timerQueue.get_min(timeGetTime());
}
}
