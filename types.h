#ifndef CAMPUS_TYPES_H
#define CAMPUS_TYPES_H
#define MAX_COURSES 160
#define BUILDING_COUNT 9
#define BUILDING_DORM 0
#define BUILDING_UNKNOWN 8
typedef struct {
    int id, day, start, end, building;
    char name[128], room[96];
} Course;
typedef struct { Course items[MAX_COURSES]; int count, next_id; } Schedule;
typedef struct { int nodes[BUILDING_COUNT], count, minutes, outdoor; } Route;
typedef struct {
    int valid, rain_probability, weather_code;
    double temperature;
    char updated[64], error[256];
} Weather;
#endif
