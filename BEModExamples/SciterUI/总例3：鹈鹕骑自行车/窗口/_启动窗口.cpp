#include <BEMod.h>

struct __启动窗口 : 窗口
{
	void 事件_创建完毕()
	{
		dom = st.取文档模型();
	}

	bool 通用事件_放开某键(BYTE key)
	{
		if (key==VK_F5) {
			dom.浏览(取当前目录()+"\\index.html");
		}
		return true;
	}

#pragma region 组件成员
	struct _st :SciterUI {

	} st;
	SciterDom dom;
#pragma endregion
	void 载入(窗口* 父窗 = 0, bool 模态 = 0);
	void 完毕(bool 模态 = 0);
} _启动窗口;