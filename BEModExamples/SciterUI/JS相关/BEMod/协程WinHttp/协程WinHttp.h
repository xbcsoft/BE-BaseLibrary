#pragma once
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
namespace 协程 {
/**协程异步 WinHTTP 客户端类（基于 WINHTTP_FLAG_ASYNC 内部线程池与 Fiberbe 单线程协程调度）
 */
class WinHttp
{
public:
	HINTERNET hSession = nullptr;
	HINTERNET hConnect = nullptr;
	HINTERNET hRequest = nullptr;
	bool 忽略证书错误 = true;

	WinHttp() = default;
	WinHttp(const WinHttp&) = delete;
	WinHttp& operator=(const WinHttp&) = delete;

	WinHttp(WinHttp&& other) noexcept;

	WinHttp& operator=(WinHttp&& other) noexcept;

	~WinHttp();

	/**关闭并释放所有 WinHTTP 句柄与异步上下文
	 */
	void 关闭();

	/**打开 HTTP/HTTPS 请求（自动解析 URL 并以 WINHTTP_FLAG_ASYNC 异步模式初始化）
	 * @param 网址 完整网址，必须包含 http:// 或 https://
	 * @param 请求方式="GET" HTTP 请求动词，如 "GET"、"POST"、"HEAD" 等
	 * @param UserAgent="" 为空时使用默认浏览器 User-Agent
	 * @return 成功返回 true，失败返回 false
	 */
	bool 打开(c_StrA 网址, c_StrA 请求方式 = "GET", c_StrA UserAgent = "");

	/**清空当前附加请求协议头
	 */
	void 清空协议头();

	/**添加单条请求协议头（键值对形式）
	 * @param 协议头 协议头名称，如 "Content-Type"
	 * @param 协议值 协议头值，如 "application/json"
	 */
	void 添加协议头(c_StrA 协议头, c_StrA 协议值);

	/**添加一条或多条完整请求协议头（以 \r\n 或 \n 分隔的 "Key: Value" 文本）
	 * @param 完整协议键值对 完整协议头文本
	 */
	void 添加协议头(c_StrA 完整协议键值对);

	/**设置 WinHTTP 超时时间（毫秒）
	 * @param 连接超时=5000 连接超时
	 * @param 发送超时=5000 发送超时
	 * @param 接收超时=5000 接收超时
	 * @param 解析超时=3000 DNS 解析超时
	 * @return 成功返回 true，失败返回 false
	 */
	bool 设置超时(int 连接超时 = 5000, int 发送超时 = 5000, int 接收超时 = 5000, int 解析超时 = 3000);

	/**设置 WinHTTP 属性选项
	 * @param 句柄类型 0=会话句柄(hSession)，1=连接句柄(hConnect)，2=请求句柄(hRequest)
	 * @param 选项 WINHTTP_OPTION_* 标志
	 * @param 值缓冲 属性值指针
	 * @param 缓冲长度=4 属性值字节长度
	 * @return 成功返回 true，失败返回 false
	 */
	bool 设置属性选项(int 句柄类型, DWORD 选项, const void* 值缓冲, DWORD 缓冲长度 = 4);

	/**协程异步发送请求并等待响应头到达
	 * @param 提交数据=Bytes() 可选请求体数据（POST/PUT 等）
	 * @return 成功返回 true，失败返回 false
	 */
	bool 发送(c_Bytes 提交数据 = Bytes());

	/**协程异步读取单个响应数据分块（适合流式大文件下载）
	 * @param out [OUT] 接收本次读取数据的字节集，到达文件尾时 out.size 为 0
	 * @param 期望大小=65536 本次最大读取字节数
	 * @return 成功返回 true（out.size == 0 表示已读完），网络出错返回 false
	 */
	bool 取返回分块(Bytes& out, DWORD 期望大小 = 65536);

	/**协程异步读取完整响应体字节集
	 * @return 完整响应数据，失败或无数据返回空字节集
	 */
	Bytes 取返回字节集();

	/**协程异步读取完整响应体文本（按 UTF-8 零拷贝封装为 StrA）
	 * @return 响应文本
	 */
	StrA 取返回文本();

	/**获取响应协议头
	 * @param 指定协议头="" 为空则返回全部原始响应头；指定名称则返回对应头的值（不区分大小写）
	 * @return 协议头文本，未找到返回空文本
	 */
	StrA 取返回协议头(c_StrA 指定协议头 = "");

	/**获取 HTTP 响应状态码
	 * @return 状态码（如 200、404），失败返回 0
	 */
	int 取状态码();

	/**获取响应 Content-Length（未知或 chunked 传输返回 -1）
	 * @return 内容字节长度，未提供返回 -1
	 */
	int64 取内容长度();

	/**获取最近一次 WinHTTP 错误码
	 * @return Win32/WinHTTP 错误码
	 */
	DWORD 取最后错误() const;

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
Bytes HttpGet(c_StrA 网址, c_StrA 附加协议头 = "", 可空<int&> 返回状态码 = 空, c_StrA UserAgent = "");

/**协程异步发起 HTTP/HTTPS POST 请求
 * @param 网址 完整 URL
 * @param 提交数据 POST 请求体数据
 * @param 附加协议头="" 可选附加请求头（如 "Content-Type: application/json"）
 * @param 返回状态码=空 可选接收 HTTP 状态码
 * @param UserAgent="" 可选 User-Agent
 * @return 响应体字节集，失败返回空字节集
 */
Bytes HttpPost(c_StrA 网址, c_Bytes 提交数据, c_StrA 附加协议头 = "", 可空<int&> 返回状态码 = 空, c_StrA UserAgent = "");
}

