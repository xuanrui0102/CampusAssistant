#ifndef CAMPUS_ROUTE_H
#define CAMPUS_ROUTE_H
#include "types.h"
extern const char *building_names[BUILDING_COUNT];
/* User-estimated dorm-to-building time, not measured map routing. */
int route_set_commute_minutes(int minutes);
int route_find(int from, int to, int prefer_covered, double speed, Route *out);
void format_clock(int minute, char *out, int cap);
#endif
