/**@ModuleTitle: 协程WinHttp
*  @version:     1.0
*  @platform:    win32(x86|x64)
*  @compiler:    msvc141
*  @author:      
*  @datetime:    2026-11-19
*  @description: 基于Fiberbe单线程UI协程与WinHTTP异步模式(WINHTTP_FLAG_ASYNC)的非阻塞HTTP客户端模块
*/
#include <BEWin32UI/BEWin32UI.h>
#include <Fiberbe/Fiberbe.h>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")

namespace {
/*根据 Microsoft Learn 的 WinHttpCloseHandle、WinHttpSetStatusCallback 与 WINHTTP_STATUS_CALLBACK 文档：
销毁与回调是来自不同工作线程异步的：在 WINHTTP_FLAG_ASYNC 模式下，
WinHttpCloseHandle 返回后，WinHTTP 后台仍可能异步继续销毁句柄或处理已在途中的回调（甚至调用 WinHttpSetStatusCallback()
也不会和后台工作线程上正在运行的回调完全同步，直接释放上下文会触发竞态 / 野指针访问）。
必须等到 WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING：微软明确要求如果给句柄关联了自定义 Context（WINHTTP_OPTION_CONTEXT_VALUE），
应当一直保持该上下文存活，直到回调函数收到 WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING
（需要注册 WINHTTP_CALLBACK_FLAG_HANDLES 才会触发，且保证是该句柄收到的最后一条回调）。
*/
struct WinHttpAsyncCtx
{
	volatile LONG refCount = 1;
	volatile LONG waitState = 0; // 0:等待中, 1:协程已让出, 2:异步已完成
	HINTERNET     hRequest = nullptr;
	协程句柄      waitFiber = nullptr;
	HANDLE        hEvent = nullptr;
	bool          opOk = false;
	DWORD         opError = 0;
	DWORD         opBytes = 0;

	void AddRef() {
		InterlockedIncrement(&refCount);
	}

	void Release() {
		if (InterlockedDecrement(&refCount) == 0) {
			if (hEvent) {
				CloseHandle(hEvent);
				hEvent = nullptr;
			}
			delete this;
		}
	}

	bool PrepareOp() {
		opOk = false;
		opError = 0;
		opBytes = 0;
		waitFiber = UI_取当前协程句柄();
		bool isMain = (waitFiber == nullptr || waitFiber == UI_取主协程句柄());
		if (isMain) {
			if (!hEvent) {
				hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
			} else {
				ResetEvent(hEvent);
			}
		}
		InterlockedExchange(&waitState, 0);
		return true;
	}

	void SignalDone() {
		LONG prev = InterlockedExchange(&waitState, 2);
		if (hEvent) {
			SetEvent(hEvent);
		}
		if (prev == 1 && waitFiber && waitFiber != UI_取主协程句柄()) {
			UI_协程切换(waitFiber, true);
		}
	}

	bool WaitOp() {
		bool isMain = (waitFiber == nullptr || waitFiber == UI_取主协程句柄());
		if (isMain) {
			while (waitState != 2) {
				if (hEvent) {
					DWORD wr = MsgWaitForMultipleObjects(1, &hEvent, FALSE, INFINITE, QS_ALLINPUT);
					if (wr == WAIT_OBJECT_0) break;
					处理事件();
				} else {
					Sleep(1);
				}
			}
		} else {
			while (true) {
				LONG s = InterlockedCompareExchange(&waitState, 1, 0);
				if (s == 2) break;
				UI_协程切换();
			}
		}
		return opOk;
	}
};

void CALLBACK _WinHttpStatusCallback(
	HINTERNET hInternet,
	DWORD_PTR dwContext,
	DWORD dwInternetStatus,
	LPVOID lpvStatusInformation,
	DWORD dwStatusInformationLength)
{
	auto* ctx = (WinHttpAsyncCtx*)dwContext;
	if (!ctx) return;

	switch (dwInternetStatus) {
	case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:
	case WINHTTP_CALLBACK_STATUS_WRITE_COMPLETE:
	case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:
		ctx->opOk = true;
		ctx->opError = 0;
		ctx->SignalDone();
		break;

	case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
		ctx->opOk = true;
		ctx->opError = 0;
		ctx->opBytes = dwStatusInformationLength;
		ctx->SignalDone();
		break;

	case WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE:
		ctx->opOk = true;
		ctx->opError = 0;
		ctx->opBytes = (lpvStatusInformation && dwStatusInformationLength >= sizeof(DWORD))
			? *(DWORD*)lpvStatusInformation : 0;
		ctx->SignalDone();
		break;

	case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR: {
		auto* pRes = (WINHTTP_ASYNC_RESULT*)lpvStatusInformation;
		ctx->opOk = false;
		ctx->opError = pRes ? pRes->dwError : ERROR_WINHTTP_OPERATION_CANCELLED;
		ctx->opBytes = 0;
		ctx->SignalDone();
		break;
	}

	case WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING:
		if (lpvStatusInformation && *(HINTERNET*)lpvStatusInformation == ctx->hRequest) {
			ctx->Release();
		}
		break;

	default:
		break;
	}
}

} // namespace

namespace 协程 {

/**协程异步 WinHTTP 客户端类（基于 WINHTTP_FLAG_ASYNC 内部线程池与 Fiberbe 单线程协程调度）
 */
class EXP WinHttp
{
public:
	HINTERNET hSession = nullptr;
	HINTERNET hConnect = nullptr;
	HINTERNET hRequest = nullptr;
	bool 忽略证书错误 = true;

	WinHttp() = default;
	WinHttp(const WinHttp&) = delete;
	WinHttp& operator=(const WinHttp&) = delete;

	WinHttp(WinHttp&& other) noexcept
		: hSession(other.hSession)
		, hConnect(other.hConnect)
		, hRequest(other.hRequest)
		, 忽略证书错误(other.忽略证书错误)
		, m_附加协议头(be::move(other.m_附加协议头))
		, m_返回协议头(be::move(other.m_返回协议头))
		, m_lastError(other.m_lastError)
		, m_ctx(other.m_ctx)
	{
		other.hSession = nullptr;
		other.hConnect = nullptr;
		other.hRequest = nullptr;
		other.m_lastError = 0;
		other.m_ctx = nullptr;
	}

	WinHttp& operator=(WinHttp&& other) noexcept {
		if (this != &other) {
			关闭();
			hSession = other.hSession;
			hConnect = other.hConnect;
			hRequest = other.hRequest;
			忽略证书错误 = other.忽略证书错误;
			m_附加协议头 = be::move(other.m_附加协议头);
			m_返回协议头 = be::move(other.m_返回协议头);
			m_lastError = other.m_lastError;
			m_ctx = other.m_ctx;
			other.hSession = nullptr;
			other.hConnect = nullptr;
			other.hRequest = nullptr;
			other.m_lastError = 0;
			other.m_ctx = nullptr;
		}
		return *this;
	}

	~WinHttp() {
		关闭();
	}

	/**关闭并释放所有 WinHTTP 句柄与异步上下文
	 */
	void 关闭() {
		auto* ctx = (WinHttpAsyncCtx*)m_ctx;
		m_ctx = nullptr;

		if (hRequest) {
			WinHttpCloseHandle(hRequest);
			hRequest = nullptr;
		}
		if (hConnect) {
			WinHttpCloseHandle(hConnect);
			hConnect = nullptr;
		}
		if (hSession) {
			WinHttpCloseHandle(hSession);
			hSession = nullptr;
		}
		if (ctx) {
			ctx->Release();
		}
		m_附加协议头 = "";
		m_返回协议头 = "";
	}

	/**打开 HTTP/HTTPS 请求（自动解析 URL 并以 WINHTTP_FLAG_ASYNC 异步模式初始化）
	 * @param 网址 完整网址，必须包含 http:// 或 https://
	 * @param 请求方式="GET" HTTP 请求动词，如 "GET"、"POST"、"HEAD" 等
	 * @param UserAgent="" 为空时使用默认浏览器 User-Agent
	 * @return 成功返回 true，失败返回 false
	 */
	bool 打开(c_StrA 网址, c_StrA 请求方式 = "GET", c_StrA UserAgent = "") {
		关闭();
		m_lastError = 0;

		if (!网址) return false;
		StrW urlW = U8toW(网址);

		URL_COMPONENTSW urlComp = {};
		urlComp.dwStructSize = sizeof(urlComp);
		urlComp.dwSchemeLength = (DWORD)-1;
		urlComp.dwHostNameLength = (DWORD)-1;
		urlComp.dwUrlPathLength = (DWORD)-1;
		urlComp.dwExtraInfoLength = (DWORD)-1;

		if (!WinHttpCrackUrl((const charW*)urlW, (DWORD)urlW.len(), 0, &urlComp)) {
			m_lastError = GetLastError();
			return false;
		}

		StrW hostW(urlComp.lpszHostName, urlComp.dwHostNameLength);
		StrW pathW;
		if (urlComp.dwUrlPathLength > 0) {
			pathW += StrW(urlComp.lpszUrlPath, urlComp.dwUrlPathLength);
		}
		if (urlComp.dwExtraInfoLength > 0) {
			pathW += StrW(urlComp.lpszExtraInfo, urlComp.dwExtraInfoLength);
		}
		if (!pathW) {
			pathW = _W("/");
		}

		StrW uaW = UserAgent
			? U8toW(UserAgent)
			: StrW(_W("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36"));

		StrW verbW = 请求方式 ? U8toW(请求方式) : StrW(_W("GET"));

		hSession = WinHttpOpen(uaW, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
			WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC);
		if (!hSession) {
			m_lastError = GetLastError();
			关闭();
			return false;
		}

		hConnect = WinHttpConnect(hSession, hostW, urlComp.nPort, 0);
		if (!hConnect) {
			m_lastError = GetLastError();
			关闭();
			return false;
		}

		DWORD reqFlags = (urlComp.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
		hRequest = WinHttpOpenRequest(hConnect, verbW, pathW, NULL,
			WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, reqFlags);
		if (!hRequest) {
			m_lastError = GetLastError();
			关闭();
			return false;
		}

		if (忽略证书错误 && reqFlags == WINHTTP_FLAG_SECURE) {
			DWORD secFlags = SECURITY_FLAG_IGNORE_UNKNOWN_CA
				| SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE
				| SECURITY_FLAG_IGNORE_CERT_CN_INVALID
				| SECURITY_FLAG_IGNORE_CERT_DATE_INVALID;
			WinHttpSetOption(hRequest, WINHTTP_OPTION_SECURITY_FLAGS, &secFlags, sizeof(secFlags));
		}

		auto* ctx = new WinHttpAsyncCtx();
		ctx->hRequest = hRequest;
		m_ctx = ctx;

		DWORD_PTR ctxVal = (DWORD_PTR)ctx;
		bool hasCtx = WinHttpSetOption(hRequest, WINHTTP_OPTION_CONTEXT_VALUE, &ctxVal, sizeof(ctxVal)) != FALSE;
		auto prevCb = WinHttpSetStatusCallback(hRequest, _WinHttpStatusCallback,
			WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS | WINHTTP_CALLBACK_FLAG_HANDLES, 0);
		if (!hasCtx || prevCb == WINHTTP_INVALID_STATUS_CALLBACK) {
			m_lastError = GetLastError();
			关闭();
			return false;
		}
		ctx->AddRef(); // 由 WinHTTP 请求句柄持有，直至 HANDLE_CLOSING 回调释放

		添加协议头("Accept", "*/*");
		return true;
	}

	/**清空当前附加请求协议头
	 */
	void 清空协议头() {
		m_附加协议头 = "";
	}

	/**添加单条请求协议头（键值对形式）
	 * @param 协议头 协议头名称，如 "Content-Type"
	 * @param 协议值 协议头值，如 "application/json"
	 */
	void 添加协议头(c_StrA 协议头, c_StrA 协议值) {
		if (!协议头) return;
		if (m_附加协议头) m_附加协议头 += "\r\n";
		m_附加协议头 += 协议头 + ": " + 协议值;
	}

	/**添加一条或多条完整请求协议头（以 \r\n 或 \n 分隔的 "Key: Value" 文本）
	 * @param 完整协议键值对 完整协议头文本
	 */
	void 添加协议头(c_StrA 完整协议键值对) {
		if (!完整协议键值对) return;
		if (m_附加协议头) m_附加协议头 += "\r\n";
		m_附加协议头 += 完整协议键值对;
	}

	/**设置 WinHTTP 超时时间（毫秒）
	 * @param 连接超时=5000 连接超时
	 * @param 发送超时=5000 发送超时
	 * @param 接收超时=5000 接收超时
	 * @param 解析超时=3000 DNS 解析超时
	 * @return 成功返回 true，失败返回 false
	 */
	bool 设置超时(int 连接超时 = 5000, int 发送超时 = 5000, int 接收超时 = 5000, int 解析超时 = 3000) {
		if (!hSession) return false;
		BOOL r = WinHttpSetTimeouts(hSession, 解析超时, 连接超时, 发送超时, 接收超时);
		if (hRequest) {
			WinHttpSetTimeouts(hRequest, 解析超时, 连接超时, 发送超时, 接收超时);
		}
		return r != FALSE;
	}

	/**设置 WinHTTP 属性选项
	 * @param 句柄类型 0=会话句柄(hSession)，1=连接句柄(hConnect)，2=请求句柄(hRequest)
	 * @param 选项 WINHTTP_OPTION_* 标志
	 * @param 值缓冲 属性值指针
	 * @param 缓冲长度=4 属性值字节长度
	 * @return 成功返回 true，失败返回 false
	 */
	bool 设置属性选项(int 句柄类型, DWORD 选项, const void* 值缓冲, DWORD 缓冲长度 = 4) {
		HINTERNET target = hSession;
		if (句柄类型 == 1) target = hConnect;
		else if (句柄类型 == 2) target = hRequest;
		if (!target) return false;
		return WinHttpSetOption(target, 选项, (LPVOID)值缓冲, 缓冲长度) != FALSE;
	}

	/**协程异步发送请求并等待响应头到达
	 * @param 提交数据=Bytes() 可选请求体数据（POST/PUT 等）
	 * @return 成功返回 true，失败返回 false
	 */
	bool 发送(c_Bytes 提交数据 = Bytes()) {
		if (!hRequest || !m_ctx) return false;
		auto* ctx = (WinHttpAsyncCtx*)m_ctx;
		m_返回协议头 = "";
		m_lastError = 0;

		StrW headersW;
		LPCWSTR pHeaders = WINHTTP_NO_ADDITIONAL_HEADERS;
		DWORD headersLen = 0;
		if (m_附加协议头) {
			headersW = U8toW(m_附加协议头);
			pHeaders = (LPCWSTR)headersW;
			headersLen = (DWORD)headersW.len();
		}

		LPVOID pBody = 提交数据 ? (LPVOID)提交数据.buf : WINHTTP_NO_REQUEST_DATA;
		DWORD bodyLen = (DWORD)提交数据.size;

		ctx->PrepareOp();
		if (!WinHttpSendRequest(hRequest, pHeaders, headersLen, pBody, bodyLen, bodyLen, (DWORD_PTR)ctx)) {
			m_lastError = GetLastError();
			return false;
		}
		if (!ctx->WaitOp()) {
			m_lastError = ctx->opError;
			return false;
		}

		ctx->PrepareOp();
		if (!WinHttpReceiveResponse(hRequest, NULL)) {
			m_lastError = GetLastError();
			return false;
		}
		if (!ctx->WaitOp()) {
			m_lastError = ctx->opError;
			return false;
		}
		return true;
	}

	/**协程异步读取单个响应数据分块（适合流式大文件下载）
	 * @param out [OUT] 接收本次读取数据的字节集，到达文件尾时 out.size 为 0
	 * @param 期望大小=65536 本次最大读取字节数
	 * @return 成功返回 true（out.size == 0 表示已读完），网络出错返回 false
	 */
	bool 取返回分块(Bytes& out, DWORD 期望大小 = 65536) {
		if (!hRequest || !m_ctx || 期望大小 == 0) {
			out.size = 0;
			return false;
		}
		auto* ctx = (WinHttpAsyncCtx*)m_ctx;
		out.reset(期望大小);

		ctx->PrepareOp();
		if (!WinHttpReadData(hRequest, out.buf, 期望大小, NULL)) {
			m_lastError = GetLastError();
			out.size = 0;
			return false;
		}
		if (!ctx->WaitOp()) {
			m_lastError = ctx->opError;
			out.size = 0;
			return false;
		}
		out.size = ctx->opBytes;
		return true;
	}

	/**协程异步读取完整响应体字节集
	 * @return 完整响应数据，失败或无数据返回空字节集
	 */
	Bytes 取返回字节集() {
		if (!hRequest || !m_ctx) return Bytes();
		auto* ctx = (WinHttpAsyncCtx*)m_ctx;

		Bytes out;
		int64 contentLen = 取内容长度();
		if (contentLen > 0 && contentLen <= 64 * 1024 * 1024) {
			out._capacity((size_t)contentLen + 2);
		}

		constexpr DWORD CHUNK_SIZE = 65536;
		while (true) {
			size_t oldSize = out.size;
			out.append(CHUNK_SIZE);

			ctx->PrepareOp();
			if (!WinHttpReadData(hRequest, out.buf + oldSize, CHUNK_SIZE, NULL)) {
				m_lastError = GetLastError();
				out.size = oldSize;
				return Bytes();
			}
			if (!ctx->WaitOp()) {
				m_lastError = ctx->opError;
				out.size = oldSize;
				return Bytes();
			}

			out.size = oldSize + ctx->opBytes;
			if (ctx->opBytes == 0) {
				break;
			}
		}
		return out;
	}

	/**协程异步读取完整响应体文本（按 UTF-8 零拷贝封装为 StrA）
	 * @return 响应文本
	 */
	StrA 取返回文本() {
		return BSA<true>(取返回字节集());
	}

	/**获取响应协议头
	 * @param 指定协议头="" 为空则返回全部原始响应头；指定名称则返回对应头的值（不区分大小写）
	 * @return 协议头文本，未找到返回空文本
	 */
	StrA 取返回协议头(c_StrA 指定协议头 = "") {
		if (!hRequest) return "";

		if (!m_返回协议头) {
			DWORD dwSize = 0;
			WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_RAW_HEADERS_CRLF,
				WINHTTP_HEADER_NAME_BY_INDEX, NULL, &dwSize, WINHTTP_NO_HEADER_INDEX);
			if (GetLastError() == ERROR_INSUFFICIENT_BUFFER && dwSize > 0) {
				StrW bufW;
				bufW.reset(dwSize / sizeof(charW));
				if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_RAW_HEADERS_CRLF,
					WINHTTP_HEADER_NAME_BY_INDEX, (LPVOID)(charW*)bufW, &dwSize, WINHTTP_NO_HEADER_INDEX)) {
					bufW.bytes.size = dwSize;
					while (bufW.bytes.size >= 2 && *(charW*)(bufW.bytes.buf + bufW.bytes.size - 2) == 0) {
						bufW.bytes.size -= 2;
					}
					m_返回协议头 = WtoU8(bufW);
				}
			}
		}

		if (!指定协议头) return m_返回协议头;

		StrA keyLower = 到小写(指定协议头);
		for (BR lineRef : SplitV<StrA>(m_返回协议头, "\r\n")) {
			if (!lineRef.size) continue;
			StrA line = _BSA(lineRef.p, lineRef.size);
			ssize_t pos = 寻找文本(line, ":");
			if (pos > 0) {
				StrA name = 到小写(删首尾空(取文本左边(line, (size_t)pos)));
				if (name == keyLower) {
					return 删首尾空(取文本右边(line, line.len() - (size_t)pos - 1));
				}
			}
		}
		return "";
	}

	/**获取 HTTP 响应状态码
	 * @return 状态码（如 200、404），失败返回 0
	 */
	int 取状态码() {
		if (!hRequest) return 0;
		DWORD statusCode = 0;
		DWORD dwSize = sizeof(statusCode);
		if (!WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
			WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &dwSize, WINHTTP_NO_HEADER_INDEX)) {
			return 0;
		}
		return (int)statusCode;
	}

	/**获取响应 Content-Length（未知或 chunked 传输返回 -1）
	 * @return 内容字节长度，未提供返回 -1
	 */
	int64 取内容长度() {
		StrA lenStr = 取返回协议头("Content-Length");
		if (!lenStr) return -1;
		return 到长整(lenStr);
	}

	/**获取最近一次 WinHTTP 错误码
	 * @return Win32/WinHTTP 错误码
	 */
	DWORD 取最后错误() const {
		return m_lastError;
	}

private:
	StrA  m_附加协议头;
	StrA  m_返回协议头;
	DWORD m_lastError = 0;
	void* m_ctx = nullptr;
};

/**协程异步发起 HTTP/HTTPS GET 请求
 * @param 网址 完整 URL
 * @param 附加协议头="" 可选附加请求头（多条用 \r\n 分隔）
 * @param 返回状态码=空 可选接收 HTTP 状态码
 * @param UserAgent="" 可选 User-Agent
 * @return 响应体字节集，失败返回空字节集
 */
Bytes HttpGet(c_StrA 网址, c_StrA 附加协议头 = "", 可空<int&> 返回状态码 = 空, c_StrA UserAgent = "")
{
	WinHttp http;
	if (!http.打开(网址, "GET", UserAgent)) {
		if (返回状态码 != 空) 返回状态码 = 0;
		return Bytes();
	}
	if (附加协议头) http.添加协议头(附加协议头);
	if (!http.发送()) {
		if (返回状态码 != 空) 返回状态码 = 0;
		return Bytes();
	}
	if (返回状态码 != 空) 返回状态码 = http.取状态码();
	return http.取返回字节集();
}

/**协程异步发起 HTTP/HTTPS POST 请求
 * @param 网址 完整 URL
 * @param 提交数据 POST 请求体数据
 * @param 附加协议头="" 可选附加请求头（如 "Content-Type: application/json"）
 * @param 返回状态码=空 可选接收 HTTP 状态码
 * @param UserAgent="" 可选 User-Agent
 * @return 响应体字节集，失败返回空字节集
 */
Bytes HttpPost(c_StrA 网址, c_Bytes 提交数据, c_StrA 附加协议头 = "", 可空<int&> 返回状态码 = 空, c_StrA UserAgent = "")
{
	WinHttp http;
	if (!http.打开(网址, "POST", UserAgent)) {
		if (返回状态码 != 空) 返回状态码 = 0;
		return Bytes();
	}
	if (附加协议头) http.添加协议头(附加协议头);
	if (!http.发送(提交数据)) {
		if (返回状态码 != 空) 返回状态码 = 0;
		return Bytes();
	}
	if (返回状态码 != 空) 返回状态码 = http.取状态码();
	return http.取返回字节集();
}

} // namespace 协程
