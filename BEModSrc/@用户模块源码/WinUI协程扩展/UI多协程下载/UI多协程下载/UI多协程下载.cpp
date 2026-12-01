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
class EXP UI多协程下载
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

	~UI多协程下载() {
		m_deleting = true;
		if (m_downloading) {
			停止下载(-1);
		}
		_CancelTimer();
		m_progressCb.clear();
		m_initDoneCb.clear();
		m_finishCb.clear();
		if ((m_activeWorkers > 0 || m_probing) && UI_取当前协程句柄() != UI_取主协程句柄()) {
			m_syncWaitFiber = UI_取当前协程句柄();
			while (m_activeWorkers > 0 || m_probing) {
				UI_协程切换();
			}
			m_syncWaitFiber = nullptr;
		}
		m_file.关闭文件();
	}

	/**设置下载分片大小与超时、重试参数（可选，在初始化或开始下载前调用）
	 * @param 分片大小=524288 每个抢占分片字节数（默认 512KB）
	 * @param 进度间隔毫秒=1000 进度回调触发周期（毫秒）
	 * @param 最大重试=5 单分片异常重试次数
	 */
	void 置_下载参数(int64 分片大小 = 524288, int 进度间隔毫秒 = 1000, int 最大重试 = 5) {
		if (分片大小 >= 4096) m_chunkSize = 分片大小;
		if (进度间隔毫秒 >= 50) m_speedIntervalMs = 进度间隔毫秒;
		if (最大重试 >= 0) m_maxRetries = 最大重试;
	}

	/**设置 HTTP 超时参数（毫秒）
	 * @param 连接超时=5000
	 * @param 发送超时=5000
	 * @param 接收超时=15000
	 */
	void 置_超时(int 连接超时 = 5000, int 发送超时 = 5000, int 接收超时 = 15000) {
		m_connectTimeoutMs = 连接超时;
		m_sendTimeoutMs = 发送超时;
		m_receiveTimeoutMs = 接收超时;
	}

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
		初始化完成回调 异步初始化回调 = {})
	{
		if (m_downloading || !下载地址) return false;

		m_url = 下载地址;
		m_userAgent = UserAgent;
		m_extraHeaders = 附加协议头;
		m_isAsync = 是否异步;
		if (进度回调) m_progressCb = be::move(进度回调);
		else m_progressCb.clear();

		// 异步模式（传入回调、开启是否异步，或在主协程中调用——主协程绝不阻塞，必须走消息循环）：立即投递协程并在完毕后回调
		if (异步初始化回调 || m_isAsync || UI_取当前协程句柄() == UI_取主协程句柄()) {
			m_initDoneCb = be::move(异步初始化回调);
			m_probing = true;
			UI_协程创建([this]() {
				bool ok = _RunInitProbe();
				m_probing = false;
				if (!m_deleting && m_initDoneCb) {
					m_initDoneCb(ok);
				}
				if (!m_deleting) {
					m_initDoneCb.clear();
				}
				if (m_syncWaitFiber && m_activeWorkers == 0 && !m_probing) {
					协程句柄 wf = m_syncWaitFiber;
					m_syncWaitFiber = nullptr;
					UI_协程切换(wf, true);
				}
			});
			return true;
		}

		// 已在子协程内同步调用：直接执行（内部 WinHttp 会挂起本协程，不阻塞消息循环）
		return _RunInitProbe();
	}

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
		下载完成回调 完成回调 = {})
	{
		if (m_downloading) return 0;
		if (!m_initialized) return -1;

		m_saveDir = 下载目录;
		m_reqFileName = 下载文件名;
		m_reqFullPath = 完整保存路径;
		m_workerCount = 协程数 < 1 ? 1 : 协程数;

		if (完成回调) m_finishCb = be::move(完成回调);
		else m_finishCb.clear();

		return _StartDownloadCore();
	}

	int _StartDownloadCore()
	{
		if (m_downloading) return 0;
		if (!m_initialized) return -1;

		// 解析本地目标路径
		if (m_reqFullPath) {
			m_savePath = m_reqFullPath;
			StrA dirPart = 路径_去文件名(m_savePath);
			if (dirPart) 创建目录Ex(dirPart);
		} else {
			StrA dir = m_saveDir ? m_saveDir : 取运行目录().str;
			dir = 路径_保证去尾(dir);
			if (dir) 创建目录Ex(dir);
			StrA name = m_reqFileName ? m_reqFileName : m_fileName;
			m_savePath = dir ? (dir + "\\" + name) : name;
		}

		// 未完成阶段统一使用 .part 临时文件（仅寻找并续传该 .part 文件）
		StrA partPath = _GetPartPath();

		// 打开本地临时文件
		m_file.关闭文件();
		if (!partPath || !m_file.打开文件(partPath, 3, 3)) {
			m_status = -2;
			_InvokeProgress();
			if (!m_deleting && m_finishCb) m_finishCb(-2);
			return -2;
		}

		int64 existingSize = m_file.取文件大小();

		// 情况1：服务端支持 Range 且已知总大小
		if (m_supportRange && m_totalSize > 0) {
			if (existingSize >= m_totalSize) {
				// 断点续传校验：.part 已包含完整数据，关闭并转正为最终文件
				m_file.关闭文件();
				if (!_FinalizePartFile()) {
					m_status = -2;
					_InvokeProgress();
					if (!m_deleting && m_finishCb) m_finishCb(-2);
					return -2;
				}
				m_status = 1;
				m_writtenSize = m_totalSize;
				m_instantBytes = m_totalSize;
				m_lastInstantBytes = m_totalSize;
				m_speedBytesPerSec = 0;
				_InvokeProgress();
				if (!m_deleting && m_finishCb) m_finishCb(1);
				return 1;
			}
			m_file.移动读写位置(0, existingSize);
			m_nextOffset = existingSize;
			m_writtenSize = existingSize;
			m_instantBytes = existingSize;
			m_lastInstantBytes = existingSize;
		} else {
			// 情况2：服务端不支持 Range（200 OK）或未知大小，必须从头流式写入
			if (existingSize > 0) {
				m_file.移动读写位置(0, 0);
				m_file.当前位置截断文件();
			}
			if (m_totalSize == 0) {
				m_file.关闭文件();
				if (!_FinalizePartFile()) {
					m_status = -2;
					_InvokeProgress();
					if (!m_deleting && m_finishCb) m_finishCb(-2);
					return -2;
				}
				m_status = 1;
				m_writtenSize = 0;
				_InvokeProgress();
				if (!m_deleting && m_finishCb) m_finishCb(1);
				return 1;
			}
			m_nextOffset = 0;
			m_writtenSize = 0;
			m_instantBytes = 0;
			m_lastInstantBytes = 0;
		}

		m_status = 0;
		m_downloading = true;
		m_speedBytesPerSec = 0;
		m_lastSpeedTick = timeGetTime();
		m_syncDone = false;
		m_syncWaitFiber = nullptr;

		int workers = m_workerCount < 1 ? 1 : m_workerCount;
		if (m_supportRange && m_totalSize > 0) {
			int64 remainChunks = (m_totalSize - existingSize + m_chunkSize - 1) / m_chunkSize;
			if (remainChunks < 1) remainChunks = 1;
			if ((int64)workers > remainChunks) workers = (int)remainChunks;

			m_activeWorkers = workers;
			for (int i = 0; i < workers; ++i) {
				UI_协程创建([this]() {
					_RunRangeWorker();
				});
			}
		} else {
			m_activeWorkers = 1;
			UI_协程创建([this]() {
				_RunFallbackStreamWorker();
			});
		}

		_ScheduleTimer();

		// 异步，或在主协程中调用（主协程绝不阻塞，自动按异步处理）：立即返回，通过进度/完成回调通知
		if (m_isAsync || UI_取当前协程句柄() == UI_取主协程句柄()) {
			return 1;
		}

		// 子协程内同步等待：挂起当前协程，由消息循环继续调度，完成后被唤醒
		m_syncWaitFiber = UI_取当前协程句柄();
		while (!m_syncDone) {
			UI_协程切换();
		}
		m_syncWaitFiber = nullptr;
		return m_status;
	}

	/**停止当前下载任务
	 * @param 停止状态=-1 必须为负数（如 -1 或自定义错误码 -1024）
	 */
	void 停止下载(int 停止状态 = -1) {
		if (停止状态 >= 0) 停止状态 = -1;
		if (m_status > 0) return;
		if (!m_downloading) {
			if (m_probing) m_status = 停止状态;
			return;
		}
		m_status = 停止状态;
		_FinishDownload(true);
	}

	/**清空初始化信息（若当前正在下载则先停止再清空）
	 */
	void 清空初始化信息() {
		if (m_downloading) {
			停止下载(-1);
		}
		_ResetInitData();
		m_url = "";
		m_userAgent = "";
		m_extraHeaders = "";
		m_progressCb.clear();
		m_finishCb.clear();
	}

	int64 取_文件大小() const {
		return m_totalSize;
	}

	int64 取_已下载大小() const {
		return m_writtenSize;
	}

	int64 取_下载速度() const {
		return m_speedBytesPerSec;
	}

	int 取_进度() const {
		if (m_status == 1) return 100;
		if (m_totalSize <= 0) return 0;
		int pct = (int)(m_writtenSize * 100 / m_totalSize);
		if (pct < 0) pct = 0;
		if (pct > 100) pct = 100;
		return pct;
	}

	StrA 取_文件名称() const {
		return m_fileName;
	}

	StrA 取_文件路径() const {
		return m_savePath;
	}

	StrA 取_临时路径() const {
		return _GetPartPath();
	}

	StrA 取_URL() const {
		return m_url;
	}

	int 取_下载状态() const {
		return m_status;
	}

	bool 是否支持分段() const {
		return m_supportRange;
	}

	/**安全异步销毁 UI多协程下载 对象（允许在回调内部直接调用；等待工作协程退出并关闭文件后再 delete）
	 * @param 任务 要销毁的对象指针
	 * @param 是否删文件=false 是否同时删除本地已下载文件（已完成删目标文件，未完成删 .part 临时文件）
	 */
	static void 异步销毁(UI多协程下载* 任务, bool 是否删文件 = false) {
		if (!任务 || 任务->m_deleting) return;
		任务->m_deleting = true;
		if (任务->m_status == 0) {
			任务->停止下载(-1);
		}
		StrA savePath = 任务->m_savePath;
		StrA partPath = 任务->_GetPartPath();
		UI_协程创建([任务, 是否删文件, savePath, partPath]() {
			bool isCompleted = (任务->m_status == 1);
			delete 任务;
			if (是否删文件) {
				if (isCompleted) {
					if (savePath && 文件是否存在(savePath)) 删除文件(savePath);
				} else {
					if (partPath && 文件是否存在(partPath)) 删除文件(partPath);
				}
			}
		});
	}

	/**设置是否由外部统一定时器驱动进度采样（启用后关闭对象自身定时器）
	 * @param 启用 true=由外部调用 刷新进度采样，false=使用内置定时器
	 */
	void 置_外部进度驱动(bool 启用) {
		m_externalProgressTick = 启用;
		if (启用) _CancelTimer();
	}

	/**采样更新当前瞬时速度并触发进度回调（供外部统一定时器批量驱动）
	 * @param now=0 统一时间戳（timeGetTime()，传 0 时内部自动获取）
	 * @return 当前仍在下载且已采样返回 true，否则返回 false
	 */
	bool 刷新进度采样(DWORD now = 0) {
		if (m_deleting || !m_downloading || m_status != 0) return false;
		if (now == 0) now = timeGetTime();

		DWORD elapsed = now - m_lastSpeedTick;
		if (elapsed == 0) elapsed = (DWORD)m_speedIntervalMs;
		m_lastSpeedTick = now;

		int64 delta = m_instantBytes - m_lastInstantBytes;
		if (delta < 0) delta = 0;
		m_lastInstantBytes = m_instantBytes;

		int64 instantSpeed = (delta > 0) ? (delta * 1000 / (int64)elapsed) : 0;
		int64 decayedSpeed = (int64)(m_speedBytesPerSec * 0.7);
		m_speedBytesPerSec = (instantSpeed >= decayedSpeed) ? instantSpeed : decayedSpeed;

		_InvokeProgress();
		return true;
	}

	static StrA 取临时路径(c_StrA 目标路径) {
		return 目标路径 ? (目标路径 + ".part") : StrA("");
	}

	static StrA 取磁盘路径(c_StrA 目标路径, bool 已完成) {
		if (!目标路径) return "";
		return 已完成 ? StrA(目标路径) : 取临时路径(目标路径);
	}

	static bool 目标是否存在(c_StrA 目标路径) {
		if (!目标路径) return false;
		return 文件是否存在(目标路径) || 文件是否存在(取临时路径(目标路径));
	}

	static int64 取断点大小(c_StrA 目标路径) {
		StrA partPath = 取临时路径(目标路径);
		if (!partPath || !文件是否存在(partPath)) return -1;
		return 取文件大小(partPath);
	}

	static void 删除关联文件(c_StrA 目标路径) {
		if (!目标路径) return;
		if (文件是否存在(目标路径)) 删除文件(目标路径);
		StrA partPath = 取临时路径(目标路径);
		if (partPath && 文件是否存在(partPath)) 删除文件(partPath);
	}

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

	void _ResetInitData() {
		m_initialized = false;
		m_supportRange = false;
		m_totalSize = 0;
		m_status = 0;
		m_fileName = "";
		m_savePath = "";
		m_nextOffset = 0;
		m_writtenSize = 0;
		m_instantBytes = 0;
		m_lastInstantBytes = 0;
		m_speedBytesPerSec = 0;
	}

	void _InvokeProgress() {
		if (m_deleting || !m_progressCb) return;
		m_progressCb(取_进度(), m_totalSize, m_writtenSize, m_speedBytesPerSec, m_status);
	}

	void _CancelTimer() {
		if (m_timerActive) {
			UI_异步投递取消(m_timerTaskId);
			m_timerActive = false;
			m_timerTaskId = -1;
		}
	}

	void _ScheduleTimer() {
		if (m_externalProgressTick || !m_downloading || m_status != 0) return;
		m_timerActive = true;
		m_timerTaskId = UI_异步投递([this]() {
			_OnTimerTick();
		}, m_speedIntervalMs);
	}

	void _OnTimerTick() {
		m_timerActive = false;
		m_timerTaskId = -1;
		if (刷新进度采样(timeGetTime())) {
			_ScheduleTimer();
		}
	}

	void _CloseFileIfIdle() {
		if (!m_diskWriting) {
			m_file.关闭文件();
		}
	}

	StrA _GetPartPath() const {
		return 取临时路径(m_savePath);
	}

	bool _FinalizePartFile() {
		StrA partPath = _GetPartPath();
		if (!partPath || !m_savePath) return false;
		if (!文件是否存在(partPath)) {
			return 文件是否存在(m_savePath);
		}
		return 移动文件(partPath, m_savePath, true);
	}

	void _FinishDownload(bool notifyCallbacks) {
		if (!m_downloading) return;
		m_downloading = false;
		_CancelTimer();
		_CloseFileIfIdle();

		if (m_status == 1) {
			if (!_FinalizePartFile()) {
				m_status = -2;
			} else {
				if (m_totalSize <= 0) m_totalSize = m_writtenSize;
				else m_writtenSize = m_totalSize;
			}
		}
		if (notifyCallbacks && !m_deleting) {
			_InvokeProgress();
			if (m_finishCb) {
				m_finishCb(m_status);
			}
		}
		m_syncDone = true;
		if (m_syncWaitFiber) {
			协程句柄 wf = m_syncWaitFiber;
			m_syncWaitFiber = nullptr;
			UI_协程切换(wf, true);
		}
	}

	void _ConfigureHttp(协程::WinHttp& http) const {
		http.设置超时(m_connectTimeoutMs, m_sendTimeoutMs, m_receiveTimeoutMs);
		if (m_extraHeaders) {
			http.清空协议头();
			if (m_userAgent) http.添加协议头("User-Agent", m_userAgent);
			http.添加协议头("Accept", "*/*");
			http.添加协议头(m_extraHeaders);
		}
	}

	bool _RunInitProbe() {
		_ResetInitData();
		if (!m_url) {
			m_status = -1;
			return false;
		}

		协程::WinHttp http;
		if (!http.打开(m_url, "GET", m_userAgent)) {
			m_status = -1;
			return false;
		}
		_ConfigureHttp(http);
		http.添加协议头("Range", "bytes=0-0");

		if (!http.发送()) {
			m_status = -1;
			return false;
		}

		int code = http.取状态码();
		if (code == 416) {
			http.关闭();
			if (!http.打开(m_url, "GET", m_userAgent)) {
				m_status = -1;
				return false;
			}
			_ConfigureHttp(http);
			if (!http.发送()) {
				m_status = -1;
				return false;
			}
			code = http.取状态码();
		}

		if (code < 200 || code >= 300) {
			m_status = -1;
			return false;
		}

		StrA disp = http.取返回协议头("Content-Disposition");
		m_fileName = _解析文件名(disp, m_url);

		if (code == 206) {
			StrA cr = http.取返回协议头("Content-Range");
			ssize_t slash = 倒找文本(cr, "/");
			if (slash >= 0) {
				StrA totalStr = 删首尾空(取文本右边(cr, cr.len() - (size_t)slash - 1));
				if (totalStr != "*" && totalStr) {
					m_totalSize = 到长整(totalStr);
					m_supportRange = (m_totalSize > 0);
				}
			}
			if (!m_supportRange) {
				int64 cl = http.取内容长度();
				if (cl > 0) m_totalSize = cl;
			}
		} else {
			m_supportRange = false;
			m_totalSize = http.取内容长度();
		}

		http.关闭();
		m_initialized = true;
		m_status = 0;
		return true;
	}

	bool _DownloadSingleChunk(int64 startPos, int64 reqLen, Bytes& outBuf) {
		int64 downloaded = 0;
		outBuf.reset(0);
		outBuf._capacity((size_t)reqLen + 2);

		int retries = 0;
		while (downloaded < reqLen) {
			if (m_status != 0) return false;

			int64 curStart = startPos + downloaded;
			int64 curEnd = startPos + reqLen - 1;

			协程::WinHttp http;
			if (!http.打开(m_url, "GET", m_userAgent)) {
				if (++retries > m_maxRetries) return false;
				UI_协程延迟(200);
				continue;
			}
			_ConfigureHttp(http);
			http.添加协议头("Range", 格式化文本("bytes=%lld-%lld", curStart, curEnd));

			if (!http.发送()) {
				if (++retries > m_maxRetries) return false;
				UI_协程延迟(200);
				continue;
			}

			int code = http.取状态码();
			if (code != 206 && code != 200) {
				if (code == 503 || code >= 500) {
					if (++retries > m_maxRetries) return false;
					UI_协程延迟(500);
					continue;
				}
				return false;
			}

			Bytes sub;
			bool readOk = true;
			while (downloaded < reqLen) {
				if (m_status != 0) return false;
				DWORD want = STREAM_SUB_CHUNK;
				int64 rem = reqLen - downloaded;
				if ((int64)want > rem) want = (DWORD)rem;

				if (!http.取返回分块(sub, want)) {
					readOk = false;
					break;
				}
				if (!sub) break;

				outBuf.append(sub);
				downloaded += (int64)sub.size;
				m_instantBytes += (int64)sub.size;
			}

			if (downloaded >= reqLen) {
				return true;
			}
			if (!readOk || downloaded < reqLen) {
				if (++retries > m_maxRetries) return false;
				UI_协程延迟(200);
			}
		}
		return downloaded >= reqLen;
	}

	void _RunRangeWorker() {
		while (m_status == 0) {
			int64 startPos = m_nextOffset;
			if (startPos >= m_totalSize) break;

			int64 reqLen = m_totalSize - startPos;
			if (reqLen > m_chunkSize) reqLen = m_chunkSize;
			m_nextOffset += reqLen;

			Bytes chunkBuf;
			if (!_DownloadSingleChunk(startPos, reqLen, chunkBuf)) {
				if (m_status == 0) m_status = -1;
				break;
			}
			if (m_status != 0) break;

			while ((m_writtenSize != startPos || m_diskWriting) && m_status == 0) {
				UI_协程延迟(10); //等待自己的顺序落盘时机（当且仅当别的协程已经完成前面的切片）
			}
			if (m_status != 0) break;

			m_diskWriting = true;
			m_file.移动读写位置(0, startPos);
			bool writeOk = m_file.写出字节集(chunkBuf);
			m_diskWriting = false;

			if (!writeOk) {
				if (m_status == 0) m_status = -2;
				break;
			}

			m_writtenSize = startPos + reqLen;
			if (m_writtenSize >= m_totalSize) {
				m_status = 1;
				break;
			}
		}

		--m_activeWorkers;
		if (m_activeWorkers == 0) {
			_CloseFileIfIdle();
			if (m_status == 0) {
				m_status = (m_writtenSize >= m_totalSize) ? 1 : -1;
			}
			_FinishDownload(true);
			if (m_syncWaitFiber) {
				协程句柄 wf = m_syncWaitFiber;
				m_syncWaitFiber = nullptr;
				UI_协程切换(wf, true);
			}
		}
	}

	void _RunFallbackStreamWorker() {
		协程::WinHttp http;
		bool ok = http.打开(m_url, "GET", m_userAgent);
		if (ok) {
			_ConfigureHttp(http);
			ok = http.发送();
		}
		if (!ok || http.取状态码() < 200 || http.取状态码() >= 300) {
			if (m_status == 0) m_status = -1;
		} else {
			Bytes sub;
			while (m_status == 0) {
				if (!http.取返回分块(sub, STREAM_SUB_CHUNK)) {
					if (m_status == 0) m_status = -1;
					break;
				}
				if (!sub) {
					m_status = 1;
					break;
				}
				m_instantBytes += (int64)sub.size;
				m_diskWriting = true;
				bool wOk = m_file.写出字节集(sub);
				m_diskWriting = false;
				if (!wOk) {
					if (m_status == 0) m_status = -2;
					break;
				}
				m_writtenSize += (int64)sub.size;
			}
		}

		--m_activeWorkers;
		if (m_activeWorkers == 0) {
			_CloseFileIfIdle();
			if (m_status == 0) m_status = -1;
			_FinishDownload(true);
			if (m_syncWaitFiber) {
				协程句柄 wf = m_syncWaitFiber;
				m_syncWaitFiber = nullptr;
				UI_协程切换(wf, true);
			}
		}
	}
};
