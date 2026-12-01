#pragma once
#include <BEMod.h>

struct _窗口02_JS异步协程 : 窗口
{
	void 事件_创建完毕();

	static void _完成WinHttp回调(SciterObj& req, int statusCode, c_StrA body, DWORD err, c_StrA failStage);

#pragma region 组件成员
	struct _st :SciterUI {
	} st;
#pragma endregion
	void 载入(窗口* 父窗 = 0, bool 模态 = 0);
	void 完毕(bool 模态 = 0);
}; extern _窗口02_JS异步协程 窗口02_JS异步协程;
