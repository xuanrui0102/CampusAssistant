#include "reminder.h"

int departure_minute(int start, int walking, int floor_buffer, int preparation)
{
    return start - walking - floor_buffer - preparation;
}

int reminder_bring_umbrella(int known, int probability, int threshold)
{
    if (!known || probability < 0 || probability > 100 || threshold < 1 || threshold > 100)
        return 0;
    return probability >= threshold;
}
