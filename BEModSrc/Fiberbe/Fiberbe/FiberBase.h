#pragma once
#include "stdafx.h"
namespace be {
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
}; extern FiberEnv g_fiber;




/**获取当前正在运行的Fiber句柄
 * @return 当前Fiber句柄，若当前线程尚未转换则返回nullptr
 */
LPVOID GetCurrentFiber();

/**获取当前正在运行的Fiber绑定的自定义数据区与长度
 * @return 返回当前Fiber绑定的数据地址
 */
LPVOID GetFiberData();

/**将当前线程转换为Fiber（对应Win32 ConvertThreadToFiber）
 * @return 成功返回主Fiber句柄，若已转换则直接返回已有的主Fiber句柄
 */
LPVOID ConvertThreadToFiber();


/**设置协程池上限个数与默认池化栈大小（底层仅做简单赋值，时机与参数校验由上层负责）
 * @param maxCount 池上限个数
 * @param stackSize 默认栈大小（字节）
 */
void SetFiberPoolConfig(int maxCount, size_t stackSize);

/**创建新的自研汇编级Fiber（单次无锁分配：整块内存 = Fiber头(含64字节内联数据区) + 协程栈，普通函数指针回调）
 * @param dwStackSize 整块内存大小（字节，传0则使用默认池化栈大小）；Fiber头及内联数据区从中划出，实际可用栈 = dwStackSize-sizeof(Fiber)
 * @param lpStartAddress Fiber入口回调普通函数 void(*)(void* data)，data指向内联数据区
 * @param data 数据源指针（已写死固定拷贝64字节到内联数据区，如&协程回调；传nullptr则不拷贝）
 * @return 成功返回创建的Fiber句柄，失败返回nullptr
 */
LPVOID CreateFiber(SIZE_T dwStackSize, LPFIBER_START_ROUTINE lpStartAddress, void* data = nullptr);

/**切换到目标Fiber上下文执行（完全对应Win32 SwitchToFiber）
 * @param lpFiber 目标Fiber句柄
 */
void SwitchToFiber(LPVOID lpFiber);

/**删除指定Fiber并回收其内存（默认自动回收到空闲栈池高速复用；超限或非标大小则归还私有堆）
 * @param lpFiber 欲销毁的Fiber句柄
 */
void DeleteFiber(LPVOID lpFiber);

/**将当前线程从Fiber状态还原为普通线程（完全对应Win32 ConvertFiberToThread）
 * @return 成功返回TRUE，失败返回FALSE
 */
BOOL ConvertFiberToThread();
}

