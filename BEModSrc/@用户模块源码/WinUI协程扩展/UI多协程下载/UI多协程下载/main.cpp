#include "stdafx.h"
#include "UI多协程下载.h" //由MakeBEC.exe自动生成
//此main.cpp仅用作模块测试不参与头文件的解析生成
//若想排除特定cpp文件的解析可在工程属性页-生成事件
//改写MakeBEC.exe参数-excludesrc=多文件[需加空格]
#include <BEWin32UI/runtime.h>

static bool _断言(bool cond, const char* msg)
{
	if (!cond) {
		打印输出("[FAIL]", msg);
		return false;
	}
	return true;
}

static Bytes _期望载荷(size_t len, int mul, int add)
{
	Bytes b(len);
	for (size_t i = 0; i < len; ++i) {
		b.buf[i] = (byte)((i * mul + add) & 0xFF);
	}
	return b;
}

void main()
{
	打印输出("========== 开始测试 UI多协程下载 模块 ==========");

	const int PAYLOAD_LEN = 1536 * 1024;
	const int SMALL_LEN = 128 * 1024;
	Bytes expectedBig = _期望载荷(PAYLOAD_LEN, 31, 7);
	Bytes expectedSmall = _期望载荷(SMALL_LEN, 17, 3);

	const char* file1 = "dl_test_1.bin";
	const char* file2 = "dl_test_2_resume.bin";
	const char* file3 = "dl_test_3_norange.bin";
	const char* file4 = "dl_test_4_cancel.bin";
	删除文件(file1);
	删除文件(file2);
	删除文件(StrA(file2) + ".part");
	删除文件(file3);
	删除文件(file4);
	删除文件(StrA(file4) + ".part");

	bool allPassed = true;

	// 1. 同步模式测试：直接在主协程调用（阻塞等待，无嵌套消息循环）
	{
		UI多协程下载 d1;
		d1.置_下载参数(128 * 1024, 200, 3); // 128KB 分片，配合服务端对首片故意延迟250ms测试乱序下载+有序落盘
		bool initOk = d1.初始化("http://127.0.0.1:18082/range",
			[](int 进度, int64 总大小, int64 已下载, int64 下载速度, int 下载状态) {
			打印输出("[测试1 进度]", 进度, "%", "已下载=", 已下载, "/", 总大小, "速度=", 下载速度, "B/s 状态=", 下载状态);
		});
		allPassed &= _断言(initOk, "测试1 同步初始化");
		allPassed &= _断言(d1.取_文件大小() == PAYLOAD_LEN, "测试1 文件大小 == 1.5MB");
		allPassed &= _断言(d1.是否支持分段(), "测试1 支持 Range");
		allPassed &= _断言(d1.取_文件名称() == "测试下载.bin", "测试1 解析 UTF-8 Content-Disposition 文件名");

		int ret = d1.开始下载("", "", 4, file1);
		allPassed &= _断言(ret == 1 && d1.取_下载状态() == 1, "测试1 同步开始下载返回 1");

		Bytes got1 = 读入文件(file1);
		allPassed &= _断言(got1 == expectedBig, "测试1 乱序分片抢占+有序落盘字节一致校验");
		打印输出("[测试1] 主协程直接同步调用通过! size =", got1.size);
	}

	// 2. 协程内并发测试：断点续传 + Range不支持自动降级 + 异步初始化/异步下载 + 中途停止
	UI协程等待器<> wg;

	// 2A. 断点续传测试（预先写入前 256KB 到 .part 临时文件）
	UI_协程创建([&]() {
		Bytes prefix(256 * 1024);
		memcpy(prefix.buf, expectedBig.buf, 256 * 1024);
		allPassed &= _断言(协程::写到文件(StrA(file2) + ".part", prefix), "测试2 预写断点文件");

		UI多协程下载 d2;
		d2.置_下载参数(128 * 1024, 300, 3);
		bool initOk = d2.初始化("http://127.0.0.1:18082/range");
		allPassed &= _断言(initOk, "测试2 协程内初始化");
		int ret = d2.开始下载("", "", 4, file2);
		allPassed &= _断言(ret == 1, "测试2 断点续传完成");
		allPassed &= _断言(!文件是否存在(StrA(file2) + ".part"), "测试2 完成后 .part 应已转正移除");

		Bytes got2 = 协程::读入文件(file2);
		allPassed &= _断言(got2 == expectedBig, "测试2 断点续传字节一致校验");
		打印输出("[测试2] 断点续传通过! size =", got2.size);
		wg.加量();
	});

	// 2B. 不支持 Range（200 chunked）自动降级为单协程流式写入 + 全异步回调模式
	UI多协程下载 d3;
	UI_协程创建([&]() {
		d3.初始化("http://127.0.0.1:18082/norange", {}, "", "", true, [&](bool ok) {
			allPassed &= _断言(ok && !d3.是否支持分段(), "测试3 异步初始化识别非Range服务端");
			int startRet = d3.开始下载("", "", 4, file3, [&](int st) {
				allPassed &= _断言(st == 1, "测试3 降级单协程异步完成");
				Bytes got3 = 读入文件(file3);
				allPassed &= _断言(got3 == expectedSmall, "测试3 chunked流式字节一致校验");
				打印输出("[测试3] 非Range自动降级+异步回调通过! size =", got3.size);
				wg.加量();
			});
			allPassed &= _断言(startRet == 1, "测试3 异步启动返回 1");
		});
	});

	// 2C. 中途停止下载测试
	UI_协程创建([&]() {
		UI多协程下载 d4;
		bool ok = d4.初始化("http://127.0.0.1:18082/slow", {}, "", "", true);
		allPassed &= _断言(ok, "测试4 初始化慢速地址");
		int startRet = d4.开始下载("", "", 2, file4);
		allPassed &= _断言(startRet == 1, "测试4 异步启动慢速下载");
		UI_协程延迟(150);
		d4.停止下载(-1024);
		allPassed &= _断言(d4.取_下载状态() == -1024, "测试4 停止下载状态 == -1024");
		打印输出("[测试4] 中途停止下载安全退出通过!");
		wg.加量();
	});

	UI_协程创建([&]() {
		wg.等待(3);
		删除文件(file1);
		删除文件(file2);
		删除文件(file3);
		删除文件(file4);
		打印输出("========== 全部测试结束, allPassed =", allPassed ? "TRUE" : "FALSE", "==========");
		PostQuitMessage(allPassed ? 0 : 1);
	});

	UI_协程消息循环();
}
