#pragma once
#include "FiberBase.h"
#pragma comment(lib, "winmm.lib")

using 协程句柄 = void*;
using 协程回调 = be::function<void(), sizeof(size_t)*2>;
using 协程等待信号回调 = void(*)(bool 已触发, LPVOID param);
namespace 协程调度器 {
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

extern 协程句柄 mainFiber;
}


// 最外层匿名命名空间：包含所有模块内部状态变量（内部链接，零全局符号污染）
namespace 协程调度器 {
DWORD 调度处理并取下次等待毫秒();
int _消息循环(HWND* pModalHwnd);

void CALLBACK _ApcWakeProc(ULONG_PTR);

void 唤醒主线程();

LONG 投递节点(任务节点* node, DWORD delayMs);

bool 取消定时任务(LONG taskId);

void _提取跨线程队列();

void _执行单个节点(任务节点* node);

void 登记已完成协程(协程句柄 hco);

DWORD 调度处理并取下次等待毫秒();
}

