# 智慧校園生活助理：北科115-1個人課表與校園地圖版 v5

本版保留三人模組分工，並依胡軒睿提供的課表與補充更新資料。完整課表見 MY_TIMETABLE.md。

## 執行

1. 解壓縮到新的資料夾，保留舊版，不混用舊的課表檔案。
2. MSYS2 UCRT64 安裝依賴：

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gtk3 mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-curl
```

3. 雙擊 build_and_run.cmd。首次啟動會依截圖建立16個上課區塊，保存為 courses_115_1.csv。
4. 以後可雙擊 run.cmd；修改程式碼後重新執行 build_and_run.cmd。
5. 若 MSYS2 不在 C:\msys64，修改 cmd 的 MSYS2_ROOT。

啟動檔會設定專案為工作目錄及 DLL 路徑；不需要改電腦全域 PATH。不含 Windows exe，會在本機編譯；GTK/curl DLL 仍來自已安裝的 UCRT64。

## 這版的差異

- 使用你的115-1課表、課名、節次與實際教室。
- 班週會依補充設為第二教學大樓203；體育為學生活動中心5樓。
- 固定從北科大東校區宿舍出發；以本人提供5–10分鐘粗估的上限10分鐘作為預設。
- 預設上樓2分鐘、準備3分鐘，都可調整；不把這些預設當成量測結果。
- 預設模擬星期一09:50，下一堂為10:10數位邏輯設計，二教201；預設最晚09:55出門。
- 沒有實際遮雨路線資料，停用遮雨路線選項；關係圖不是地理地圖。
- 正常模式使用電腦本機星期與時間，並每秒更新。請確認Windows為臺北時區。
- 情境模擬時間固定；真實天氣和模擬天氣分開顯示。

## 頁面與操作

- 今日總覽：下堂課、宿舍出發時間、通勤關係、天氣與帶傘建議。
- 課表管理：新增／修改／刪除、UTF-8 CSV匯入匯出、自動保存；按「載入我的115-1課表」可還原（先備份自己的修改）。
- 位置與模擬：調整模擬星期／時間、降雨、通勤分鐘、上樓與準備時間。出發點固定宿舍。
- 技術與說明：三人建議分工、課堂技術、自訂模組、第三方套件及限制。

除課表外的設定在重新開啟時回到預設。出發規劃每次均假設人在宿舍；若已在校內，請不要把這個假設當成定位結果。學期課表每週循環，沒有停課／假日行事曆。

## 天氣

來源 Open-Meteo https://open-meteo.com/ ，資料 CC BY 4.0；免金鑰介面適用非商業學生展示，正式部署需再確認條款。

取消模擬後按「更新真實天氣」，取得current溫度與資料時間起三個整點預報的最高降雨機率，顯示臺北資料時間。它是當下附近區域預報，不是某間教室即時下雨，也不是下週課程時段的預報。預設座標25.0423,121.5353，可調整。

查詢有18秒逾時且在背景執行，失敗會標示，不假造預報；未取得天氣會提醒自行確認。HTTPS驗證保持開啟；自訂可信CA可用 CURL_CA_BUNDLE 或 SSL_CERT_FILE。模擬模式資料明確標示，不被真實查詢覆寫。

## CSV與檔案

課表保存為專案目錄的 courses_115_1.csv；匯入參考 examples/ntut_115_1.csv。

格式：id,day,start,end,building,name,room,version。day為1到7；start/end為午夜起的分鐘數；version為1。

建築代碼：0東校區宿舍、1第二教學大樓、2第一教學大樓、3第四教學大樓、4共同科館、5億光大樓、6綜合科館、7學生活動中心、8地點待確認。

**不要匯入舊v1/v2的CSV**，建築代碼不同。UTF-8支援中文、逗號、引號，不支援欄位內換行。重疊或非法資料會拒絕；錯誤匯入保留原資料。最多160堂。新增修改刪除先寫暫存檔，再替換正式檔。

## 程式與分工

成員：胡軒睿115360202、簡讚115360208、吳秉程115360209。功能分工為建議配置，依真實參與確認；不把提供的原型當作每人已開發的紀錄。

- main.c / ui.c/.h：入口與GTK整合，建議胡軒睿接手。
- reminder.c/.h：出發與帶傘規則，建議胡軒睿接手。
- schedule.c/.h / file_util.h：課表、CSV、UTF-8路徑，建議簡讚接手。
- route.c/.h / weather.c/.h：Dijkstra通勤模型、HTTPS與JSON，建議吳秉程接手。
- types.h：共用資料契約。
- vendor/cJSON：第三方MIT函式庫，原授權保留。

請閱讀 TEAM_PLAN.md、GIT_WORKFLOW.md、TEACHER_CHECKLIST.md、REPORT_NOTES.md、DEMO_SCRIPT.md、evidence/README.md。GitHub、簡報、影片與實際分支提交仍需小組完成。

## 編譯與測試

```bash
bash build.sh --run
bash test.sh
# 額外真實網路查詢
bash test.sh --live
```

手動編譯：

```bash
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic main.c ui.c reminder.c schedule.c route.c weather.c vendor/cJSON.c -o campus.exe $(pkg-config --cflags --libs gtk+-3.0 libcurl) -lm
```

若無法覆寫exe先關閉舊視窗；缺DLL用run.cmd；編輯器紅線先以build.sh實際結果判斷。所有程式與CSV使用UTF-8。

驗證範圍見 VERIFICATION.md。開發端Linux編譯與邏輯測試不能取代Windows實機畫面確認。

## 校園地圖

assets/ntut_campus_map_source.webp 保留使用者原圖；ntut_campus_map.png 僅作格式轉換，方便GTK載入。原圖沒有裁切或重畫。顯示時以等比例縮放，另外由Cairo疊加建築中心標記與關係虛線，可按放大查看。標記不是校門或建築入口，沒有推導道路長度、過街點、遮雨或安全步行路線。通勤時間仍採本人提供的估計。來源與限制見 assets/MAP_SOURCE.md。
