#pragma once
class 容器类;

class 组件基类
{
public:
	struct 参数 {
		float 左边;
		float 顶边;
		float 宽度;
		float 高度;
	};
	virtual ~组件基类() = default;
	//注意：析构函数内部若调到下方 组件基类::销毁()，并不会多态到派生类的销毁()
	//C++有个比较恶心的设定陷阱那就是析构函数中所调用的任何虚函数它一定都是本级类中
	//所以白易的解决方案在派生类的[创建]中采用 _子入父列表() 后能够多态调用销毁方法而安全delete

	virtual bool 销毁(bool 同步 = false);

	容器类* 父容器 = 0;

protected:
	void _子入父列表(bool 静态组件不入父 = true);
};
