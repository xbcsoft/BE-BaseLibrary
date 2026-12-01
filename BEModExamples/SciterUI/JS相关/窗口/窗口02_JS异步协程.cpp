#include <BEMod.h>

struct _窗口02_JS异步协程 : 窗口
{
	void 事件_创建完毕()
	{
		标题_(L"SciterUI - JS 异步协程并发演示");
		// 在测试时先启动 python out/server.py（每个请求协程延迟1秒）

		// 默认情况下 fetch 使用的是 WinINet，只能最大并发 4 个 HTTP 请求；
		// 改为 Sciter 内置 HTTP 客户端可突破 4 并发，但无连接池（每个 fetch 都是一个新 TCP 连接）。
		g_sapi->SciterSetOption(NULL, SCITER_USE_INTERNAL_HTTP_CLIENT, TRUE);

		// 注意：Sciter.JS 内置 QuickJS 对 Promise 微任务队列按帧心跳推进（~16ms/个）存在性能瓶颈 且无官方优化配置，
		// 此外Fetch本身也是套用Promise一样存在性能瓶颈（而async-await也仅是其语法糖）


		// 故高并发场景下应避免套用 JS Promise/async-await，建议由 JS 提交任务给 C++，直接走异步回调验收结果。
		SciterDom dom = st.取文档模型();
		dom.注入JS函数("nativeHttpGet", [this](SciterObj& req) -> SciterObj {
			StrA url = req.取属性("url");
			StrA headers = req.取属性("headers");

			if (!url) {
				req.方法("onError", "url 不能为空");
				return false;
			}

			// Fiberbe 单线程 UI 协程模式（按同步顺序写法自动让出协程，不阻塞 UI 消息循环）
			UI_协程创建([req, url, headers]() mutable {
				协程::WinHttp http;
				if (!http.打开(url, "GET")) {
					_完成WinHttp回调(req, 0, "", http.取最后错误(), "WinHttp.打开失败");
					return;
				}
				if (headers) http.添加协议头(headers);
				if (!http.发送()) {
					_完成WinHttp回调(req, 0, "", http.取最后错误(), "WinHttp.发送失败");
					return;
				}
				int statusCode = http.取状态码();
				StrA body = http.取返回文本();
				_完成WinHttp回调(req, statusCode, body, http.取最后错误(), "WinHttp读取失败");
			});
			return true;
		});
	}

	static void _完成WinHttp回调(SciterObj& req, int statusCode, c_StrA body, DWORD err, c_StrA failStage)
	{
		if (err != 0 || statusCode <= 0) {
			StrA errMsg = failStage;
			if (err != 0) errMsg += ", WinHTTP错误码=" + 到文本(err);
			req.方法("onError", errMsg);
			return;
		}
		SciterObj res(T_MAP);
		res.置属性("status", statusCode);
		res.置属性("body", body);
		req.方法("onSuccess", res);
	}

#pragma region 组件成员
	struct _st :SciterUI {
	} st;
#pragma endregion
	void 载入(窗口* 父窗 = 0, bool 模态 = 0);
	void 完毕(bool 模态 = 0);
} 窗口02_JS异步协程;