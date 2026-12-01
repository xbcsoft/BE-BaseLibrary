#include "../_启动窗口.h"

void __启动窗口::载入(窗口* 父窗, bool 模态)
{
	if (窗口句柄)return;

	窗口::参数 cs{ 0, 0, 500, 400 };
	//提供原生能力的支持！注意只有改为普通可调的边框后才能进行拉伸
	cs.最大化按钮 = true; //提供双击标题栏自动最大化
	cs.最小化按钮 = true; //提供任务栏可进行最小化
	cs.边框 = 窗口边框::普通可调边框;
	窗口::创建(cs);

	主菜单.创建(this);
	主菜单.添加项(1001, L"浏览html(&O)");

	this->完毕(模态);
}

void __启动窗口::完毕(bool 模态)
{
	SciterUI::引擎参数 cs;
	//本工程已将启动目录设置为$(ProjectDir)\out

#ifdef _DEBUG
	cs.文件_html = "编辑框.html";
#else
	cs.内存_html = R"(<html><meta charset='UTF-8'><body>
		<center>可拖放sciter-html文件进来</center>
		<center>按F5可进行页面刷新，F12调出开发者工具</center>
		<br>源码存在: BEModExamples\SciterUI\MahApps.Metro\@可复用组件拆分
		</body></html>
	)";
	g_sapi->SciterSetOption(NULL, SCITER_SET_SCRIPT_RUNTIME_FEATURES,
		ALLOW_FILE_IO | ALLOW_SOCKET_IO | ALLOW_EVAL | ALLOW_SYSINFO);
	g_sapi->SciterSetOption(NULL, SCITER_SET_DEBUG_MODE, TRUE);
#endif // _DEBUG

	st.绑定(cs, this);
	dom = st.取文档模型();
	窗口::完毕(模态);
}
