#include "weather.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <curl/curl.h>
int main(int argc, char **argv) {
    Weather w;
    const char *json = "{\"current\":{\"temperature_2m\":22,\"weather_code\":3,\"time\":\"2026-12-31T12:15\"},"
        "\"hourly\":{\"time\":[\"2026-12-31T12:00\",\"2026-12-31T13:00\",\"2026-12-31T14:00\",\"2026-12-31T15:00\"],"
        "\"precipitation_probability\":[99,10,70,30]}}";
    assert(weather_parse(json,&w)); assert(w.valid && w.rain_probability == 70 && w.temperature == 22);
    assert(!weather_parse("{}",&w) && !w.valid);
    assert(!weather_parse("not json",&w));
    assert(!weather_parse("{\"current\":null}",&w));
    puts("PASS: weather parser, future-slot selection, missing fields and malformed JSON.");
    if (argc > 1 && strcmp(argv[1],"--live") == 0) {
        curl_global_init(CURL_GLOBAL_DEFAULT);
        int ok = weather_fetch(25.0423,121.5353,&w);
        if (ok) printf("LIVE OK %.1f C, %d%%, %s\n",w.temperature,w.rain_probability,w.updated);
        else printf("LIVE UNAVAILABLE: %s\n",w.error);
        curl_global_cleanup(); return ok ? 0 : 2;
    }
    return 0;
}
