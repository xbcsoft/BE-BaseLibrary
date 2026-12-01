#pragma once
/**@ModuleTitle: UI多协程下载
*  @version:     1.0
*  @platform:    win32(x86|x64)
*  @compiler:    msvc141
*  @author:      
*  @datetime:    2026-11-19
*  @description: 基于Fiberbe单线程UI协程、协程WinHttp与协程文件读写的连续最近分片抢占式多协程下载模块（支持断点续传、有序落盘、Range降级及同步/异步双模式）
*/
#include "stdafx.h"
#include "base.hpp"

/**UI单线程多协程下载器（基于 Fiberbe 协程调度 + 协程WinHttp + 协程文件读写）
 * 采用连续最近分片抢占式下载与有序顺序落盘，天然支持断点续传、Range 自动降级及主线程/协程内双模式调用
 */
class UI多协程下载
{
public:
	using 下载进度回调 = be::function<void(int 进度, int64 总大小, int64 已下载, int64 下载速度, int 下载状态)>;
	using 初始化完成回调 = be::function<void(bool 成功)>;
	using 下载完成回调 = be::function<void(int 下载状态)>;

	UI多协程下载() = default;
	UI多协程下载(const UI多协程下载&) = delete;
	UI多协程下载& operator=(const UI多协程下载&) = delete;
	UI多协程下载(UI多协程下载&&) = delete;
	UI多协程下载& operator=(UI多协程下载&&) = delete;

	~UI多协程下载();

	/**设置下载分片大小与超时、重试参数（可选，在初始化或开始下载前调用）
	 * @param 分片大小=524288 每个抢占分片字节数（默认 512KB）
	 * @param 进度间隔毫秒=1000 进度回调触发周期（毫秒）
	 * @param 最大重试=5 单分片异常重试次数
	 */
	void 置_下载参数(int64 分片大小 = 524288, int 进度间隔毫秒 = 1000, int 最大重试 = 5);

	/**设置 HTTP 超时参数（毫秒）
	 * @param 连接超时=5000
	 * @param 发送超时=5000
	 * @param 接收超时=15000
	 */
	void 置_超时(int 连接超时 = 5000, int 发送超时 = 5000, int 接收超时 = 15000);

	/**初始化下载任务（探测文件总大小、文件名及是否支持 Range 分段）
	 * @param 下载地址 完整 http:// 或 https:// 地址
	 * @param 进度回调={} 进度回调函数 (进度, 总大小, 已下载, 下载速度, 下载状态)
	 * @param UserAgent="" 可选 User-Agent
	 * @param 附加协议头="" 可选请求头（多条以 \r\n 分隔）
	 * @param 是否异步=false 是否启用异步模式（影响初始化与后续开始下载：false=在子协程内挂起等待完成，true=立即返回并在完成后通过回调通知；在主协程中调用时永不阻塞，一律按异步处理）
	 * @param 异步初始化回调={} 异步初始化完成回调
	 * @return 子协程同步模式返回初始化是否成功；异步/主协程模式返回任务是否成功投递
	 */
	bool 初始化(
		c_StrA 下载地址,
		下载进度回调 进度回调 = {},
		c_StrA UserAgent = "",
		c_StrA 附加协议头 = "",
		bool 是否异步 = false,
		初始化完成回调 异步初始化回调 = {});

	/**开始下载（支持单协程/多协程抢占式下载与断点续传，同步/异步模式由初始化()的 是否异步 参数决定）
	 * @param 下载目录="" 本地保存目录，为空默认取运行目录
	 * @param 下载文件名="" 本地文件名，为空则使用初始化获取的文件名
	 * @param 协程数=4 并发下载协程数（仅服务端支持 Range 时生效；不支持时自动降级为单协程流式）
	 * @param 完整保存路径="" 若指定完整文件路径，则忽略下载目录与下载文件名
	 * @param 完成回调={} 下载结束时的回调通知（接收最终下载状态：1成功，<0失败/取消）
	 * @return 同步模式返回最终状态(1成功,-1失败,-2文件打开失败)；异步模式返回 1=已启动,0=正在下载,-1=未初始化,-2=打开文件失败
	 */
	int 开始下载(
		c_StrA 下载目录 = "",
		c_StrA 下载文件名 = "",
		int 协程数 = 4,
		c_StrA 完整保存路径 = "",
		下载完成回调 完成回调 = {});

	int _StartDownloadCore();

	/**停止当前下载任务
	 * @param 停止状态=-1 必须为负数（如 -1 或自定义错误码 -1024）
	 */
	void 停止下载(int 停止状态 = -1);

	/**清空初始化信息（若当前正在下载则先停止再清空）
	 */
	void 清空初始化信息();

	int64 取_文件大小() const;

	int64 取_已下载大小() const;

	int64 取_下载速度() const;

	int 取_进度() const;

	StrA 取_文件名称() const;

	StrA 取_文件路径() const;

	StrA 取_临时路径() const;

	StrA 取_URL() const;

	int 取_下载状态() const;

	bool 是否支持分段() const;

	/**安全异步销毁 UI多协程下载 对象（允许在回调内部直接调用；等待工作协程退出并关闭文件后再 delete）
	 * @param 任务 要销毁的对象指针
	 * @param 是否删文件=false 是否同时删除本地已下载文件（已完成删目标文件，未完成删 .part 临时文件）
	 */
	static void 异步销毁(UI多协程下载* 任务, bool 是否删文件 = false);

	/**设置是否由外部统一定时器驱动进度采样（启用后关闭对象自身定时器）
	 * @param 启用 true=由外部调用 刷新进度采样，false=使用内置定时器
	 */
	void 置_外部进度驱动(bool 启用);

	/**采样更新当前瞬时速度并触发进度回调（供外部统一定时器批量驱动）
	 * @param now=0 统一时间戳（timeGetTime()，传 0 时内部自动获取）
	 * @return 当前仍在下载且已采样返回 true，否则返回 false
	 */
	bool 刷新进度采样(DWORD now = 0);

	static StrA 取临时路径(c_StrA 目标路径);

	static StrA 取磁盘路径(c_StrA 目标路径, bool 已完成);

	static bool 目标是否存在(c_StrA 目标路径);

	static int64 取断点大小(c_StrA 目标路径);

	static void 删除关联文件(c_StrA 目标路径);

private:
	// 配置与元信息
	StrA  m_url;
	StrA  m_userAgent;
	StrA  m_extraHeaders;
	StrA  m_saveDir;
	StrA  m_reqFileName;
	StrA  m_reqFullPath;
	int   m_workerCount = 4;
	StrA  m_fileName;
	StrA  m_savePath;
	int64 m_chunkSize = DEFAULT_CHUNK_SIZE;
	int   m_maxRetries = MAX_CHUNK_RETRIES;
	int   m_speedIntervalMs = 1000;
	int   m_connectTimeoutMs = 5000;
	int   m_sendTimeoutMs = 5000;
	int   m_receiveTimeoutMs = 15000;

	// 服务端探测结果
	bool  m_isAsync = false;
	bool  m_deleting = false;
	bool  m_probing = false;
	bool  m_initialized = false;
	bool  m_supportRange = false;
	int64 m_totalSize = 0;

	// 运行期下载状态（均在单线程UI协程下访问，无锁）
	int   m_status = 0; // 0:未开始/下载中, 1:完成, <0:失败/停止
	bool  m_downloading = false;
	int64 m_nextOffset = 0;
	int64 m_writtenSize = 0;
	int64 m_instantBytes = 0;
	int64 m_lastInstantBytes = 0;
	int64 m_speedBytesPerSec = 0;
	DWORD m_lastSpeedTick = 0;

	int   m_activeWorkers = 0;
	bool  m_diskWriting = false;
	LONG  m_timerTaskId = -1;
	bool  m_timerActive = false;
	bool  m_externalProgressTick = false;

	协程::文件读写      m_file{ false };
	协程句柄            m_syncWaitFiber = nullptr;
	bool                m_syncDone = false;

	下载进度回调        m_progressCb;
	初始化完成回调      m_initDoneCb;
	下载完成回调        m_finishCb;

	void _ResetInitData();

	void _InvokeProgress();

	void _CancelTimer();

	void _ScheduleTimer();

	void _OnTimerTick();

	void _CloseFileIfIdle();

	StrA _GetPartPath() const;

	bool _FinalizePartFile();

	void _FinishDownload(bool notifyCallbacks);

	void _ConfigureHttp(协程::WinHttp& http) const;

	bool _RunInitProbe();

	bool _DownloadSingleChunk(int64 startPos, int64 reqLen, Bytes& outBuf);

	void _RunRangeWorker();

	void _RunFallbackStreamWorker();
};
