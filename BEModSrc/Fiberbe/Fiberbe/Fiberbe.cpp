/**@ModuleTitle: WinUI单线程协程
*  @version:     1.0
*  @platform:    win32(x86|x64)
*  @compiler:    msvc141
*  @author:      xbcsoft
*  @datetime:    2026-10-31
*  @description: 面向UI单线程，基于无锁私有堆(HEAP_NO_SERIALIZE)与be::仿Win32FiberAPI实现（底层汇编上下文切换源自Treasure Box库）
*/
#include "FiberScheduler.h"

/**取当前正在执行的Fiber协程句柄
 * @return 当前协程句柄
 */
协程句柄 UI_取当前协程句柄()
{
	return be::g_fiber.currFiber;
}

/**取UI主线程对应的主协程句柄
 * @return 主协程句柄
 */
协程句柄 UI_取主协程句柄()
{
	return 协程调度器::mainFiber;
}

/**取消尚未触发的UI_异步投递定时任务
 * @param 任务ID UI_异步投递返回的定时任务ID（支持ID为0）
 * @return 成功取消返回真，已执行或不存在返回假
 */
bool UI_异步投递取消(LONG 任务ID)
{
	return 协程调度器::取消定时任务(任务ID);
}

/**向UI主线程异步队列投递无参回调通知（支持Lambda或无参函数指针、支持跨线程调用、支持延迟毫秒投递）
 * @param 延迟投递 单位为毫秒，为0则在进入UI消息队列后立即执行
 * @param 回调 无参Lambda或可调用对象 (be::function<void()>)
 * @return 若延迟投递>0则返回定时任务ID（可用UI_异步投递取消），否则返回值不可用
 */
LONG UI_异步投递(协程回调 回调, int 延迟投递 = 0)
{
	auto* node = new 协程调度器::任务节点();
	node->type = 协程调度器::任务类型::异步回调;
	node->fn = be::move(回调);
	return 协程调度器::投递节点(node, 延迟投递 <= 0 ? 0 : 延迟投递);
}

/**指定要切换到的协程，或让出当前协程回到UI主消息循环处理事件
 * @param 目标协程句柄 如果为nullptr则立即切换回主线程消息循环；若指定协程句柄则切换到目标协程
 * @param 异步切换 为真（默认）则投递到消息队列待当前过程结束后切换（支持跨线程唤醒）；为假则立即同步SwitchToFiber
 */
void UI_协程切换(协程句柄 目标协程句柄 = nullptr, bool 异步切换 = true)
{
	if (目标协程句柄 == nullptr) {
		be::SwitchToFiber(协程调度器::mainFiber);
		return;
	}

	if (异步切换) {
		auto* node = new 协程调度器::任务节点();
		node->type = 协程调度器::任务类型::切换协程;
		node->fiber = 目标协程句柄;
		协程调度器::投递节点(node, 0);
	} else {
		be::SwitchToFiber(目标协程句柄);
	}
}

/**初始化协程池配置（只能在创建任何协程之前调用，否则抛出运行时异常）
 * @param 池上限个数=1024 空闲栈池最大缓存数量（传 0 表示禁用栈池）
 * @param 默认栈大小=0 默认与池化协程栈大小（单位字节，保持默认64KB，不可小于4096）
 */
void UI_初始化协程池配置(DWORD 池上限个数 = 1024, size_t 默认栈大小 = 65536)
{
	if (be::g_fiber.stackPoolCount > 0 || (be::g_fiber.currFiber && be::g_fiber.currFiber != &be::g_fiber.mainFiber)) {
		throw "UI_初始化协程池配置: 只能在创建任何协程之前调用";
	}
	if (默认栈大小 < 4096) {
		throw "UI_初始化协程池配置: 默认栈大小不能小于 4096 字节";
	}
	be::SetFiberPoolConfig(池上限个数, 默认栈大小);
}

/**创建UI单线程协程并自动投递启动
 * @param 回调 协程入口回调（be::function<void()>，可传入普通无参函数或带捕获的Lambda）
 * @param 栈大小 协程栈大小（字节），默认为 0（使用当前协程池配置的默认栈大小，默认 64KB）
 * @return 返回创建的协程句柄
 */
协程句柄 UI_协程创建(协程回调 回调, size_t 栈大小 = 0)
{
	协程句柄 hco = be::CreateFiber(栈大小, [](be::Fiber* fb) {
		auto* fn = (协程回调*)fb->buffer;
		(*fn)(); fn->~function();
		协程调度器::登记已完成协程(fb);
	}, &回调);

	// 已在Fiber内联内存中原样搬迁并负责析构，将当前栈上局部变量清空避免离开作用域时重复析构
	memset(&回调, 0, sizeof(协程回调));

	UI_协程切换(hco, true);
	return hco;
}

/**在协程内进行非阻塞延迟（自动让出执行权回UI主协程消息循环，窗口绝不卡死且绝无嵌套重叠延迟，到期后自动切回本协程继续往下执行）
 * @param 毫秒 延迟毫秒数（支持1ms级高精度）
 */
void UI_协程延迟(int 毫秒)
{
	auto* node = new 协程调度器::任务节点;
	node->type = 协程调度器::任务类型::切换协程;
	node->fiber = be::GetCurrentFiber();
	协程调度器::投递节点(node, 毫秒 <= 0 ? 0 : (DWORD)毫秒);
	be::SwitchToFiber(协程调度器::mainFiber);
}

void CALLBACK _WaitOrTimerCallback(PVOID lpParameter, BOOLEAN TimerOrWaitFired)
{
	auto* task = (协程调度器::内核信号任务*)lpParameter;
	task->taskId = TimerOrWaitFired ? 0 : 1;
	协程调度器::投递节点(task, 0);
}

/**在协程内非阻塞等待Windows内核对象信号（线程、进程、事件、互斥体、信号量等）
 * @param 信号对象句柄 Windows内核对象句柄
 * @param 等待超时 毫秒，默认为INFINITE(-1)永久等待
 * @param 异步回调 若为nullptr则采用协程模式挂起当前协程等待（触发返回1，超时返回0，失败返回-1）；若填入回调则采用异步通知模式立即返回0
 * @param param 异步回调模式下附加的自定义参数
 * @return 协程模式下：对象触发返回1，超时返回0，失败返回-1；异步模式下：成功注册返回0，失败返回-1
 */
int UI_协程等待对象信号(HANDLE 信号对象句柄, int 等待超时 = -1,
	协程等待信号回调 异步回调 = nullptr, LPVOID param = nullptr)
{
	auto* task = new 协程调度器::内核信号任务;
	task->type = 协程调度器::任务类型::等待信号完成;

	if (异步回调) {
		task->fiber = nullptr;
		*(协程等待信号回调*)&task->fn = 异步回调;
		task->param = param;
	} else {
		task->fiber = be::GetCurrentFiber();
	}

	if (!RegisterWaitForSingleObject(
		&task->waitHandle,
		信号对象句柄,
		_WaitOrTimerCallback,
		task,
		等待超时,
		WT_EXECUTEONLYONCE
	)) {
		delete task;
		return -1;
	}

	int res = 0;
	if (!异步回调) {
		be::SwitchToFiber(协程调度器::mainFiber);
		res = (int)task->taskId;
		delete task;
	}
	return res;
}

/**UI单线程协程主消息循环（替代传统Win32消息循环，基于MsgWaitForMultipleObjectsEx零内核Timer对象开销）
 */
void UI_协程消息循环()
{
	协程调度器::_消息循环(nullptr);
}



/**UI单线程协程等待器 (单消费者多生产者信号同步/计数门闩/WaitGroup，零堆内存分配，支持跨多线程安全加量)
 * wait等待直到计数达标后自动重置，
   注意：该对象支持多协程及跨多线程并发调用 加量()，但同一时刻仅支持单协程调用 等待()
 */
template <typename T = char>
class UI协程等待器
{
	协程句柄 m_waitFiber = nullptr;
	long     m_target = 0x7FFFFFFF;
	long     m_count = 0;

public:
	T t;

	/**对内部计数器增加计数，支持在多个协程及后台工作线程中并发调用
	 * @param 计数=1
	 */
	void 加量(int 计数 = 1)
	{
		long curCount = InterlockedExchangeAdd(&m_count, 计数) + 计数;
		if (curCount < InterlockedCompareExchange(&m_target, 0, 0)) return;
		协程句柄 f = InterlockedExchangePointer((PVOID volatile*)&m_waitFiber, nullptr);
		if (!f) return;
		if (f == UI_取主协程句柄()) {
			协程调度器::唤醒主线程();
		} else {
			UI_协程切换(f, true);
		}
	}

	/**支持在一个协程(包括主协程)里进行等待目标增量（窗口不卡死/不占用CPU）
	 * @param 目标值=1
	 */
	void 等待(int 目标值 = 1)
	{
		InterlockedExchange(&m_target, 目标值);
		if (InterlockedCompareExchange(&m_count, 0, 0) < 目标值) {
			协程句柄 cur = UI_取当前协程句柄();
			if (cur == UI_取主协程句柄()) {
				InterlockedExchangePointer((PVOID volatile*)&m_waitFiber, cur);
				if (InterlockedCompareExchange(&m_count, 0, 0) < 目标值) {
					协程调度器::_消息循环((HWND*)&m_waitFiber);
				}
			} else {
				while (true) {
					InterlockedExchangePointer((PVOID volatile*)&m_waitFiber, cur);
					if (InterlockedCompareExchange(&m_count, 0, 0) >= 目标值) {
						if (InterlockedExchangePointer((PVOID volatile*)&m_waitFiber, nullptr) == nullptr)
							UI_协程切换();
						break;
					}
					UI_协程切换();
				}
			}
		}
		InterlockedExchangePointer((PVOID volatile*)&m_waitFiber, nullptr);
		InterlockedExchange(&m_target, 0x7FFFFFFF);
		InterlockedExchange(&m_count, 0);
	}
};
