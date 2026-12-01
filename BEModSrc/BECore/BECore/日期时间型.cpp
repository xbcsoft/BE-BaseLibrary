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
char& 期::全局时区 = TBE::global_timezone;

/**如当前系统时区是东八区，则取出正8
 */
char 取系统本地时区() {
	return be::get_system_timezone();
}

/**日期时间型（总结一句：从时间戳解析是入/再转时间戳是出，入加出减）
 */
struct EXP 日期时间型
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
	日期时间型(const Timebe& t)
		: 年(t.year), 月(t.month), 日(t.day), 时区偏移(t.tz_offset),
		  时(t.hour), 分(t.minute), 秒(t.second), 毫秒(t.millisecond) {}

	operator Timebe() const {
		Timebe t;
		t.year = 年; t.month = 月; t.day = 日; t.tz_offset = 时区偏移;
		t.hour = 时; t.minute = 分; t.second = 秒; t.millisecond = 毫秒;
		return t;
	}

	日期时间型& operator=(const Timebe& t) {
		年 = t.year; 月 = t.month; 日 = t.day; 时区偏移 = t.tz_offset;
		时 = t.hour; 分 = t.minute; 秒 = t.second; 毫秒 = t.millisecond;
		return *this;
	}

	/**根据时间戳构造，并自动设置实例的时区偏移
	 * @param 时间戳秒
	 * @param 跨时区小时=期::全局时区
	 */
	日期时间型(int64 时间戳秒, char 跨时区小时 = 期::全局时区) {
		*this = Timebe(时间戳秒, 跨时区小时);
	}

	/**取时间戳
	 * @param 跨时区小时<可空> 默认为该实例内置的时区偏移
	 * @return
	 */
	int64 取时间戳(NilOpt<char> 跨时区小时 = nil) const {
		return ((Timebe)*this).timestamp(跨时区小时);
	}
};

AutoStr __AutoStr__(const 日期时间型& dt) {
	return __AutoStr__((Timebe)dt);
}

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
日期时间型 到时间(c_StrX 投入文本, c_StrX 格式文本 = "y-m-d h:i:s") {
	return be::parse_time(投入文本, 格式文本);
}

/**默认为用当前全局时区取现行时间
 */
日期时间型 取现行时间(char 跨时区小时 = 期::全局时区) {
	return be::now(跨时区小时);
}

日期时间型 增减时间(日期时间型 时间, byte 被增加部分, int 增加值) {
	return be::add_time((Timebe)时间, 被增加部分, 增加值);
}

StrX 到格式化JS时间(日期时间型 时间) {
	return be::to_js_time((Timebe)时间);
}

// ==================== 随机数中文别名支持 ====================
void 置随机数种子() { be::randomize(); }
void 置随机数种子(int64 seed) { be::randomize((uint64)seed); }
int 取随机数(int 最小值, int 最大值) { return be::random(最小值, 最大值); }


