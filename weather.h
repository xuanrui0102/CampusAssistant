#ifndef CAMPUS_WEATHER_H
#define CAMPUS_WEATHER_H
#include "types.h"
int weather_fetch(double lat, double lon, Weather *out);
int weather_parse(const char *json, Weather *out);
const char *weather_description(int code);
#endif
