#include <BEMod.h>

struct __启动窗口 : 窗口
{
	SciterDom dom;
	UINT_PTR timerId = 0;

	void 事件_创建本体()
	{
		SciterUI::全局初始化();
		SciterUI::引擎参数 cs;
		cs.文件_html = "index.html";
		st.绑定(cs, this);
		dom = st.取文档模型();
	}
	void 事件_创建完毕()
	{
		// 注入 4 个供前端调用的 C++ 原生能力函数
		dom.注入JS函数("getSysInfo", [this](SciterObj& arg) -> SciterObj {
			StrA sysName, ntVer;
			int buildVer = 取系统版本(sysName, ntVer);
			StrU8 result = sprintF("%s (NT %s, Build %d)", (char*)sysName, (char*)ntVer, buildVer);
			return result;
		});

		dom.注入JS函数("nativeMsgBox", [this](SciterObj& arg) -> SciterObj {
			信息框("这是来自 C++ 宿主的原生 Win32 消息框！", "原生交互演示", MB_OK | MB_ICONINFORMATION);
			return "已弹出原生消息框并确认";
		});

		dom.注入JS函数("openFileDialog", [this](SciterObj& arg) -> SciterObj {
			StrA filePath = 文件对话框_打开("选择文件", "所有文件(*.*)|*.*|文本文件(*.txt)|*.txt", 0, "", true, 窗口句柄);
			if (filePath.len() == 0) {
				return SciterObj("已取消文件选择");
			}
			StrU8 msg = "已选择文件: " + filePath;
			return msg;
		});

		dom.注入JS函数("toggleTopmost", [this](SciterObj& arg) -> SciterObj {
			总在最前_(!总在最前);
			if (总在最前) {
				return "置顶状态: 已开启 (总在最前)";
			} else {
				return "置顶状态: 已关闭";
			}
		});

		dom.注入JS函数("captureScreen", [this](SciterObj& arg) -> SciterObj {
			保存截图到文件();
			return "已触发完整截屏 (Ctrl+Shift+P)";
		});

		// 启动独立无句柄定时器（避免 SciterProcND 吞掉窗口 WM_TIMER 消息）
		timerId = SetTimer(NULL, 0, 1000, [](HWND, UINT, UINT_PTR, DWORD) {
			if (!_启动窗口.窗口句柄) return;
			SYSTEMTIME st;
			GetLocalTime(&st);
			StrU8 timeStr = sprintF("%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
			_启动窗口.dom.调用JS函数("updateClock", timeStr);
		});
	}

	void 事件_尺寸被改变()
	{
		StrU8 sizeStr = sprintF("%d × %d", (int)宽度, (int)高度);
		dom.调用JS函数("updateWindowSize", sizeStr);
	}

	void 事件_将被销毁()
	{
		if (timerId) {
			KillTimer(NULL, timerId);
			timerId = 0;
		}
	}

	bool 保存截图到文件()
	{
		StrX filename = sprintF("screenshot_%I64u.png", GetTickCount64());
		StrA fullPath = 取运行目录() + "\\" + filename;
		Bytes png = dom.保存截图(空, true);
		if (png && 写到文件(fullPath, png)) {
			信息框("已成功保存网页完整截图！\n文件名：" + fullPath, "提示", MB_OK | MB_ICONINFORMATION);
			return true;
		} else {
			信息框("保存网页截图失败！", "错误", MB_OK | MB_ICONERROR);
			return false;
		}
	}

	/**若要同时获取控制键的状态可调 控制键_是否被下()
	 * @param key
	 */
	bool 通用事件_按下某键(BYTE key)
	{
		if (key == 'P' && 控制键_是否按下(VK_CONTROL) && 控制键_是否按下(VK_SHIFT)) {
			保存截图到文件();
		}
		return true;
	}

#pragma region 组件成员
	struct _st :SciterUI {
		/** DWM 原生边框模式下自定义窗口外围拉伸热区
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
		可空<char> 事件_窗口外围被拉伸(int x, int y, int w, int h, bool inLeft, bool inRight, bool inTop, bool inBottom, bool inCornerLeft, bool inCornerRight, bool inCornerTop, bool inCornerBottom)
		{
			// 【示范】：DWM 原生边框 + 右侧含内滚动条的差异化数值配置
			// 左/底无滚动条可适当向内放大；右侧仅保留外延隐形边框宽度（约 7px），避免抢占右侧 8dip 滚动条；
			// 顶部无外延框且紧邻标题栏按钮，维持 4px 窄热区。
			int leftMargin = dpi(12);       // 左侧放大至 12px（约 7px 外延 + 5px 内侧）
			int rightMargin = dpi(7);       // 右侧保持 7px（不侵入客户区右侧滚动条）
			int topMargin = dpi(4);         // 顶部保持 4px 窄热区
			int bottomMargin = dpi(12);     // 底部放大至 12px（约 7px 外延 + 5px 内侧）
			int topCornerW = dpi(15);       // 顶角横向热区 15px
			int topCornerH = dpi(8);        // 顶角纵向热区 8px（避免误触右上角关闭按钮）
			int bottomCornerSize = dpi(18); // 底角斜向大热区扩展为 18x18px

			// 1. 优先判定四个角
			if (x >= 0 && x < topCornerW && y >= 0 && y < topCornerH)
				return (char)HTTOPLEFT;
			if (x >= w - topCornerW && x < w && y >= 0 && y < topCornerH)
				return (char)HTTOPRIGHT;
			if (x >= 0 && x < bottomCornerSize && y >= h - bottomCornerSize && y < h)
				return (char)HTBOTTOMLEFT;
			if (x >= w - bottomCornerSize && x < w && y >= h - bottomCornerSize && y < h)
				return (char)HTBOTTOMRIGHT;

			// 2. 判定四条边
			if (x >= 0 && x < leftMargin)
				return (char)HTLEFT;
			if (x >= w - rightMargin && x < w)
				return (char)HTRIGHT;
			if (y >= 0 && y < topMargin)
				return (char)HTTOP;
			if (y >= h - bottomMargin && y < h)
				return (char)HTBOTTOM;

			// 3. 其余内部区域返回 nil，交由客户区/滚动条正常响应
			return nil;
		}
	} st;
#pragma endregion
	void 载入(窗口* 父窗 = 0, bool 模态 = 0);
	void 完毕(bool 模态 = 0);
} _启动窗口;
