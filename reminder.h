#ifndef CAMPUS_REMINDER_H
#define CAMPUS_REMINDER_H
int departure_minute(int start, int walking, int floor_buffer, int preparation);
/* Unknown or invalid weather must not be treated as a reliable forecast. */
int reminder_bring_umbrella(int known, int probability, int threshold);
#endif
