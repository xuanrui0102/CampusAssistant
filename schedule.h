#ifndef CAMPUS_SCHEDULE_H
#define CAMPUS_SCHEDULE_H
#include "types.h"
int schedule_load(Schedule *s, const char *path, char *error, int cap);
int schedule_save(const Schedule *s, const char *path, char *error, int cap);
int schedule_put(Schedule *s, const Course *course, char *error, int cap);
int schedule_delete(Schedule *s, int id);
/* offset=0 means today; active is reported separately. */
const Course *schedule_next(const Schedule *s, int day, int minute, int *offset);
const Course *schedule_active(const Schedule *s, int day, int minute);
void schedule_demo(Schedule *s);
#endif
