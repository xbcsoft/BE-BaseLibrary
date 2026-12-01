#include "stdafx.h"

namespace be
{
using LPFIBER_START_ROUTINE = void(*)(struct Fiber* fb);
using tb_context_t = void*;

struct Fiber
{
	tb_context_t          ctx;
	LPFIBER_START_ROUTINE startRoutine;
	bool                  isPooled;
	Fiber*                nextPool;   //仅在空闲栈池中使用
	alignas(8)byte        buffer[32]; //附加数据区（实则是存函数闭包）
	//作为首地址8字节对齐保底结构内常规double作为最大成员对齐
};

// 专为UI单线程设计：无TLS寻址开销、无锁私有堆与轻量侵入式空闲栈池
struct FiberEnv
{
	Fiber* currFiber;
	HANDLE fiberHeap;
	Fiber  mainFiber;                  // 主Fiber用静态对象，无需堆分配
	Fiber* fiberPoolHead;
	int    stackPoolCount;
	int    maxPoolCount;               // 协程池常驻上限个数（默认1024）
	size_t defaultStackSize;           // 池化及默认协程栈大小（默认64KB）
}g_fiber;

#pragma region BE_IGNORE

// 默认开启的轻量侵入式空闲栈池（LIFO链表，0次堆申请/释放，极致局部性）
const int FIBER_DEFAULT_STACK_SIZE = 65536;      // 默认64KB栈
const int FIBER_HEAP_INIT_SIZE = 256 * 1024;     // 初始保留256KB段，确保主Segment常驻不退回内核
const int FIBER_POOL_MAX_STACK_COUNT = 1024;     // 栈池常驻上限个数（最大缓存1024个64KB栈）

// 底层汇编上下文结构与接口定义（源自开源库 Treasure Box 的 tb_context 模块）
using tb_context_func_t = void(__cdecl*)();

extern "C" tb_context_t __cdecl tb_context_make(void* stack_Bottom, size_t stack_size, tb_context_func_t func);
extern "C" void __cdecl tb_context_jump(tb_context_t to_ctx, void* from_fiber);


void _BeFiberEntryTrampoline()
{
	Fiber* self = g_fiber.currFiber;
	self->startRoutine(self);
	// 若Fiber入口函数自然返回，自动切回主协程（在上层其实已经标记子协程已失效了）
	g_fiber.currFiber = &g_fiber.mainFiber;
	tb_context_jump(g_fiber.mainFiber.ctx, self);
}

#pragma endregion


/**获取当前正在运行的Fiber句柄
 * @return 当前Fiber句柄，若当前线程尚未转换则返回nullptr
 */
LPVOID GetCurrentFiber()
{
	return (LPVOID)g_fiber.currFiber;
}

/**获取当前正在运行的Fiber绑定的自定义数据区与长度
 * @return 返回当前Fiber绑定的数据地址
 */
LPVOID GetFiberData()
{
	return g_fiber.currFiber->buffer;
}

/**将当前线程转换为Fiber（对应Win32 ConvertThreadToFiber）
 * @return 成功返回主Fiber句柄，若已转换则直接返回已有的主Fiber句柄
 */
LPVOID ConvertThreadToFiber()
{
	if (!g_fiber.currFiber) {
		if (!g_fiber.fiberHeap) {
			g_fiber.fiberHeap = HeapCreate(HEAP_NO_SERIALIZE, FIBER_HEAP_INIT_SIZE, 0);
		}
		g_fiber.currFiber = &g_fiber.mainFiber;
	}
	return &g_fiber.mainFiber;
}


/**设置协程池上限个数与默认池化栈大小（底层仅做简单赋值，时机与参数校验由上层负责）
 * @param maxCount 池上限个数
 * @param stackSize 默认栈大小（字节）
 */
void SetFiberPoolConfig(int maxCount, size_t stackSize)
{
	g_fiber.maxPoolCount = maxCount;
	g_fiber.defaultStackSize = stackSize;
}

/**创建新的自研汇编级Fiber（单次无锁分配：整块内存 = Fiber头(含64字节内联数据区) + 协程栈，普通函数指针回调）
 * @param dwStackSize 整块内存大小（字节，传0则使用默认池化栈大小）；Fiber头及内联数据区从中划出，实际可用栈 = dwStackSize-sizeof(Fiber)
 * @param lpStartAddress Fiber入口回调普通函数 void(*)(void* data)，data指向内联数据区
 * @param data 数据源指针（已写死固定拷贝64字节到内联数据区，如&协程回调；传nullptr则不拷贝）
 * @return 成功返回创建的Fiber句柄，失败返回nullptr
 */
LPVOID CreateFiber(SIZE_T dwStackSize, LPFIBER_START_ROUTINE lpStartAddress, void* data = nullptr)
{
	if (g_fiber.defaultStackSize == 0) {
		g_fiber.maxPoolCount = FIBER_POOL_MAX_STACK_COUNT;
		g_fiber.defaultStackSize = FIBER_DEFAULT_STACK_SIZE;
	}
	if (dwStackSize == 0) dwStackSize = g_fiber.defaultStackSize;
	bool pooled = dwStackSize <= g_fiber.defaultStackSize; //可否采用协程池
	if (pooled) dwStackSize = g_fiber.defaultStackSize;

	Fiber* fb;
	if (pooled && g_fiber.fiberPoolHead) {
		fb = g_fiber.fiberPoolHead;
		g_fiber.fiberPoolHead = fb->nextPool;
	} else {
		fb = (Fiber*)HeapAlloc(g_fiber.fiberHeap, HEAP_NO_SERIALIZE, dwStackSize);
		if (pooled && g_fiber.stackPoolCount < g_fiber.maxPoolCount) {
			++g_fiber.stackPoolCount;
			fb->isPooled = true;
		} else {
			fb->isPooled = false;
		}
	}

	fb->startRoutine = lpStartAddress;
	if (data) {
		memcpy(fb->buffer, data, sizeof(fb->buffer));
	}
	// 新栈顶地址也有在汇编中两重保险可自动修正到16字节对齐（当然这里Fiber本身为96是16的倍数）
	fb->ctx = tb_context_make(fb + 1, dwStackSize-sizeof(Fiber), _BeFiberEntryTrampoline); // 栈区=头部之后到块尾
	return (LPVOID)fb;
}

/**切换到目标Fiber上下文执行（完全对应Win32 SwitchToFiber）
 * @param lpFiber 目标Fiber句柄
 */
void SwitchToFiber(LPVOID lpFiber)
{
	Fiber* target = (Fiber*)lpFiber;
	Fiber* current = g_fiber.currFiber;
	if (target == current) return;

	g_fiber.currFiber = target;
	tb_context_jump(target->ctx, current);
}

/**删除指定Fiber并回收其内存（默认自动回收到空闲栈池高速复用；超限或非标大小则归还私有堆）
 * @param lpFiber 欲销毁的Fiber句柄
 */
void DeleteFiber(LPVOID lpFiber)
{
	Fiber* fb = (Fiber*)lpFiber;
	if (!fb) return;

	if (fb->isPooled) {
		fb->nextPool = g_fiber.fiberPoolHead;
		g_fiber.fiberPoolHead = fb;
	} else {
		HeapFree(g_fiber.fiberHeap, HEAP_NO_SERIALIZE, fb);
	}
}

/**将当前线程从Fiber状态还原为普通线程（完全对应Win32 ConvertFiberToThread）
 * @return 成功返回TRUE，失败返回FALSE
 */
BOOL ConvertFiberToThread()
{
	if (g_fiber.currFiber == nullptr) {
		SetLastError(ERROR_ALREADY_THREAD);
		return FALSE;
	}

	//清理协程池
	while (g_fiber.fiberPoolHead) {
		Fiber* next = g_fiber.fiberPoolHead->nextPool;
		HeapFree(g_fiber.fiberHeap, HEAP_NO_SERIALIZE, g_fiber.fiberPoolHead);
		g_fiber.fiberPoolHead = next;
	}
	g_fiber.stackPoolCount = 0;

	g_fiber.currFiber = nullptr;
	return TRUE;
}

} // namespace be
