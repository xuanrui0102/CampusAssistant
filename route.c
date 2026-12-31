#include "route.h"
#include <stdio.h>
#include <math.h>
#include <limits.h>
const char *building_names[BUILDING_COUNT] = {
    "北科大東校區宿舍", "第二教學大樓", "第一教學大樓", "第四教學大樓",
    "共同科館", "億光大樓", "綜合科館", "學生活動中心", "地點待確認"
};
/* Star graph is a travel-time model, NOT a geographic street map.
 * Every edge uses the user's 5-10 minute estimate; default 10 is conservative.
 * No inter-building route via the dorm is presented as actual campus navigation.
 */
typedef struct { int a, b, minutes, covered; } Edge;
static Edge edges[] = {
    {0,1,10,0}, {0,2,10,0}, {0,3,10,0}, {0,4,10,0},
    {0,5,10,0}, {0,6,10,0}, {0,7,10,0}
};
int route_set_commute_minutes(int minutes) {
    if (minutes < 1 || minutes > 180) return 0;
    for (unsigned i = 0; i < sizeof edges / sizeof edges[0]; ++i) edges[i].minutes = minutes;
    return 1;
}
int route_find(int from, int to, int covered, double speed, Route *out) {
    if (!out || from < 0 || from >= BUILDING_COUNT || to < 0 || to >= BUILDING_COUNT ||
        !isfinite(speed) || speed < 0.5 || speed > 2.0) return 0;
    if (from == BUILDING_UNKNOWN || to == BUILDING_UNKNOWN || (from != BUILDING_DORM && from != to)) return 0;
    int cost[BUILDING_COUNT], prev[BUILDING_COUNT], used[BUILDING_COUNT] = {0};
    for (int i = 0; i < BUILDING_COUNT; ++i) { cost[i] = INT_MAX / 4; prev[i] = -1; }
    cost[from] = 0;
    for (int k = 0; k < BUILDING_COUNT; ++k) {
        int u = -1;
        for (int i = 0; i < BUILDING_COUNT; ++i)
            if (!used[i] && (u < 0 || cost[i] < cost[u])) u = i;
        if (u < 0 || cost[u] == INT_MAX / 4) break;
        used[u] = 1;
        for (unsigned j = 0; j < sizeof edges / sizeof edges[0]; ++j) {
            const Edge *e = &edges[j];
            int v = e->a == u ? e->b : (e->b == u ? e->a : -1);
            if (v < 0 || used[v]) continue;
            /* Outdoor penalty affects route choice only, not estimated minutes. */
            int w = e->minutes + (covered && !e->covered ? 12 : 0);
            if (cost[u] + w < cost[v]) { cost[v] = cost[u] + w; prev[v] = u; }
        }
    }
    if (cost[to] == INT_MAX / 4) return 0;
    Route r = {0};
    for (int u = to; u != -1; u = prev[u]) {
        if (r.count >= BUILDING_COUNT) return 0;
        r.nodes[r.count++] = u;
    }
    for (int i = 0; i < r.count / 2; ++i) {
        int t = r.nodes[i]; r.nodes[i] = r.nodes[r.count - 1 - i]; r.nodes[r.count - 1 - i] = t;
    }
    int base = 0;
    for (int i = 1; i < r.count; ++i) for (unsigned j = 0; j < sizeof edges / sizeof edges[0]; ++j) {
        const Edge *e = &edges[j]; int a = r.nodes[i-1], b = r.nodes[i];
        if ((a == e->a && b == e->b) || (a == e->b && b == e->a)) {
            base += e->minutes; if (!e->covered) r.outdoor += e->minutes; break;
        }
    }
    r.minutes = (int)ceil(base / speed); *out = r; return 1;
}
void format_clock(int minute, char *out, int cap) {
    int d = minute / 1440, m = minute % 1440;
    if (m < 0) { m += 1440; --d; }
    if (d == 0) snprintf(out, (size_t)cap, "%02d:%02d", m / 60, m % 60);
    else snprintf(out, (size_t)cap, "%s%d天 %02d:%02d", d > 0 ? "+" : "", d, m / 60, m % 60);
}
