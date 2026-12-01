#include "stdafx.h"
#include "协程WinHttp.h" //由MakeBEC.exe自动生成
//此main.cpp仅用作模块测试不参与头文件的解析生成
//若想排除特定cpp文件的解析可在工程属性页-生成事件
//改写MakeBEC.exe参数-excludesrc=多文件[需加空格]
#include <BEWin32UI/runtime.h>


static Bytes _发单请求(int id)
{
	StrA url = 格式化文本("http://127.0.0.1:8000/api/test?id=%d", id);
	int code = 0;
	Bytes res = 协程::HttpGet(url, "", code);
	return code == 200 ? res : Bytes();
}

static void _跑并发压测(const char* title, int count)
{
	UI协程等待器<> wg;
	int okCount = 0;
	DWORD sumCost = 0;
	DWORD maxCost = 0;
	DWORD tAll = timeGetTime();

	for (int i = 1; i <= count; ++i) {
		UI_协程创建([&, i]() {
			DWORD t0 = timeGetTime();
			Bytes res = _发单请求(i);
			DWORD cost = timeGetTime() - t0;
			if (res) {
				++okCount;
				sumCost += cost;
				if (cost > maxCost) maxCost = cost;
			}
			wg.加量();
		});
	}

	wg.等待(count);
	DWORD totalMs = timeGetTime() - tAll;
	打印输出(title, "| 成功:", okCount, "/", count,
		"| 总耗时:", totalMs, "ms",
		"| 单请求均耗时:", (okCount ? sumCost / okCount : 0), "ms",
		"| 最长:", maxCost, "ms");
}

void main()
{
	打印输出("========== 复刻 Sciter 异步并发测试 (对接 server.py :8000, 每请求休眠1秒) ==========");

	UI_协程创建([]() {
		// 1. 串行对比测试 (10个)
		DWORD tSerial = timeGetTime();
		int serialOk = 0;
		for (int i = 1; i <= 10; ++i) {
			//if (_发单请求(i)) ++serialOk; //慢速，根据需要自己打开
		}
		打印输出("[1. 串行 10 个] | 成功:", serialOk, "/ 10 | 总耗时:", timeGetTime() - tSerial, "ms");

		// 2. 协程并发测试 (10个)
		_跑并发压测("[2. 并发 10 个]", 10);

		// 3. 协程并发测试 (100个)
		_跑并发压测("[3. 并发100个]", 100);

		打印输出("========== 全部压测完成 ==========");
		PostQuitMessage(0);
	});

	UI_协程消息循环();
}
