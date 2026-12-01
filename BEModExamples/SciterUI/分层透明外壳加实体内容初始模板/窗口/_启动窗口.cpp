#include <BEMod.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")

//前三种模式已被正式写进白易管理启动器的初始模板中
//虽然层叠透明没法直接嵌入子窗口，但可以通过Windows的拥有者窗口来做附属独立窗口
//（这样不需要刻意维护Z次序状态同步，而且好处是外层可自定义透明，内层有性能最佳的实体），
//
//但有个缺点就是若依旧采用系统DWM动画最大最小化其窗口外层(边框)会不容易跟随
//（如果不加定时器限制则直接先边框显示然后再显示出窗口本体，现在这个方案是延迟一定毫秒后再把边框显示出来，做法上确实不够理想），
//不过，若不需要DWM动画直接显示的话效果最佳（QQTim的这个窗口其实就没让DWM参与动效——也算是知道他们的苦衷了）
//
// ============================================================================
// 现在这个具体方案D（Owned Window 拥有者模式）：
//   一个用来画不规则阴影，一个用来显示不需要透明的主体窗口（这个透明指透过多个窗口表面）
//   1. 主窗口（index.html, window-frame="solid"）不启用 WS_EX_LAYERED，原生 Direct2D 渲染
//   2. 阴影窗口（shadow.html, window-frame="transparent"）作为主窗口的 Owned Window：
//      - 系统自动管理任务栏单图标与第三方窗口 Z 序分组，无需手动维护 Z 序或 ITaskbarList
//      - 关闭阴影窗自身的 DWM 过渡动画，并在最大化/还原动画期间自动退避
//      - 不使用 SetWindowRgn 强行裁剪分层表面，彻底避免与动画错位
//      - 从隐藏恢复显示时先使其可视并定位，再在可视状态下强制重绘提交透明分层位图
// ============================================================================
static WNDPROC g_D_oldProc = nullptr;
static HWND    g_D_shadowHwnd = nullptr;
static WNDPROC g_D_shadowOldProc = nullptr;
static bool    g_D_wasMinimized = false;
static bool    g_D_wasZoomed = false;
static bool    g_D_waitRestoreAnim = false;
static bool    g_D_inSizeMove = false;
static constexpr UINT_PTR D_TIMER_RESTORE_SHADOW = 0xBEE1;
static constexpr UINT     D_MIN_RESTORE_DELAY_MS = 200;
static constexpr UINT     D_ZOOM_RESTORE_DELAY_MS = 165;

static LRESULT CALLBACK D_ShadowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
	if (msg == WM_ERASEBKGND) return 1;
	if (msg == WM_STYLECHANGING && wp == GWL_EXSTYLE) {
		auto* ss = (STYLESTRUCT*)lp;
		if (ss) {
			ss->styleNew |= WS_EX_TOOLWINDOW;
			ss->styleNew &= ~WS_EX_APPWINDOW;
		}
	}
	BOOL handled = FALSE;
	LRESULT lr = SciterProcND(hwnd, msg, wp, lp, &handled);
	if (handled) return lr;
	return CallWindowProcW(g_D_shadowOldProc, hwnd, msg, wp, lp);
}

static void D_ForceShadowPaint()
{
	if (!g_D_shadowHwnd || !IsWindowVisible(g_D_shadowHwnd)) return;
	if (g_sapi) {
		HELEMENT root = NULL;
		if (g_sapi->SciterGetRootElement(g_D_shadowHwnd, &root) == SCDOM_OK && root) {
			g_sapi->SciterUpdateElement(root, TRUE);
		}
	}
	RedrawWindow(g_D_shadowHwnd, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
	SciterUpdateWindow(g_D_shadowHwnd);
}

static void D_SetShadowActive(bool active)
{
	if (!g_D_shadowHwnd || !g_sapi) return;
	HELEMENT root = NULL;
	if (g_sapi->SciterGetRootElement(g_D_shadowHwnd, &root) == SCDOM_OK && root) {
		g_sapi->SciterSetAttributeByName(root, "window-active", active ? L"" : nullptr);
		g_sapi->SciterUpdateElement(root, TRUE);
	}
	D_ForceShadowPaint();
}

static void D_SyncShadowRect(HWND ownerHwnd, int x, int y, int cx, int cy)
{
	if (!g_D_shadowHwnd || !IsWindow(ownerHwnd)) return;

	if (IsZoomed(ownerHwnd) || IsIconic(ownerHwnd) || !IsWindowVisible(ownerHwnd)) {
		if (IsWindowVisible(g_D_shadowHwnd)) {
			ShowWindow(g_D_shadowHwnd, SW_HIDE);
		}
		return;
	}

	// 最大化/最小化还原的 DWM 飞行动画期间暂不显示阴影框，等主窗口动画落位后再显现
	if (g_D_waitRestoreAnim) {
		if (IsWindowVisible(g_D_shadowHwnd)) {
			ShowWindow(g_D_shadowHwnd, SW_HIDE);
		}
		return;
	}

	const int margin = dpi(10);
	bool wasHidden = !IsWindowVisible(g_D_shadowHwnd);

	SetWindowPos(
		g_D_shadowHwnd,
		NULL,
		x - margin,
		y - margin,
		cx + margin * 2,
		cy + margin * 2,
		SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_SHOWWINDOW
	);

	// 当阴影窗刚从隐藏恢复显示时，必须在窗体已是可见状态后刷新激活态并强制提交分层位图，
	// 否则隐藏期间的重绘提交会被 Win32/Sciter 忽略导致再次还原后无阴影
	if (wasHidden) {
		bool isActive = (GetForegroundWindow() == ownerHwnd || GetActiveWindow() == ownerHwnd);
		D_SetShadowActive(isActive);
	} else {
		SciterUpdateWindow(g_D_shadowHwnd);
	}
}

static void D_SyncShadow(HWND ownerHwnd)
{
	if (!ownerHwnd || !IsWindow(ownerHwnd)) return;
	RECT rc = {};
	GetWindowRect(ownerHwnd, &rc);
	D_SyncShadowRect(ownerHwnd, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top);
}

static void D_ScheduleRestoreShadow(HWND hwnd, UINT delayMs, bool syncIfDisabled)
{
	ANIMATIONINFO ai = { sizeof(ai) };
	SystemParametersInfoW(SPI_GETANIMATION, sizeof(ai), &ai, 0);
	if (ai.iMinAnimate) {
		g_D_waitRestoreAnim = true;
		if (g_D_shadowHwnd) ShowWindow(g_D_shadowHwnd, SW_HIDE);
		SetTimer(hwnd, D_TIMER_RESTORE_SHADOW, delayMs, NULL);
	} else if (syncIfDisabled) {
		g_D_waitRestoreAnim = false;
		KillTimer(hwnd, D_TIMER_RESTORE_SHADOW);
		D_SyncShadow(hwnd);
	}
}

static void D_CreateShadowWindow(HWND ownerHwnd)
{
	WNDCLASSEXW wc = {};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = DefWindowProcW;
	wc.hInstance = GetModuleHandleW(NULL);
	wc.lpszClassName = L"BESciterShadowWindow";
	RegisterClassExW(&wc);

	// 将 hWndParent 设为 ownerHwnd，使其成为主窗口的所属窗口（Owned Window）
	g_D_shadowHwnd = CreateWindowExW(
		WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
		L"BESciterShadowWindow",
		L"",
		WS_POPUP,
		0, 0, 100, 100,
		ownerHwnd,
		NULL,
		GetModuleHandleW(NULL),
		NULL
	);

	BOOL forceDisabled = TRUE;
	DwmSetWindowAttribute(g_D_shadowHwnd, DWMWA_TRANSITIONS_FORCEDISABLED, &forceDisabled, sizeof(forceDisabled));

	g_D_shadowOldProc = (WNDPROC)SetWindowLongPtrW(g_D_shadowHwnd, GWLP_WNDPROC, (LONG_PTR)D_ShadowProc);
	SciterSetOption(g_D_shadowHwnd, SCITER_ALPHA_WINDOW, TRUE);
	BOOL handled = FALSE;
	SciterProcND(g_D_shadowHwnd, WM_CREATE, 0, 0, &handled);

	wchar_t absPath[MAX_PATH] = {};
	if (GetFullPathNameW(L"shadow.html", MAX_PATH, absPath, nullptr) > 0) {
		SciterLoadFile(g_D_shadowHwnd, absPath);
	} else {
		SciterLoadFile(g_D_shadowHwnd, L"shadow.html");
	}

	LONG_PTR exStyle = GetWindowLongPtrW(g_D_shadowHwnd, GWL_EXSTYLE);
	exStyle |= WS_EX_TOOLWINDOW;
	exStyle &= ~WS_EX_APPWINDOW;
	SetWindowLongPtrW(g_D_shadowHwnd, GWL_EXSTYLE, exStyle);

	D_SetShadowActive(true);
	D_SyncShadow(ownerHwnd);
}

static LRESULT CALLBACK D_FrameProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg) {
	case WM_NCCALCSIZE:
		if (wp) {
			if (IsZoomed(hwnd)) {
				auto* p = (NCCALCSIZE_PARAMS*)lp;
				int fx = GetSystemMetrics(SM_CXFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
				int fy = GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
				p->rgrc[0].left += fx; p->rgrc[0].right -= fx;
				p->rgrc[0].top += fy;  p->rgrc[0].bottom -= fy;
			}
			return 0;
		}
		break;
	case WM_NCACTIVATE:
		return DefWindowProcW(hwnd, msg, wp, -1);
	case WM_ACTIVATE: {
		bool active = (LOWORD(wp) != WA_INACTIVE);
		D_SetShadowActive(active);
		if (active && g_D_shadowHwnd && IsWindowVisible(hwnd) && !IsIconic(hwnd) && !IsZoomed(hwnd)) {
			// 主窗口被激活时，确保阴影窗口显示并紧随主窗口之后
			D_SyncShadow(hwnd);
		}
		break;
	}
	case WM_SIZE: {
		if (wp == SIZE_MINIMIZED) {
			g_D_wasMinimized = true;
			g_D_waitRestoreAnim = false;
			KillTimer(hwnd, D_TIMER_RESTORE_SHADOW);
			if (g_D_shadowHwnd) ShowWindow(g_D_shadowHwnd, SW_HIDE);
		} else if (wp == SIZE_MAXIMIZED) {
			g_D_wasMinimized = false;
			g_D_wasZoomed = true;
			g_D_waitRestoreAnim = false;
			KillTimer(hwnd, D_TIMER_RESTORE_SHADOW);
			if (g_D_shadowHwnd) ShowWindow(g_D_shadowHwnd, SW_HIDE);
		} else if (wp == SIZE_RESTORED) {
			bool fromMin = g_D_wasMinimized;
			bool fromZoom = g_D_wasZoomed;
			g_D_wasMinimized = false;
			g_D_wasZoomed = false;
			if (fromMin) {
				D_ScheduleRestoreShadow(hwnd, D_MIN_RESTORE_DELAY_MS, true);
			} else if (fromZoom && !g_D_inSizeMove) {
				D_ScheduleRestoreShadow(hwnd, D_ZOOM_RESTORE_DELAY_MS, true);
			} else {
				g_D_waitRestoreAnim = false;
				KillTimer(hwnd, D_TIMER_RESTORE_SHADOW);
				D_SyncShadow(hwnd);
			}
		}
		break;
	}
	case WM_TIMER: {
		if (wp == D_TIMER_RESTORE_SHADOW) {
			KillTimer(hwnd, D_TIMER_RESTORE_SHADOW);
			g_D_waitRestoreAnim = false;
			D_SyncShadow(hwnd);
			return 0;
		}
		break;
	}
	case WM_ENTERSIZEMOVE: {
		g_D_inSizeMove = true;
		if (g_D_waitRestoreAnim) {
			KillTimer(hwnd, D_TIMER_RESTORE_SHADOW);
			g_D_waitRestoreAnim = false;
			D_SyncShadow(hwnd);
		}
		break;
	}
	case WM_EXITSIZEMOVE: {
		g_D_inSizeMove = false;
		break;
	}
	case WM_SIZING: {
		auto* prc = (RECT*)lp;
		if (prc && IsWindowVisible(hwnd) && !IsIconic(hwnd) && !IsZoomed(hwnd)) {
			D_SyncShadowRect(hwnd, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top);
		}
		break;
	}
	case WM_WINDOWPOSCHANGING: {
		auto* pwp = (WINDOWPOS*)lp;
		if (!(pwp->flags & SWP_NOSIZE) || !(pwp->flags & SWP_NOMOVE)) {
			if (IsWindowVisible(hwnd) && !IsIconic(hwnd) && !IsZoomed(hwnd) && !g_D_wasZoomed && !g_D_waitRestoreAnim) {
				RECT rc = {};
				GetWindowRect(hwnd, &rc);
				int tx = (pwp->flags & SWP_NOMOVE) ? rc.left : pwp->x;
				int ty = (pwp->flags & SWP_NOMOVE) ? rc.top : pwp->y;
				int tw = (pwp->flags & SWP_NOSIZE) ? (rc.right - rc.left) : pwp->cx;
				int th = (pwp->flags & SWP_NOSIZE) ? (rc.bottom - rc.top) : pwp->cy;
				D_SyncShadowRect(hwnd, tx, ty, tw, th);
			}
		}
		break;
	}
	case WM_WINDOWPOSCHANGED: {
		LRESULT r = CallWindowProcW(g_D_oldProc, hwnd, msg, wp, lp);
		D_SyncShadow(hwnd);
		return r;
	}
	case WM_SYSCOMMAND: {
		WORD cmd = (WORD)(wp & 0xFFF0);
		if (cmd == SC_MINIMIZE) {
			g_D_wasMinimized = true;
			g_D_waitRestoreAnim = false;
			KillTimer(hwnd, D_TIMER_RESTORE_SHADOW);
			if (g_D_shadowHwnd) ShowWindow(g_D_shadowHwnd, SW_HIDE);
		} else if (cmd == SC_MAXIMIZE) {
			g_D_wasMinimized = false;
			g_D_wasZoomed = true;
			g_D_waitRestoreAnim = false;
			KillTimer(hwnd, D_TIMER_RESTORE_SHADOW);
			if (g_D_shadowHwnd) ShowWindow(g_D_shadowHwnd, SW_HIDE);
		} else if (cmd == SC_RESTORE && IsIconic(hwnd)) {
			D_ScheduleRestoreShadow(hwnd, D_MIN_RESTORE_DELAY_MS, false);
		} else if (cmd == SC_RESTORE && IsZoomed(hwnd)) {
			D_ScheduleRestoreShadow(hwnd, D_ZOOM_RESTORE_DELAY_MS, false);
		}
		break;
	}
	case WM_QUERYOPEN: {
		D_ScheduleRestoreShadow(hwnd, D_MIN_RESTORE_DELAY_MS, false);
		break;
	}
	case WM_SHOWWINDOW:
		if (!wp && g_D_shadowHwnd) {
			ShowWindow(g_D_shadowHwnd, SW_HIDE);
		}
		break;
	case WM_DESTROY:
		KillTimer(hwnd, D_TIMER_RESTORE_SHADOW);
		if (g_D_shadowHwnd) {
			DestroyWindow(g_D_shadowHwnd);
			g_D_shadowHwnd = nullptr;
		}
		break;
	case WM_NCLBUTTONDOWN: {
		if (IsZoomed(hwnd) && wp == HTCLOSE) {
			PostMessageW(hwnd, WM_CLOSE, 0, 0);
			return 0;
		}
		break;
	}
	case WM_NCHITTEST: {
		if (IsZoomed(hwnd)) {
			POINT screenPoint = { (short)LOWORD(lp), (short)HIWORD(lp) };
			MONITORINFO monitorInfo = { sizeof(monitorInfo) };
			HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);

			// 最大化时屏幕最顶部 (y == rcWork.top) 恰好位于 DOM 边界上，
			// 向内容区探测 1 个物理像素直接请 Sciter 引擎识别。
			// 若右上角命中关闭按钮则返回 HTCLOSE，其余交给下方映射为 HTCAPTION。
			if (GetMonitorInfoW(monitor, &monitorInfo) &&
				screenPoint.y == monitorInfo.rcWork.top) {
				LPARAM probeLparam = MAKELPARAM(screenPoint.x, monitorInfo.rcWork.top + 1);
				BOOL probeHandled = FALSE;
				LRESULT probeLr = SciterProcND(hwnd, msg, wp, probeLparam, &probeHandled);
				if (probeHandled && probeLr == HTCLOSE) {
					return HTCLOSE;
				}
			}

			BOOL handled = FALSE;
			LRESULT lr = SciterProcND(hwnd, msg, wp, lp, &handled);
			if (handled) {
				switch (lr) {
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
				return lr;
			}
			return HTCLIENT;
		}
		RECT rc; GetWindowRect(hwnd, &rc);
		int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
		int b = dpi(6);
		bool L = x < rc.left + b, R = x >= rc.right - b;
		bool T = y < rc.top + b, B = y >= rc.bottom - b;
		if (T && L) return HTTOPLEFT;
		if (T && R) return HTTOPRIGHT;
		if (B && L) return HTBOTTOMLEFT;
		if (B && R) return HTBOTTOMRIGHT;
		if (L) return HTLEFT;
		if (R) return HTRIGHT;
		if (T) return HTTOP;
		if (B) return HTBOTTOM;
		break;
	}
	}
	return CallWindowProcW(g_D_oldProc, hwnd, msg, wp, lp);
}

struct __启动窗口 : 窗口
{
	void 事件_创建完毕()
	{
		g_D_oldProc = (WNDPROC)SetWindowLongPtrW(窗口句柄, GWLP_WNDPROC, (LONG_PTR)D_FrameProc);
		SetWindowPos(窗口句柄, NULL, 0, 0, 0, 0,
			SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

		D_CreateShadowWindow(窗口句柄);
	}
	
#pragma region 组件成员
	struct _st :SciterUI {

	} st;
#pragma endregion
	void 载入(窗口* 父窗 = 0, bool 模态 = 0);
	void 完毕(bool 模态 = 0);
} _启动窗口;
