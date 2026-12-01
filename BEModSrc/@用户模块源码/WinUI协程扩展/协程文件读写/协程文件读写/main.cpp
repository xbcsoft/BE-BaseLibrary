#include "stdafx.h"
#include "协程文件读写.h" //由MakeBEC.exe自动生成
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

void main()
{
	打印输出("========== 开始测试 协程::文件读写 模块 ==========");

	const char* path1 = "test_co_file_1.bin";
	const char* path2 = "测试协程中文文件.txt";

	// 1. 测试主协程兜底路径（SleepEx alertable wait）
	Bytes initData = 到字节集("0123456789ABCDEF");
	bool ok = 协程::写到文件(path1, initData);
	_断言(ok, "主协程 协程::写到文件");
	Bytes readBack = 协程::读入文件(path1);
	_断言(readBack == initData, "主协程 协程::读入文件");
	打印输出("[主协程测试] 读写一致, len =", readBack.size);

	// 2. 启动多个UI协程并发测试文件读写
	UI协程等待器<> wg;
	bool allPassed = true;

	UI_协程创建([&]() {
		协程::文件读写 f(false);
		allPassed &= _断言(f.打开文件(path2, 3, 3), "协程::文件读写.打开文件");
		if (f.hFile) {
			allPassed &= _断言(f.写出字节集(到字节集("HelloCoroFileWorld!")), "写出字节集");
			f.当前位置截断文件();
			allPassed &= _断言(f.移动读写位置(0, 0), "移动读写位置(0, 0)");

			Bytes part1 = f.读入字节集(5);
			Bytes part2 = f.读入字节集(4);
			allPassed &= _断言(part1 == 到字节集("Hello"), "分段读入 part1");
			allPassed &= _断言(part2 == 到字节集("Coro"), "分段读入 part2");
			allPassed &= _断言(f.获取当前位置() == 9, "获取当前位置 == 9");

			// 测试不偏移读
			Bytes peek = f.读入字节集(4, true);
			allPassed &= _断言(peek == 到字节集("File"), "是否不偏移读入");
			allPassed &= _断言(f.获取当前位置() == 9, "不偏移后位置仍为 9");

			// 测试扩容与写入
			int64 oldSize = f.取文件大小();
			allPassed &= _断言(f.文件扩容(4), "文件扩容");
			allPassed &= _断言(f.取文件大小() == oldSize + 4, "扩容后文件大小");
			allPassed &= _断言(f.移动读写位置(2, -4), "移动到扩容区域起点");
			allPassed &= _断言(f.写出字节集(到字节集("1234")), "写入扩容区域");

			// 测试删除字节集
			f.移动读写位置(0, 5);
			allPassed &= _断言(f.删除字节集(4), "删除字节集('Coro')");
			f.移动读写位置(0, 0);
			Bytes afterDel = f.读入字节集();
			allPassed &= _断言(afterDel == 到字节集("HelloFileWorld!1234"), "删除后完整内容校验");

			allPassed &= _断言(f.关闭文件(), "关闭文件");
		}
		打印输出("[协程1] 协程::文件读写全接口测试完成");
		wg.加量();
	});

	UI_协程创建([&]() {
		// 1MB 大块异步读写测试
		Bytes bigData(1024 * 1024);
		for (size_t i = 0; i < bigData.size; ++i) {
			bigData.buf[i] = (byte)(i & 0xFF);
		}
		{
			协程::文件读写 f(false);
			allPassed &= _断言(f.打开文件(path1, 3, 3), "1MB 打开文件");
			allPassed &= _断言(f.写出字节集(bigData), "1MB 写出字节集");
			f.当前位置截断文件();
			allPassed &= _断言(f.取文件大小() == 1024 * 1024, "1MB 文件大小校验");
			f.移动读写位置(0, 0);
			Bytes got = f.读入字节集();
			allPassed &= _断言(got == bigData, "1MB 读入字节集一致性校验");
		}
		打印输出("[协程2] 1MB异步读写测试完成");
		wg.加量();
	});

	UI_协程创建([&]() {
		// 定时器并发协程，验证文件I/O期间调度器正常运转
		for (int i = 1; i <= 3; ++i) {
			UI_协程延迟(10);
			打印输出("[协程3] 延迟唤醒", i);
		}
		wg.加量();
	});

	UI_协程创建([&]() {
		wg.等待(3);
		DeleteFileA(path1);
		DeleteFileW(StrX(path2));
		打印输出("========== 全部测试结束, allPassed =", allPassed ? "TRUE" : "FALSE", "==========");
		PostQuitMessage(allPassed ? 0 : 1);
	});

	UI_协程消息循环();
}
