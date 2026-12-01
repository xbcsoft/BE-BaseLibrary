#include <BEWin32UI/runtime.h>
#include <SciterUI/SciterUI.h>
#include "窗口\窗口_内外均增强.h"
#include "窗口\窗口_含内滚动条.h"

int main(int nCShow = SW_SHOWNORMAL, char** argvec = nullptr)
{
	全局初始化配置(GetModuleHandle(0), true);
	SciterUI::全局初始化();

	窗口_内外均增强.初显(nCShow).载入();
	窗口_含内滚动条.初显(nCShow).载入();
	return Win32消息循环();
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPTSTR, int nCShow)
{
	return main(nCShow);
}