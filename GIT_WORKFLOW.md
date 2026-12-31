# GitHub 分支與合併操作

老師要求：程式碼公開、每位成員有不同 branch 並實際參與程式開發、組長有效合併至 Master，簡報放上分支與 commit 截圖。

本檔提供操作指令，不會代替成員建立提交，也沒有把檔案上傳 GitHub。

## 已有 GitHub 專案時

沿用原本專案，不要在既有儲存庫中再次 git init。先由組長整合這個版本，通知組員共同基準的 commit。下列 master 請依實際分支確認；若目前是 main，先確認老師是否接受，或由組長統一改名並更新遠端預設分支，不能直接假設兩者相同。

## 還沒有儲存庫時（組長）

在解壓縮後的專案目錄執行；這會建立本機版本紀錄：

```bash
git init -b master
git add .
git commit -m "建立 C 與 GTK 校園助理整合原型"
```

使用真實作者身份；若 Git 未設定身份，設定本人姓名與 email，再提交。不要使用別人的姓名代簽。

接著在 GitHub 建立 **Public** 儲存庫，依 GitHub 該儲存庫顯示的指令設定 origin 並推送。遠端網址需填你們自己的專案，不要照抄別組網址。把組員加入 collaborator。

初始提交可以在說明中註明「由組長以 AI 協助建立整合原型」。vendor/cJSON 是第三方，不列為組員自寫。

## 組員各自開分支

先 clone 組長提供的正確儲存庫，再進入目錄。使用自己的帳號與身份。

組長胡軒睿（115360202）：

```bash
git switch master
git pull --ff-only
git switch -c feature/ui-reminder
```

組員 A 簡讚（115360208）：

```bash
git switch master
git pull --ff-only
git switch -c feature/schedule
```

組員 B 吳秉程（115360209）：

```bash
git switch master
git pull --ff-only
git switch -c feature/route-weather
```

## 開發完成後

先執行 build_and_run.cmd 與 bash test.sh。檢查變更：

```bash
git status
git diff
```

只把自己實際修改、需要交付的檔案加入暫存，再提交。以下為「有修改課表模組時」的例子，沒有修改就不要使用這個提交說明：

```bash
git add schedule.c schedule.h tests/test_core.c
git commit -m "完成課表查詢功能並驗證空課表"
git push -u origin feature/schedule
```

其他分支依實際檔案與內容調整，再於 GitHub 建立指向 master 的 Pull Request。PR 說明包含實際修改、測試結果與截圖。

## 組長合併

確認 PR 內容、測試及作者，使用 GitHub **Create a merge commit** 進行合併，可保留清楚分支關係。不要只覆蓋複製檔案就當作 Merge。

如果採本機合併，先確認工作目錄乾淨、各分支已推送：

```bash
git switch master
git pull --ff-only
git fetch origin
git merge --no-ff origin/feature/schedule -m "合併課表模組"
git merge --no-ff origin/feature/route-weather -m "合併路線與天氣模組"
git merge --no-ff origin/feature/ui-reminder -m "合併介面與提醒整合"
```

發生衝突時先解決，再提交；不要直接丟棄他人的修改。合併後再編譯測試，通過才推送 master：

```bash
git push origin master
git log --graph --oneline --decorate --all
```

錄影與截圖要以真正執行後的紀錄為準。本檔中的指令不代表合併已完成。
