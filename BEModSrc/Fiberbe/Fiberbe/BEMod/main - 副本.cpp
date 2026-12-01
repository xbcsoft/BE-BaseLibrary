#include "stdafx.h"
#include "Fiberbe.h" //由MakeBEC.exe自动生成

int __获取图标ID() { return 0; }
extern 协程调度器 g_sched;

static int g_benchCounter = 0;
static void CALLBACK _BenchApcProc(ULONG_PTR dwParam)
{
	++g_benchCounter;
}
static void _BenchSimpleProc(size_t)
{
	++g_benchCounter;
}
static void CALLBACK _EmptyApcWake(ULONG_PTR) {}

struct CrossThreadBenchCtx
{
	DWORD  uiThreadId;
	HANDLE hUiThread;
	HANDLE hWorkerEvent;
	int    totalRounds;
	int    currentRound;
	bool   useApc;
};

static DWORD WINAPI _BenchWorkerThread(LPVOID lpParam)
{
	auto* ctx = (CrossThreadBenchCtx*)lpParam;
	for (int i = 0; i < ctx->totalRounds; ++i) {
		WaitForSingleObject(ctx->hWorkerEvent, INFINITE);
		if (ctx->useApc) {
			QueueUserAPC(_EmptyApcWake, ctx->hUiThread, 0);
		} else {
			PostThreadMessageW(ctx->uiThreadId, WM_USER + 1, 0, 0);
		}
	}
	return 0;
}

void main()
{
	timeBeginPeriod(1);
	打印输出("========== PostMessage vs QueueUserAPC 真实性能对比压测 ==========");

	// 确保线程消息队列已建立
	MSG msg;
	PeekMessageW(&msg, NULL, WM_USER, WM_USER, PM_NOREMOVE);
	DWORD uiTid = GetCurrentThreadId();
	HANDLE hUiThread = NULL;
	DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &hUiThread, 0, FALSE, DUPLICATE_SAME_ACCESS);

	// -------------------------------------------------------------------------
	// 对比1：逐条投递并消费 50,000 个任务（分10批×5000条，因Windows消息队列硬上限为10000条）
	// -------------------------------------------------------------------------
	const int BATCHES = 10;
	const int PER_BATCH = 5000;
	const int TOTAL_TASKS = BATCHES * PER_BATCH;

	// [1A] PostThreadMessageW + PeekMessageW 逐条派发 50,000 次
	g_benchCounter = 0;
	DWORD t0 = timeGetTime();
	for (int b = 0; b < BATCHES; ++b) {
		for (int i = 0; i < PER_BATCH; ++i) {
			PostThreadMessageW(uiTid, WM_USER + 2, 0, 0);
		}
		while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
			if (msg.message == WM_USER + 2) {
				++g_benchCounter;
			}
		}
	}
	DWORD tPostBatch = timeGetTime() - t0;
	打印输出("[压测1-批量投递50,000次] PostThreadMessage + PeekMessage 耗时:", tPostBatch, "ms (完成数:", g_benchCounter, ")");

	// [1B] QueueUserAPC + MsgWaitForMultipleObjectsEx(MWMO_ALERTABLE) 逐条派发 50,000 次
	g_benchCounter = 0;
	t0 = timeGetTime();
	for (int b = 0; b < BATCHES; ++b) {
		for (int i = 0; i < PER_BATCH; ++i) {
			QueueUserAPC(_BenchApcProc, hUiThread, 0);
		}
		MsgWaitForMultipleObjectsEx(0, nullptr, 0, QS_ALLINPUT, MWMO_ALERTABLE);
	}
	DWORD tApcBatch = timeGetTime() - t0;
	打印输出("[压测1-批量投递50,000次] QueueUserAPC + MWMO_ALERTABLE  耗时:", tApcBatch, "ms (完成数:", g_benchCounter, ")");

	// [1C] 我们当前协程框架（用户态队列合并 + MsgWait调度）批量投递 50,000 次
	g_benchCounter = 0;
	t0 = timeGetTime();
	for (int b = 0; b < BATCHES; ++b) {
		for (int i = 0; i < PER_BATCH; ++i) {
			BCS_异步投递(0, _BenchSimpleProc, 0);
		}
		g_sched.调度处理并取下次等待毫秒();
	}
	DWORD tOurBatch = timeGetTime() - t0;
	打印输出("[压测1-批量投递50,000次] 我们的用户态队列合并调度       耗时:", tOurBatch, "ms (完成数:", g_benchCounter, ")");

	// -------------------------------------------------------------------------
	// 对比2：跨线程真实休眠唤醒 10,000 次往返 (Worker线程唤醒正在MsgWait的UI主线程)
	// -------------------------------------------------------------------------
	const int PINGPONG_ROUNDS = 10000;
	HANDLE hWorkerEvent = CreateEventW(NULL, FALSE, FALSE, NULL);

	// [2A] 跨线程 PostThreadMessageW 唤醒 MsgWait + PeekMessage 抽消息 10,000 次
	CrossThreadBenchCtx ctxPost = { uiTid, hUiThread, hWorkerEvent, PINGPONG_ROUNDS, 0, false };
	HANDLE hThread1 = CreateThread(NULL, 0, _BenchWorkerThread, &ctxPost, 0, NULL);
	t0 = timeGetTime();
	for (int i = 0; i < PINGPONG_ROUNDS; ++i) {
		SetEvent(hWorkerEvent);
		while (true) {
			if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
				if (msg.message == WM_USER + 1) break;
			} else {
				MsgWaitForMultipleObjectsEx(0, nullptr, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
			}
		}
	}
	DWORD tPostCross = timeGetTime() - t0;
	WaitForSingleObject(hThread1, INFINITE);
	CloseHandle(hThread1);
	打印输出("[压测2-跨线程唤醒10,000次] PostThreadMessage + PeekMessage 耗时:", tPostCross, "ms");

	// [2B] 跨线程 QueueUserAPC 唤醒 MsgWait(MWMO_ALERTABLE) 10,000 次（无需PeekMessage抽废消息）
	CrossThreadBenchCtx ctxApc = { uiTid, hUiThread, hWorkerEvent, PINGPONG_ROUNDS, 0, true };
	HANDLE hThread2 = CreateThread(NULL, 0, _BenchWorkerThread, &ctxApc, 0, NULL);
	t0 = timeGetTime();
	for (int i = 0; i < PINGPONG_ROUNDS; ++i) {
		SetEvent(hWorkerEvent);
		while (MsgWaitForMultipleObjectsEx(0, nullptr, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE | MWMO_ALERTABLE) != WAIT_IO_COMPLETION) {
		}
	}
	DWORD tApcCross = timeGetTime() - t0;
	WaitForSingleObject(hThread2, INFINITE);
	CloseHandle(hThread2);
	打印输出("[压测2-跨线程唤醒10,000次] QueueUserAPC + MWMO_ALERTABLE  耗时:", tApcCross, "ms");

	CloseHandle(hWorkerEvent);
	CloseHandle(hUiThread);
	打印输出("========== 压测完毕 ==========");
}
