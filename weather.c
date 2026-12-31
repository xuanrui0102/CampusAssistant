#include "weather.h"
#include "vendor/cJSON.h"
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct { char *data; size_t size; } Buffer;
static size_t receive(void *ptr, size_t size, size_t n, void *user) {
    Buffer *b = user;
    if (size && n > (1024 * 1024) / size) return 0;
    size_t bytes = size * n;
    if (b->size + bytes > 1024 * 1024) return 0;
    char *p = realloc(b->data, b->size + bytes + 1);
    if (!p) return 0;
    b->data = p; memcpy(p + b->size, ptr, bytes); b->size += bytes; p[b->size] = 0;
    return bytes;
}
int weather_parse(const char *json, Weather *w) {
    *w = (Weather){0};
    cJSON *root = cJSON_Parse(json);
    cJSON *current = cJSON_GetObjectItemCaseSensitive(root, "current");
    cJSON *temp = cJSON_GetObjectItemCaseSensitive(current, "temperature_2m");
    cJSON *code = cJSON_GetObjectItemCaseSensitive(current, "weather_code");
    cJSON *now = cJSON_GetObjectItemCaseSensitive(current, "time");
    cJSON *hourly = cJSON_GetObjectItemCaseSensitive(root, "hourly");
    cJSON *times = cJSON_GetObjectItemCaseSensitive(hourly, "time");
    cJSON *rain = cJSON_GetObjectItemCaseSensitive(hourly, "precipitation_probability");
    if (!cJSON_IsNumber(temp) || !isfinite(temp->valuedouble) ||
        !cJSON_IsNumber(code) || !cJSON_IsString(now) || strlen(now->valuestring) < 16 ||
        !cJSON_IsArray(times) || !cJSON_IsArray(rain)) goto bad;
    /* Compare ISO strings in the same Asia/Taipei timezone; next 3 hourly slots. */
    int seen = 0, highest = 0;
    for (int i = 0; i < cJSON_GetArraySize(times) && seen < 3; ++i) {
        cJSON *t = cJSON_GetArrayItem(times, i), *r = cJSON_GetArrayItem(rain, i);
        if (!cJSON_IsString(t) || strcmp(t->valuestring, now->valuestring) < 0) continue;
        if (!cJSON_IsNumber(r) || !isfinite(r->valuedouble) || r->valuedouble < 0 || r->valuedouble > 100) goto bad;
        if (r->valueint > highest) highest = r->valueint;
        ++seen;
    }
    if (seen != 3) goto bad;
    w->valid = 1; w->temperature = temp->valuedouble; w->weather_code = code->valueint;
    w->rain_probability = highest;
    snprintf(w->updated, sizeof w->updated, "%s", now->valuestring);
    cJSON_Delete(root); return 1;
bad:
    snprintf(w->error, sizeof w->error, "氣象回應格式不完整，無法判斷；請改用明確標示的模擬模式。");
    cJSON_Delete(root); return 0;
}
int weather_fetch(double lat, double lon, Weather *w) {
    *w = (Weather){0};
    if (!isfinite(lat) || !isfinite(lon) || lat < -90 || lat > 90 || lon < -180 || lon > 180) return 0;
    CURL *curl = curl_easy_init();
    if (!curl) { snprintf(w->error, sizeof w->error, "無法初始化網路函式庫。"); return 0; }
    char url[768], error[CURL_ERROR_SIZE] = {0}; Buffer b = {0};
    snprintf(url, sizeof url,
        "https://api.open-meteo.com/v1/forecast?latitude=%.5f&longitude=%.5f"
        "&current=temperature_2m,weather_code&hourly=precipitation_probability"
        "&forecast_days=2&timezone=Asia%%2FTaipei", lat, lon);
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &b);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 7L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 18L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "CampusAssistant-StudentProject/1.0");
    const char *ca = getenv("CURL_CA_BUNDLE");
    if (!ca || !*ca) ca = getenv("SSL_CERT_FILE");
    if (ca && *ca) curl_easy_setopt(curl, CURLOPT_CAINFO, ca);
    CURLcode result = curl_easy_perform(curl); long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    int ok = 0;
    if (result == CURLE_OK && status == 200 && b.data) ok = weather_parse(b.data, w);
    else snprintf(w->error, sizeof w->error, "天氣更新失敗（HTTP %ld / %s）。請檢查網路或使用模擬模式。",
                  status, curl_easy_strerror(result));
    free(b.data); curl_easy_cleanup(curl); return ok;
}
const char *weather_description(int code) {
    if (code == 0) return "晴朗";
    if (code <= 3) return "晴到多雲";
    if (code == 45 || code == 48) return "霧";
    if (code >= 51 && code <= 67) return "降雨";
    if (code >= 71 && code <= 77) return "降雪";
    if (code >= 80 && code <= 82) return "陣雨";
    if (code >= 85 && code <= 86) return "陣雪";
    if (code >= 95) return "雷雨";
    return "其他天氣";
}
int weather_low_temp(int known, double temperature, double threshold) {
    if (!known || !isfinite(temperature) || !isfinite(threshold)) return 0;
    return temperature <= threshold;
}