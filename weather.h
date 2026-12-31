#ifndef CAMPUS_WEATHER_H
#define CAMPUS_WEATHER_H
#include "types.h"
int weather_fetch(double lat, double lon, Weather *out);
int weather_parse(const char *json, Weather *out);
const char *weather_description(int code);
const char *weather_description(int code);
/* 低溫提醒門檻（攝氏） */
#define LOW_TEMP_THRESHOLD 15.0
/* 溫度低於或等於門檻回傳 1；高於門檻或天氣未知回傳 0。 */
int weather_low_temp(int known, double temperature, double threshold);
#endif
