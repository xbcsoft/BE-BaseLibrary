#include "../_启动窗口.h"

void __启动窗口::载入(窗口* 父窗, bool 模态)
{
	if (窗口句柄)return;
	窗口::参数 cs{};
	cs.边框 = 窗口边框::普通可调边框;
	//cs.边框 = 窗口边框::普通固定边框;
	cs.最大化按钮 = 1;
	cs.最小化按钮 = 1;
	窗口::创建(cs);

	//按钮1.创建({ 200, 100, 50, 30 }, this);

	this->完毕(模态);
}

void __启动窗口::完毕(bool 模态)
{
	SciterUI::参数 cs;
	cs.文件_html = "index.html";
	st.绑定(cs, this);
	窗口::完毕(模态);
}