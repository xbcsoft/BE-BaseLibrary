/**@ModuleTitle:
*  @version:     1.0
*  @platform:    win32(x86|x64)
*  @compiler:    source
*  @author:
*  @datetime:
*  @description:
*/
#include "stdafx.h"
#include "SciterDom.h"
#include "NTCps.h"
#include "SciterZip.h"

ISciterAPI* g_sapi = nullptr;
HMODULE g_sciterModule = nullptr;
POINT g_sciterMaximizedMargin = {};

#pragma region BE_IGNORE
#define WM_SCITER_POST_PAINT_SYNC (WM_APP + 0x100)
#define TIMER_BE_TOOLTIP ((UINT_PTR)0x7E01)
// 修改版 Sciter DLL 中预留的可写光标仲裁标志（x86/x64 各自固定 RVA）。
#ifdef _WIN64
static constexpr SIZE_T SCITER_CURSOR_SUPPRESS_FLAG_RVA = 0x7CF7F8;
#else
static constexpr SIZE_T SCITER_CURSOR_SUPPRESS_FLAG_RVA = 0x5F57F0;
#endif
#pragma endregion

//#ifdef _WIN64
//#define _SCITER_DLL_PATH LR"(C:\Users\admin\AppData\Local\Temp\be\sciter64_5.0.3.15_fix.dll)"
//#else
//#define _SCITER_DLL_PATH LR"(C:\Users\admin\AppData\Local\Temp\be\sciter_5.0.3.15_fix.dll)"
//#endif

class EXP SciterUI
{
public:
	/**全局初始化
	 * @param 使用DLL路径=NULL 要使用此参数必须开启模板：使用本地DLL=true
	 */
	template<class T = void>
	static void 全局初始化() {
		if (!g_sapi) {
#ifdef _SCITER_DLL_PATH
			g_sciterModule = LoadLibraryW(_SCITER_DLL_PATH);
#else
#ifdef _WIN64
			Bytes dll = DLL::sciter64;
			StrA s_dll = "be\\sciter64_5.0.3.15_x.dll";
#else
			Bytes dll = DLL::sciter;
			StrA s_dll = "be\\sciter_5.0.3.15_x.dll";
#endif
			g_sciterModule = NTCps::加载DLL(dll, s_dll, true);
#endif
			__初始化();
		}
	}
	static void __初始化() {
		auto getSciterAPI = (SciterAPI_ptr)GetProcAddress(g_sciterModule, "SciterAPI");
		g_sapi = _SAPI(getSciterAPI());

		//g_sciterModule = NULL;

#ifdef _DEBUG
		g_sapi->SciterSetOption(NULL, SCITER_SET_SCRIPT_RUNTIME_FEATURES,
			ALLOW_FILE_IO | ALLOW_SOCKET_IO | ALLOW_EVAL | ALLOW_SYSINFO);
		g_sapi->SciterSetOption(NULL, SCITER_SET_DEBUG_MODE, TRUE);
#endif

		// Sciter 5.0.3.15 会在非空文本选区的终点继续绘制 caret。
		// 约一个系统闪烁周期后 caret 消失，肉眼看起来就像选区在收尾时又闪了一次。
		static const BYTE masterFixCss[] =
			"[sciter-selection-caret-hidden]{text-selection-caret-color:transparent !important;}"
			"input,textarea,[selectable]{text-selection-background-color:transparent !important;text-selection-color:currentcolor !important;}"
			"input:focus,textarea:focus,[selectable]:focus,"
			"input:owns-popup,textarea:owns-popup,[selectable]:owns-popup,"
			"input[sciter-ctx-open],textarea[sciter-ctx-open],[selectable][sciter-ctx-open],"
			"input[text-menu-open],textarea[text-menu-open],[selectable][text-menu-open]"
			"{text-selection-background-color:#0078D7 !important;text-selection-color:#ffffff !important;}"
			"menu.context{min-width:150px;}"
			"menu.context>li{padding:4px 16px;foreground-image:none;flow:horizontal;}"
			"menu.context>li>span{margin-left:*;}"
			"button{box-sizing:border-box;padding-inline:6px;}";
		g_sapi->SciterAppendMasterCSS(masterFixCss, sizeof(masterFixCss) - 1);

		const int frameX = GetSystemMetrics(SM_CXSIZEFRAME) +
			GetSystemMetrics(SM_CXPADDEDBORDER);
		const int frameY = GetSystemMetrics(SM_CYSIZEFRAME) +
			GetSystemMetrics(SM_CXPADDEDBORDER);
		const int padX = static_cast<int>(rdpi(frameX) + 0.5f);
		const int padY = static_cast<int>(rdpi(frameY) + 0.5f);
		g_sciterMaximizedMargin.x = padX > 1 ? padX - 1 : 0;
		g_sciterMaximizedMargin.y = padY > 1 ? padY - 1 : 0;
	}

	struct 引擎参数
	{
		可空<StrU8> 内存_html; //UTF8编码的内存字符串数据
		可空<StrU8> 内存_url; //如果填了内存_html，则该参数默认为L"file:///index.html"
		可空<StrU8> 文件_html; //html文件的路径
		可空<Bytes> 内存_zip; //内存中ZIP文件的二进制数据
		bool 是否有启动动画 = false; //如果有启动动画则默认禁止DWM过渡，开启后将直接令窗口可视为假（之后由JS那边控制窗口可视）
		//如后续还需要DWM联动，则可 推迟调用子程序(一定毫秒数) 到动画结束后开启。
	};

	struct 参数 : 控件类::参数, 引擎参数 {
	} static _df;

	// 仅用于承接白易 窗口 ABI 的内部子窗口壳
	class 子窗口 : public 窗口
	{
	public:
		bool 销毁(bool 同步 = true) {
			DestroyWindow(窗口句柄);
			return true;
		}
	}*_wnd = NULL;


	bool 创建(const 参数& cs, 容器类* 父容器)
	{
		if (_origWndProc != NULL) return false; //防重入保护

		// 1. 提取父窗口句柄
		HWND hParent = 父容器 ? 父容器->窗口句柄 : NULL;
		if (!hParent) return false;

		// 2. 注册专属子窗口类（只注册一次）
		static bool s_registered = false;
		if (!s_registered) {
			WNDCLASSEXW wc = {};
			wc.cbSize = sizeof(WNDCLASSEXW);
			wc.lpfnWndProc = DefWindowProcW;
			wc.hInstance = g_hInst;
			wc.hbrBackground = NULL; // Sciter 自绘，防白闪
			wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
			wc.lpszClassName = L"BESciter";
			RegisterClassExW(&wc);
		}

		// 3. 分配并初始化内部子窗口对象（构造函数内已初始化 _原窗口过程=DefWindowProcW）
		_wnd = new 子窗口();
		_wnd->左边 = cs.左边;
		_wnd->顶边 = cs.顶边;
		_wnd->宽度 = cs.宽度;
		_wnd->高度 = cs.高度;
		_wnd->可视 = cs.可视;
		_wnd->禁止 = cs.禁止;
		_wnd->父容器 = 父容器;
		_wnd->父窗口句柄 = hParent;

		DWORD dwStyle = WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
		if (cs.可视) dwStyle |= WS_VISIBLE;
		if (cs.禁止) dwStyle |= WS_DISABLED;

		// 4. 创建子窗口句柄（WM_NCCREATE 时 _WndProc 绑定 GWLP_USERDATA = _wnd）
		_wnd->窗口句柄 = CreateWindowExW(
			WS_EX_CONTROLPARENT,
			L"BESciter",
			L"",
			dwStyle,
			dpi(cs.左边), dpi(cs.顶边),
			dpi(cs.宽度), dpi(cs.高度),
			hParent,
			NULL,
			g_hInst,
			_wnd
		);
		SetWindowLongPtrW(_wnd->窗口句柄, GWLP_USERDATA, (LONG_PTR)_wnd);

		// 5. 托管进父容器组件列表，父容器销毁时自动调用 _wnd->销毁()
		父容器->_组件列表.push(_wnd);
		绑定(cs, _wnd);
		return true;
	}


	WNDPROC _origWndProc = NULL;
	HWND hwnd = NULL;
	int _shadowMargin = 0;
	int _shadowMarginR = 0;
	bool _isTransparentFrame = false; // 是否声明了由 HTML 完整接管非客户区的自绘框架
	bool _isExtendedFrame = false; // 是否声明了 window-frame="extended" 扩展框架
	bool _isDragging = false; // 是否正在被拖动或改变大小
	bool _dragIsMove = false;
	bool _dragFromMaximized = false;
	bool _dragRestoreAdjusted = false;
	int _dragRestoreShiftX = 0;
	int _dragRestoreShiftY = 0;
	// -1: 尚未同步；0: 普通窗口；1: 最大化。避免拖拽拉伸期间
	// 重复写入 html[window-maximized] 属性。
	int _windowMaximizedState = -1;
	bool _pendingMaximizedSync = false;
	bool _needMaxAttrSync = false;
	bool _tempBorderCleared = false;
	bool _app317Queued = false;

	void _同步最大化属性(bool syncRoot, bool syncButton)
	{
		if (!hwnd || !g_sapi) return;
		int maximizedState = IsZoomed(hwnd) ? 1 : 0;
		_windowMaximizedState = maximizedState;
		HELEMENT root = NULL;
		if (g_sapi->SciterGetRootElement(hwnd, &root) != SCDOM_OK || !root) return;

		if (syncButton) {
			g_sapi->SciterSelectElements(root, "[role='window-maximize']",
				[](HELEMENT he, LPVOID param) -> BOOL {
				const int state = *reinterpret_cast<const int*>(param);
				g_sapi->SciterSetAttributeByName(
					he, "window-maximized", state ? L"" : nullptr);
				return FALSE;
			}, &maximizedState);
		}
		if (syncRoot) {
			g_sapi->SciterSetAttributeByName(
				root, "window-maximized", maximizedState ? L"" : nullptr);
		}
	}

	~SciterUI()
	{
		zip.关闭();
	}

	virtual UINT 事件_资源加载(LPSCN_LOAD_DATA pld) {
		return LOAD_OK;
	}

	/**
	 * @brief 阴影窗口拉伸/命中测试事件 (WM_NCHITTEST)
	 * 供派生类/用户高度定制无边框阴影窗口边缘拉伸与区域命中结果。
	 *
	 * @param x, y               鼠标在窗口内部的相对坐标 (0 <= x <= w, 0 <= y <= h)
	 * @param w, h               窗口当前的实际宽度与高度
	 * @param inLeft, inRight    默认计算出的左/右窄边热区命中状态
	 * @param inTop, inBottom    默认计算出的上/下窄边热区命中状态
	 * @param inCornerLeft       默认计算出的左侧角区 (左上/左下) 命中状态
	 * @param inCornerRight      默认计算出的右侧角区 (右上/右下) 命中状态
	 * @param inCornerTop        默认计算出的顶部角区 (左上/右上) 命中状态
	 * @param inCornerBottom     默认计算出的底部角区 (左下/右下) 命中状态
	 *
	 * @return 可空<char>        返回 nil 表示不进行自定义，沿用系统默认判定；
	 *                           返回具体的 Win32 HitTest 码 (如 HTTOPLEFT=13, HTRIGHT=11, HTCLIENT=1 等)
	 *                           则直接作为 WM_NCHITTEST 的响应返回值。
	 */
	virtual 可空<char> 事件_窗口外围被拉伸(
		int x, int y, int w, int h,
		bool inLeft, bool inRight, bool inTop, bool inBottom,
		bool inCornerLeft, bool inCornerRight, bool inCornerTop, bool inCornerBottom) {
		return nil;
	}

	//在 Sciter 引擎里，向它提供资源数据有两条平行且互斥的通道：
	//	通道 A：直接写入成员字段（延迟拷贝）
	//	做法：赋值 pld->outData = 缓冲区指针; 。
	//	过程：回调函数返回 LOAD_OK->Sciter 引擎拿到控制权->引擎读取该指针并复制数据。
	//	弊端：必须保证指针在函数返回后依然有效（所以之前需要使用 static）。

	//	通道 B：调用 SciterDataReady（即时拷贝，我们现在使用的方法）
	//	做法：调用 SciterDataReady(hwnd, uri, 数据, 长度)。
	//	过程：当场立即拷贝。在 SciterDataReady 函数被执行的瞬间，数据就已经被塞进 Sciter 引擎的统一缓存区里了。
	//	优势：函数返回前数据就已经安全到达引擎，局部变量死活无所谓了。
	int 资源返回(LPSCN_LOAD_DATA pld, c_Bytes 数据, int 返回码 = LOAD_OK)
	{
		SciterDataReady(hwnd, pld->uri, 数据.buf, 数据.size);
		pld->outData = nullptr; pld->outDataSize = 0;
		return 返回码;
	}

	int 资源返回(LPSCN_LOAD_DATA pld, c_StrA 数据, int 返回码 = LOAD_OK)
	{
		SciterDataReady(hwnd, pld->uri, 数据.bytes, 数据.len());
		pld->outData = nullptr; pld->outDataSize = 0;
		return 返回码;
	}

	void 绑定(const 引擎参数& cs, 窗口* 宿主窗口)
	{
		if (_origWndProc != NULL) return; // 防重入保护
		hwnd = 宿主窗口->窗口句柄;
		宿主窗口->标记_置整数((size_t)this);

		// 如果有内存zip，直接通过内存二进制数据流式加载打开
		if (cs.内存_zip != nil) {
			zip.打开(cs.内存_zip.val, ((Bytes&)cs.内存_zip.val)._capacity() == 0);
		}

		// 1. 进行主动子类化，接管窗口消息路由，使用白易内置 of 窗口_句柄取对象 实现超低开销的对象访问
		_origWndProc = (WNDPROC)SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)(WNDPROC)[](HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) -> LRESULT {
			auto* pThis = (SciterUI*)reinterpret_cast<窗口*>(窗口_句柄取对象(hwnd))->标记_取整数();
			BOOL handled = FALSE; LRESULT lr = 0;

			// 子窗口模式忽略这些窗口过程
			if (pThis->_wnd) {
				switch (msg) {
				case WM_WINDOWPOSCHANGING:
				case WM_WINDOWPOSCHANGED:
				case WM_MOVE:
				case WM_NCPAINT:
				case WM_NCCALCSIZE:
				case WM_NCACTIVATE:
				case WM_SYSCOMMAND:
				case WM_NCLBUTTONDOWN:
				case WM_NCLBUTTONDBLCLK:
					return CallWindowProcW(pThis->_origWndProc, hwnd, msg, wParam, lParam);
				}
			}

			switch (msg) {
			case WM_ENTERSIZEMOVE: {
				pThis->_isDragging = true;
				if (IsZoomed(hwnd)) {
					pThis->_dragIsMove = true;
					pThis->_dragFromMaximized = true;
					pThis->_dragRestoreAdjusted = false;
					pThis->_dragRestoreShiftX = 0;
					pThis->_dragRestoreShiftY = 0;
				}
				break;
			}
			case WM_EXITSIZEMOVE: {
				pThis->_重置拖拽状态(false, false, false);
				break;
			}
			case WM_WINDOWPOSCHANGING: {
				auto* wp = (WINDOWPOS*)lParam;
				pThis->_调整最大化拖拽还原位置(wp);
				if ((wp->flags & SWP_NOSIZE) && pThis->_isDragging) {
					// 仅移动窗口（且处于拖动状态）时，完全绕过 Sciter 引擎的计算，防止引擎在内部进行排版计算导致拖动阻力
					return CallWindowProcW(pThis->_origWndProc, hwnd, msg, wParam, lParam);
				}
				if (pThis->_isExtendedFrame && IsWindowVisible(hwnd) && !IsIconic(hwnd) &&
					pThis->_windowMaximizedState != 1 && !pThis->_tempBorderCleared && !(wp->flags & SWP_NOSIZE) &&
					!(pThis->_isDragging && !pThis->_dragIsMove)) {
					RECT rcCur = {};
					MONITORINFO mi = { sizeof(mi) };
					HMONITOR hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
					if (GetWindowRect(hwnd, &rcCur) && hMon && GetMonitorInfoW(hMon, &mi)) {
						const int workW = mi.rcWork.right - mi.rcWork.left;
						const int workH = mi.rcWork.bottom - mi.rcWork.top;
						const int curW = rcCur.right - rcCur.left;
						const int curH = rcCur.bottom - rcCur.top;
						if (wp->cx >= workW && wp->cy >= workH &&
							(wp->cx > curW + 50 || wp->cy > curH + 50)) {
							HELEMENT root = NULL, bodyEl = NULL;
							if (g_sapi && g_sapi->SciterGetRootElement(hwnd, &root) == SCDOM_OK && root &&
								g_sapi->SciterGetNthChild(root, 1, &bodyEl) == SCDOM_OK && bodyEl) {
								wchar_t bgBuf[64] = {};
								auto readBg = [](HELEMENT el, wchar_t* out, size_t cap) {
									out[0] = L'\0';
									struct Ctx { wchar_t* out; size_t cap; } ctx = { out, cap };
									g_sapi->SciterGetStyleAttributeCB(el, "background-color",
										[](LPCWSTR text, UINT len, LPVOID param) {
										auto* c = reinterpret_cast<Ctx*>(param);
										if (text && len > 0 && len < c->cap) {
											wcsncpy_s(c->out, c->cap, text, len);
										}
									}, &ctx);
								};
								readBg(bodyEl, bgBuf, _countof(bgBuf));
								if (!bgBuf[0] || _wcsicmp(bgBuf, L"transparent") == 0 ||
									(wcsncmp(bgBuf, L"rgba(", 5) == 0 && (wcsstr(bgBuf, L",0)") != nullptr || wcsstr(bgBuf, L", 0)") != nullptr))) {
									readBg(root, bgBuf, _countof(bgBuf));
								}
								pThis->_tempBorderCleared = true;
								g_sapi->SciterSetStyleAttribute(bodyEl, "border-color", bgBuf[0] ? bgBuf : L"transparent");
								g_sapi->SciterUpdateWindow(hwnd);
								RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE);
							}
						}
					}
				}
				break;
			}
			case WM_NCPAINT: // 拦截非客户区重绘，防止拖动窗口时 DWM 尝试使用 GDI 绘制边框导致严重的掉帧和卡顿
				if (pThis->_isTransparentFrame) {
					return 0;
				}
				break;
			case WM_NCCALCSIZE:
			{
				if (pThis->_isTransparentFrame) {
					// 拦截 WM_NCCALCSIZE 防止倒扣标题栏导致缩水，同时不论 wParam 真假都返回 0
					// 消除原生非客户区尺寸，完美保留 Win32 原生行为同时由我们自绘
					return 0;
				}
				if (pThis->_isExtendedFrame && wParam == TRUE && IsZoomed(hwnd)) {
					// extended 模式下最大化时，系统会把建议窗口矩形向外扩出不可见缩放边框厚度，
					// 若不裁剪回工作区，顶部标题栏与右上角控制按钮会被挤出屏幕外侧。
					lr = SciterProcND(hwnd, msg, wParam, lParam, &handled);
					auto* p = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
					MONITORINFO mi = { sizeof(mi) };
					HMONITOR hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
					if (hMon && GetMonitorInfoW(hMon, &mi)) {
						p->rgrc[0] = mi.rcWork;
					}
					return handled ? lr : 0;
				}
				break;
			}
			case WM_NCACTIVATE: {
				if (pThis->_isTransparentFrame) { //
					// 拦截原生标题栏激活状态绘制，并返回 1 表示允许状态变更，但不交由 DefWindowProc 绘制
					return 1;
				}
				break;
			}
			case WM_ERASEBKGND: {
				if (pThis->_isExtendedFrame || pThis->_isTransparentFrame) {
					return 1;
				}
				break;
			}
			case WM_SIZE: {
				bool stateTransitioned = false;
				if (wParam == SIZE_MAXIMIZED || wParam == SIZE_RESTORED) {
					// transparent 分层窗口不改写根属性；extended 等非 transparent 窗口只在
					// WM_SIZE 同步更新 [role="window-maximize"] 局部按钮属性，根节点
					// html[window-maximized] 延后至新尺寸 WM_PAINT 呈递后再写入，避免阻塞首帧引发白框闪烁。
					const int maximizedState = wParam == SIZE_MAXIMIZED ? 1 : 0;
					if (pThis->_windowMaximizedState != maximizedState) {
						stateTransitioned = true;
						if (!pThis->_isTransparentFrame) {
							pThis->_windowMaximizedState = maximizedState;
							pThis->_同步最大化属性(false, true);
							if (!IsWindowVisible(hwnd)) {
								pThis->_同步最大化属性(true, false);
							} else {
								pThis->_pendingMaximizedSync = true;
							}
						}
					}
					if (wParam == SIZE_MAXIMIZED && pThis->_isDragging && pThis->_dragIsMove) {
						pThis->_dragFromMaximized = true;
						pThis->_dragRestoreAdjusted = false;
						pThis->_dragRestoreShiftX = 0;
						pThis->_dragRestoreShiftY = 0;
					}
				}

				if (pThis->_shadowMargin > 0) {
					// 拖动拉伸的每一步也会收到 SIZE_RESTORED。旧实现每一步都
					// 清空并恢复 box-shadow，造成透明表面反复重建和底部残影。
					// 这里只在“普通 <-> 最大化”真正切换时更新一次布局。
					int newLayoutState = pThis->_shadowLayoutState;
					if (wParam == SIZE_MAXIMIZED) {
						newLayoutState = 1;
					} else if (wParam == SIZE_RESTORED) {
						RECT rc = {};
						GetWindowRect(hwnd, &rc);
						HMONITOR hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
						newLayoutState = _计算贴靠阴影布局状态(
							rc.right - rc.left, rc.bottom - rc.top, hMon);
					}

					pThis->_应用阴影布局状态(newLayoutState, FALSE);
				}
				if (pThis->_isExtendedFrame && stateTransitioned && IsWindowVisible(hwnd)) {
					if (wParam == SIZE_MAXIMIZED) {
						// extended 模式将类背景刷置为 NULL_BRUSH 且拦截 WM_ERASEBKGND，
						// 最大化窗口尺寸骤增后，内核新分配的 DWM 重定向表面未绘制区域默认为纯黑 (0x00000000)。
						// 当页面 DOM/SVG 较复杂导致 Sciter 首帧重排重绘超过一个 VSync 周期时，
						// DWM 会把尚未重绘的纯黑区域合成到屏幕上造成闪黑。
						// 在调用 SciterProcND(WM_SIZE) 之前立即用页面实际背景色填充客户区即可彻底消除闪黑。
						COLORREF bg = RGB(255, 255, 255);
						if (_读取Sciter页面背景色(hwnd, bg)) {
							if (HDC hdc = GetDC(hwnd)) {
								RECT rcCli = {};
								GetClientRect(hwnd, &rcCli);
								HBRUSH hbr = CreateSolidBrush(bg);
								FillRect(hdc, &rcCli, hbr);
								DeleteObject(hbr);
								ReleaseDC(hwnd, hdc);
							}
						}
					}
					lr = SciterProcND(hwnd, msg, wParam, lParam, &handled);
					if (!handled) {
						lr = CallWindowProcW(pThis->_origWndProc, hwnd, msg, wParam, lParam);
					}
					RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE);
					return handled ? lr : 0;
				}
				break;
			}
			case WM_ACTIVATE: {
				// Sciter 5 嵌入现有 Win32 窗口时不会自动维护
					// :window-active。把原生激活状态显式同步为 DOM 属性，
					// 供 HTML 使用 html[window-active] 选择器。
				const bool active = LOWORD(wParam) != WA_INACTIVE;
				HELEMENT root = NULL;
				if (g_sapi->SciterGetRootElement(hwnd, &root) == SCDOM_OK && root) {
					g_sapi->SciterSetAttributeByName(
						root, "window-active", active ? L"" : nullptr);
				}
				if (active) {
					POINT pt = {};
					RECT rc = {};
					if (GetCursorPos(&pt) && ScreenToClient(hwnd, &pt) && GetClientRect(hwnd, &rc) && PtInRect(&rc, pt)) {
						pThis->_重置悬停提示计时(pt);
					}
				} else {
					pThis->_隐藏悬停提示(true);
				}
				break;
			}
			case WM_SYSCOMMAND: {
				WORD cmd = (WORD)(wParam & 0xFFF0);
				const bool restoringFromMaximized =
					cmd == SC_RESTORE && IsZoomed(hwnd) && !IsIconic(hwnd);
				auto* pWin = reinterpret_cast<窗口*>(窗口_句柄取对象(hwnd));
				if (pWin) {
					if (cmd == SC_MINIMIZE && !pWin->最小化按钮) {
						return 0; // C++ 侧拦截：如果 最小化按钮 == false，直接禁止最小化！
					}
					if (cmd == SC_MAXIMIZE && !pWin->最大化按钮) {
						return 0; // C++ 侧拦截：如果 最大化按钮 == false，直接禁止最大化！
					}
					if (cmd == SC_RESTORE && IsZoomed(hwnd) && !pWin->最大化按钮) {
						return 0; // 仅在从最大化还原且无最大化按钮时拦截；从最小化还原 (IsIconic) 永远放行！
					}
				}

				if (cmd == SC_MOVE) {
					pThis->_dragIsMove = true;
					pThis->_dragFromMaximized = IsZoomed(hwnd) != FALSE;
					pThis->_dragRestoreAdjusted = false;
					pThis->_dragRestoreShiftX = 0;
					pThis->_dragRestoreShiftY = 0;
				} else if (cmd == SC_SIZE) {
					pThis->_重置拖拽状态(false, false, false);
				}

				// 必须在 DefWindowProc/Sciter 启动 DWM 窗口动画之前提交目标
				// padding。否则动画第一帧仍是普通窗口的阴影镂空画面，
				// WM_SIZE 到达后才会发生肉眼可见的二次纠正。
				if (cmd == SC_MAXIMIZE) {
					pThis->_应用阴影布局状态(1, TRUE);
				} else if (restoringFromMaximized) {
					pThis->_应用阴影布局状态(0, TRUE);
				}
				break;
			}
			case WM_NCLBUTTONDBLCLK: {
				if (wParam == HTCAPTION) {
					auto* pWin = reinterpret_cast<窗口*>(窗口_句柄取对象(hwnd));
					if (pWin && !pWin->最大化按钮) {
						return 0; // 标题栏双击：如果没有最大化按钮，禁止双击标题栏最大化！
					}
				}
				break;
			}
			case WM_NCLBUTTONDOWN: {
				switch ((int)wParam) {
				case HTLEFT:
				case HTRIGHT:
				case HTTOP:
				case HTBOTTOM:
				case HTTOPLEFT:
				case HTTOPRIGHT:
				case HTBOTTOMLEFT:
				case HTBOTTOMRIGHT:
					// 拉伸区完全归原生窗口过程处理，避免 Sciter 吞掉
					// 非客户区按下消息而只显示缩放光标却无法拖动。
					return CallWindowProcW(pThis->_origWndProc, hwnd, msg, wParam, lParam);
				}
				if ((pThis->_shadowMargin > 0 || pThis->_isExtendedFrame) &&
					IsZoomed(hwnd) && wParam == HTCLOSE) {
					PostMessageW(hwnd, WM_CLOSE, 0, 0);
					return 0;
				}
				break;
			}
			case WM_SETCURSOR: {
				if (!pThis->_允许窗口边缘拉伸(hwnd)) {
					switch (LOWORD(lParam)) {
					case HTLEFT: case HTRIGHT: case HTTOP: case HTBOTTOM:
					case HTTOPLEFT: case HTTOPRIGHT: case HTBOTTOMLEFT: case HTBOTTOMRIGHT:
						_设置Sciter内部光标屏蔽(true);
						SetCursor(LoadCursorW(nullptr, IDC_ARROW));
						return TRUE;
					}
				}
				POINT screenPoint = {};
				if (GetCursorPos(&screenPoint)) {
					可空<char> customHit = pThis->_查询自定义拉伸命中(screenPoint);
					if (customHit != nil && SciterUI::_应用拉伸光标((char)customHit)) {
						return TRUE;
					}
				}
				SciterUI::_设置Sciter内部光标屏蔽(false);
				break;
			}
			case WM_NCHITTEST: {
				// 每次命中测试先释放屏蔽；只有确认返回拉伸命中码时才重新置位。
				_设置Sciter内部光标屏蔽(false);

				if (!pThis->_允许窗口边缘拉伸(hwnd)) {
					lr = SciterProcND(hwnd, msg, wParam, lParam, &handled);
					if (handled) {
						switch (lr) {
						case HTLEFT: case HTRIGHT: case HTTOP: case HTBOTTOM:
						case HTTOPLEFT: case HTTOPRIGHT: case HTBOTTOMLEFT: case HTBOTTOMRIGHT:
							return HTCLIENT;
						default:
							return lr;
						}
					}
					return HTCLIENT;
				}

				if ((pThis->_shadowMargin > 0 || pThis->_isTransparentFrame || pThis->_isExtendedFrame) && IsZoomed(hwnd)) {
					POINT screenPoint = {
						(short)LOWORD(lParam),
						(short)HIWORD(lParam)
					};
					MONITORINFO monitorInfo = { sizeof(monitorInfo) };
					HMONITOR monitor =
						MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);

					LRESULT topProbeLr = 0;
					bool hasTopProbeLr = false;
					// 最大化时屏幕最顶部 (y == rcWork.top) 恰好位于 DOM 边界上，
					// 向内容区探测直接请 Sciter 引擎识别。
					// 若右上角命中关闭按钮则返回 HTCLOSE，其余标题栏区域确保映射为 HTCAPTION。
					if (GetMonitorInfoW(monitor, &monitorInfo) &&
						screenPoint.y == monitorInfo.rcWork.top) {
						LPARAM probeLparam = MAKELPARAM(screenPoint.x, monitorInfo.rcWork.top + dpi(2));
						BOOL probeHandled = FALSE;
						LRESULT probeLr = SciterProcND(hwnd, msg, wParam, probeLparam, &probeHandled);
						if (probeHandled) {
							hasTopProbeLr = true;
							topProbeLr = probeLr;
							if (probeLr == HTCLOSE) {
								return HTCLOSE;
							}
						}
					}

					// 最大化时全屏为 HTCLIENT，彻底杜绝边缘误拉伸
					lr = SciterProcND(hwnd, msg, wParam, lParam, &handled);
					const LRESULT effectiveLr =
						(handled && lr != HTCLIENT) ? lr : (hasTopProbeLr ? topProbeLr : lr);
					if (handled || hasTopProbeLr) {
						switch (effectiveLr) {
							// 最大化窗口不能从顶部继续拉伸，但原生窗口会把
							// 最顶端视作标题栏：可向下拖动还原，也可双击还原。
						case HTCAPTION:
						case HTTOP:
						case HTTOPLEFT:
						case HTTOPRIGHT:
							return HTCAPTION;
						case HTRIGHT:
						case HTLEFT:
						case HTBOTTOM:
						case HTBOTTOMLEFT:
						case HTBOTTOMRIGHT:
							return HTCLIENT;
						}
					}
					return HTCLIENT;
				}

				if (pThis->_shadowMargin > 0) {
					POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
					char edgeHit = 0;
					可空<char> customRes = pThis->_查询自定义拉伸命中(pt, &edgeHit);
					if (customRes != nil) {
						// 命中测试阶段立即切换光标，消除从 DOM/滚动条进入
						// 自定义拉伸热区时等待 WM_SETCURSOR 的单帧闪烁。
						SciterUI::_应用拉伸光标((char)customRes);
						return (LRESULT)(char)customRes;
					}

					if (edgeHit != 0) {
						SciterUI::_应用拉伸光标(edgeHit);
						return edgeHit;
					}

					// 处于内部 body 内容区域（包含滚动条），完全交由 Sciter 处理，彻底消除游标反复闪烁与干扰
					lr = SciterProcND(hwnd, msg, wParam, lParam, &handled);
					if (handled) return lr;

					return HTCLIENT;
				}
				break;
			}
			case WM_SETTINGCHANGE: {
				LPCWSTR section = (LPCWSTR)lParam;
				if (section && wcscmp(section, L"ImmersiveColorSet") == 0) {
					bool isDark = (读注册表整数(L"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize\\AppsUseLightTheme") == 0);

					HELEMENT root = NULL;
					if (g_sapi && g_sapi->SciterGetRootElement(hwnd, &root) == SCDOM_OK && root) {
						wchar_t code[128] = {};
						swprintf(code, 128, L"if(typeof window.onSystemThemeChanged==='function') window.onSystemThemeChanged(%s);", isDark ? L"true" : L"false");
						VALUE dummy;
						g_sapi->ValueInit(&dummy);
						g_sapi->SciterEvalElementScript(root, code, (UINT)wcslen(code), &dummy);
						g_sapi->ValueClear(&dummy);
					}
				}
				break;
			}
			case WM_PAINT: {
				lr = SciterProcND(hwnd, msg, wParam, lParam, &handled);
				if (!handled) {
					lr = CallWindowProcW(pThis->_origWndProc, hwnd, msg, wParam, lParam);
				}
				if (pThis->_pendingMaximizedSync || pThis->_tempBorderCleared) {
					if (pThis->_pendingMaximizedSync) {
						pThis->_pendingMaximizedSync = false;
						pThis->_needMaxAttrSync = true;
					}
					if (!pThis->_app317Queued) {
						pThis->_app317Queued = true;
						PostMessageW(hwnd, WM_SCITER_POST_PAINT_SYNC, 0, 0);
					}
				}
				return lr;
			}
			case WM_SCITER_POST_PAINT_SYNC: {
				pThis->_app317Queued = false;
				if (pThis->_tempBorderCleared) {
					pThis->_tempBorderCleared = false;
					HELEMENT root = NULL, bodyEl = NULL;
					if (g_sapi && g_sapi->SciterGetRootElement(hwnd, &root) == SCDOM_OK && root &&
						g_sapi->SciterGetNthChild(root, 1, &bodyEl) == SCDOM_OK && bodyEl) {
						g_sapi->SciterSetStyleAttribute(bodyEl, "border-color", nullptr);
					}
				}
				if (pThis->_needMaxAttrSync) {
					pThis->_needMaxAttrSync = false;
					if (!pThis->_isTransparentFrame) {
						pThis->_同步最大化属性(true, true);
					}
				}
				return 0;
			}
			case WM_MOUSEMOVE: {
				POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
				if (!pThis->_mouseLeaveTracked) {
					TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
					if (TrackMouseEvent(&tme)) {
						pThis->_mouseLeaveTracked = true;
					}
				}
				if ((wParam & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)) != 0) {
					pThis->_隐藏悬停提示(true);
				} else {
					pThis->_重置悬停提示计时(pt);
				}
				break;
			}
			case WM_MOUSELEAVE: {
				pThis->_mouseLeaveTracked = false;
				pThis->_隐藏悬停提示(true);
				break;
			}
			case WM_LBUTTONDOWN:
			case WM_RBUTTONDOWN:
			case WM_MBUTTONDOWN:
			case WM_MOUSEWHEEL:
			case WM_KEYDOWN:
			case WM_NCMOUSEMOVE: {
				pThis->_隐藏悬停提示(true);
				break;
			}
			case WM_TIMER: {
				if (wParam == TIMER_BE_TOOLTIP) {
					pThis->_弹出悬停提示();
					return 0;
				}
				break;
			}
			default:
				break;
			}
			if (msg == WM_DESTROY) {
				pThis->_销毁悬停提示();
			}
			lr = SciterProcND(hwnd, msg, wParam, lParam, &handled);
			if (msg == WM_DESTROY || msg == WM_NCDESTROY) {
				WNDPROC origProc = pThis->_origWndProc;
				if (msg == WM_NCDESTROY) {
					pThis->_origWndProc = NULL;
					pThis->hwnd = NULL;
				}
				LRESULT origLr = origProc ? CallWindowProcW(origProc, hwnd, msg, wParam, lParam) : 0;
				return handled ? lr : origLr;
			}
			if (handled) return lr;
			lr = CallWindowProcW(pThis->_origWndProc, hwnd, msg, wParam, lParam);
			return lr;
		});

		// 2. 主动向 SciterProcND 发送 WM_CREATE 进行引擎的绑定初始化
		BOOL handled = FALSE;
		SciterProcND(hwnd, WM_CREATE, 0, 0, &handled);

		// C++ 侧接管原生 DOM 鼠标滚轮事件，完全由 C++ 精确掌控滚动与累加
		g_sapi->SciterWindowAttachEventHandler(hwnd, _StaticWindowMouseEventHandler, this,
			HANDLE_MOUSE | HANDLE_KEY | HANDLE_BEHAVIOR_EVENT);

		// 3. 注册 SciterUI 回调处理函数，用于资源请求拦截等
		SciterSetCallback(hwnd, [](LPSCITER_CALLBACK_NOTIFICATION pns, LPVOID callbackParam) -> UINT {
			auto* pThis = (SciterUI*)callbackParam;
			if (pns->code == SC_SET_CURSOR) {
				UINT forcedCursorId = CURSOR_ARROW;
				if (pThis->_强制自定义拉伸光标(&forcedCursorId)) {
					// 宿主拉伸热区活动：宿主已经提交拉伸光标，DLL 包装器会
					// 仅跳过 Sciter 紧随其后的这次 SetCursor。
					_设置Sciter内部光标屏蔽(true);
					return 1;
				}

				// 普通 DOM 区域完全交还 Sciter，保留 I-beam、hand、URL 自定义
				// 光标及引擎内部的完整状态切换。
				_设置Sciter内部光标屏蔽(false);
				return 0;
			}
			if (pns->code == SC_LOAD_DATA) {
				auto* pld = (LPSCN_LOAD_DATA)pns;
				StrW uri(pld->uri);
				dbg_print("SciterUI SC_LOAD_DATA: ", uri);

				Bytes fileData;

				// 优先从 ZIP 内存中提取资源并填充至 outData
				if (pThis->zip.是否已打开()) {
					StrW relPathW = uri;
					if (文本_对比左边<W>(uri, L"file:///")) {
						relPathW = (const charW*)uri + 8;
					}
					StrU8 relPath = WtoU8(relPathW);
					relPath = 子文本替换(relPath, "\\", "/");

					fileData = pThis->zip.读取成员(relPath);
					if (fileData) {
						pld->outData = fileData.buf;
						pld->outDataSize = (UINT)fileData.size;
						dbg_print("Loaded from ZIP: ", relPath);
					}
				}

				// 后期再委托给虚函数事件进行改写/覆盖/处理
				UINT res = pThis->事件_资源加载(pld);
				if (res == LOAD_OK && pld->outData) {
					SciterDataReady(pThis->hwnd, pld->uri, pld->outData, pld->outDataSize);
					return LOAD_OK;
				}
				return res;
			}
			return LOAD_OK;
		}, this);

		// 4. 载入 HTML 渲染内容
		if (cs.文件_html != nil) {
			StrW path = U8toW(cs.文件_html);
			wchar_t absPath[MAX_PATH];
			if (GetFullPathNameW(path, MAX_PATH, absPath, nullptr) > 0) {
				SciterLoadFile(hwnd, absPath);
			} else {
				SciterLoadFile(hwnd, path);
			}
		} else if (cs.内存_html != nil) {
			const StrU8& htmlVal = cs.内存_html;
			StrW url = L"file:///index.html";
			if (cs.内存_url != nil) {
				url = U8toW(cs.内存_url);
			}
			SciterLoadHtml(hwnd, htmlVal.bytes, htmlVal.len(), url);
		} else if (zip.是否已打开()) {
			Bytes htmlVal = zip.读取成员("index.html");
			if (htmlVal) {
				SciterLoadHtml(hwnd, htmlVal.buf, htmlVal.size, L"file:///index.html");
			}
		}
		if (_wnd)return;

		// body 的单值 margin 就是外围阴影及拉伸热区宽度。
		HELEMENT root = NULL;
		if (g_sapi->SciterGetRootElement(hwnd, &root) == SCDOM_OK) {
			// transparent 与 solid-with-shadow 都由 HTML 完整绘制标题栏。
			// 后者不启用 WS_EX_LAYERED，可让滚动内容走普通 DWM 合成路径。
			g_sapi->SciterGetAttributeByNameCB(
				root, "window-frame",
				[](LPCWSTR text, UINT length, LPVOID param) {
				if (!text || !length || !param) return;
				auto* self = reinterpret_cast<SciterUI*>(param);
				if (wcsstr(text, L"transparent")) {
					self->_isTransparentFrame = true;
				} else if (wcsstr(text, L"extended")) {
					self->_isExtendedFrame = true;
				}
			}, this);

			if (!_isTransparentFrame) {
				// 页面加载时 WM_SIZE 可能已早于根节点创建，此处补齐初始状态。
				_同步最大化属性(true, true);
			}

			HELEMENT bodyEl = NULL;
			g_sapi->SciterGetNthChild(root, 1, &bodyEl);
			g_sapi->SciterGetStyleAttributeCB(bodyEl, "margin-left",
				[](LPCWSTR text, UINT, LPVOID param) {
				*reinterpret_cast<int*>(param) = _wtoi(text);
			}, &_shadowMargin);
			_shadowMarginR = _shadowMargin;
		}

		if (!_wnd) {
			if (cs.是否有启动动画) {
				宿主窗口->可视_(false); //由JS那边控制动画开始时才设置可视
				支持DWM动效(false);
			} else {
				支持DWM动效(true);
			}
			if (_isExtendedFrame) {
				SetClassLongPtrW(hwnd, GCLP_HBRBACKGROUND, (LONG_PTR)GetStockObject(NULL_BRUSH));
			}

			// extended 模式下全窗口即客户区，没有原生窗口自带的左/右/底隐形外延边距。
			// 按对应原生边框厚度（可调边框用 SM_CXSIZEFRAME，其余用 SM_CXFIXEDFRAME，均加上 SM_CXPADDEDBORDER）
			// 向内收齐，使可见矩形与同参数创建的原生 Win32 窗口一致。
			if (_isExtendedFrame && !IsZoomed(hwnd)) {
				RECT rcWin = {}, rcCli = {};
				if (GetWindowRect(hwnd, &rcWin) && GetClientRect(hwnd, &rcCli)) {
					MapWindowPoints(hwnd, HWND_DESKTOP, reinterpret_cast<POINT*>(&rcCli), 2);
					const bool thick = (int)宿主窗口->边框 == 1;
					const int paddedBorder = GetSystemMetrics(SM_CXPADDEDBORDER);
					const int frameX = GetSystemMetrics(thick ? SM_CXSIZEFRAME : SM_CXFIXEDFRAME) + paddedBorder;
					const int frameY = GetSystemMetrics(thick ? SM_CYSIZEFRAME : SM_CYFIXEDFRAME) + paddedBorder;
					const int leftBand = rcCli.left - rcWin.left;
					const int rightBand = rcWin.right - rcCli.right;
					const int bottomBand = rcWin.bottom - rcCli.bottom;
					const int subLeft = frameX > leftBand ? frameX - leftBand : 0;
					const int subRight = frameX > rightBand ? frameX - rightBand : 0;
					const int subBottom = frameY > bottomBand ? frameY - bottomBand : 0;
					const int winW = rcWin.right - rcWin.left;
					const int winH = rcWin.bottom - rcWin.top;
					const int shrinkW = subLeft + subRight;
					const int shrinkH = subBottom;
					if ((shrinkW > 0 || shrinkH > 0) && winW > shrinkW && winH > shrinkH) {
						SetWindowPos(hwnd, NULL,
							rcWin.left + subLeft,
							rcWin.top,
							winW - shrinkW,
							winH - shrinkH,
							SWP_NOZORDER | SWP_NOACTIVATE);
					}
				}
			}
		}
	}

	void 支持DWM动效(bool is)
	{
		if (is) {
			窗口_添加风格(hwnd, WS_CAPTION | WS_THICKFRAME);
		} else {
			窗口_移除风格(hwnd, WS_CAPTION | WS_THICKFRAME);
		}
		SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
	}

	SciterDom 取文档模型()
	{
		HELEMENT root = NULL;
		g_sapi->SciterGetRootElement(hwnd, &root);
		SciterDom r; r.ctx = root; r._st = this;
		return r;
	}

	//  宏	作用对象	含义
	//	WS_CLIPSIBLINGS	同级子窗口之间；
	/*当父窗口有多个子窗口（siblings），且它们在位置上有重叠时：
	  不设 WS_CLIPSIBLINGS：子窗口 A 调用 WM_PAINT 时，GDI 绘图会"穿透"到兄弟子窗口 B 的区域，导致 B 的内容被覆盖/污染。
	  设了 WS_CLIPSIBLINGS：Windows 在给 A 发 WM_PAINT 前，会把 B 的矩形区域从 A 的 DC clip region 中剪掉，A 的绘制绝对不会画到 B 的区域里。
	*/
	//	WS_CLIPCHILDREN	父窗口与其子窗口	我自己(是父)画的时候裁掉我的子窗口所在区域（这样父的部分不用重复绘制）
	void _支持Win32子控件()
	{
		if ((GetWindowLongW(hwnd, GWL_STYLE) & WS_CLIPCHILDREN)==0) {
			窗口_添加风格(hwnd, WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
		}
	}

	void _设置BodyMargin(HELEMENT root, LPCWSTR marginStr)
	{
		HELEMENT bodyEl = NULL;
		g_sapi->SciterGetNthChild(root, 1, &bodyEl);
		g_sapi->SciterSetStyleAttribute(bodyEl, "margin", marginStr);
	}

	static void _设置Sciter内部光标屏蔽(bool enabled)
	{
		if (g_sciterModule) {
			auto* flag = reinterpret_cast<volatile BYTE*>(
				reinterpret_cast<BYTE*>(g_sciterModule) + SCITER_CURSOR_SUPPRESS_FLAG_RVA);
			*flag = enabled ? 1 : 0;
		}
	}

	static bool _允许窗口边缘拉伸(HWND targetHwnd)
	{
		auto* targetWindow = reinterpret_cast<窗口*>(窗口_句柄取对象(targetHwnd));
		return !targetWindow || (int)targetWindow->边框 == 1;
	}

	static bool _应用拉伸光标(char hit, UINT* sciterCursorId = nullptr)
	{
		LPCWSTR cursorId = nullptr;
		UINT mappedSciterCursor = 0;
		switch (hit) {
		case HTLEFT:
		case HTRIGHT:
			cursorId = IDC_SIZEWE;
			mappedSciterCursor = CURSOR_SIZEWE;
			break;
		case HTTOP:
		case HTBOTTOM:
			cursorId = IDC_SIZENS;
			mappedSciterCursor = CURSOR_SIZENS;
			break;
		case HTTOPLEFT:
		case HTBOTTOMRIGHT:
			cursorId = IDC_SIZENWSE;
			mappedSciterCursor = CURSOR_SIZENWSE;
			break;
		case HTTOPRIGHT:
		case HTBOTTOMLEFT:
			cursorId = IDC_SIZENESW;
			mappedSciterCursor = CURSOR_SIZENESW;
			break;
		default:
			_设置Sciter内部光标屏蔽(false);
			return false;
		}
		if (sciterCursorId) *sciterCursorId = mappedSciterCursor;
		_设置Sciter内部光标屏蔽(true);
		SetCursor(LoadCursorW(nullptr, cursorId));
		return true;
	}

	可空<char> _查询自定义拉伸命中(POINT screenPoint, char* defaultEdgeHit = nullptr)
	{
		if (!hwnd || _shadowMargin <= 0 || IsZoomed(hwnd) || (_isDragging && _dragIsMove)) return nil;
		if (!_允许窗口边缘拉伸(hwnd)) return nil;

		RECT rc = {};
		if (!GetWindowRect(hwnd, &rc)) return nil;
		const int x = screenPoint.x - rc.left;
		const int y = screenPoint.y - rc.top;
		const int w = rc.right - rc.left;
		const int h = rc.bottom - rc.top;
		if (x < 0 || y < 0 || x >= w || y >= h) return nil;

		const int activeMargin = dpi(_shadowMargin - 1);
		const int cornerMargin = dpi(_shadowMargin < 10 ? 10 : _shadowMargin);

		const bool inLeft = x < activeMargin;
		const bool inRight = x >= w - activeMargin;
		const bool inTop = y < activeMargin;
		const bool inBottom = y >= h - activeMargin;
		const bool inCornerLeft = x < cornerMargin;
		const bool inCornerRight = x >= w - cornerMargin;
		const bool inCornerTop = y < cornerMargin;
		const bool inCornerBottom = y >= h - cornerMargin;

		可空<char> customRes = 事件_窗口外围被拉伸(
			x, y, w, h,
			inLeft, inRight, inTop, inBottom,
			inCornerLeft, inCornerRight, inCornerTop, inCornerBottom);
		if (customRes != nil) return customRes;

		if (defaultEdgeHit) {
			if (inCornerLeft && inCornerTop) *defaultEdgeHit = HTTOPLEFT;
			else if (inCornerRight && inCornerTop) *defaultEdgeHit = HTTOPRIGHT;
			else if (inCornerLeft && inCornerBottom) *defaultEdgeHit = HTBOTTOMLEFT;
			else if (inCornerRight && inCornerBottom) *defaultEdgeHit = HTBOTTOMRIGHT;
			else if (inLeft) *defaultEdgeHit = HTLEFT;
			else if (inRight) *defaultEdgeHit = HTRIGHT;
			else if (inTop) *defaultEdgeHit = HTTOP;
			else if (inBottom) *defaultEdgeHit = HTBOTTOM;
		}
		return nil;
	}
	SciterZip zip;

private:

	static HELEMENT _查找文本编辑框(HELEMENT target)
	{
		for (HELEMENT el = target; el;) {
			LPCSTR type = nullptr;
			if (g_sapi->SciterGetElementType(el, &type) == SCDOM_OK && type &&
				(_stricmp(type, "input") == 0 || _stricmp(type, "textarea") == 0 ||
					_stricmp(type, "plaintext") == 0 || _stricmp(type, "htmlarea") == 0))
				return el;

			HELEMENT parent = NULL;
			if (g_sapi->SciterGetParentElement(el, &parent) != SCDOM_OK || !parent)
				break;
			el = parent;
		}
		return NULL;
	}

	static void _同步文本选区光标(HELEMENT target, bool prepareForSelection)
	{
		HELEMENT editor = _查找文本编辑框(target);
		if (!editor) return;

		if (prepareForSelection) {
			g_sapi->SciterSetAttributeByName(
				editor, "sciter-selection-caret-hidden", L"");
			return;
		}

		static constexpr wchar_t syncScript[] =
			L"var a=this.edit||this.textarea||this.plaintext;"
			L"if(a&&typeof a.selectionText==='string'&&a.selectionText.length>0)this.setAttribute('sciter-selection-caret-hidden','');"
			L"else this.removeAttribute('sciter-selection-caret-hidden');";
		SciterObj r;
		g_sapi->SciterEvalElementScript(
			editor, syncScript, (UINT)(sizeof(syncScript) / sizeof(wchar_t) - 1), &r.val);
	}

	static void _注入文本编辑历史API(HELEMENT documentElement)
	{
		static constexpr wchar_t historyScript[] =
#include "SciterHistoryJs.h"
			;
		SciterObj result;
		g_sapi->SciterEvalElementScript(
			documentElement, historyScript, (UINT)(sizeof(historyScript) / sizeof(wchar_t) - 1), &result.val);
	}

	// -1: 尚未同步；0: 普通窗口；1: 最大化；2: 贴靠；3: 仅垂直铺满。
	// 最小化不是一种阴影布局，必须保留最小化前的状态，否则还原时会
	// 重复改写 DOM 样式并导致透明窗口表面重建。
	int _shadowLayoutState = -1;

	static int _计算贴靠阴影布局状态(int w, int h, HMONITOR hMon)
	{
		if (!hMon) return 0;
		MONITORINFO mi = { sizeof(mi) };
		if (!GetMonitorInfoW(hMon, &mi)) return 0;

		const int workW = mi.rcWork.right - mi.rcWork.left;
		const int workH = mi.rcWork.bottom - mi.rcWork.top;
		const bool fillsHeight = h >= workH - 2;
		const bool fillsWidth = w >= workW - 2;
		const bool halfWidth = abs(w - workW / 2) < 10;
		const bool quarter = halfWidth && abs(h - workH / 2) < 10;

		// 双击顶部/底部缩放边框产生的是“仅垂直铺满”：高度占满，
		// 宽度仍是原窗口宽度。它不能与左右半屏贴靠共用 padding:0。
		if (fillsHeight && !fillsWidth && !halfWidth) {
			return 3;
		}
		if (fillsHeight || fillsWidth || quarter) {
			return 2; // 贴边状态 (Snapped)
		}
		return 0;
	}

	void _重置拖拽状态(bool isDragging = false, bool isMove = false, bool fromMaximized = false)
	{
		_isDragging = isDragging;
		_dragIsMove = isMove;
		_dragFromMaximized = fromMaximized;
		_dragRestoreAdjusted = false;
		_dragRestoreShiftX = 0;
		_dragRestoreShiftY = 0;
	}

	void _调整最大化拖拽还原位置(WINDOWPOS* wp)
	{
		if (!wp || _shadowMargin <= 0 ||
			!_isDragging || !_dragIsMove || !_dragFromMaximized ||
			(wp->flags & SWP_NOMOVE)) {
			return;
		}

		// 偏移锁存且窗口已脱离最大化后，纯移动帧直接复用偏移，避免反复查询窗口与监视器信息。
		if (_dragRestoreAdjusted && (wp->flags & SWP_NOSIZE) && !IsZoomed(hwnd)) {
			wp->x -= _dragRestoreShiftX;
			wp->y -= _dragRestoreShiftY;
			return;
		}

		RECT rcCur = {};
		if (!GetWindowRect(hwnd, &rcCur)) return;
		const int targetW = (wp->flags & SWP_NOSIZE) ? (rcCur.right - rcCur.left) : wp->cx;
		const int targetH = (wp->flags & SWP_NOSIZE) ? (rcCur.bottom - rcCur.top) : wp->cy;
		if (targetW <= 0 || targetH <= 0) return;

		RECT targetRect = { wp->x, wp->y, wp->x + targetW, wp->y + targetH };
		HMONITOR hMon = MonitorFromRect(&targetRect, MONITOR_DEFAULTTONEAREST);
		MONITORINFO mi = { sizeof(mi) };
		if (!GetMonitorInfoW(hMon, &mi)) return;

		const int workW = mi.rcWork.right - mi.rcWork.left;
		const int workH = mi.rcWork.bottom - mi.rcWork.top;
		const bool targetLooksMaximized =
			!(wp->flags & SWP_NOSIZE) && targetW >= workW && targetH >= workH;
		// 仍处于最大化（或拖回顶部重新最大化）时不做还原偏移。
		if (targetLooksMaximized ||
			(IsZoomed(hwnd) && ((wp->flags & SWP_NOSIZE) || targetLooksMaximized))) {
			return;
		}

		if (!_dragRestoreAdjusted) {
			POINT pt = {};
			if (!GetCursorPos(&pt)) return;

			const int layoutState = _计算贴靠阴影布局状态(targetW, targetH, hMon);
			const int shadowPx = dpi(_shadowMargin);
			const int activeMargin = dpi(_shadowMargin - 1);
			const int topShadowPx = (layoutState == 0) ? shadowPx : 0;
			const int sideShadowPx = (layoutState == 0 || layoutState == 3) ? shadowPx : 0;

			// 等待 Win32 完成光标锚定后再锁定偏移，避免被非光标锚定的过渡帧误算。
			if (pt.y < wp->y - shadowPx || pt.y > wp->y + targetH ||
				pt.x < wp->x - shadowPx || pt.x > wp->x + targetW + shadowPx) {
				return;
			}

			_dragRestoreAdjusted = true;

			{
				const int rawRelY = pt.y - wp->y;
				const int maxSafeRelY = (targetH > shadowPx * 2) ? (targetH - shadowPx - dpi(4)) : (targetH / 2);
				int minRelY = topShadowPx > 0 ? (topShadowPx + dpi(8)) : (activeMargin + dpi(2));
				if (minRelY > maxSafeRelY) minRelY = maxSafeRelY;
				if (rawRelY < minRelY) {
					_dragRestoreShiftY = minRelY - rawRelY;
				}
			}

			{
				const int minRelX = (sideShadowPx > 0 ? sideShadowPx : activeMargin) + dpi(4);
				if (targetW > minRelX * 2 + dpi(8)) {
					const int rawRelX = pt.x - wp->x;
					const int maxRelX = targetW - minRelX;
					if (rawRelX < minRelX) {
						_dragRestoreShiftX = minRelX - rawRelX;
					} else if (rawRelX > maxRelX) {
						_dragRestoreShiftX = maxRelX - rawRelX;
					}
				}
			}
		}

		wp->x -= _dragRestoreShiftX;
		wp->y -= _dragRestoreShiftY;
	}

	bool _应用阴影布局状态(int newLayoutState, BOOL forceRender)
	{
		if (_shadowMargin <= 0 ||
			newLayoutState == _shadowLayoutState)
			return false;

		HELEMENT root = NULL;
		if (g_sapi->SciterGetRootElement(hwnd, &root) != SCDOM_OK || !root)
			return false;
		wchar_t margin[64];
		if (newLayoutState == 1) {
			// 最大化窗口的原生边框位于工作区之外。这里使用系统边框宽度
			// 抵消那部分越界，而不是继续使用 HTML 的外围边距。
			// 因而屏幕可见区域中的 body 恰好从 (0,0) 开始，不会镂空，
			// 同时也不会因直接 margin:0 而让内容被原生边框裁掉。
			swprintf(margin, 64, L"%dpx %dpx",
				g_sciterMaximizedMargin.y, g_sciterMaximizedMargin.x);
			_设置BodyMargin(root, margin);
		} else if (newLayoutState == 2) {
			_设置BodyMargin(root, L"0px");
		} else if (newLayoutState == 3) {
			// 双击顶部/底部缩放边框只会把窗口垂直铺满。上下阴影应消失，
			// 但左右阴影仍须保留，否则可见内容会凭空增宽 2 * shadowMargin。
			swprintf(margin, 48, L"0px %dpx", _shadowMarginR);
			_设置BodyMargin(root, margin);
		} else {
			swprintf(margin, 32, L"%dpx", _shadowMarginR);
			_设置BodyMargin(root, margin);
		}

		_shadowLayoutState = newLayoutState;
		return true;
	}

	// Sciter原版的鼠标滚轮存在滚动中途产生僵硬问题，我们这里接管滚动让其丝滑运行
	static BOOL SC_CALLBACK _StaticWindowMouseEventHandler(LPVOID tag, HELEMENT he, UINT evtg, LPVOID prms) {
		if (!tag) return FALSE;
		if (evtg == HANDLE_BEHAVIOR_EVENT) {
			auto* p = (BEHAVIOR_EVENT_PARAMS*)prms;
			if ((p->cmd & ~SINKING) == DOCUMENT_READY)
				_注入文本编辑历史API(p->heTarget ? p->heTarget : he);
			// 剪切、删除、撤销等操作会折叠选区，但不会经过鼠标抬起事件。
			// 在值变更完成后重新检查选区，及时移除透明 caret 属性。
			if ((p->cmd & SINKING) == 0 && (p->cmd & ~SINKING) == VALUE_CHANGED)
				_同步文本选区光标(p->heTarget, false);
			return FALSE;
		}
		if (evtg == HANDLE_KEY) {
			auto* p = (KEY_PARAMS*)prms;
			if ((p->cmd & 0xFF) == KEY_DOWN && p->key_code == 'A' &&
				(p->alt_state & CONTROL_KEY_PRESSED) != 0) {
				// 捕获阶段先隐藏；冒泡阶段全选已经完成，再按实际选区同步。
				_同步文本选区光标(p->target, (p->cmd & SINKING) != 0);
			}
			return FALSE;
		}
		if (evtg != HANDLE_MOUSE) return FALSE;
		auto* p = (MOUSE_PARAMS*)prms;
		auto* self = (SciterUI*)tag;
		const UINT mouseCommand = p->cmd & 0xFF;
		// 窗口事件处理器会最先收到 SINKING（捕获）阶段。只在这一阶段
		// 截断拉伸热区内的事件，使目标 DOM/原生滚动条没有机会改写光标。
		// 从客户区进入非客户区时首先可能出现 MOUSE_LEAVE，因此不能只拦 MOVE。
		if ((p->cmd & SINKING) != 0 && mouseCommand == MOUSE_IDLE) {
			// 由底层统一 Win32 Tooltip 接管 HTML title 提示，阻止 Sciter 自带气泡重复弹出。
			return TRUE;
		}

		if ((p->cmd & SINKING) != 0 &&
			(mouseCommand == MOUSE_ENTER || mouseCommand == MOUSE_LEAVE ||
				mouseCommand == MOUSE_MOVE || mouseCommand == MOUSE_IDLE)) {
			UINT forcedCursorId = CURSOR_ARROW;
			if (self->_强制自定义拉伸光标(&forcedCursorId)) {
				p->cursor_type = forcedCursorId;
				return TRUE;
			}
		}

		// 不要在捕获阶段改写 textarea 属性。Sciter 5 在处理按下位置前若收到
		// DOM 属性变更，会重建多行编辑器并把内部滚动位置归零，后续点击坐标
		// 也会按回顶后的内容解释。等引擎完成选择后再同步属性，仍赶在绘制前生效。
		if ((p->cmd & SINKING) == 0 &&
			(mouseCommand == MOUSE_UP || mouseCommand == MOUSE_DCLICK ||
			(mouseCommand == MOUSE_MOVE && (p->button_state & MAIN_MOUSE_BUTTON) != 0))) {
			_同步文本选区光标(p->target, false);
			return FALSE;
		}

		// 滚轮完全交给补丁 DLL；应用层不查找容器、不累计目标、不拦截事件。
		return FALSE;
	}

	// 按当前鼠标位置查询用户定义的原生拉伸区，并强制对应光标。
	bool _强制自定义拉伸光标(UINT* sciterCursorId)
	{
		_设置Sciter内部光标屏蔽(false);
		if (!hwnd || _shadowMargin <= 0 || IsZoomed(hwnd) || (_isDragging && _dragIsMove)) return false;
		if (!_允许窗口边缘拉伸(hwnd)) return false;

		POINT pt = {};
		if (!GetCursorPos(&pt)) return false;

		可空<char> hit = _查询自定义拉伸命中(pt);
		if (hit == nil) return false;

		return _应用拉伸光标((char)hit, sciterCursorId);
	}

	static bool _读取Sciter页面背景色(HWND hwnd, COLORREF& outColor)
	{
		if (!g_sapi || !hwnd) return false;
		static constexpr wchar_t kScript[] =
			L"(()=>{let c=document.body?.style.colorOf('background-color');"
			L"if(c&&c.a>0)return c;c=document.style.colorOf('background-color');return c&&c.a>0?c:null})()";
		VALUE val = {};
		g_sapi->ValueInit(&val);
		bool ok = false;
		if (g_sapi->SciterEval(hwnd, kScript, (UINT)(sizeof(kScript) / sizeof(wchar_t) - 1), &val) && val.t == T_COLOR) {
			INT tbgr = 0;
			if (g_sapi->ValueIntData(&val, &tbgr) == HV_OK && (((unsigned)tbgr >> 24) & 0xFF) < 255) {
				outColor = (COLORREF)((unsigned)tbgr & 0x00FFFFFFu);
				ok = true;
			}
		}
		g_sapi->ValueClear(&val);
		return ok;
	}

	HWND _tooltipHwnd = NULL;
	HELEMENT _hoverTitleEl = NULL;
	POINT _hoverClientPt = { -1, -1 };
	bool _hoverTimerActive = false;
	bool _tooltipVisible = false;
	bool _mouseLeaveTracked = false;

	static HELEMENT _查找标题提示元素(HWND targetHwnd, POINT clientPt, wchar_t* outBuf, size_t outCap)
	{
		if (outBuf && outCap > 0) outBuf[0] = L'\0';
		if (!g_sapi || !targetHwnd) return NULL;

		HELEMENT cur = NULL;
		if (g_sapi->SciterFindElement(targetHwnd, clientPt, &cur) != SCDOM_OK || !cur) {
			return NULL;
		}

		struct AttrCtx { wchar_t* buf; size_t cap; bool found; };
		for (int depth = 0; cur && depth < 32; ++depth) {
			AttrCtx ctx = { outBuf, outCap, false };
			if (g_sapi->SciterGetAttributeByNameCB(cur, "title",
				[](LPCWSTR text, UINT len, LPVOID param) {
				auto* c = reinterpret_cast<AttrCtx*>(param);
				if (text && len > 0) {
					c->found = true;
					if (c->buf && c->cap > 1) {
						size_t copyLen = len < (c->cap - 1) ? len : (c->cap - 1);
						memcpy(c->buf, text, copyLen * sizeof(wchar_t));
						c->buf[copyLen] = L'\0';
					}
				}
			}, &ctx) == SCDOM_OK && ctx.found) {
				return cur;
			}
			HELEMENT parent = NULL;
			if (g_sapi->SciterGetParentElement(cur, &parent) != SCDOM_OK || !parent || parent == cur) {
				break;
			}
			cur = parent;
		}
		return NULL;
	}

	void _隐藏悬停提示(bool killTimer = true)
	{
		if (killTimer && _hoverTimerActive && hwnd) {
			KillTimer(hwnd, TIMER_BE_TOOLTIP);
			_hoverTimerActive = false;
		}
		if (_tooltipVisible && _tooltipHwnd && hwnd) {
			TTTOOLINFOW ti = {};
			ti.cbSize = TTTOOLINFOW_V1_SIZE;
			ti.hwnd = hwnd;
			ti.uId = (UINT_PTR)hwnd;
			SendMessageW(_tooltipHwnd, TTM_TRACKACTIVATE, FALSE, (LPARAM)&ti);
		}
		_tooltipVisible = false;
		_hoverTitleEl = NULL;
	}

	void _重置悬停提示计时(POINT clientPt)
	{
		if (!hwnd) return;
		if (_tooltipVisible) {
			HELEMENT curEl = _查找标题提示元素(hwnd, clientPt, nullptr, 0);
			if (curEl && curEl == _hoverTitleEl) {
				return;
			}
			_隐藏悬停提示(true);
		}

		int dx = clientPt.x - _hoverClientPt.x;
		int dy = clientPt.y - _hoverClientPt.y;
		if (_hoverTimerActive && dx >= -2 && dx <= 2 && dy >= -2 && dy <= 2) {
			return;
		}
		_hoverClientPt = clientPt;
		SetTimer(hwnd, TIMER_BE_TOOLTIP, 420, NULL);
		_hoverTimerActive = true;
	}

	void _弹出悬停提示()
	{
		if (_hoverTimerActive && hwnd) {
			KillTimer(hwnd, TIMER_BE_TOOLTIP);
			_hoverTimerActive = false;
		}
		if (!hwnd || !IsWindowVisible(hwnd)) return;
		if (GetForegroundWindow() != hwnd && GetActiveWindow() != hwnd) return;
		if ((GetKeyState(VK_LBUTTON) & 0x8000) || (GetKeyState(VK_RBUTTON) & 0x8000)) return;

		POINT screenPt = {};
		if (!GetCursorPos(&screenPt)) return;
		POINT clientPt = screenPt;
		ScreenToClient(hwnd, &clientPt);
		RECT rc = {};
		if (!GetClientRect(hwnd, &rc) || !PtInRect(&rc, clientPt)) return;

		wchar_t tipText[512] = {};
		HELEMENT matchedEl = _查找标题提示元素(hwnd, clientPt, tipText, _countof(tipText));
		if (!matchedEl || !tipText[0]) {
			_隐藏悬停提示(false);
			return;
		}

		if (!_tooltipHwnd) {
			INITCOMMONCONTROLSEX icce = { sizeof(icce), ICC_WIN95_CLASSES };
			InitCommonControlsEx(&icce);
			_tooltipHwnd = CreateWindowExW(
				WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
				TOOLTIPS_CLASSW, NULL,
				WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
				CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
				hwnd, NULL, GetModuleHandleW(NULL), NULL);
			if (!_tooltipHwnd) return;
			SendMessageW(_tooltipHwnd, TTM_SETMAXTIPWIDTH, 0, 480);

			TTTOOLINFOW ti = {};
			ti.cbSize = TTTOOLINFOW_V1_SIZE;
			ti.uFlags = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
			ti.hwnd = hwnd;
			ti.uId = (UINT_PTR)hwnd;
			ti.lpszText = const_cast<LPWSTR>(L"");
			SendMessageW(_tooltipHwnd, TTM_ADDTOOLW, 0, (LPARAM)&ti);
		}

		TTTOOLINFOW ti = {};
		ti.cbSize = TTTOOLINFOW_V1_SIZE;
		ti.uFlags = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
		ti.hwnd = hwnd;
		ti.uId = (UINT_PTR)hwnd;
		ti.lpszText = tipText;
		SendMessageW(_tooltipHwnd, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
		SendMessageW(_tooltipHwnd, TTM_TRACKPOSITION, 0, (LPARAM)MAKELONG(screenPt.x + 12, screenPt.y + 20));
		SendMessageW(_tooltipHwnd, TTM_TRACKACTIVATE, TRUE, (LPARAM)&ti);

		_hoverTitleEl = matchedEl;
		_tooltipVisible = true;
	}

	void _销毁悬停提示()
	{
		_隐藏悬停提示(true);
		if (_tooltipHwnd) {
			DestroyWindow(_tooltipHwnd);
			_tooltipHwnd = NULL;
		}
		_mouseLeaveTracked = false;
	}
};

void SciterDom::嵌入原生控件(c_StrX 选择器, HWND childHwnd)
{
	HELEMENT found = NULL;
	StrA selector = 选择器;
	_st->_支持Win32子控件();
	g_sapi->SciterSelectElements(ctx, selector, [](HELEMENT he, LPVOID param)
	{
		*(HELEMENT*)param = he;
		return TRUE;
	}, &found);
	if (found && g_sapi) g_sapi->SciterAttachHwndToElement(found, childHwnd);
}

void SciterDom::浏览(c_StrU8 路径, bool 相对url目录)
{
	if (!路径) {
		(StrU8&)路径 = 取页面地址();
	}
	StrA url = 格式化文本("'%s'", 子文本替换(路径, "\\", "/"));
	if (相对url目录) url = "document.url("+url+")";
	bool p = 执行JS脚本("(function(u){var p=document.parentElement;if(p)p.src=u; \
		else Window.this.load(u); return p==null})("+url+")");
	if (p && _st)*this = _st->取文档模型();
}
