#include "beout.hpp"
#include <time.h>

#ifdef _WIN32
typedef struct _TIME_ZONE_INFORMATION TIME_ZONE_INFORMATION;
extern "C" __declspec(dllimport) unsigned long __stdcall
GetTimeZoneInformation(TIME_ZONE_INFORMATION*);
#endif

struct TBE {
	enum {
		Year = 1,
		Quarter = 2,
		Month = 3,
		Week = 4,
		Day = 5,
		Hour = 6,
		Minute = 7,
		Second = 8
	};
	static char global_timezone;
};

namespace be {

/**Get local system timezone offset in hours (e.g., UTC+8 returns 8)
 */
char get_system_timezone() {
#ifdef _WIN32
	int tz[43]{}; // 172 bytes
	unsigned int id = GetTimeZoneInformation((TIME_ZONE_INFORMATION*)tz);
	int bias = tz[0];
	if (id == 2) bias += tz[42];      // id == TIME_ZONE_ID_DAYLIGHT
	else if (id == 1) bias += tz[21]; // id == TIME_ZONE_ID_STANDARD
	return (char)(-bias / 60);
#else
	time_t now = time(nullptr);
	struct tm local {};
	localtime_r(&now, &local);
	long offset = local.tm_gmtoff; // seconds east of UTC
	return (char)(offset / 3600);
#endif
}

} // namespace be

char TBE::global_timezone = be::get_system_timezone();

/**Timebe: cross-platform date and time structure
 */
struct EXP Timebe {
	uint year = 1970;
	char month = 1;
	char day = 1;
	char tz_offset = 0;
	char hour = 0;
	char minute = 0;
	char second = 0;
	short millisecond = 0;

	Timebe() = default;
	Timebe(const Timebe&) = default;
	Timebe& operator=(const Timebe&) = default;

	/**Construct from unix timestamp in seconds
	 * @param timestamp_sec Unix timestamp in seconds
	 * @param tz_hour Timezone offset in hours (defaults to be::TBE::global_timezone)
	 */
	Timebe(int64 timestamp_sec, char tz_hour = TBE::global_timezone) {
		this->tz_offset = tz_hour;
		time_t tt = (time_t)(timestamp_sec + (int64)tz_hour * 3600);
		struct tm t {};
#ifdef _WIN32
		gmtime_s(&t, &tt);
#else
		gmtime_r(&tt, &t);
#endif
		year = t.tm_year + 1900;
		month = (char)(t.tm_mon + 1);
		day = (char)t.tm_mday;
		hour = (char)t.tm_hour;
		minute = (char)t.tm_min;
		second = (char)t.tm_sec;
	}

	/**Convert to unix timestamp in seconds (100% platform-independent pure algorithm)
	 * @param tz_hour Optional timezone offset in hours. If omitted, uses this->tz_offset
	 */
	int64 timestamp(NilOpt<char> tz_hour = nil) const {
		int y = (int)year - (month <= 2);
		int m = month;
		int era = (y >= 0 ? y : y - 399) / 400;
		uint yoe = (uint)(y - era * 400);
		uint doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + (uint)day - 1;
		uint doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
		int64 days = era * 146097LL + (int64)doe - 719468LL;
		int64 utc = days * 86400LL + (int64)hour * 3600LL + (int64)minute * 60LL + (int64)second;
		char offset = (tz_hour == nil) ? tz_offset : (char)tz_hour;
		return utc - (int64)offset * 3600;
	}
};

AutoStr __AutoStr__(const Timebe& dt) {
	if (dt.millisecond == 0) {
		return sprintF("%04u-%02u-%02u %02u:%02u:%02u", dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second);
	} else {
		return sprintF("%04u-%02u-%02u %02u:%02u:%02u.%03d", dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second, (int)dt.millisecond);
	}
}

// ==================== Date Literal Support (2026_y/3/11/ 12/30/10) ====================
struct _year_lit { uint v; };
struct _year_month_lit { uint y; uint m; };
struct _time_hour_lit { Timebe dt; operator Timebe(); };
struct _time_minute_lit { Timebe dt; operator Timebe(); };

_year_lit operator "" _y(unsigned long long v) { return { (uint)v }; }
_year_month_lit operator/(const _year_lit& y, int m) { return { y.v, (uint)m }; }
Timebe operator/(const _year_month_lit& ym, int d) {
	Timebe dt;
	dt.year = ym.y;
	dt.month = (char)ym.m;
	dt.day = (char)d;
	dt.tz_offset = TBE::global_timezone;
	return dt;
}
_time_hour_lit operator/(const Timebe& dt, int h) {
	Timebe res = dt;
	res.hour = (char)h;
	return { res };
}
_time_minute_lit operator/(const _time_hour_lit& dth, int m) {
	Timebe res = dth.dt;
	res.minute = (char)m;
	return { res };
}
Timebe operator/(const _time_minute_lit& dtm, int s) {
	Timebe res = dtm.dt;
	res.second = (char)s;
	return res;
}
Timebe operator+(const Timebe& dt, int offset) {
	Timebe res = dt;
	res.tz_offset = (char)offset;
	return res;
}
_time_hour_lit::operator Timebe() { return dt; }
_time_minute_lit::operator Timebe() { return dt; }

static bool _parse_time_internal(const char* s, size_t slen, const char* f,
	int& y, int& m, int& d, int& h, int& mi, int& sec) {
	size_t i = 0;
	y = 1970; m = 1; d = 1; h = 0; mi = 0; sec = 0;

	auto read_digits = [&](int count, int& out) {
		if (i + (size_t)count > slen) return false;
		int val = 0;
		for (int k = 0; k < count; k++) {
			char c = s[i + k];
			if (c < '0' || c > '9') return false;
			val = val * 10 + (c - '0');
		}
		out = val;
		i += (size_t)count;
		return true;
	};

	for (; *f; f++) {
		switch (*f) {
		case 'y': if (!read_digits(4, y))   return false; continue;
		case 'm': if (!read_digits(2, m))   return false; continue;
		case 'd': if (!read_digits(2, d))   return false; continue;
		case 'h': if (!read_digits(2, h))   return false; continue;
		case 'i': if (!read_digits(2, mi))  return false; continue;
		case 's': if (!read_digits(2, sec)) return false; continue;
		default:
			if (i >= slen || s[i] != *f) return false;
			i++;
		}
	}
	return true;
}

namespace be {

/**Parse time string into Timebe structure
 * @param input_text Formatted date-time string
 * @param format Format pattern, defaults to "y-m-d h:i:s"
 */
Timebe parse_time(c_StrX input_text, c_StrX format = "y-m-d h:i:s") {
	const char* input = input_text;
	size_t inputLen = input_text.str.len();
	const char* fmt = format;

	Timebe ret{};
	if (inputLen == 0) return ret;

	int y = 1970, m = 1, d = 1, h = 0, mi = 0, sec = 0;
	if (fmt == nullptr || !_parse_time_internal(input, inputLen, fmt, y, m, d, h, mi, sec))
		return ret;

	ret.year = y;
	ret.month = (char)m;
	ret.day = (char)d;
	ret.hour = (char)h;
	ret.minute = (char)mi;
	ret.second = (char)sec;
	ret.tz_offset = TBE::global_timezone;
	return ret;
}

/**Get current local time
 */
Timebe now(char tz_hour = TBE::global_timezone) {
	return Timebe(time(nullptr), tz_hour);
}

/**Add or subtract time units
 */
Timebe add_time(Timebe time_val, byte part, int delta) {
	if (delta == 0) return time_val;

	struct tm t {};
	t.tm_year = time_val.year - 1900;
	t.tm_mon = time_val.month - 1;
	t.tm_mday = time_val.day;
	t.tm_hour = time_val.hour;
	t.tm_min = time_val.minute;
	t.tm_sec = time_val.second;
	t.tm_isdst = -1;

	switch (part) {
	case TBE::Year:    t.tm_year += delta; break;
	case TBE::Quarter: t.tm_mon += delta * 3; break;
	case TBE::Month:   t.tm_mon += delta; break;
	case TBE::Week:    t.tm_mday += delta * 7; break;
	case TBE::Day:     t.tm_mday += delta; break;
	case TBE::Hour:    t.tm_hour += delta; break;
	case TBE::Minute:  t.tm_min += delta; break;
	case TBE::Second:  t.tm_sec += delta; break;
	}

	mktime(&t);

	Timebe res = time_val;
	res.year = t.tm_year + 1900;
	res.month = (char)(t.tm_mon + 1);
	res.day = (char)t.tm_mday;
	res.hour = (char)t.tm_hour;
	res.minute = (char)t.tm_min;
	res.second = (char)t.tm_sec;
	return res;
}

/**Format date-time to RFC/JS GMT time string
 */
StrX to_js_time(Timebe time_val) {
	static const char* week[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
	static const char* month[] = { "", "Jan", "Feb", "Mar", "Apr", "May", "Jun",
		"Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

	int y = time_val.year, m = time_val.month, d = time_val.day;
	if (m <= 2) { m += 12; y -= 1; }
	int wday = (d + 2 * m + 3 * (m + 1) / 5 + y + y / 4 - y / 100 + y / 400 + 1) % 7;
	const char* mon_str = (time_val.month >= 1 && time_val.month <= 12) ? month[time_val.month] : "Jan";

	if (time_val.tz_offset == 0) {
		return sprintF("%s, %02u %s %04u %02u:%02u:%02u GMT",
			week[wday], (uint)time_val.day, mon_str, (uint)time_val.year,
			(uint)time_val.hour, (uint)time_val.minute, (uint)time_val.second);
	}

	char sign = time_val.tz_offset > 0 ? '+' : '-';
	int absOffset = time_val.tz_offset > 0 ? time_val.tz_offset : -time_val.tz_offset;

	return sprintF("%s, %02u %s %04u %02u:%02u:%02u GMT%c%02d00",
		week[wday], (uint)time_val.day, mon_str, (uint)time_val.year,
		(uint)time_val.hour, (uint)time_val.minute, (uint)time_val.second,
		sign, absOffset);
}

// ==================== Cross-Platform Pseudo-Random Number Generator ====================

namespace {

uint64 g_random_state = 0x853c49e6748fea9bULL;

inline uint64 _splitmix64(uint64& state) {
	uint64 z = (state += 0x9e3779b97f4a7c15ULL);
	z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
	z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
	return z ^ (z >> 31);
}

inline uint64 _next_rand64() {
	return _splitmix64(g_random_state);
}

}

/**Seed random number generator (with explicit seed value)
 * @param seed 64-bit unsigned integer seed
 */
void randomize(uint64 seed) {
	if (seed == 0) seed = 0x9e3779b97f4a7c15ULL;
	g_random_state = seed;
	_splitmix64(g_random_state);
	_splitmix64(g_random_state);
}

/**Seed random number generator (platform-independent)
 * Mixes standard C timestamp, process clock, call count perturbation, and ASLR address entropy
 */
void randomize() {
	static uint64 s_call_count = 0;
	int dummy = 0;
	uint64 seed = (uint64)time(nullptr);
	seed ^= ((uint64)clock() << 16);
	seed ^= (++s_call_count * 0x9e3779b97f4a7c15ULL);
	seed ^= ((uint64)(size_t)&dummy << 32);
	randomize(seed);
}

/**Generate random integer in closed interval [min, max]
 * Platform-independent and breaks through the 32767 limit of standard CRT rand()
 * @param min Lower bound
 * @param max Upper bound
 */
int random(int min, int max) {
	if (min > max) {
		int t = min; min = max; max = t;
	}
	if (min == max) return min;

	uint64 range = (uint64)((int64)max - (int64)min + 1);
	uint64 r = _next_rand64();
	return (int)((int64)min + (int64)(r % range));
}

int rand(int min, int max) { return random(min, max); }

} // namespace be


#pragma region BE_IGNORE
const Bytes BNULLA("\0", BRef, 1);
const Bytes BNULLW("\0\0", BRef, 2);
#ifdef _MSC_VER
int __console_utf8_init = SetConsoleOutputCP(65001);
#endif
#pragma endregion