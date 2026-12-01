#include "../BEWin32UI.h"

struct __启动窗口 : 窗口
{
	void 事件_创建完毕()
	{

	}

	void _按钮1_被单击()
	{
		//信息框(到数值(编辑框1.内容) + 到数值(编辑框2.内容));
	}

#pragma region 组件成员

#pragma endregion
	void 载入(窗口* 父窗 = 0, bool 模态 = 0);
	void 完毕(bool 模态 = 0);
} _启动窗口;