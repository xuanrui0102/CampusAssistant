#include <gtk/gtk.h>
#include <curl/curl.h>
#include <time.h>
#include <string.h>
#include "schedule.h"
#include "route.h"
#include "reminder.h"
#include "ui.h"
#include "weather.h"

typedef struct {
    Schedule schedule;
    Weather weather;
    GtkWidget *window, *sim, *day, *hour, *minute, *location, *speed, *floors, *buffer;
    GtkWidget *covered, *rain, *threshold, *temp, *lat, *lon, *fetch;
    GtkWidget *clock, *next, *departure, *route, *weather_text, *notice, *active;
    GtkWidget *commute;
    GtkWidget *name, *room, *edit_day, *edit_building, *sh, *sm, *eh, *em, *editing;
    GtkWidget *tree, *map, *map_window, *large_map;
    GdkPixbuf *map_image;
    GtkListStore *store;
    int edit_id, busy;
    Route current_route;
    char *data_path;
} App;
static App app;
static const char *days[] = {"星期一", "星期二", "星期三", "星期四", "星期五", "星期六", "星期日"};
static void update(void);
static void refresh_table(void);

static GtkWidget *label(const char *s, const char *css) {
    GtkWidget *w = gtk_label_new(s);
    gtk_label_set_xalign(GTK_LABEL(w), 0);
    gtk_label_set_line_wrap(GTK_LABEL(w), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(w), 60);
    if (css) gtk_style_context_add_class(gtk_widget_get_style_context(w), css);
    return w;
}
static GtkWidget *box(int spacing) { return gtk_box_new(GTK_ORIENTATION_VERTICAL, spacing); }
static void pack(GtkWidget *b, GtkWidget *w) { gtk_box_pack_start(GTK_BOX(b), w, FALSE, FALSE, 0); }
static GtkWidget *spin(int lo, int hi, int value) {
    GtkWidget *w = gtk_spin_button_new_with_range(lo, hi, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(w), value);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(w), TRUE);
    return w;
}
static int val(GtkWidget *w) { return gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(w)); }
static int selected(GtkWidget *w) { return gtk_combo_box_get_active(GTK_COMBO_BOX(w)); }
static GtkWidget *combo(const char **items, int n, int initial) {
    GtkWidget *w = gtk_combo_box_text_new();
    for (int i = 0; i < n; ++i) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(w), items[i]);
    gtk_combo_box_set_active(GTK_COMBO_BOX(w), initial); return w;
}
static GtkWidget *card(const char *title, GtkWidget **content) {
    GtkWidget *frame = gtk_frame_new(NULL), *b = box(10);
    gtk_container_set_border_width(GTK_CONTAINER(b), 18);
    gtk_container_add(GTK_CONTAINER(frame), b);
    pack(b, label(title, "card-title")); *content = b;
    gtk_style_context_add_class(gtk_widget_get_style_context(frame), "card");
    return frame;
}
static void field(GtkWidget *grid, int row, const char *name, GtkWidget *w) {
    gtk_grid_attach(GTK_GRID(grid), label(name, NULL), 0, row, 1, 1);
    gtk_widget_set_hexpand(w, TRUE);
    gtk_grid_attach(GTK_GRID(grid), w, 1, row, 1, 1);
}
static GtkWidget *grid(void) {
    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(g), 10); gtk_grid_set_column_spacing(GTK_GRID(g), 14); return g;
}
static GtkWidget *time_pair(GtkWidget **h, GtkWidget **m, int initial) {
    GtkWidget *b = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    *h = spin(0, 23, initial / 60); *m = spin(0, 59, initial % 60);
    pack(b, *h); pack(b, label(":", NULL)); pack(b, *m); return b;
}
static void message(GtkMessageType type, const char *text) {
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(app.window), GTK_DIALOG_MODAL,
                                         type, GTK_BUTTONS_OK, "%s", text);
    gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
}
static int confirm(const char *text) {
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(app.window), GTK_DIALOG_MODAL,
        GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO, "%s", text);
    int yes = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_YES;
    gtk_widget_destroy(d); return yes;
}
/* Save into a sibling temp file, then replace; memory is updated only on success. */
static int persist(const Schedule *s) {
    char error[512], *tmp = g_strconcat(app.data_path, ".tmp", NULL);
    int ok = schedule_save(s, tmp, error, sizeof error);
    if (ok) {
        GFile *src = g_file_new_for_path(tmp), *dst = g_file_new_for_path(app.data_path);
        GError *ge = NULL;
        ok = g_file_move(src, dst, G_FILE_COPY_OVERWRITE, NULL, NULL, NULL, &ge);
        if (!ok) { g_snprintf(error, sizeof error, "課表替換失敗：%s", ge->message); g_error_free(ge); }
        g_object_unref(src); g_object_unref(dst);
    }
    if (!ok) message(GTK_MESSAGE_ERROR, error);
    g_free(tmp); return ok;
}
static void reset_form(GtkWidget *unused, gpointer data) {
    (void)unused; (void)data;
    app.edit_id = 0;
    gtk_entry_set_text(GTK_ENTRY(app.name), ""); gtk_entry_set_text(GTK_ENTRY(app.room), "");
    gtk_label_set_text(GTK_LABEL(app.editing), "新增課程模式（點選右側課程可編輯）");
    gtk_tree_selection_unselect_all(gtk_tree_view_get_selection(GTK_TREE_VIEW(app.tree)));
}
static void save_course(GtkWidget *unused, gpointer data) {
    (void)unused; (void)data;
    Course c = {.id = app.edit_id, .day = selected(app.edit_day) + 1,
        .start = val(app.sh) * 60 + val(app.sm), .end = val(app.eh) * 60 + val(app.em),
        .building = selected(app.edit_building)};
    const char *name = gtk_entry_get_text(GTK_ENTRY(app.name)), *room = gtk_entry_get_text(GTK_ENTRY(app.room));
    if (strlen(name) >= sizeof c.name || strlen(room) >= sizeof c.room) {
        message(GTK_MESSAGE_ERROR, "名稱或教室過長，請縮短後再儲存。"); return;
    }
    g_strlcpy(c.name, name, sizeof c.name); g_strlcpy(c.room, room, sizeof c.room);
    Schedule copy = app.schedule; char error[512];
    if (!schedule_put(&copy, &c, error, sizeof error)) { message(GTK_MESSAGE_ERROR, error); return; }
    if (persist(&copy)) { app.schedule = copy; refresh_table(); reset_form(NULL, NULL); update(); }
}
static int selected_id(void) {
    GtkTreeModel *model; GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(app.tree)), &model, &it)) return 0;
    int id; gtk_tree_model_get(model, &it, 0, &id, -1); return id;
}
static void selection_changed(GtkTreeSelection *selection, gpointer data) {
    (void)selection; (void)data;
    int id = selected_id();
    for (int i = 0; i < app.schedule.count; ++i) if (app.schedule.items[i].id == id) {
        const Course *c = &app.schedule.items[i]; app.edit_id = id;
        gtk_entry_set_text(GTK_ENTRY(app.name), c->name); gtk_entry_set_text(GTK_ENTRY(app.room), c->room);
        gtk_combo_box_set_active(GTK_COMBO_BOX(app.edit_day), c->day - 1);
        gtk_combo_box_set_active(GTK_COMBO_BOX(app.edit_building), c->building);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(app.sh), c->start / 60);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(app.sm), c->start % 60);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(app.eh), c->end / 60);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(app.em), c->end % 60);
        gtk_label_set_text(GTK_LABEL(app.editing), "編輯既有課程；儲存會更新選取的課程。"); break;
    }
}
static void delete_course(GtkWidget *unused, gpointer data) {
    (void)unused; (void)data;
    int id = selected_id();
    if (!id) { message(GTK_MESSAGE_INFO, "請先點選一堂課程。"); return; }
    if (!confirm("確定刪除選取的課程？")) return;
    Schedule copy = app.schedule;
    if (schedule_delete(&copy, id) && persist(&copy)) {
        app.schedule = copy; refresh_table(); reset_form(NULL, NULL); update();
    }
}
static void demo_courses(GtkWidget *unused, gpointer data) {
    (void)unused; (void)data;
    if (!confirm("以胡軒睿 115-1 課表取代目前課表？需要保留時，請先匯出 CSV。")) return;
    Schedule copy; schedule_demo(&copy);
    if (persist(&copy)) { app.schedule = copy; refresh_table(); reset_form(NULL, NULL); update(); }
}
static void transfer_csv(GtkWidget *unused, gpointer data) {
    (void)unused; int importing = GPOINTER_TO_INT(data);
    GtkWidget *d = gtk_file_chooser_dialog_new(importing ? "匯入課表 CSV" : "匯出課表 CSV",
        GTK_WINDOW(app.window), importing ? GTK_FILE_CHOOSER_ACTION_OPEN : GTK_FILE_CHOOSER_ACTION_SAVE,
        "取消", GTK_RESPONSE_CANCEL, importing ? "匯入" : "匯出", GTK_RESPONSE_ACCEPT, NULL);
    if (!importing) {
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d), "courses_export.csv");
        gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(d), TRUE);
    }
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
        char error[512]; Schedule copy;
        if (importing) {
            if (!schedule_load(&copy, path, error, sizeof error)) message(GTK_MESSAGE_ERROR, error);
            else {
                int utf8 = 1;
                for (int i = 0; i < copy.count; ++i) if (!g_utf8_validate(copy.items[i].name, -1, NULL) ||
                    !g_utf8_validate(copy.items[i].room, -1, NULL)) utf8 = 0;
                if (!utf8) message(GTK_MESSAGE_ERROR, "CSV 必須使用 UTF-8 編碼，原課表未變更。");
                else if (confirm("匯入會取代目前課表，確定繼續？") && persist(&copy)) {
                    app.schedule = copy; refresh_table(); reset_form(NULL, NULL); update();
                }
            }
        } else if (!schedule_save(&app.schedule, path, error, sizeof error)) message(GTK_MESSAGE_ERROR, error);
        else message(GTK_MESSAGE_INFO, "課表 CSV 匯出成功。");
        g_free(path);
    }
    gtk_widget_destroy(d);
}
static void refresh_table(void) {
    gtk_list_store_clear(app.store);
    for (int i = 0; i < app.schedule.count; ++i) {
        const Course *c = &app.schedule.items[i]; GtkTreeIter it; char a[32], b[32], t[80], dest[180];
        format_clock(c->start, a, sizeof a); format_clock(c->end, b, sizeof b);
        g_snprintf(t, sizeof t, "%s–%s", a, b);
        g_snprintf(dest, sizeof dest, "%s %s", building_names[c->building], c->room);
        gtk_list_store_append(app.store, &it);
        gtk_list_store_set(app.store, &it, 0, c->id, 1, c->day, 2, c->start,
                           3, days[c->day - 1], 4, t, 5, c->name, 6, dest, -1);
    }
}
static gint sort_courses(GtkTreeModel *m, GtkTreeIter *a, GtkTreeIter *b, gpointer user) {
    (void)user; int da, db, ta, tb;
    gtk_tree_model_get(m, a, 1, &da, 2, &ta, -1); gtk_tree_model_get(m, b, 1, &db, 2, &tb, -1);
    return da == db ? ta - tb : da - db;
}
static void changed(GtkWidget *w, gpointer data) { (void)w; (void)data; update(); }
static gboolean tick(gpointer data) { (void)data; update(); return G_SOURCE_CONTINUE; }
static void update(void) {
    if (!app.clock) return;
    int sim = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(app.sim));
    gtk_widget_set_sensitive(app.day, sim); gtk_widget_set_sensitive(app.hour, sim);
    gtk_widget_set_sensitive(app.minute, sim); gtk_widget_set_sensitive(app.rain, sim);
    gtk_widget_set_sensitive(app.temp, sim);
    time_t raw = time(NULL); struct tm *tm = localtime(&raw);
    int day = sim ? selected(app.day) + 1 : (tm->tm_wday ? tm->tm_wday : 7);
    int minute = sim ? val(app.hour) * 60 + val(app.minute) : tm->tm_hour * 60 + tm->tm_min;
    char text[2048], now[32]; format_clock(minute, now, sizeof now);
    if (sim) g_snprintf(text, sizeof text, "情境模擬中  ·  %s %s（時間不自動前進）", days[day - 1], now);
    else g_snprintf(text, sizeof text, "電腦本機時間  ·  %04d/%02d/%02d %s %s", tm->tm_year + 1900,
                     tm->tm_mon + 1, tm->tm_mday, days[day - 1], now);
    gtk_label_set_text(GTK_LABEL(app.clock), text);
    const Course *active = schedule_active(&app.schedule, day, minute);
    g_snprintf(text, sizeof text, "目前課程：%s", active ? active->name : "目前沒有進行中的課程");
    gtk_label_set_text(GTK_LABEL(app.active), text);
    int offset = 0; const Course *c = schedule_next(&app.schedule, day, minute, &offset);
    int rain_known = sim || app.weather.valid;
    int rain = sim ? val(app.rain) : app.weather.rain_probability;
    int wet = reminder_bring_umbrella(rain_known, rain, val(app.threshold));
    int covered = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(app.covered));
    route_set_commute_minutes(val(app.commute));
    memset(&app.current_route, 0, sizeof app.current_route);
    if (c) {
        char start[32], end[32], when[64]; format_clock(c->start, start, sizeof start);
        format_clock(c->end, end, sizeof end);
        if (offset == 0) g_strlcpy(when, "今天", sizeof when);
        else g_snprintf(when, sizeof when, "%d 天後", offset);
        g_snprintf(text, sizeof text, "%s\n%s %s %s–%s\n%s · 教室 %s", c->name, when,
                   days[c->day - 1], start, end, building_names[c->building], c->room);
		char countdown[80];
		int until_class = offset * 1440 + c->start - minute;

		g_snprintf(countdown, sizeof countdown,"\n距離上課還有 %d 分鐘", until_class);

		g_strlcat(text, countdown, sizeof text);
        gtk_label_set_text(GTK_LABEL(app.next), text);
        Route r;
        if (route_find(selected(app.location), c->building, covered,
                       gtk_spin_button_get_value(GTK_SPIN_BUTTON(app.speed)), &r)) {
            app.current_route = r;
            int depart = departure_minute(offset * 1440 + c->start, r.minutes, val(app.floors), val(app.buffer));
            int remaining = depart - minute; char clock[64]; format_clock(depart, clock, sizeof clock);
            g_snprintf(text, sizeof text, "最晚出發：%s\n宿舍通勤估計 %d 分鐘 ＋ 上樓 %d 分鐘 ＋ 準備 %d 分鐘",
                       clock, r.minutes, val(app.floors), val(app.buffer));
            gtk_label_set_text(GTK_LABEL(app.departure), text);
            GString *path = g_string_new(NULL);
            for (int i = 0; i < r.count; ++i) {
                if (i) g_string_append(path, " → ");
                g_string_append(path, building_names[r.nodes[i]]);
            }
            g_string_append(path, "\n依你提供的 5–10 分鐘估算；預設取上限 10 分鐘。非實際街道路線導航。");
            gtk_label_set_text(GTK_LABEL(app.route), path->str); g_string_free(path, TRUE);
            if (remaining > 0) g_snprintf(text, sizeof text, "距離最晚出發還有 %d 分鐘。%s", remaining,
                wet ? " 降雨機率達提醒門檻，建議帶傘。" : (!rain_known ? " 天氣尚未取得，請自行確認是否帶傘。" : ""));
            else if (remaining == 0) g_snprintf(text, sizeof text, "現在就是最晚出發時間，請準備出發！%s", wet ? " 請帶傘。" : "");
            else g_snprintf(text, sizeof text, "已超過建議出發時間 %d 分鐘，可能無法提前抵達，請立即出發。%s",
                            -remaining, wet ? " 請帶傘。" : "");
            gtk_label_set_text(GTK_LABEL(app.notice), text);
        } else {
            gtk_label_set_text(GTK_LABEL(app.departure), "地點待確認，暫不提供出發時間。");
            gtk_label_set_text(GTK_LABEL(app.route), "請在課表管理選擇已確認的上課建築。");
            gtk_label_set_text(GTK_LABEL(app.notice), "課程地點尚未確認，不能可靠估算通勤。");
        }
    } else {
        gtk_label_set_text(GTK_LABEL(app.next), "尚無課程\n請到「課表管理」新增或匯入課程。");
        gtk_label_set_text(GTK_LABEL(app.departure), "尚無出發時間");
        gtk_label_set_text(GTK_LABEL(app.route), "新增課程後即可計算路線。");
        gtk_label_set_text(GTK_LABEL(app.notice), "目前沒有可計算的下堂課。");
    }
    if (sim) g_snprintf(text, sizeof text,
        "模擬天氣｜%d °C\n情境降雨機率 %d%%｜提醒門檻 %d%%\n%s\n此處為自行設定的展示資料，不是真實預報。",
        val(app.temp), rain, val(app.threshold), wet ? "建議攜帶雨傘" : "未達帶傘提醒門檻，仍請留意天候");
    else if (app.weather.valid) g_snprintf(text, sizeof text,
        "Open-Meteo｜%.1f °C · %s\n未來三個小時整點預報的最高降雨機率：%d%%\n%s\n資料時間（臺北）：%s\n區域預報，不代表校內某條路線即時下雨。",
        app.weather.temperature, weather_description(app.weather.weather_code), rain,
        wet ? "建議攜帶雨傘" : "未達提醒門檻，仍請留意天候", app.weather.updated);
    else g_snprintf(text, sizeof text, "尚無有效的即時天氣資料。\n%s\n按「更新真實天氣」，或切回情境模擬。",
                    app.weather.error[0] ? app.weather.error : "尚未連線查詢。");
    gtk_label_set_text(GTK_LABEL(app.weather_text), text);
    if (app.map) gtk_widget_queue_draw(app.map);
    if (app.large_map) gtk_widget_queue_draw(app.large_map);
}
typedef struct { double lat, lon; Weather result; } WeatherJob;
static gboolean weather_done(gpointer ptr) {
    WeatherJob *job = ptr; app.weather = job->result; app.busy = 0;
    gtk_widget_set_sensitive(app.fetch, TRUE);
    gtk_button_set_label(GTK_BUTTON(app.fetch), "更新真實天氣");
    update();
    if (!app.weather.valid) message(GTK_MESSAGE_WARNING, app.weather.error);
    g_free(job); return G_SOURCE_REMOVE;
}
static gpointer weather_worker(gpointer ptr) {
    WeatherJob *job = ptr; weather_fetch(job->lat, job->lon, &job->result);
    g_idle_add(weather_done, job); return NULL;
}
static void fetch_weather(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    if (app.busy) return;
    WeatherJob *job = g_new0(WeatherJob, 1);
    job->lat = gtk_spin_button_get_value(GTK_SPIN_BUTTON(app.lat));
    job->lon = gtk_spin_button_get_value(GTK_SPIN_BUTTON(app.lon));
    app.busy = 1; gtk_widget_set_sensitive(app.fetch, FALSE);
    gtk_button_set_label(GTK_BUTTON(app.fetch), "更新中（最多約 18 秒）…");
    g_thread_unref(g_thread_new("weather", weather_worker, job));
}
/* Building centers read from the USER-SUPPLIED 1171x718 map.
 * These are image pixels, not latitude/longitude, entrances or walkable paths. */
static const double pos[BUILDING_COUNT][2] = {
    {965,218}, {403,285}, {273,296}, {250,400}, {420,510},
    {1060,600}, {745,470}, {710,265}, {0,0}
};
static gboolean draw_map(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)data;
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    cairo_set_source_rgb(cr, 1, 1, 1); cairo_paint(cr);
    if (!app.map_image) {
        PangoLayout *layout = gtk_widget_create_pango_layout(w, "找不到 assets/ntut_campus_map.png，請保留完整專案資料夾。");
        cairo_set_source_rgb(cr,.4,.2,.1); cairo_move_to(cr,12,20);
        pango_cairo_show_layout(cr,layout); g_object_unref(layout); return FALSE;
    }
    double iw = gdk_pixbuf_get_width(app.map_image), ih = gdk_pixbuf_get_height(app.map_image);
    double scale = MIN(width/iw, height/ih);
    double ox = (width-iw*scale)/2, oy = (height-ih*scale)/2;
    cairo_save(cr); cairo_translate(cr,ox,oy); cairo_scale(cr,scale,scale);
    gdk_cairo_set_source_pixbuf(cr,app.map_image,0,0); cairo_paint(cr); cairo_restore(cr);
    if (app.current_route.count > 1) {
        int to=app.current_route.nodes[app.current_route.count-1];
        if (to>=0 && to<BUILDING_UNKNOWN) {
            /* Dashed straight line indicates a relationship only; no road route is asserted. */
            double dash[]={7,6}; cairo_set_dash(cr,dash,2,0);
            cairo_set_source_rgba(cr,.02,.4,.7,.85); cairo_set_line_width(cr,3);
            cairo_move_to(cr,ox+pos[0][0]*scale,oy+pos[0][1]*scale);
            cairo_line_to(cr,ox+pos[to][0]*scale,oy+pos[to][1]*scale); cairo_stroke(cr);
            cairo_set_dash(cr,NULL,0,0);
        }
    }
    for (int i=0;i<BUILDING_UNKNOWN;++i) {
        double x=ox+pos[i][0]*scale,y=oy+pos[i][1]*scale;
        int target=app.current_route.count>0 && app.current_route.nodes[app.current_route.count-1]==i;
        cairo_set_source_rgba(cr,1,1,1,.92); cairo_arc(cr,x,y,12,0,6.2831853); cairo_fill(cr);
        if (i==BUILDING_DORM) cairo_set_source_rgb(cr,.94,.43,.1);
        else if(target) cairo_set_source_rgb(cr,.02,.4,.7);
        else cairo_set_source_rgb(cr,.25,.31,.39);
        cairo_arc(cr,x,y,10,0,6.2831853); cairo_fill(cr);
        char number[8]; g_snprintf(number,sizeof number,"%d",i+1);
        PangoLayout *layout=gtk_widget_create_pango_layout(w,number);
        PangoFontDescription *font=pango_font_description_from_string("Sans Bold 10");
        pango_layout_set_font_description(layout,font); pango_font_description_free(font);
        int tw,th;pango_layout_get_pixel_size(layout,&tw,&th);
        cairo_set_source_rgb(cr,1,1,1);cairo_move_to(cr,x-tw/2.,y-th/2.);
        pango_cairo_show_layout(cr,layout);g_object_unref(layout);
    }
    return FALSE;
}
static void zoom_map(GtkWidget *unused, gpointer data) {
    (void)unused; (void)data;
    if(app.map_window) {gtk_window_present(GTK_WINDOW(app.map_window));return;}
    app.map_window=gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g_object_add_weak_pointer(G_OBJECT(app.map_window),(gpointer*)&app.map_window);
    gtk_window_set_title(GTK_WINDOW(app.map_window),"北科大校園地圖（建物位置示意）");
    gtk_window_set_transient_for(GTK_WINDOW(app.map_window),GTK_WINDOW(app.window));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(app.map_window),TRUE);
    gtk_window_set_default_size(GTK_WINDOW(app.map_window),1160,760);
    GtkWidget *scroll=gtk_scrolled_window_new(NULL,NULL);
    gtk_container_add(GTK_CONTAINER(app.map_window),scroll);
    app.large_map=gtk_drawing_area_new();
    g_object_add_weak_pointer(G_OBJECT(app.large_map),(gpointer*)&app.large_map);
    gtk_widget_set_size_request(app.large_map,1171,718);
    gtk_container_add(GTK_CONTAINER(scroll),app.large_map);
    g_signal_connect(app.large_map,"draw",G_CALLBACK(draw_map),NULL);
    gtk_widget_show_all(app.map_window);
}
static GtkWidget *button(const char *text, GCallback callback, gpointer data) {
    GtkWidget *w = gtk_button_new_with_label(text);
    g_signal_connect(w, "clicked", callback, data); return w;
}
static void connect_update(GtkWidget *w, const char *signal) { g_signal_connect(w, signal, G_CALLBACK(changed), NULL); }
static GtkWidget *overview(void) {
    GtkWidget *page = box(14); gtk_container_set_border_width(GTK_CONTAINER(page), 18);
    app.clock = label("", "clock"); pack(page, app.clock);
    GtkWidget *columns = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18); pack(page, columns);
    GtkWidget *left = box(14), *right = box(14);
    gtk_box_pack_start(GTK_BOX(columns), left, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(columns), right, TRUE, TRUE, 0);
    GtkWidget *content, *frame = card("NEXT CLASS / 下一堂課", &content); pack(left, frame);
    app.next = label("", "next"); pack(content, app.next);
    app.active = label("", "muted"); pack(content, app.active);
    frame = card("LEAVE ON TIME / 出發規劃", &content); pack(left, frame);
    app.departure = label("", "departure"); pack(content, app.departure);
    app.route = label("", NULL); pack(content, app.route);
    frame = card("WEATHER / 天氣與帶傘", &content); pack(right, frame);
    app.weather_text = label("", NULL); pack(content, app.weather_text);
    app.fetch = button("更新真實天氣", G_CALLBACK(fetch_weather), NULL); pack(content, app.fetch);
    pack(content, label("模擬模式不會被真實天氣覆寫；切回正常模式即可查看查詢結果。", "muted"));
    frame = card("REMINDER / 行動提醒", &content); pack(right, frame);
    app.notice = label("", "notice"); pack(content, app.notice);
    pack(page, label("115-1 課表依你提供的圖片與補充轉錄。通勤依你估計的 5–10 分鐘；非官方導航，上樓與準備另外計入。", "muted"));
    return page;
}
static GtkWidget *schedule_page(void) {
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
    gtk_container_set_border_width(GTK_CONTAINER(page), 18);
    GtkWidget *left = box(10); gtk_widget_set_size_request(left, 320, -1);
    pack(page, left); pack(left, label("課程資料", "next"));
    app.editing = label("新增課程模式（點選右側課程可編輯）", "muted"); pack(left, app.editing);
    GtkWidget *g = grid(); pack(left, g);
    app.name = gtk_entry_new(); app.room = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(app.name), "例如：微積分");
    gtk_entry_set_placeholder_text(GTK_ENTRY(app.room), "例如：302");
    app.edit_day = combo(days, 7, 3); app.edit_building = combo(building_names, BUILDING_COUNT, 1);
    field(g, 0, "課程名稱", app.name); field(g, 1, "星期", app.edit_day);
    field(g, 2, "開始時間", time_pair(&app.sh, &app.sm, 790));
    field(g, 3, "結束時間", time_pair(&app.eh, &app.em, 900));
    field(g, 4, "建築", app.edit_building); field(g, 5, "教室", app.room);
    pack(left, button("儲存課程（自動寫入檔案）", G_CALLBACK(save_course), NULL));
    pack(left, button("清空表單 / 新增另一堂課", G_CALLBACK(reset_form), NULL));
    pack(left, button("刪除選取課程", G_CALLBACK(delete_course), NULL));
    pack(left, button("匯入 CSV（取代課表）", G_CALLBACK(transfer_csv), GINT_TO_POINTER(1)));
    pack(left, button("匯出 CSV", G_CALLBACK(transfer_csv), GINT_TO_POINTER(0)));
    pack(left, button("載入我的 115-1 課表", G_CALLBACK(demo_courses), NULL));
    pack(left, label("每次新增、修改、刪除皆會保存。CSV 使用 UTF-8；可先匯出查看格式。", "muted"));
    app.store = gtk_list_store_new(7, G_TYPE_INT, G_TYPE_INT, G_TYPE_INT, G_TYPE_STRING,
                                  G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    gtk_tree_sortable_set_default_sort_func(GTK_TREE_SORTABLE(app.store), sort_courses, NULL, NULL);
    gtk_tree_sortable_set_sort_column_id(GTK_TREE_SORTABLE(app.store), GTK_TREE_SORTABLE_DEFAULT_SORT_COLUMN_ID, GTK_SORT_ASCENDING);
    app.tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(app.store));
    const char *titles[] = {"星期", "時間", "課程", "上課地點"};
    for (int i = 0; i < 4; ++i) {
        GtkCellRenderer *r = gtk_cell_renderer_text_new();
        GtkTreeViewColumn *col = gtk_tree_view_column_new_with_attributes(titles[i], r, "text", i+3, NULL);
        gtk_tree_view_column_set_resizable(col, TRUE); gtk_tree_view_append_column(GTK_TREE_VIEW(app.tree), col);
    }
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(app.tree)), "changed", G_CALLBACK(selection_changed), NULL);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scroll), app.tree);
    gtk_box_pack_start(GTK_BOX(page), scroll, TRUE, TRUE, 0); return page;
}
static GtkWidget *settings_page(void) {
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
    gtk_container_set_border_width(GTK_CONTAINER(page), 18);
    GtkWidget *left = box(12); gtk_widget_set_size_request(left, 390, -1); pack(page, left);
    pack(left, label("位置、移動與模擬設定", "next"));
    app.sim = gtk_check_button_new_with_label("啟用情境模擬（時間、天氣手動設定）");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app.sim), TRUE); pack(left, app.sim);
    GtkWidget *g = grid(); pack(left, g);
    app.day = combo(days, 7, 0); field(g, 0, "模擬星期", app.day);
    field(g, 1, "模擬時間", time_pair(&app.hour, &app.minute, 9*60+50));
    app.location = combo(building_names, BUILDING_COUNT, BUILDING_DORM);
    gtk_widget_set_sensitive(app.location, FALSE);
    field(g, 2, "預設出發點", app.location);
    app.speed = gtk_spin_button_new_with_range(.5, 2., .1);
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(app.speed), 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(app.speed), 1.0);
    gtk_widget_set_sensitive(app.speed, FALSE);
    field(g, 3, "步行速度倍率（固定）", app.speed);
    app.floors = spin(0, 30, 2); app.buffer = spin(0, 60, 3);
    field(g, 4, "上樓時間（分）", app.floors); field(g, 5, "提前準備（分）", app.buffer);
    app.rain = spin(0, 100, 70); app.temp = spin(-20, 50, 22); app.threshold = spin(1, 100, 50);
    field(g, 6, "模擬降雨機率 %", app.rain); field(g, 7, "模擬溫度 °C", app.temp);
    field(g, 8, "帶傘提醒門檻 %", app.threshold);
    app.covered = gtk_check_button_new_with_label("遮雨導航尚未建置，本版採宿舍直達時間估算"); pack(left, app.covered);
    gtk_widget_set_sensitive(app.covered, FALSE);
    app.lat = gtk_spin_button_new_with_range(-90, 90, .001);
    app.lon = gtk_spin_button_new_with_range(-180, 180, .001);
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(app.lat), 4); gtk_spin_button_set_digits(GTK_SPIN_BUTTON(app.lon), 4);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(app.lat), 25.0423);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(app.lon), 121.5353);
    field(g, 9, "查詢緯度", app.lat); field(g, 10, "查詢經度", app.lon);
    app.commute = spin(1, 180, 10); field(g, 11, "宿舍單程估計（分）", app.commute);
    pack(left, label("通勤預設為你提供範圍的上限 10 分鐘，可依實測調整。預估上樓 2 分鐘、提前準備 3 分鐘，體育在五樓可另加上樓時間。課表會保存；其他設定每次開啟回到預設。", "muted"));
    GtkWidget *right = box(10); gtk_box_pack_start(GTK_BOX(page), right, TRUE, TRUE, 0);
    pack(right, label("北科大校園地圖", "next"));
    app.map_image = gdk_pixbuf_new_from_file("assets/ntut_campus_map.png", NULL);
    pack(right, button("放大校園地圖", G_CALLBACK(zoom_map), NULL));
    app.map = gtk_drawing_area_new(); gtk_widget_set_size_request(app.map, 580, 380);
    gtk_box_pack_start(GTK_BOX(right), app.map, TRUE, TRUE, 0);
    g_signal_connect(app.map, "draw", G_CALLBACK(draw_map), NULL);
    pack(right, label("①東校區宿舍 ②二教 ③一教 ④四教\n⑤共同 ⑥億光 ⑦綜科 ⑧學生活動中心\n橘點：宿舍　藍點：下堂課建築\n虛線僅連結建物位置，不是可直接走的路線。\n通勤仍採你提供的5–10分鐘粗估，未由圖片換算距離。", "muted"));
    connect_update(app.sim, "toggled"); connect_update(app.day, "changed");
    connect_update(app.hour, "value-changed"); connect_update(app.minute, "value-changed");
    connect_update(app.location, "changed"); connect_update(app.speed, "value-changed");
    connect_update(app.floors, "value-changed"); connect_update(app.buffer, "value-changed");
    connect_update(app.rain, "value-changed"); connect_update(app.temp, "value-changed");
    connect_update(app.threshold, "value-changed"); connect_update(app.covered, "toggled");
    connect_update(app.commute, "value-changed");
    return page;
}
static GtkWidget *about_page(void) {
    GtkWidget *b = box(16); gtk_container_set_border_width(GTK_CONTAINER(b), 24);
    pack(b, label("智慧校園生活助理 / Campus Assistant", "next"));
    pack(b, label("把課表、位置與天氣轉換成實際行動：何時出發、走哪條路、要不要帶傘。", NULL));
    pack(b, label("小組成員（分工為建議配置）\n胡軒睿 115360202：介面、提醒與整合\n簡讚 115360208：課表與檔案處理\n吳秉程 115360209：路線與天氣", NULL));
    pack(b, label("課堂技術\n• 陣列：課表與路網資料。\n• 指標：傳遞並更新課程與查詢結果。\n• struct：Course、Schedule、Route、Weather。\n• 函式、迴圈與條件判斷：搜尋下一堂課、驗證資料。\n• 檔案讀寫：UTF-8 CSV 匯入、匯出與持久保存。", NULL));
    pack(b, label("自訂函式庫\nschedule.c/.h：課表與 CSV\nroute.c/.h：Dijkstra 通勤模型與時間格式\nreminder.c/.h：出發與帶傘規則\nweather.c/.h：網路預報與 JSON 解析", NULL));
    pack(b, label("課外技術\nGTK 3：圖形介面與事件處理\nlibcurl：HTTPS 天氣查詢\ncJSON 1.7.19：解析 JSON\nGLib 執行緒：查詢天氣時保持畫面可操作", NULL));
    pack(b, label("已完成：個人課表、宿舍通勤模型、出發提醒、天氣查詢、模擬模式。\n未串接：校園帳號、官方課表、成績；無背景推播或手機定位。\n提醒顯示於程式視窗，使用者需保持程式開啟；正常模式使用電腦本機時區。", "muted"));
    GtkWidget *link = gtk_link_button_new_with_label("https://open-meteo.com/", "天氣來源：Open-Meteo（CC BY 4.0）"); pack(b, link);
    return b;
}
int ui_run(int argc, char **argv) {
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return 1;
    gtk_init(&argc, &argv);
    app.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(app.window), "智慧校園生活助理 | C + GTK");
    gtk_window_set_default_size(GTK_WINDOW(app.window), 1160, 800);
    g_signal_connect(app.window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css,
        "window{background:#f1f5f9;color:#172b42;} label{font-size:14px;}"
        "button{padding:7px 12px;} entry,spinbutton,combobox{font-size:14px;}"
        ".hero{background:#142d4e;color:white;padding:18px;}"
        ".hero label{color:white;} .brand{font-size:25px;font-weight:bold;}"
        ".card{background:white;border:1px solid #dae2ec;border-radius:10px;}"
        ".card-title{color:#58718e;font-size:12px;font-weight:bold;}"
        ".next{font-size:21px;font-weight:bold;} .departure{font-size:19px;color:#087b8e;font-weight:bold;}"
        ".notice{font-size:17px;color:#9b4e0d;} .clock{font-size:16px;font-weight:bold;}"
        ".muted{font-size:12px;color:#60748b;} treeview{font-size:14px;}"
        "notebook header{background:#e6edf5;} notebook tab{padding:10px 18px;}", -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
    GtkWidget *root = box(0); gtk_container_add(GTK_CONTAINER(app.window), root);
    GtkWidget *hero = box(6); gtk_style_context_add_class(gtk_widget_get_style_context(hero), "hero");
    pack(hero, label("CAMPUS ASSISTANT  /  智慧校園生活助理", "brand"));
    pack(hero, label("課表 × 校園路線 × 天氣，讓每一次出發都有準備。", NULL)); pack(root, hero);
    GtkWidget *tabs = gtk_notebook_new(); gtk_box_pack_start(GTK_BOX(root), tabs, TRUE, TRUE, 0);
    /* Build widgets before first update; settings owns simulation controls. */
    GtkWidget *dash = overview(), *courses = schedule_page(), *settings = settings_page(), *about = about_page();
    GtkWidget *pages[] = {dash, courses, settings, about};
    const char *names[] = {"今日總覽", "課表管理", "位置與模擬", "技術與說明"};
    for (int i = 0; i < 4; ++i) {
        GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
        gtk_container_add(GTK_CONTAINER(scroll), pages[i]);
        gtk_notebook_append_page(GTK_NOTEBOOK(tabs), scroll, gtk_label_new(names[i]));
    }
    /* Launchers set cwd to the project directory. UTF-8 absolute path enables Unicode usernames on Windows. */
    char *cwd = g_get_current_dir();
    app.data_path = g_build_filename(cwd, "courses_115_1.csv", NULL);
    g_free(cwd);
    char error[512];
    if (!g_file_test(app.data_path, G_FILE_TEST_EXISTS)) {
        schedule_demo(&app.schedule); persist(&app.schedule);
    } else if (!schedule_load(&app.schedule, app.data_path, error, sizeof error)) {
        app.schedule = (Schedule){ .next_id = 1 }; message(GTK_MESSAGE_WARNING, error);
    } else {
        for (int i = 0; i < app.schedule.count; ++i) {
            Course *c = &app.schedule.items[i];
            if (!g_utf8_validate(c->name, -1, NULL) || !g_utf8_validate(c->room, -1, NULL)) {
                app.schedule = (Schedule){ .next_id = 1 };
                message(GTK_MESSAGE_WARNING, "課表不是 UTF-8 編碼；未載入，原檔案保留。請先備份並轉為 UTF-8。"); break;
            }
        }
    }
    refresh_table(); update(); gtk_widget_show_all(app.window);
    g_timeout_add_seconds(1, tick, NULL);
    gtk_main();
    /* A detached request may still be completing; process exit reclaims it. */
    if (!app.busy) curl_global_cleanup();
    return 0;
}
