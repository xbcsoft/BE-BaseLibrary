/**@ModuleTitle: 协程文件读写
*  @version:     1.0
*  @platform:    win32(x86|x64)
*  @compiler:    msvc141
*  @author:      
*  @datetime:    2026-11-19
*  @description: 基于Fiberbe单线程UI协程与Win32重叠I/O(ReadFileEx/WriteFileEx + APC)的非阻塞文件读写模块
*/
#include "stdafx.h"

namespace {

struct 重叠上下文
{
	OVERLAPPED ovlp;
	协程句柄   hFiber;
	DWORD      bytesTransferred;
	DWORD      errorCode;
	bool       completed;
};

void CALLBACK _FileIOCompletionRoutine(DWORD dwErrorCode, DWORD dwNumberOfBytesTransfered, LPOVERLAPPED lpOverlapped)
{
	auto* ctx = (重叠上下文*)lpOverlapped;
	ctx->errorCode = dwErrorCode;
	ctx->bytesTransferred = dwNumberOfBytesTransfered;
	ctx->completed = true;
	if (ctx->hFiber && ctx->hFiber != UI_取主协程句柄()) {
		UI_协程切换(ctx->hFiber, true);
	}
}

inline bool _是否有效句柄(HANDLE hFile)
{
	return hFile != nullptr && hFile != INVALID_HANDLE_VALUE;
}

inline void _设置重叠偏移(OVERLAPPED& ovlp, int64 pos)
{
	uint64 uPos = (uint64)pos;
	ovlp.Offset = (DWORD)(uPos & 0xFFFFFFFFULL);
	ovlp.OffsetHigh = (DWORD)(uPos >> 32);
}

bool _等待重叠完成(重叠上下文& ctx)
{
	bool isMain = (ctx.hFiber == nullptr || ctx.hFiber == UI_取主协程句柄());
	while (!ctx.completed) {
		if (isMain) {
			SleepEx(INFINITE, TRUE);
		} else {
			UI_协程切换();
		}
	}
	return ctx.errorCode == 0 || ctx.errorCode == ERROR_HANDLE_EOF;
}

} // namespace

namespace 协程 {

/**协程异步文件读写类（面向Fiberbe单线程UI协程，接口风格对齐 BEWin32Base::文件读写）
 */
class EXP 文件读写
{
public:
	bool 必须存在 = true;
	HANDLE hFile = 0;

	文件读写(bool 必须存在 = true) : 必须存在(必须存在) {}

	文件读写(const 文件读写&) = delete;
	文件读写& operator=(const 文件读写&) = delete;

	文件读写(文件读写&& other) noexcept : 必须存在(other.必须存在), hFile(other.hFile) {
		other.hFile = 0;
	}
	文件读写& operator=(文件读写&& other) noexcept {
		if (this != &other) {
			关闭文件();
			必须存在 = other.必须存在;
			hFile = other.hFile;
			other.hFile = 0;
		}
		return *this;
	}

	/**打开文件（异步重叠模式 FILE_FLAG_OVERLAPPED）
	 * @param 文件名 文件路径
	 * @param 打开方式=3 1读，2写，3读写
	 * @param 共享方式=3 0不共享，1允许别的进程读，2允许别的进程写，3=1+2
	 * @return 成功返回true，失败返回false
	 */
	bool 打开文件(c_StrX 文件名, int 打开方式 = 3, int 共享方式 = 3) {
		if (_是否有效句柄(hFile)) 关闭文件();

		DWORD access = 0;
		switch (打开方式) {
		case 1:  access = GENERIC_READ; break;
		case 2:  access = GENERIC_WRITE; break;
		default: access = GENERIC_READ | GENERIC_WRITE; break;
		}

		DWORD share = 0;
		switch (共享方式) {
		case 0:  share = 0; break;
		case 1:  share = FILE_SHARE_READ; break;
		case 2:  share = FILE_SHARE_WRITE; break;
		default: share = FILE_SHARE_READ | FILE_SHARE_WRITE; break;
		}

		DWORD dwCreation = 必须存在 ? OPEN_EXISTING : OPEN_ALWAYS;
		HANDLE h = CreateFileW(文件名, access, share, NULL, dwCreation,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, NULL);
		if (h == INVALID_HANDLE_VALUE) {
			hFile = 0;
			return false;
		}
		hFile = h;
		return true;
	}

	int64 获取当前位置() {
		if (!_是否有效句柄(hFile)) return 0;
		LARGE_INTEGER offset = { 0 };
		LARGE_INTEGER newPos = { 0 };
		if (SetFilePointerEx(hFile, offset, &newPos, FILE_CURRENT)) {
			return newPos.QuadPart;
		}
		return 0;
	}

	int64 取文件大小() {
		if (!_是否有效句柄(hFile)) return 0;
		LARGE_INTEGER liSize = { 0 };
		if (GetFileSizeEx(hFile, &liSize)) {
			return liSize.QuadPart;
		}
		return 0;
	}

	/**移动读写位置
	 * @param 起始位置=0 0=开头，1=当前，2=结尾
	 * @param 移动距离=0
	 * @return
	 */
	bool 移动读写位置(int 起始位置 = 0, int64 移动距离 = 0) {
		if (!_是否有效句柄(hFile)) return false;

		DWORD moveMethod = FILE_BEGIN;
		if (起始位置 == 1) moveMethod = FILE_CURRENT;
		else if (起始位置 == 2) moveMethod = FILE_END;

		LARGE_INTEGER liDistance;
		liDistance.QuadPart = 移动距离;
		return SetFilePointerEx(hFile, liDistance, NULL, moveMethod) != FALSE;
	}

	/**协程异步读入字节集
	 * @param 读入长度=0 为<=0时读取从当前位置到文件末尾的全部数据
	 * @param 是否不偏移=false 默认false，读取后自动向后移动实际读入的字节数
	 * @return 读取到的字节集，失败或到达文件尾返回空字节集
	 */
	Bytes 读入字节集(int64 读入长度 = 0, bool 是否不偏移 = false) {
		if (!_是否有效句柄(hFile)) return Bytes();

		int64 startPos = 获取当前位置();
		if (读入长度 <= 0) {
			读入长度 = 取文件大小() - startPos;
		}
		if (读入长度 <= 0) return Bytes();

		size_t targetLen = (size_t)读入长度;
		Bytes 文件数据(targetLen);
		size_t totalRead = 0;
		constexpr size_t MAX_IO_CHUNK = 0x7FFF0000ULL;

		while (totalRead < targetLen) {
			size_t remain = targetLen - totalRead;
			DWORD chunkLen = (DWORD)(remain > MAX_IO_CHUNK ? MAX_IO_CHUNK : remain);

			重叠上下文 ctx = {};
			_设置重叠偏移(ctx.ovlp, startPos + (int64)totalRead);
			ctx.hFiber = UI_取当前协程句柄();

			if (!ReadFileEx(hFile, 文件数据.buf + totalRead, chunkLen, &ctx.ovlp, _FileIOCompletionRoutine)) {
				if (totalRead == 0) return Bytes();
				break;
			}
			if (!_等待重叠完成(ctx)) {
				if (totalRead == 0) return Bytes();
				break;
			}
			totalRead += ctx.bytesTransferred;
			if (ctx.bytesTransferred < chunkLen) {
				break;
			}
		}

		if (totalRead == 0) return Bytes();
		文件数据.size = totalRead;

		if (!是否不偏移) {
			移动读写位置(0, startPos + (int64)totalRead);
		}
		return 文件数据;
	}

	/**协程异步写出字节集
	 * @param 文件数据 欲写入的字节集数据
	 * @param 是否不偏移=false 默认false，写出后自动向后移动实际写出的字节数
	 * @return 成功返回true，失败返回false
	 */
	bool 写出字节集(c_Bytes 文件数据, bool 是否不偏移 = false) {
		if (!_是否有效句柄(hFile)) return false;
		if (!文件数据) return true;

		int64 startPos = 获取当前位置();
		size_t targetLen = 文件数据.size;
		size_t totalWritten = 0;
		constexpr size_t MAX_IO_CHUNK = 0x7FFF0000ULL;

		while (totalWritten < targetLen) {
			size_t remain = targetLen - totalWritten;
			DWORD chunkLen = (DWORD)(remain > MAX_IO_CHUNK ? MAX_IO_CHUNK : remain);

			重叠上下文 ctx = {};
			_设置重叠偏移(ctx.ovlp, startPos + (int64)totalWritten);
			ctx.hFiber = UI_取当前协程句柄();

			if (!WriteFileEx(hFile, 文件数据.buf + totalWritten, chunkLen, &ctx.ovlp, _FileIOCompletionRoutine)) {
				return false;
			}
			if (!_等待重叠完成(ctx)) {
				return false;
			}
			totalWritten += ctx.bytesTransferred;
			if (ctx.bytesTransferred == 0) {
				return false;
			}
		}

		if (!是否不偏移) {
			移动读写位置(0, startPos + (int64)totalWritten);
		}
		return true;
	}

	bool 关闭文件() {
		if (_是否有效句柄(hFile)) {
			BOOL r = CloseHandle(hFile);
			hFile = 0;
			return r != FALSE;
		}
		hFile = 0;
		return false;
	}

	bool 当前位置截断文件() {
		if (!_是否有效句柄(hFile)) return false;
		return SetEndOfFile(hFile) != FALSE;
	}

	/**从当前位置开始删除指定数量的字节
	 * @param 删的字节数
	 * @return
	 */
	bool 删除字节集(int64 删的字节数) {
		if (!_是否有效句柄(hFile) || 删的字节数 <= 0) return false;

		int64 oldPos = 获取当前位置();
		int64 fileLen = 取文件大小();
		if (oldPos >= fileLen) {
			return false;
		}

		int64 srcPos = oldPos + 删的字节数;
		if (srcPos >= fileLen) {
			移动读写位置(0, oldPos);
			return 当前位置截断文件();
		}

		int64 moveBytes = fileLen - srcPos;
		const int bufferSize = 65536;
		int64 currDst = oldPos;
		int64 currSrc = srcPos;

		while (moveBytes > 0) {
			int64 readLen = moveBytes > bufferSize ? bufferSize : moveBytes;

			移动读写位置(0, currSrc);
			Bytes dat = 读入字节集(readLen, true);
			if (!dat) break;

			移动读写位置(0, currDst);
			if (!写出字节集(dat, true)) {
				移动读写位置(0, oldPos);
				return false;
			}

			currSrc += (int64)dat.size;
			currDst += (int64)dat.size;
			moveBytes -= (int64)dat.size;
		}

		移动读写位置(0, currDst);
		当前位置截断文件();
		移动读写位置(0, oldPos);
		return true;
	}

	bool 文件扩容(int64 扩容大小) {
		if (!_是否有效句柄(hFile)) return false;
		if (!移动读写位置(2, 扩容大小)) return false;
		return SetEndOfFile(hFile) != FALSE;
	}

	~文件读写() {
		关闭文件();
	}
};

/**协程异步读入整个文件
 * @param 文件路径 文件路径
 * @return 文件内容字节集，失败返回空字节集
 */
Bytes 读入文件(c_StrX 文件路径)
{
	文件读写 f;
	if (f.打开文件(文件路径, 1, 1)) {
		return f.读入字节集();
	}
	return Bytes();
}

/**协程异步写出整个文件（不存在则创建，存在则覆盖截断）
 * @param 文件路径 文件路径
 * @param dat 欲写入的字节集数据
 * @return 成功返回true，失败返回false
 */
bool 写到文件(c_StrX 文件路径, c_Bytes dat)
{
	文件读写 f(false);
	if (f.打开文件(文件路径, 2)) {
		bool ret = f.写出字节集(dat);
		if (ret) f.当前位置截断文件();
		return ret;
	}
	return false;
}

} // namespace 协程
