#pragma once
#include "Timebe.h"

struct 期 {
	enum {
		年 = 1,
		季 = 2,
		月 = 3,
		周 = 4,
		日 = 5,
		时 = 6,
		分 = 7,
		秒 = 8
	};
	static char& 全局时区;
};

/**如当前系统时区是东八区，则取出正8
 */
char 取系统本地时区();

/**日期时间型（总结一句：从时间戳解析是入/再转时间戳是出，入加出减）
 */
struct 日期时间型
{
	uint 年 = 1970;
	char 月 = 1;
	char 日 = 1;
	char 时区偏移 = 0;
	char 时 = 0;
	char 分 = 0;
	char 秒 = 0;
	short 毫秒 = 0;

	日期时间型() = default;
	日期时间型(const 日期时间型&) = default;
	日期时间型& operator=(const 日期时间型&) = default;

	// 与 Timebe 类型互通：构造、转换与赋值运算符重载
	日期时间型(const Timebe& t);

	operator Timebe() const;

	日期时间型& operator=(const Timebe& t);

	/**根据时间戳构造，并自动设置实例的时区偏移
	 * @param 时间戳秒
	 * @param 跨时区小时=期::全局时区
	 */
	日期时间型(int64 时间戳秒, char 跨时区小时 = 期::全局时区);

	/**取时间戳
	 * @param 跨时区小时<可空> 默认为该实例内置的时区偏移
	 * @return
	 */
	int64 取时间戳(NilOpt<char> 跨时区小时 = nil) const;
};

AutoStr __AutoStr__(const 日期时间型& dt);

// ==================== 日期字面量中文运算符桥接 ====================
inline 日期时间型 operator+(const 日期时间型& dt, int offset) {
	return (Timebe)dt + offset;
}
inline _time_hour_lit operator/(const 日期时间型& dt, int h) {
	return (Timebe)dt / h;
}

/**到时间
 * @param 投入文本
 * @param 格式文本="y-m-d h:i:s" 注意这里仅支持ANSI字符集,y必须4位字符,其余必须都是2位
 * @return
 */
日期时间型 到时间(c_StrX 投入文本, c_StrX 格式文本 = "y-m-d h:i:s");

/**默认为用当前全局时区取现行时间
 */
日期时间型 取现行时间(char 跨时区小时 = 期::全局时区);

日期时间型 增减时间(日期时间型 时间, byte 被增加部分, int 增加值);

StrX 到格式化JS时间(日期时间型 时间);

// ==================== 随机数中文别名支持 ====================
void 置随机数种子();
void 置随机数种子(int64 seed);
int 取随机数(int 最小值, int 最大值);
