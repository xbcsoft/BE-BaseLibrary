#pragma once
#include "组件基类.h"
#include "窗口.h"

class 时钟 : public 组件基类
{
public:
	struct 参数 :组件基类::参数 {
		int 时钟周期 = 0;
	} static _df;

	bool 创建(const 参数& cs, 容器类* 父容器 = NULL);
	bool 销毁(bool 同步 = false) override;

	void 时钟周期_(int 周期);

private:
	static void CALLBACK _TimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime);
public:
	virtual void 事件_周期事件();

	//C++有个比较恶心的设定陷阱那就是析构函数中所调用的任何虚函数它一定都是本级类中
	//~时钟() { 销毁(true); } 子类这里可以不写析构的前提是必须实现 销毁() 方法，
	//且必须还在 创建() 中调用 _子入父列表();
	//由父容器销毁时它里边会再自动调用真正多态的 销毁(true); 而后遍历子组件进行各自delete
	//当然子组件也未必定义销毁/析构方法，只要每个成员都符合RAII在父容器delete时会自动析构

public:
	int 时钟周期 = 0;
};
