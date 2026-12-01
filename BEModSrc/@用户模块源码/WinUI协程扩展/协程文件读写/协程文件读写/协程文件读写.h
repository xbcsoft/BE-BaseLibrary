#pragma once
/**@ModuleTitle: 协程文件读写
*  @version:     1.0
*  @platform:    win32(x86|x64)
*  @compiler:    msvc141
*  @author:      
*  @datetime:    2026-11-19
*  @description: 基于Fiberbe单线程UI协程与Win32重叠I/O(ReadFileEx/WriteFileEx + APC)的非阻塞文件读写模块
*/
#include "stdafx.h"
namespace 协程 {
/**协程异步文件读写类（面向Fiberbe单线程UI协程，接口风格对齐 BEWin32Base::文件读写）
 */
class 文件读写
{
public:
	bool 必须存在 = true;
	HANDLE hFile = 0;

	文件读写(bool 必须存在 = true);

	文件读写(const 文件读写&) = delete;
	文件读写& operator=(const 文件读写&) = delete;

	文件读写(文件读写&& other) noexcept;
	文件读写& operator=(文件读写&& other) noexcept;

	/**打开文件（异步重叠模式 FILE_FLAG_OVERLAPPED）
	 * @param 文件名 文件路径
	 * @param 打开方式=3 1读，2写，3读写
	 * @param 共享方式=3 0不共享，1允许别的进程读，2允许别的进程写，3=1+2
	 * @return 成功返回true，失败返回false
	 */
	bool 打开文件(c_StrX 文件名, int 打开方式 = 3, int 共享方式 = 3);

	int64 获取当前位置();

	int64 取文件大小();

	/**移动读写位置
	 * @param 起始位置=0 0=开头，1=当前，2=结尾
	 * @param 移动距离=0
	 * @return
	 */
	bool 移动读写位置(int 起始位置 = 0, int64 移动距离 = 0);

	/**协程异步读入字节集
	 * @param 读入长度=0 为<=0时读取从当前位置到文件末尾的全部数据
	 * @param 是否不偏移=false 默认false，读取后自动向后移动实际读入的字节数
	 * @return 读取到的字节集，失败或到达文件尾返回空字节集
	 */
	Bytes 读入字节集(int64 读入长度 = 0, bool 是否不偏移 = false);

	/**协程异步写出字节集
	 * @param 文件数据 欲写入的字节集数据
	 * @param 是否不偏移=false 默认false，写出后自动向后移动实际写出的字节数
	 * @return 成功返回true，失败返回false
	 */
	bool 写出字节集(c_Bytes 文件数据, bool 是否不偏移 = false);

	bool 关闭文件();

	bool 当前位置截断文件();

	/**从当前位置开始删除指定数量的字节
	 * @param 删的字节数
	 * @return
	 */
	bool 删除字节集(int64 删的字节数);

	bool 文件扩容(int64 扩容大小);

	~文件读写();
};

/**协程异步读入整个文件
 * @param 文件路径 文件路径
 * @return 文件内容字节集，失败返回空字节集
 */
Bytes 读入文件(c_StrX 文件路径);

/**协程异步写出整个文件（不存在则创建，存在则覆盖截断）
 * @param 文件路径 文件路径
 * @param dat 欲写入的字节集数据
 * @return 成功返回true，失败返回false
 */
bool 写到文件(c_StrX 文件路径, c_Bytes dat);
}

