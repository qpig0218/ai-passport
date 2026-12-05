#include "passport_text.h"

#include "passport_cfg.h"
#include "shell_ids.h"

#include <stdio.h>

static const char *const k_zh[TX_COUNT] = {
    "護照", "識別證", "語音便條", "番茄鐘", "相簿", "行事曆", "小遊戲", "待機",
    "Tesla 鑰匙", "NFC", "硬體測試", "設定",
    "長按返回", "上下選擇  確定進入", "上下翻頁",
    "開", "關", "顯示於主選單", "亮度", "休眠秒數", "待機秒數", "語言", "繁體中文",
    "電量", "關於", "Wi-Fi", "藍牙", "尚未設定", "已儲存", "失敗",
    "正面", "背面", "手機條碼", "藍牙編輯", "熱點編輯",
    "錄音", "便條清單", "播放", "刪除", "變聲", "原聲", "尖聲", "低沉",
    "秒數", "音量", "快捷鍵", "無", "長按上鍵", "長按下鍵", "沒有便條", "錄音中",
    "工作", "休息", "長休息", "循環", "變暗", "開始", "暫停",
    "尚無照片", "上傳照片",
    "今日", "月曆", "同步", "沒有行程", "尚未對時", "宜", "忌",
    "分數", "最高", "結束",
    "配對", "指令", "狀態", "車身號碼", "角色", "車主", "駕駛", "自動連線",
    "需實車測試", "解鎖", "上鎖", "喚醒", "後車廂", "充電口", "充電狀態", "尚未產生金鑰",
    "被動標籤", "請用手機寫入", "不支援複製門禁或悠遊卡", "讀卡機未編譯",
    "螢幕", "按鍵", "音訊", "無線網路", "低功耗",
    "熱點已開", "即將休眠", "條碼格式錯誤",
    "通知", "未與 iPhone 配對", "名片", "尚未寫入 NVS", "沒有讀卡器，加密會話未完成",
};

static const char *const k_en[TX_COUNT] = {
    "Passport", "Badge", "Voice Memo", "Pomodoro", "Album", "Calendar", "Game", "Idle",
    "Tesla Key", "NFC", "Hardware", "Settings",
    "Hold OK to go back", "Up/Down select  OK enter", "Up/Down flip",
    "On", "Off", "Show on launcher", "Brightness", "Sleep seconds", "Idle seconds", "Language", "Traditional Chinese",
    "Battery", "About", "Wi-Fi", "Bluetooth", "Not set", "Saved", "Failed",
    "Front", "Back", "Carrier barcode", "Edit over BLE", "Edit over hotspot",
    "Record", "Memo list", "Play", "Delete", "Pitch", "Normal", "High", "Low",
    "Seconds", "Volume", "Shortcut", "None", "Hold Up", "Hold Down", "No memos", "Recording",
    "Work", "Break", "Long break", "Cycles", "Dim", "Start", "Pause",
    "No photos", "Upload photos",
    "Today", "Month", "Sync", "No events", "Clock not set", "Suitable", "Avoid",
    "Score", "Best", "Over",
    "Pair", "Commands", "Status", "VIN", "Role", "Owner", "Driver", "Auto connect",
    "Needs a real car", "Unlock", "Lock", "Wake", "Trunk", "Charge port", "Charge state", "No key yet",
    "Passive tag", "Write it from a phone", "No cloning of access or transit cards", "Reader not built",
    "Display", "Buttons", "Audio", "Wi-Fi demo", "Low power",
    "Hotspot is on", "Sleeping soon", "Bad carrier code",
    "Notifications", "Not paired to iPhone", "Name card", "NVS secret missing", "No NFC reader; encrypted session not done",
};

_Static_assert(sizeof(k_zh) / sizeof(k_zh[0]) == TX_COUNT, "zh table");
_Static_assert(sizeof(k_en) / sizeof(k_en[0]) == TX_COUNT, "en table");

const char *ui_tx(int lang, int id)
{
    if (id < 0 || id >= TX_COUNT) return "?";
    return lang ? k_en[id] : k_zh[id];
}

static const char *const k_gan_zh[] = {"甲", "乙", "丙", "丁", "戊", "己", "庚", "辛", "壬", "癸"};
static const char *const k_zhi_zh[] = {"子", "丑", "寅", "卯", "辰", "巳", "午", "未", "申", "酉", "戌", "亥"};
static const char *const k_gan_en[] = {"Jia", "Yi", "Bing", "Ding", "Wu", "Ji", "Geng", "Xin", "Ren", "Gui"};
static const char *const k_zhi_en[] = {"Zi", "Chou", "Yin", "Mao", "Chen", "Si", "Wu", "Wei", "Shen", "You", "Xu", "Hai"};
static const char *const k_jian_zh[] = {"建", "除", "滿", "平", "定", "執", "破", "危", "成", "收", "開", "閉"};
static const char *const k_jian_en[] = {"Build", "Remove", "Full", "Level", "Settle", "Hold", "Break", "Risk", "Done", "Store", "Open", "Close"};
static const char *const k_act_zh[] = {"祭祀", "祈福", "出行", "嫁娶", "開市", "交易", "修造", "動土", "安葬", "詞訟", "納財", "掃舍"};
static const char *const k_act_en[] = {"rite", "prayer", "travel", "wedding", "shop", "trade", "repair", "ground", "burial", "lawsuit", "income", "sweep"};
static const char *const k_mon_zh[] = {"正", "二", "三", "四", "五", "六", "七", "八", "九", "十", "冬", "臘"};
static const char *const k_term_zh[] = {
    "小寒", "大寒", "立春", "雨水", "驚蟄", "春分", "清明", "穀雨", "立夏", "小滿", "芒種", "夏至",
    "小暑", "大暑", "立秋", "處暑", "白露", "秋分", "寒露", "霜降", "立冬", "小雪", "大雪", "冬至",
};
static const char *const k_term_en[] = {
    "Minor Cold", "Major Cold", "Start of Spring", "Rain Water", "Awakening of Insects", "Spring Equinox",
    "Qingming", "Grain Rain", "Start of Summer", "Grain Buds", "Grain in Ear", "Summer Solstice",
    "Minor Heat", "Major Heat", "Start of Autumn", "Limit of Heat", "White Dew", "Autumn Equinox",
    "Cold Dew", "Frost Descent", "Start of Winter", "Minor Snow", "Major Snow", "Winter Solstice",
};

const char *ui_term_name(int lang, int term)
{
    if (term < 0 || term > 23) return "";
    return lang ? k_term_en[term] : k_term_zh[term];
}

static void lunar_day_words(int day, const char **a, const char **b)
{
    static const char *digit[] = {"", "一", "二", "三", "四", "五", "六", "七", "八", "九", "十"};
    *a = "";
    *b = "";
    if (day <= 10) {
        *a = "初";
        *b = digit[day];
    } else if (day < 20) {
        *a = "十";
        *b = digit[day - 10];
    } else if (day == 20) {
        *a = "二十";
    } else if (day < 30) {
        *a = "廿";
        *b = digit[day - 20];
    } else {
        *a = "三十";
    }
}

void ui_lunar_line(int lang, const lunar_day_t *day, char *out, size_t cap)
{
    if (lang) {
        snprintf(out, cap, "Lunar %d%s%d-%d %s%s",
                 day->year, day->leap ? "L" : "-", day->month, day->day,
                 k_gan_en[day->year_gan], k_zhi_en[day->year_zhi]);
        return;
    }
    const char *a = "";
    const char *b = "";
    lunar_day_words(day->day, &a, &b);
    snprintf(out, cap, "%s%s年%s%s月%s%s %s%s",
             k_gan_zh[day->year_gan], k_zhi_zh[day->year_zhi],
             day->leap ? "閏" : "", k_mon_zh[day->month - 1], a, b,
             k_gan_zh[day->day_gan], k_zhi_zh[day->day_zhi]);
}

void ui_huangli_line(int lang, int jianchu, char *out, size_t cap)
{
    int yi[3], ji[3];
    lunar_jianchu_rule(jianchu, yi, ji);
    if (jianchu < 0 || jianchu > 11) jianchu = 0;
    if (lang) {
        snprintf(out, cap, "%s  %s %s/%s/%s  %s %s/%s/%s",
                 k_jian_en[jianchu], k_en[TX_YI], k_act_en[yi[0]], k_act_en[yi[1]], k_act_en[yi[2]],
                 k_en[TX_JI], k_act_en[ji[0]], k_act_en[ji[1]], k_act_en[ji[2]]);
        return;
    }
    snprintf(out, cap, "%s日 %s%s %s %s  %s%s %s %s",
             k_jian_zh[jianchu], k_zh[TX_YI], k_act_zh[yi[0]], k_act_zh[yi[1]], k_act_zh[yi[2]],
             k_zh[TX_JI], k_act_zh[ji[0]], k_act_zh[ji[1]], k_act_zh[ji[2]]);
}

const char *ui_menu_label(int lang, int id)
{
    switch (id) {
    case APP_BADGE: return ui_tx(lang, TX_BADGE);
    case APP_VOICE: return ui_tx(lang, TX_VOICE);
    case APP_POMO: return ui_tx(lang, TX_POMO);
    case APP_ALBUM: return ui_tx(lang, TX_ALBUM);
    case APP_CAL: return ui_tx(lang, TX_CAL);
    case APP_GAME: return ui_tx(lang, TX_GAME);
    case APP_IDLE: return ui_tx(lang, TX_IDLE);
    case APP_TESLA: return ui_tx(lang, TX_TESLA);
    case APP_NFC: return ui_tx(lang, TX_NFC);
    case APP_HW: return ui_tx(lang, TX_HW);
    case APP_SETTINGS: return ui_tx(lang, TX_SETTINGS);
    case SET_BRIGHTNESS: return ui_tx(lang, TX_BRIGHT);
    case SET_SLEEP: return ui_tx(lang, TX_SLEEP);
    case SET_IDLE: return ui_tx(lang, TX_IDLE_TIME);
    case SET_LANG: return ui_tx(lang, TX_LANG);
    case SET_ENABLE_BADGE:
    case SET_ENABLE_VOICE:
    case SET_ENABLE_POMO:
    case SET_ENABLE_ALBUM:
    case SET_ENABLE_CAL:
    case SET_ENABLE_GAME:
    case SET_ENABLE_IDLE:
    case SET_ENABLE_TESLA:
    case SET_ENABLE_NFC:
    case SET_ENABLE_HW: return ui_tx(lang, TX_ENABLE);
    case SET_MEMO_SECONDS: return ui_tx(lang, TX_SECONDS);
    case SET_MEMO_VOLUME: return ui_tx(lang, TX_VOLUME);
    case SET_MEMO_PITCH: return ui_tx(lang, TX_PITCH);
    case SET_MEMO_SAVE_PITCH: return ui_tx(lang, TX_PITCH);
    case SET_MEMO_SHORTCUT: return ui_tx(lang, TX_SHORTCUT);
    case SET_POMO_WORK: return ui_tx(lang, TX_WORK);
    case SET_POMO_BREAK: return ui_tx(lang, TX_BREAK);
    case SET_POMO_LONG: return ui_tx(lang, TX_LONG_BREAK);
    case SET_POMO_CYCLES: return ui_tx(lang, TX_CYCLES);
    case SET_POMO_DIM: return ui_tx(lang, TX_DIM);
    case SET_TESLA_ROLE: return ui_tx(lang, TX_ROLE);
    case SET_TESLA_AUTO: return ui_tx(lang, TX_AUTO);
    case SET_IDLE_LUNAR: return ui_tx(lang, TX_CAL);
    case SET_IDLE_EVENT: return ui_tx(lang, TX_TODAY);
    case SET_CAL_AUTO_SYNC: return ui_tx(lang, TX_SYNC);
    case ACT_BADGE_VIEW: return ui_tx(lang, TX_FRONT);
    case ACT_BADGE_CODE: return ui_tx(lang, TX_CODE);
    case ACT_BADGE_BLE: return ui_tx(lang, TX_BLE_EDIT);
    case ACT_BADGE_AP: return ui_tx(lang, TX_AP_EDIT);
    case ACT_VOICE_REC: return ui_tx(lang, TX_RECORD);
    case ACT_VOICE_LIST: return ui_tx(lang, TX_MEMO_LIST);
    case ACT_POMO_RUN: return ui_tx(lang, TX_START);
    case ACT_ALBUM_VIEW: return ui_tx(lang, TX_ALBUM);
    case ACT_ALBUM_UP: return ui_tx(lang, TX_UPLOAD);
    case ACT_CAL_TODAY: return ui_tx(lang, TX_TODAY);
    case ACT_CAL_MONTH: return ui_tx(lang, TX_MONTH);
    case ACT_CAL_SYNC: return ui_tx(lang, TX_SYNC);
    case ACT_GAME_PLAY: return ui_tx(lang, TX_START);
    case ACT_IDLE_SHOW: return ui_tx(lang, TX_IDLE);
    case ACT_TESLA_STATUS: return ui_tx(lang, TX_STATUS);
    case ACT_TESLA_PAIR: return ui_tx(lang, TX_PAIR);
    case ACT_TESLA_CMD: return ui_tx(lang, TX_COMMANDS);
    case ACT_NFC_INFO: return ui_tx(lang, TX_TAG);
    case ACT_NFC_QR: return ui_tx(lang, TX_CODE);
    case ACT_HW_SHOW: return ui_tx(lang, TX_HW);
    case ACT_NOTIFY: return ui_tx(lang, TX_NOTIFY);
    case ACT_NAMECARD: return ui_tx(lang, TX_NAMECARD);
    case ACT_CAL_FEED: return ui_tx(lang, TX_CAL);
    case ACT_PORTAL: return ui_tx(lang, TX_WIFI);
    case ACT_ABOUT: return ui_tx(lang, TX_ABOUT);
    case ACT_BATTERY: return ui_tx(lang, TX_BATTERY);
    case ACT_SET_BADGE: return ui_tx(lang, TX_BADGE);
    case ACT_SET_VOICE: return ui_tx(lang, TX_VOICE);
    case ACT_SET_POMO: return ui_tx(lang, TX_POMO);
    case ACT_SET_ALBUM: return ui_tx(lang, TX_ALBUM);
    case ACT_SET_CAL: return ui_tx(lang, TX_CAL);
    case ACT_SET_GAME: return ui_tx(lang, TX_GAME);
    case ACT_SET_IDLE: return ui_tx(lang, TX_IDLE);
    case ACT_SET_TESLA: return ui_tx(lang, TX_TESLA);
    case ACT_SET_NFC: return ui_tx(lang, TX_NFC);
    case ACT_SET_HW: return ui_tx(lang, TX_HW);
    case ACT_MEMO_PLAY: return ui_tx(lang, TX_PLAY);
    case ACT_MEMO_DEL: return ui_tx(lang, TX_DELETE);
    case ACT_CMD_UNLOCK: return ui_tx(lang, TX_UNLOCK);
    case ACT_CMD_LOCK: return ui_tx(lang, TX_LOCK);
    case ACT_CMD_WAKE: return ui_tx(lang, TX_WAKE);
    case ACT_CMD_TRUNK: return ui_tx(lang, TX_TRUNK);
    case ACT_CMD_PORT: return ui_tx(lang, TX_CHARGE_PORT);
    case ACT_CMD_CHARGE: return ui_tx(lang, TX_CHARGE_STATE);
    default: return "?";
    }
}
