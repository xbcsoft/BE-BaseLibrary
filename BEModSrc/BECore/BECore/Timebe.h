#pragma once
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
char get_system_timezone();
}


/**Timebe: cross-platform date and time structure
 */
struct Timebe {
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
	Timebe(int64 timestamp_sec, char tz_hour = TBE::global_timezone);

	/**Convert to unix timestamp in seconds (100% platform-independent pure algorithm)
	 * @param tz_hour Optional timezone offset in hours. If omitted, uses this->tz_offset
	 */
	int64 timestamp(NilOpt<char> tz_hour = nil) const;
};

AutoStr __AutoStr__(const Timebe& dt);

// ==================== Date Literal Support (2026_y/3/11/ 12/30/10) ====================
struct _year_lit { uint v; };
struct _year_month_lit { uint y; uint m; };
struct _time_hour_lit { Timebe dt; operator Timebe(); };
struct _time_minute_lit { Timebe dt; operator Timebe(); };

_year_lit operator "" _y(unsigned long long v);
_year_month_lit operator/(const _year_lit& y, int m);
Timebe operator/(const _year_month_lit& ym, int d);
_time_hour_lit operator/(const Timebe& dt, int h);
_time_minute_lit operator/(const _time_hour_lit& dth, int m);
Timebe operator/(const _time_minute_lit& dtm, int s);
Timebe operator+(const Timebe& dt, int offset);
namespace be {
/**Parse time string into Timebe structure
 * @param input_text Formatted date-time string
 * @param format Format pattern, defaults to "y-m-d h:i:s"
 */
Timebe parse_time(c_StrX input_text, c_StrX format = "y-m-d h:i:s");

/**Get current local time
 */
Timebe now(char tz_hour = TBE::global_timezone);

/**Add or subtract time units
 */
Timebe add_time(Timebe time_val, byte part, int delta);

/**Format date-time to RFC/JS GMT time string
 */
StrX to_js_time(Timebe time_val);

// ==================== Cross-Platform Pseudo-Random Number Generator ====================

/**Seed random number generator (with explicit seed value)
 * @param seed 64-bit unsigned integer seed
 */
void randomize(uint64 seed);

/**Seed random number generator (platform-independent)
 * Mixes standard C timestamp, process clock, call count perturbation, and ASLR address entropy
 */
void randomize();

/**Generate random integer in closed interval [min, max]
 * Platform-independent and breaks through the 32767 limit of standard CRT rand()
 * @param min Lower bound
 * @param max Upper bound
 */
int random(int min, int max);

int rand(int min, int max);
}

