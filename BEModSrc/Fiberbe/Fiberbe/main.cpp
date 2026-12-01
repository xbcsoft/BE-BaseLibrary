#include "stdafx.h"
#include "Fiberbe.h" //由MakeBEC.exe自动生成
//此main.cpp仅用作模块测试不参与头文件的解析生成
//若想排除特定cpp文件的解析可在工程属性页-生成事件
//改写MakeBEC.exe参数-excludesrc=多文件[需加空格]

// 提供BEWin32UI链接所需的默认图标ID钩子
int __获取图标ID() { return 0; }

static int g_subFinished = 0;

void 协程_子任务(size_t msg, const StrA& text)
{
	// 故意声明大于4KB的栈上大数组以测试 _chkstk 与 TEB StackBase/StackLimit 的正确维护
	char bigStackBuf[8192];
	bigStackBuf[0] = (char)msg;
	bigStackBuf[8191] = text[0];

	// 测试浮点运算（验证x64下XMM6-XMM15非易失性寄存器保存与恢复）
	double fval = (double)msg * 1.25 + (double)bigStackBuf[0];

	for (int i = 1; i <= 2; ++i) {
		UI_协程延迟(50);
		fval += 0.5;
		打印输出(格式化文本("[子协程%d,线程ID=%d]", UI_取当前协程句柄(), GetCurrentThreadId()),
			"第", i, "次唤醒", "msg=", msg, "fval=", fval, "内容=", text);
	}
	++g_subFinished;
}

DWORD WINAPI 后台工作线程(LPVOID param)
{
	HANDLE hEvent = (HANDLE)param;
	Sleep(60);
	UI_异步投递([]() {
		打印输出("[跨线程APC唤醒投递，1秒后将激活事件]", "已在UI主线程执行！当前线程ID=", GetCurrentThreadId());
	});
	Sleep(300);
	SetEvent(hEvent);
	return 0;
}

UI协程等待器 cowait; // 正确的协程等待方案！

void main()
{
	打印输出("========== 开始测试白易UI单线程协程模块 (MsgWait+APC唤醒 + be::Fiber汇编引擎) ==========");
	打印输出("主线程ID =", GetCurrentThreadId());

	// 在创建任何协程之前初始化协程池配置
	UI_初始化协程池配置(1024, 65536);

	// 测试定时任务投递与取消
	LONG task1 = UI_异步投递([]() {
		打印输出("[错误] task1 不应该被执行！");
	}, 1000);
	打印输出("[测试] 首个定时任务ID =", task1);
	bool cancel1 = UI_异步投递取消(task1);
	打印输出("[测试] 取消定时任务结果 =", cancel1);

	// 创建两个子协程（带捕获参数的Lambda闭包：整型值捕获 + StrA对象闭包捕获）
	int taskId1 = 101;
	StrA taskMsg1 = "Hello-Fiber-1";
	UI_协程创建([taskId1, taskMsg1]() {
		协程_子任务(taskId1, taskMsg1);
	});

	int taskId2 = 202;
	StrA taskMsg2 = "Hello-Fiber-2";
	UI_协程创建([&]() { //如果外层生命周期是够的则直接捕引用
		协程_子任务(taskId2, taskMsg2);
	});

	// 创建主控协程（无参Lambda）
	UI_协程创建([]() {
		打印输出("[主控协程] 启动，用笨方法等待2个子协程执行完成...");
		while (g_subFinished < 2) {
			UI_协程延迟(10);
		}
		打印输出("[主控协程] 收到子协程已全部正常结束通知，完成数 =", g_subFinished);

		// 测试：先挂起几个1000ms的慢协程，紧接着当前协程执行3次 2ms 高精度短延迟，验证绝无延迟叠加且精度在1~3ms级！
		for (int i = 0; i < 5; i++)
		{
			UI_协程创建([i]() {
				UI_协程延迟(1000);
				打印输出("慢协程", i, "执行完毕");
				cowait.加量();
			});
		}


		DWORD tShort0 = timeGetTime();
		UI_协程延迟(2);
		UI_协程延迟(2);
		UI_协程延迟(2);
		DWORD tShortElapsed = timeGetTime() - tShort0;
		打印输出("[高精度与防重叠测试] 在1000ms任务挂起期间连续执行3次 UI_协程延迟(2) 总耗时:", tShortElapsed, "ms");

		// 测试C++异常捕获（验证x86 SEH链表 / x64异常栈展开正确性）
		try {
			throw 8848;
		} catch (int ex) {
			打印输出("[主控协程] 协程栈内C++异常捕获成功! val =", ex);
		}

		// 验证创建协程后再次调用 UI_初始化协程池配置 必须抛出 const char* 异常
		try {
			UI_初始化协程池配置(512, 0);
			打印输出("[错误] 创建协程后调用 UI_初始化协程池配置 未抛异常！");
		} catch (const char* errMsg) {
			打印输出("[测试] 预期异常捕获成功:", errMsg);
		}

		// 测试内核对象等待 + 跨线程APC唤醒投递
		HANDLE hEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
		创建线程(后台工作线程, hEvent);

		打印输出("[主控协程] 开始非阻塞等待后台线程Event信号...");
		int waitRes = UI_协程等待对象信号(hEvent, 500);
		CloseHandle(hEvent);
		打印输出("[主控协程] 内核对象等待返回:", waitRes, "(1代表成功触发)");

		// 测试定时投递与取消
		LONG cancelTask = UI_异步投递([]() {
			打印输出("[错误] 这条已被取消的定时任务不应该被打印！");
		}, 500);
		bool canceled = UI_异步投递取消(cancelTask);
		打印输出("[主控协程] 取消500ms定时任务ID=", cancelTask, "结果:", canceled);


		// 基准性能对比：直接使用底层 be::CreateFiber(0, Lambda) / be::SwitchToFiber 切换 200,000 次
		struct PingCtx {
			LPVOID caller;
			int count;
		} pingCtx = { be::GetCurrentFiber(), 0 };

		PingCtx* pCtx = &pingCtx;
		LPVOID pingFiber = be::CreateFiber(0, [](be::Fiber* fb) {
			PingCtx* ctx = *(PingCtx**)fb->buffer;
			while (ctx->count < 100000) {
				++ctx->count;
				be::SwitchToFiber(ctx->caller);
			}
		}, &pCtx);

		DWORD t0 = timeGetTime();
		while (pingCtx.count < 100000) {
			be::SwitchToFiber(pingFiber);
		}
		DWORD elapsed = timeGetTime() - t0;
		be::DeleteFiber(pingFiber);
		打印输出("[性能压测] be::SwitchToFiber 汇编引擎同步切换 200,000 次耗时:", elapsed, "ms");

		UI_协程延迟(20);
		打印输出("========== 继续等待所有慢协程完毕后方可退出消息循环 ==========");

		cowait.等待(5); // 等待那5个慢协程退出信号
		PostQuitMessage(0);
	});

	UI_协程消息循环();
}
