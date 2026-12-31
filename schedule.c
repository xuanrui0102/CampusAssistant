#include "schedule.h"
#include "file_util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>

static int fail(char *e, int cap, const char *msg) {
    if (cap > 0) snprintf(e, (size_t)cap, "%s", msg);
    return 0;
}
static int clean(const char *s) {
    if (!*s) return 0;
    int visible = 0;
    for (; *s; ++s) {
        if ((unsigned char)*s < 32) return 0;
        if (!isspace((unsigned char)*s)) visible = 1;
    }
    return visible;
}
static int valid(const Course *c) {
    return c->id >= 0 && c->day >= 1 && c->day <= 7 && c->start >= 0 &&
        c->end <= 1440 && c->end > c->start && c->building >= 0 &&
        c->building < BUILDING_COUNT && clean(c->name) && clean(c->room);
}
int schedule_put(Schedule *s, const Course *c, char *e, int cap) {
    if (!valid(c)) return fail(e, cap, "課程名稱、教室不可空白，結束時間必須晚於開始時間。");
    int index = -1;
    for (int i = 0; i < s->count; ++i) {
        const Course *old = &s->items[i];
        if (old->id == c->id && c->id != 0) { index = i; continue; }
        if (old->day == c->day && c->start < old->end && old->start < c->end)
            return fail(e, cap, "這個時段已有其他課程，請先調整時間。");
    }
    if (c->id != 0 && index < 0) return fail(e, cap, "找不到要修改的課程。");
    if (index < 0) {
        if (s->count >= MAX_COURSES) return fail(e, cap, "課程數量已達上限。");
        index = s->count++;
    }
    s->items[index] = *c;
    if (!c->id) s->items[index].id = s->next_id++;
    return 1;
}
int schedule_delete(Schedule *s, int id) {
    for (int i = 0; i < s->count; ++i) if (s->items[i].id == id) {
        for (int j = i; j + 1 < s->count; ++j) s->items[j] = s->items[j + 1];
        --s->count; return 1;
    }
    return 0;
}
const Course *schedule_active(const Schedule *s, int day, int minute) {
    for (int i = 0; i < s->count; ++i) {
        const Course *c = &s->items[i];
        if (c->day == day && c->start <= minute && minute < c->end) return c;
    }
    return NULL;
}
const Course *schedule_next(const Schedule *s, int day, int minute, int *offset) {
    const Course *best = NULL;
    int best_delta = 8 * 1440;
    for (int i = 0; i < s->count; ++i) {
        const Course *c = &s->items[i];
        int days = (c->day - day + 7) % 7;
        int delta = days * 1440 + c->start - minute;
        if (delta < 0) { delta += 7 * 1440; days += 7; }
        if (delta < best_delta) { best = c; best_delta = delta; *offset = days; }
    }
    return best;
}
/* CSV supports quoted fields, commas and doubled quotes. Embedded newlines are rejected. */
static int fields(const char *p, char out[8][256]) {
    for (int n = 0; n < 8; ++n) {
        int quoted = (*p == '"'), k = 0;
        if (quoted) ++p;
        while (*p) {
            if (quoted && *p == '"') {
                if (p[1] == '"') { if (k >= 255) return 0; out[n][k++] = '"'; p += 2; }
                else { ++p; quoted = 0; break; }
            } else if (!quoted && (*p == ',' || *p == '\r' || *p == '\n')) break;
            else { if (*p == '\r' || *p == '\n' || k >= 255) return 0; out[n][k++] = *p++; }
        }
        if (quoted) return 0;
        out[n][k] = 0;
        if (n < 7) { if (*p != ',') return 0; ++p; }
        else { while (*p == '\r' || *p == '\n') ++p; if (*p) return 0; }
    }
    return 1;
}
static int number(const char *s, int *v) {
    char *end;
    errno = 0; long x = strtol(s, &end, 10);
    if (errno || !*s || *end || x < 0 || x > 1000000) return 0;
    *v = (int)x; return 1;
}
int schedule_load(Schedule *s, const char *path, char *e, int cap) {
    FILE *f = campus_fopen(path, "rb");
    if (!f) return fail(e, cap, "無法開啟課表檔案。");
    Schedule temp = { .next_id = 1 };
    char line[4096]; int row = 0, ok = 1;
    while (fgets(line, sizeof line, f)) {
        ++row;
        const char *p = line;
        if (row == 1 && strlen(p) >= 3 && (unsigned char)p[0] == 0xef &&
            (unsigned char)p[1] == 0xbb && (unsigned char)p[2] == 0xbf) p += 3;
        if (!*p || *p == '\n' || *p == '\r') continue;
        const char *header = "id,day,start,end,building,name,room,version";
        size_t hlen = strlen(header);
        if (row == 1 && strncmp(p, header, hlen) == 0 &&
            (p[hlen] == 0 || p[hlen] == '\r' || p[hlen] == '\n')) continue;
        char a[8][256]; Course c = {0}; int version;
        if (!fields(p, a) || !number(a[0], &c.id) || c.id < 1 ||
            !number(a[1], &c.day) || !number(a[2], &c.start) || !number(a[3], &c.end) ||
            !number(a[4], &c.building) || !number(a[7], &version) || version != 1 ||
            strlen(a[5]) >= sizeof c.name || strlen(a[6]) >= sizeof c.room) { ok = 0; break; }
        memcpy(c.name, a[5], strlen(a[5]) + 1); memcpy(c.room, a[6], strlen(a[6]) + 1);
        for (int i = 0; i < temp.count; ++i) if (temp.items[i].id == c.id) ok = 0;
        if (!ok || !valid(&c) || temp.count >= MAX_COURSES) { ok = 0; break; }
        for (int i = 0; i < temp.count; ++i) if (temp.items[i].day == c.day &&
            temp.items[i].start < c.end && c.start < temp.items[i].end) ok = 0;
        if (!ok) break;
        temp.items[temp.count++] = c;
        if (c.id >= temp.next_id) temp.next_id = c.id + 1;
    }
    if (ferror(f)) ok = 0;
    fclose(f);
    if (!ok) {
        if (cap > 0) snprintf(e, (size_t)cap, "CSV 第 %d 行格式、資料或課程時段不正確；原課表未變更。", row);
        return 0;
    }
    *s = temp; return 1;
}
static void quoted(FILE *f, const char *s) {
    fputc('"', f);
    for (; *s; ++s) { if (*s == '"') fputc('"', f); fputc(*s, f); }
    fputc('"', f);
}
int schedule_save(const Schedule *s, const char *path, char *e, int cap) {
    FILE *f = campus_fopen(path, "wb");
    if (!f) return fail(e, cap, "無法寫入檔案；請確認資料夾可寫入、檔案未被其他程式鎖定。");
    fputs("id,day,start,end,building,name,room,version\n", f);
    for (int i = 0; i < s->count; ++i) {
        const Course *c = &s->items[i];
        fprintf(f, "%d,%d,%d,%d,%d,", c->id, c->day, c->start, c->end, c->building);
        quoted(f, c->name); fputc(',', f); quoted(f, c->room); fputs(",1\n", f);
    }
    int ok = !ferror(f);
    if (fclose(f) != 0) ok = 0;
    return ok ? 1 : fail(e, cap, "寫入課表失敗，請確認磁碟空間。");
}
void schedule_demo(Schedule *s) {
    *s = (Schedule){ .next_id = 1 };
    const Course initial[] = {
        {.day=1, .start=610, .end=720, .building=1, .name="數位邏輯設計", .room="201"},
        {.day=1, .start=790, .end=900, .building=5, .name="物理", .room="1035"},
        {.day=1, .start=910, .end=1020, .building=6, .name="計算機概論", .room="501"},
        {.day=2, .start=610, .end=720, .building=1, .name="班週會及導師時間", .room="203"},
        {.day=2, .start=790, .end=840, .building=5, .name="物理", .room="0628"},
        {.day=2, .start=850, .end=1020, .building=5, .name="物理實驗", .room="0628"},
        {.day=3, .start=550, .end=720, .building=1, .name="微積分", .room="203"},
        {.day=3, .start=910, .end=1020, .building=3, .name="職場倫理", .room="204"},
        {.day=4, .start=490, .end=600, .building=7, .name="體育", .room="5 樓"},
        {.day=4, .start=610, .end=720, .building=1, .name="國文", .room="203"},
        {.day=4, .start=850, .end=900, .building=1, .name="數位邏輯設計", .room="307"},
        {.day=4, .start=910, .end=960, .building=1, .name="基礎專業英文-電資（一）", .room="303"},
        {.day=5, .start=550, .end=720, .building=4, .name="高階語言程式實習", .room="413"},
        {.day=5, .start=790, .end=900, .building=1, .name="基礎專業英文-電資（一）", .room="202"},
        {.day=5, .start=910, .end=1020, .building=1, .name="大學入門與工程倫理", .room="203"},
        {.day=5, .start=1030, .end=1080, .building=6, .name="計算機概論", .room="501"},
    };
    for (unsigned i = 0; i < sizeof initial / sizeof initial[0]; ++i)
        schedule_put(s, &initial[i], NULL, 0);
}
