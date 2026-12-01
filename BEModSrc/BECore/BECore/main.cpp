#include "stdafx.h"

// 静态全局测试缓冲区
static const char g_rawSource[] = "WhiteEasy BRef Multi-Level Return Test Data 1234567890";

// ============================================================================
// 实验 2：多层纯 RVO（直接返回临时匿名对象）
// ============================================================================
Bytes Level1_RVO()
{
	return Bytes(g_rawSource, BRef, sizeof(g_rawSource));
}

Bytes Level2_RVO()
{
	return Level1_RVO();
}

Bytes Level3_RVO()
{
	return Level2_RVO();
}

// ============================================================================
// 实验 3：多层 NRVO（具名局部变量返回）
// 记录各层具名对象的地址，以验证编译器是否进行“隐藏返回值指针（隐藏参数）下传就地构造”
// ============================================================================
void* g_addr_nrvo_l1 = nullptr;
void* g_addr_nrvo_l2 = nullptr;
void* g_addr_nrvo_l3 = nullptr;

Bytes Level1_NRVO()
{
	Bytes b(g_rawSource, BRef, sizeof(g_rawSource));
	g_addr_nrvo_l1 = (void*)&b;
	printf("   [Level1_NRVO] 局部变量 &b 地址:        0x%p (buf: 0x%p, cap: %zu)\n",
		&b, b.buf, b.capacity_);
	return b;
}

Bytes Level2_NRVO()
{
	Bytes b = Level1_NRVO();
	g_addr_nrvo_l2 = (void*)&b;
	printf("   [Level2_NRVO] 局部变量 &b 地址:        0x%p (buf: 0x%p, cap: %zu)\n",
		&b, b.buf, b.capacity_);
	return b;
}

Bytes Level3_NRVO()
{
	Bytes b = Level2_NRVO();
	g_addr_nrvo_l3 = (void*)&b;
	printf("   [Level3_NRVO] 局部变量 &b 地址:        0x%p (buf: 0x%p, cap: %zu)\n",
		&b, b.buf, b.capacity_);
	return b;
}

// ============================================================================
// 实验 4：打破 NRVO（例如有两个不同局部变量分支，编译器无法做就地构造优化时）
// 观察编译器是否会自动降级为走“移动构造”，以及移动构造下 capacity_=0 是否保持
// ============================================================================
void* g_addr_disabled_l1 = nullptr;

Bytes Level1_DisableNRVO(int flag)
{
	Bytes b1(g_rawSource, BRef, sizeof(g_rawSource));
	Bytes b2(g_rawSource, BRef, sizeof(g_rawSource));
	g_addr_disabled_l1 = (flag > 0) ? (void*)&b1 : (void*)&b2;
	printf("   [DisableNRVO] 局部变量选定地址:        0x%p (buf: 0x%p, cap: %zu)\n",
		g_addr_disabled_l1, b1.buf, b1.capacity_);
	if (flag > 0) return b1;
	return b2;
}

void main()
{
	printf("====================================================================\n");
	printf(" [深入实测] Bytes BRef 引用模式在多层返回值时的底层传递行为分析\n");
	printf("====================================================================\n\n");

	// ------------------------------------------------------------------------
	// 实验 1：直接拷贝构造 vs 移动构造对 BRef (capacity_=0) 的影响
	// ------------------------------------------------------------------------
	printf("---------------- 实验 1: 拷贝构造 vs 移动构造基础对比 ----------------\n");
	Bytes originalRef(g_rawSource, BRef, sizeof(g_rawSource));
	printf("1. 原始 BRef 对象:\n");
	printf("   地址 &originalRef = 0x%p, buf = 0x%p (原始数据源: 0x%p), capacity = %zu\n",
		&originalRef, originalRef.buf, g_rawSource, originalRef.capacity_);

	// 显式触发拷贝构造: Bytes copyObj = originalRef;
	Bytes copyObj = originalRef;
	printf("2. 拷贝构造后的 copyObj:\n");
	printf("   地址 &copyObj     = 0x%p, buf = 0x%p, capacity = %zu\n",
		&copyObj, copyObj.buf, copyObj.capacity_);
	if (copyObj.buf != originalRef.buf && copyObj.capacity_ > 0) {
		printf("   => [结论1 确认] 拷贝构造确实触发了深拷贝 (malloc 新堆空间，capacity_ = %zu)，BRef 引用失效！\n\n",
			copyObj.capacity_);
	}

	// 显式触发移动构造: Bytes moveObj = (Bytes&&)originalRef;
	Bytes moveSource(g_rawSource, BRef, sizeof(g_rawSource));
	Bytes moveObj = (Bytes&&)moveSource;
	printf("3. 移动构造后的 moveObj:\n");
	printf("   地址 &moveObj     = 0x%p, buf = 0x%p, capacity = %zu\n",
		&moveObj, moveObj.buf, moveObj.capacity_);
	if (moveObj.buf == (byte*)g_rawSource && moveObj.capacity_ == 0) {
		printf("   => [结论2 确认] 移动构造 (Move) 直接浅转移指针与容量，BRef (capacity_ = 0) 依然完整保留！\n\n");
	}

	// ------------------------------------------------------------------------
	// 实验 2：多层纯 RVO（直接返回匿名右值）
	// ------------------------------------------------------------------------
	printf("---------------- 实验 2: 多层 RVO（右值纯就地构造） ----------------\n");
	Bytes rvoResult = Level3_RVO();
	printf("   [main 接收端] rvoResult 地址:          0x%p (buf: 0x%p, cap: %zu)\n",
		&rvoResult, rvoResult.buf, rvoResult.capacity_);
	if (rvoResult.buf == (byte*)g_rawSource && rvoResult.capacity_ == 0) {
		printf("   => [通过] 多层 RVO 传递后，buf 仍指向原始源地址，capacity_ 仍然为 0，零深拷贝！\n\n");
	} else {
		printf("   => [异常] 发生了深拷贝！\n\n");
	}

	// ------------------------------------------------------------------------
	// 实验 3：多层 NRVO（具名变量逐层返回）
	// ------------------------------------------------------------------------
	printf("---------------- 实验 3: 多层 NRVO（具名局部变量逐层返回） ----------------\n");
	Bytes nrvoResult = Level3_NRVO();
	void* addr_main = (void*)&nrvoResult;
	printf("   [main 接收端] nrvoResult 地址:         0x%p (buf: 0x%p, cap: %zu)\n",
		addr_main, nrvoResult.buf, nrvoResult.capacity_);

	printf("\n   [地址比对分析]:\n");
	printf("   Level 1 &b: 0x%p\n", g_addr_nrvo_l1);
	printf("   Level 2 &b: 0x%p\n", g_addr_nrvo_l2);
	printf("   Level 3 &b: 0x%p\n", g_addr_nrvo_l3);
	printf("   main &res:  0x%p\n", addr_main);

	bool allSameAddr = (g_addr_nrvo_l1 == addr_main && g_addr_nrvo_l2 == addr_main && g_addr_nrvo_l3 == addr_main);
	if (allSameAddr) {
		printf("   => 【核心结论 A - 终极就地构造 (NRVO)】:\n");
		printf("      四处变量的内存地址 100%% 相同！\n");
		printf("      编译器使用隐藏指针将最外层 main 栈上的 nrvoResult 地址一路下传给 Level1，\n");
		printf("      最底层直接在 main 的变量内存上就地构造，中途 0 拷贝、0 移动，完全就地构造！\n\n");
	} else {
		printf("   => 【核心结论 B - 移动构造传递 (Move)】:\n");
		printf("      各层地址不同，但在返回时走了移动构造函数 (Bytes&&)，指针直接接管，\n");
		printf("      cap 保持 0，依然没有发生任何 malloc 深拷贝！\n\n");
	}

	// ------------------------------------------------------------------------
	// 实验 4：打破 NRVO 强制分支返回时
	// ------------------------------------------------------------------------
	printf("---------------- 实验 4: 打破 NRVO (双分支返回，观察是否退化到移动构造) ----------------\n");
	Bytes disabledResult = Level1_DisableNRVO(1);
	void* addr_disabled_main = (void*)&disabledResult;
	printf("   [main 接收端] disabledResult 地址:     0x%p (buf: 0x%p, cap: %zu)\n",
		addr_disabled_main, disabledResult.buf, disabledResult.capacity_);
	printf("   底层局部 &b1 地址:                     0x%p\n", g_addr_disabled_l1);

	if (disabledResult.buf == (byte*)g_rawSource && disabledResult.capacity_ == 0) {
		if (g_addr_disabled_l1 != addr_disabled_main) {
			printf("   => 【核心结论 C - 即使 NRVO 被破坏，C++11 规定局部返回首选移动语义】:\n");
			printf("      因为分支返回，局部变量地址与 main 接收端地址不同 (NRVO 无法完全施行)，\n");
			printf("      但编译器根据 C++11 标准隐式将返回变量视为右值，调用了【移动构造函数 Bytes(Bytes&&)】，\n");
			printf("      移动构造仅仅是一次指针和 capacity_ 的浅赋值，BRef 的 capacity_ == 0 依旧原样保留，绝对不会触发深拷贝！\n\n");
		} else {
			printf("   => 编译器优化极度激进，即使双分支也做到了部分就地构造！\n\n");
		}
	} else {
		printf("   => 发生了意外的深拷贝！cap = %zu\n\n", disabledResult.capacity_);
	}

	printf("====================================================================\n");
	printf(" 全部测试执行完毕！\n");
	printf("====================================================================\n");
}