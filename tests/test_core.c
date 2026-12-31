#include "schedule.h"
#include "route.h"
#include "reminder.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int main(void) {
    Schedule s; schedule_demo(&s); assert(s.count == 16);
    int offset = -1;
    const Course *c = schedule_next(&s, 4, 775, &offset);
    assert(c && c->day == 4 && c->start == 850 && offset == 0);
    assert(!schedule_active(&s, 4, 775));
    assert(schedule_active(&s, 4, 650));
    c = schedule_next(&s, 5, 23*60, &offset); assert(c && c->day == 1 && offset == 3);
    c = schedule_next(&s, 1, 610, &offset); assert(c && c->start == 610 && offset == 0);
    Course add = {.day=6,.start=60,.end=120,.building=1};
    strcpy(add.name, "測試,含\"引號\""); strcpy(add.room, "A,302");
    char e[512]; assert(schedule_put(&s, &add, e, sizeof e));
    add.id = s.items[s.count-1].id;
    assert(schedule_put(&s, &add, e, sizeof e));
    Course overlap = add; overlap.id = 0; overlap.start = 119;
    assert(!schedule_put(&s, &overlap, e, sizeof e));
    overlap.start = 120; overlap.end = 180; assert(schedule_put(&s, &overlap, e, sizeof e));
    overlap.day = 0; assert(!schedule_put(&s, &overlap, e, sizeof e));
    assert(schedule_save(&s, "test_roundtrip.csv", e, sizeof e));
    Schedule roundtrip; assert(schedule_load(&roundtrip, "test_roundtrip.csv", e, sizeof e));
    assert(roundtrip.count == s.count);
    assert(strcmp(roundtrip.items[16].name, add.name) == 0);
    assert(strcmp(roundtrip.items[16].room, add.room) == 0);
    assert(schedule_delete(&roundtrip, add.id)); assert(roundtrip.count == s.count-1);
    assert(!schedule_delete(&roundtrip, add.id));
    FILE *f = fopen("test_bad.csv", "wb"); assert(f);
    fputs("broken csv\n", f); fclose(f);
    int oldcount = roundtrip.count;
    assert(!schedule_load(&roundtrip, "test_bad.csv", e, sizeof e));
    assert(roundtrip.count == oldcount);
    f = fopen("test_bad.csv", "wb"); assert(f);
    fputs("1,1,550,660,2,\"X\",\"302\",1\n1,2,550,660,2,\"Y\",\"302\",1\n", f); fclose(f);
    assert(!schedule_load(&roundtrip, "test_bad.csv", e, sizeof e));
    assert(roundtrip.count == oldcount);
    Route r, wet;
    assert(route_find(0,1,0,1.0,&r)); assert(r.minutes == 10 && r.count == 2);
    assert(route_find(0,1,1,1.0,&wet)); assert(wet.minutes == 10);
    assert(route_find(1,1,0,1.0,&r)); assert(r.minutes == 0 && r.count == 1);
    assert(!route_find(-1,4,0,1.0,&r)); assert(!route_find(0,4,0,0,&r));
    assert(!route_find(0,BUILDING_UNKNOWN,0,1.0,&r));
    assert(!route_find(1,4,0,1.0,&r));
    assert(route_set_commute_minutes(8)); assert(route_find(0,4,0,1.0,&r)); assert(r.minutes == 8);
    assert(!route_set_commute_minutes(0)); assert(route_set_commute_minutes(10));
    assert(route_find(0,4,0,2.0,&r)); assert(r.minutes == 5);
    assert(departure_minute(610,10,2,3) == 595);
    assert(s.items[3].building == 1 && strcmp(s.items[3].room,"203") == 0);
    assert(s.items[8].building == 7 && strcmp(s.items[8].room,"5 樓") == 0);
    assert(departure_minute(790,8,1,2) == 779);
    assert(reminder_bring_umbrella(1,50,50));
    assert(!reminder_bring_umbrella(1,49,50));
    assert(!reminder_bring_umbrella(0,80,50));
    assert(!reminder_bring_umbrella(1,101,50));
    char clock[64]; format_clock(-10,clock,sizeof clock); assert(strcmp(clock,"-1天 23:50")==0);
    format_clock(3*1440+550,clock,sizeof clock); assert(strcmp(clock,"+3天 09:10")==0);
    Schedule empty = {.next_id=1}; assert(!schedule_next(&empty,1,0,&offset));
    remove("test_roundtrip.csv"); remove("test_bad.csv");
    puts("PASS: schedule CRUD, CSV roundtrip, invalid CSV preserves data, overlap, week rollover, active class, dorm estimate, unknown location refusal, departure and midnight.");
    return 0;
}
