// SPDX-License-Identifier: GPL-2.0-only
// Copyright (c) 2026 AVS OpenAudio Driver Project contributors
//
// avs_settings.c -- "AVS Audio Settings": one dialog for the user-facing
// keys of avswin.cfg, with Apply (save + restart the devices) and Defaults.
//
//  * avswin.cfg lives in %SystemRoot%\System32\drivers\avs\ (the driver's
//    data folder). Only the lines of the keys below are rewritten, in the
//    same "Key=value" form the driver parses (key at line start, case-
//    insensitive, '=' right after it); comments and all other keys stay.
//    The driver reads at most 8 KB, so a larger result is refused.
//  * Speakers is an expander (collapsed at start). DSP gain works with any
//    amplifier. Amp* keys are not read by avswin.sys: they are copied into
//    each MAX98927's "Device Parameters" registry key, where the patched
//    opengmaxcodec.sys (opengmaxcodec-mod) reads SpeakerGain /
//    DigitalVolume / BoostCurrentLimit. Its INF creates SpeakerGain, so
//    the amplifier controls are enabled only when that value exists.
//  * Debug: where the driver takes the board from (SoundParamDetect):
//      Table  (default) no key in avswin.cfg -- Linux board table
//      Nhlt   SoundParamDetect=Nhlt -- detected again at every start
//      Custom SoundParamDetect=Custom + the "Custom Parameters" block
//    What the driver picked is read back from the AVS device's Device
//    Parameters (DetectMode, DetectSource, Speaker*, Headset*, Dmic*, the
//    formats in use, SpeakerDspVolume / MicDspVolume)
//    and shown greyed out; Edit (or choosing Custom) makes the fields
//    editable. Leaving Custom keeps the block in the file, unused.
//    Bits / Channels are lists of the variants the loaded topology has
//    (driver: SpeakerFormats / HeadsetFormats / DmicFormats); a list with one
//    entry stays greyed out, the topology's default is stored as no key.
//  * DSP gain / mic gain are greyed out when the loaded topologies have no
//    such control (max98357a: no "DSP Volume").
//  * Apply restarts what changed: the amps (if Amp* changed), then the AVS
//    ADSP device (avswin.sys reads avswin.cfg and detects the board at start).
//  * Defaults come from avswin.cfg.default (installed next to avswin.cfg),
//    falling back to the built-in table below. They only fill the form;
//    Apply saves them.
//
// Plain Win32 + SetupAPI, x64 only (a 32-bit process cannot restart devices
// on 64-bit Windows).
//
// UI language: Russian for ru/uk/be Windows, else English, switchable live
// with the combo next to the buttons. A choice that differs from that
// automatic one is remembered as "Lang=EN" / "Lang=RU" in avswin.cfg
// (avswin.sys ignores the key); going back to the automatic language
// removes the line again.

#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <strsafe.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "resource.h"

#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "cfgmgr32.lib")
#endif

#define CFG_MAX_SIZE      8192            // avs_config.c AVS_CONFIG_MAX_FILE_SIZE
#define CFG_ADDED_HDR     "; ===== added by AVS Audio Settings ====="
#define CFG_CUSTOM_RULE   "; ---------------------------------------------------"
#define CFG_CUSTOM_TITLE  "; Custom Parameters (used only with SoundParamDetect=Custom)"
#define ADSP_ID_PREFIX    L"CSAUDIO\\ADSP"
#define AMP_ID_PREFIX     L"ACPI\\MX98927"
#define MAX_SSP           5               // SSP0..SSP5

// ---------------------------------------------------------------- strings
enum {
    S_TITLE, S_GRP_SPK, S_LBL_DSPVOL, S_LBL_AMPGAIN, S_LBL_AMPDIG, S_LBL_BOOST,
    S_TOTAL, S_WARN_CLIP, S_WARN_HOT, S_AMP_NEEDMOD, S_GRP_MIC, S_LBL_MICVOL, S_GRP_HP,
    S_CHK_JACK, S_GRP_DEBUG, S_LBL_DETECT, S_MODE_TABLE, S_MODE_NHLT, S_MODE_CUSTOM,
    S_BTN_EDITPARAMS, S_COL_CODEC, S_COL_SSP, S_COL_TPLG, S_COL_BITS, S_ROW_SPK, S_ROW_HS,
    S_ROW_DMIC, S_CHK_DMIC, S_LBL_DMICCH, S_NO_DSPVOL, S_NO_MICVOL, S_ST_CODEC, S_ST_NOTPRESENT,
    S_DETECTED, S_DETECTED_NONE, S_NONE, S_ON, S_OFF,
    S_CHK_DBGSTREAM, S_CHK_IPCDUMP, S_BTN_EDITFILE, S_BTN_DEFAULTS, S_BTN_APPLY, S_BTN_CLOSE,
    S_DB, S_MUTE, S_ST_DEVICE, S_ST_RUNNING, S_ST_PROBLEM, S_ST_NOTFOUND,
    S_ST_NOCFG, S_ST_APPLYING, S_ST_APPLIED, S_ST_SAVED, S_ST_REBOOT, S_ST_NOCHANGE,
    S_ST_DEFAULTS, S_ERR_WRITE, S_ERR_SIZE, S_ERR_RANGE, S_ERR_REG,
    S_ERR_SSP, S_ERR_CODEC, S_ERR_TPLG, S_ERR_NOROLE,
    S_COUNT
};

static const WCHAR* const g_str[S_COUNT][2] = {
    /* S_TITLE        */ { L"AVS Audio Settings", L"Настройки звука AVS" },
    /* S_GRP_SPK      */ { L"Speakers", L"Динамики" },
    /* S_LBL_DSPVOL   */ { L"DSP gain", L"Усиление DSP" },
    /* S_LBL_AMPGAIN  */ { L"Amplifier gain", L"Усиление усилителя" },
    /* S_LBL_AMPDIG   */ { L"Amplifier volume", L"Громкость усилителя" },
    /* S_LBL_BOOST    */ { L"Boost current limit", L"Ограничение тока" },
    /* S_TOTAL        */ { L"Amplifier total: %+.1f dB  (Linux default: +13 dB)",
                           L"Усилитель всего: %+.1f дБ  (по умолчанию в Linux: +13 дБ)" },
    /* S_WARN_CLIP    */ { L"Amplifier volume above 0 dB: loud passages will clip.",
                           L"Громкость усилителя выше 0 дБ: громкие места будут обрезаться." },
    /* S_WARN_HOT     */ { L"Above the Linux defaults: listen for distortion, loud playback heats the speakers.",
                           L"Выше значений Linux: следите за искажениями, громкая игра греет динамики." },
    /* S_AMP_NEEDMOD  */ { L"Amplifier settings need a MAX98927 with opengmaxcodec-mod.",
                           L"Настройки усилителя: нужен MAX98927 с opengmaxcodec-mod." },
    /* S_GRP_MIC      */ { L"Microphones", L"Микрофоны" },
    /* S_LBL_MICVOL   */ { L"Built-in mic gain", L"Встроенный микрофон" },
    /* S_GRP_HP       */ { L"Headphones", L"Наушники" },
    /* S_CHK_JACK     */ { L"Jack detection (switch speakers / headphones automatically)",
                           L"Определение гнезда (автоматически переключать динамики / наушники)" },
    /* S_GRP_DEBUG    */ { L"Debug", L"Отладка" },
    /* S_LBL_DETECT   */ { L"Sound parameters", L"Параметры звука" },
    /* S_MODE_TABLE   */ { L"Table (Linux)", L"Таблица (Linux)" },
    /* S_MODE_NHLT    */ { L"NHLT", L"NHLT" },
    /* S_MODE_CUSTOM  */ { L"Custom", L"Вручную" },
    /* S_BTN_EDITPARAMS*/{ L"Edit", L"Изменить" },
    /* S_COL_CODEC    */ { L"Codec", L"Кодек" },
    /* S_COL_SSP      */ { L"SSP", L"SSP" },
    /* S_COL_TPLG     */ { L"Topology", L"Топология" },
    /* S_COL_BITS     */ { L"Bits", L"Бит" },
    /* S_ROW_SPK      */ { L"Speakers", L"Динамики" },
    /* S_ROW_HS       */ { L"Headset", L"Гарнитура" },
    /* S_ROW_DMIC     */ { L"Microphones", L"Микрофоны" },
    /* S_CHK_DMIC     */ { L"DMIC", L"DMIC" },
    /* S_LBL_DMICCH   */ { L"Channels", L"Каналы" },
    /* S_NO_DSPVOL    */ { L"DSP gain: the speaker topology has no DSP volume module.",
                           L"Усиление DSP: в топологии динамиков нет модуля громкости." },
    /* S_NO_MICVOL    */ { L"no DSP gain", L"нет усиления DSP" },
    /* S_ST_CODEC     */ { L"%S \x00D7%u", L"%S \x00D7%u" },
    /* S_ST_NOTPRESENT*/ { L"%S (not present)", L"%S (нет в системе)" },
    /* S_DETECTED     */ { L"Detected: %s, %s, DMIC %s (source: %s)",
                           L"Выявлено: %s, %s, DMIC %s (источник: %s)" },
    /* S_DETECTED_NONE*/ { L"Detected: nothing reported by the driver yet.",
                           L"Выявлено: драйвер пока ничего не сообщил." },
    /* S_NONE         */ { L"none", L"нет" },
    /* S_ON           */ { L"on", L"вкл." },
    /* S_OFF          */ { L"off", L"выкл." },
    /* S_CHK_DBGSTREAM*/ { L"Stream register dump", L"Дамп регистров потока" },
    /* S_CHK_IPCDUMP  */ { L"IPC payload dump", L"Дамп IPC-сообщений" },
    /* S_BTN_EDITFILE */ { L"Edit file...", L"Файл..." },
    /* S_BTN_DEFAULTS */ { L"Defaults", L"По умолчанию" },
    /* S_BTN_APPLY    */ { L"Apply", L"Применить" },
    /* S_BTN_CLOSE    */ { L"Close", L"Закрыть" },
    /* S_DB           */ { L"dB", L"дБ" },
    /* S_MUTE         */ { L"mute", L"выкл." },
    /* S_ST_DEVICE    */ { L"Audio device: %s  \x00B7  amplifier: %s  \x00B7  headset codec: %s",
                           L"Аудиоустройство: %s  \x00B7  усилитель: %s  \x00B7  кодек гарнитуры: %s" },
    /* S_ST_RUNNING   */ { L"running", L"работает" },
    /* S_ST_PROBLEM   */ { L"problem code %u", L"ошибка, код %u" },
    /* S_ST_NOTFOUND  */ { L"not found", L"не найдено" },
    /* S_ST_NOCFG     */ { L"avswin.cfg not found - Apply creates it from the defaults.",
                           L"avswin.cfg не найден - «Применить» создаст его из значений по умолчанию." },
    /* S_ST_APPLYING  */ { L"Applying, restarting the devices...", L"Применение, перезапуск устройств..." },
    /* S_ST_APPLIED   */ { L"Applied, devices restarted.", L"Применено, устройства перезапущены." },
    /* S_ST_SAVED     */ { L"Saved (no AVS device to restart).", L"Сохранено (нет устройства AVS для перезапуска)." },
    /* S_ST_REBOOT    */ { L"Saved. Restart Windows to apply.", L"Сохранено. Перезагрузите Windows, чтобы применить." },
    /* S_ST_NOCHANGE  */ { L"No changes.", L"Изменений нет." },
    /* S_ST_DEFAULTS  */ { L"Defaults loaded - press Apply to save them.",
                           L"Загружены значения по умолчанию - нажмите «Применить»." },
    /* S_ERR_WRITE    */ { L"Cannot write %s (error %lu).", L"Не удалось записать %s (ошибка %lu)." },
    /* S_ERR_SIZE     */ { L"avswin.cfg would exceed 8 KB, the driver's limit. Shorten its comments.",
                           L"avswin.cfg превысит 8 КБ - предел драйвера. Сократите комментарии." },
    /* S_ERR_RANGE    */ { L"%s: allowed range is %lu..%lu.", L"%s: допустимый диапазон %lu..%lu." },
    /* S_ERR_REG      */ { L"Cannot write the amplifier settings to the registry (error %lu).",
                           L"Не удалось записать настройки усилителя в реестр (ошибка %lu)." },
    /* S_ERR_SSP      */ { L"%s: SSP must be 0..5, or empty to leave this part out.",
                           L"%s: SSP должен быть 0..5, или пустым, чтобы не использовать." },
    /* S_ERR_CODEC    */ { L"%s: codec is the ACPI ID (letters and digits, up to 15), e.g. MX98357A.",
                           L"%s: кодек - это ACPI ID (буквы и цифры, до 15), например MX98357A." },
    /* S_ERR_TPLG     */ { L"%s: topology file \"%s\" is not in %s.",
                           L"%s: файла топологии \"%s\" нет в %s." },
    /* S_ERR_NOROLE   */ { L"Custom: set at least speakers, headset or DMIC.",
                           L"Вручную: укажите хотя бы динамики, гарнитуру или DMIC." },
};

static int g_lang;                         // 0 = English, 1 = Russian
static int g_autoLang;                     // what Windows' UI language implies
#define T(id) (g_str[(id)][g_lang])

// ------------------------------------------------------------ the keys
enum {
    K_DSPVOL, K_MICVOL, K_AMPGAIN, K_AMPDIG, K_AMPBOOST,
    K_JACK, K_DBGSTREAMS, K_IPCDUMP,
    K_COUNT
};

typedef struct {
    const char*  Key;          // avswin.cfg key
    ULONG        Def;          // built-in default (= shipped avswin.cfg)
    ULONG        Min, Max;
    BOOL         Hex;          // written as 0x..
    const WCHAR* AmpValue;     // non-NULL: also an amp registry value
} KEYDEF;

static const KEYDEF g_keys[K_COUNT] = {
    { "DspVolumePercent",     100,  0,   200,   FALSE, NULL },
    { "MicVolumePercent",     100,  0,   100,   FALSE, NULL },
    { "AmpSpeakerGain",       5,    1,   6,     FALSE, L"SpeakerGain" },
    { "AmpDigitalVolume",     0x38, 0,   0x7F,  TRUE,  L"DigitalVolume" },
    { "AmpBoostCurrentLimit", 0x3E, 0,   0x3E,  TRUE,  L"BoostCurrentLimit" },
    { "JackDetect",           1,    0,   1,     FALSE, NULL },   // default: see LoadApplied
    { "DebugStreams",         0,    0,   1,     FALSE, NULL },
    { "IpcDumpPayloads",      0,    0,   1,     FALSE, NULL },
};

// ------------------------------------------------------------ the board
enum { MODE_TABLE, MODE_NHLT, MODE_CUSTOM };

typedef struct {
    char Codec[16];
    char Ssp[4];               // "" = part not used
    char Tplg[48];
    char Bits[4];              // "" = topology's first variant
} LINKUI;

typedef struct {
    int    Mode;               // MODE_*
    LINKUI Spk, Hs;            // Custom values (meaningful in MODE_CUSTOM)
    BOOL   Dmic;
    char   DmicBits[4], DmicCh[4];
} BOARDUI;

// what the running driver reported (AVS device's Device Parameters)
typedef struct {
    BOOL   Have;
    WCHAR  Mode[16], Source[64];
    LINKUI Spk, Hs;
    BOOL   Dmic;
    char   DmicBits[4], DmicCh[4];  // formats in use ("" = not reported)
    char   SpkFormats[96], HsFormats[96], DmicFormats[96];  // offered: "bits/ch,..." first = default
    BOOL   SpkDspVol, MicDspVol;    // topologies have the gain controls
} DETECTED;

static const char* const g_customKeys[] = {
    "SpeakerCodec", "SpeakerSsp", "SpeakerTplg",
    "SpeakerBits", "HeadsetCodec", "HeadsetSsp", "HeadsetTplg", "HeadsetBits",
    "DmicEnable", "DmicBits", "DmicChannels",
};

static void BoardNormalize(BOARDUI* b);

static ULONG    g_applied[K_COUNT];   // what avswin.cfg / the amps hold now
static ULONG    g_defaults[K_COUNT];
static BOARDUI  g_boardApplied;       // SoundParamDetect + Custom block in avswin.cfg
static DETECTED g_det;
static BOOL     g_ampMod;             // a MAX98927 runs opengmaxcodec-mod
static BOOL     g_expanded;           // Speakers expander
static WCHAR g_dataDir[MAX_PATH];     // ...\System32\drivers\avs\  (trailing '\')
static WCHAR g_cfgPath[MAX_PATH];
static WCHAR g_defPath[MAX_PATH];
static HWND  g_dlg;
static BOOL  g_loading;               // suppress change tracking while filling controls

static ULONG ClampKey(int k, ULONG v)
{
    if (v < g_keys[k].Min) return g_keys[k].Min;
    if (v > g_keys[k].Max) return g_keys[k].Max;
    return v;
}

// ------------------------------------------------------------ text file
typedef struct { char* Data; size_t Len; } TEXT;

static BOOL TextLoad(const WCHAR* path, TEXT* t)
{
    t->Data = NULL; t->Len = 0;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart > 1024 * 1024) { CloseHandle(h); return FALSE; }
    t->Data = (char*)malloc((size_t)sz.QuadPart + 1);
    DWORD rd = 0;
    if (!t->Data || !ReadFile(h, t->Data, (DWORD)sz.QuadPart, &rd, NULL)) {
        CloseHandle(h); free(t->Data); t->Data = NULL; return FALSE;
    }
    CloseHandle(h);
    t->Len = rd;
    t->Data[rd] = 0;
    return TRUE;
}

// Same rule as AvsConfigFindValue(): "Key=" at the start of a line.
static BOOL TextFindKey(const TEXT* t, const char* key, size_t* lineStart, size_t* lineEnd)
{
    size_t kl = strlen(key), i = 0;
    while (t->Data && i < t->Len) {
        size_t s = i;
        while (i < t->Len && t->Data[i] != '\n' && t->Data[i] != '\r') i++;
        size_t e = i;
        while (i < t->Len && (t->Data[i] == '\n' || t->Data[i] == '\r')) i++;
        if (e - s > kl && t->Data[s + kl] == '=' && _strnicmp(t->Data + s, key, kl) == 0) {
            *lineStart = s; *lineEnd = e;
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL TextGetUlong(const TEXT* t, const char* key, ULONG* out)
{
    size_t s, e;
    if (!TextFindKey(t, key, &s, &e)) return FALSE;
    char tmp[32];
    size_t p = s + strlen(key) + 1, n = 0;
    if (p < e && t->Data[p] == '"') p++;
    while (p < e && n < sizeof(tmp) - 1 && t->Data[p] != '"' && t->Data[p] != ' ' &&
           t->Data[p] != '\t' && t->Data[p] != ';')
        tmp[n++] = t->Data[p++];
    tmp[n] = 0;
    if (n == 0) return FALSE;
    char* end;
    unsigned long v = strtoul(tmp, &end, 0);
    if (*end) return FALSE;
    *out = (ULONG)v;
    return TRUE;
}

// Value of key as text (quotes stripped), FALSE if absent.
static BOOL TextGetString(const TEXT* t, const char* key, char* out, size_t outLen)
{
    size_t s, e, n = 0;
    if (!TextFindKey(t, key, &s, &e) || outLen == 0) return FALSE;
    size_t p = s + strlen(key) + 1;
    if (p < e && t->Data[p] == '"') p++;
    while (p < e && n < outLen - 1 && t->Data[p] != '"' && t->Data[p] != ' ' &&
           t->Data[p] != '\t' && t->Data[p] != ';')
        out[n++] = t->Data[p++];
    out[n] = 0;
    return n > 0;
}

// Deletes key's line (with its line break). FALSE if it was not there.
static BOOL TextRemoveKey(TEXT* t, const char* key)
{
    size_t s, e;
    if (!TextFindKey(t, key, &s, &e)) return FALSE;
    if (e < t->Len && t->Data[e] == '\r') e++;
    if (e < t->Len && t->Data[e] == '\n') e++;
    memmove(t->Data + s, t->Data + e, t->Len - e + 1);   // +1 keeps the terminator
    t->Len -= e - s;
    return TRUE;
}

static BOOL TextFindLine(const TEXT* t, const char* text, size_t from, size_t* lineStart, size_t* next);

// Replaces the value of key's line, or adds "key=value" under our section
// header (appending the header at the end the first time).
static BOOL TextSet(TEXT* t, const char* key, const char* value, BOOL* appendedHeader)
{
    size_t s, e;
    char line[128];
    StringCchPrintfA(line, sizeof(line), "%s=%s", key, value);
    size_t ll = strlen(line);
    const char* nl = (t->Data && strstr(t->Data, "\r\n")) ? "\r\n" : "\n";

    if (TextFindKey(t, key, &s, &e)) {
        size_t newLen = t->Len - (e - s) + ll;
        char* d = (char*)malloc(newLen + 1);
        if (!d) return FALSE;
        memcpy(d, t->Data, s);
        memcpy(d + s, line, ll);
        memcpy(d + s + ll, t->Data + e, t->Len - e);
        d[newLen] = 0;
        free(t->Data); t->Data = d; t->Len = newLen;
        return TRUE;
    }

    // our section exists already: the new key goes right under its header
    const char* hdr = CFG_ADDED_HDR;
    if (TextFindLine(t, hdr, 0, &s, &e)) {
        size_t pos = s + strlen(hdr);
        if (pos < t->Len && t->Data[pos] == '\r') pos++;
        if (pos < t->Len && t->Data[pos] == '\n') pos++;
        size_t nll = strlen(nl);
        char* d = (char*)malloc(t->Len + ll + nll + 1);
        if (!d) return FALSE;
        memcpy(d, t->Data, pos);
        memcpy(d + pos, line, ll);
        memcpy(d + pos + ll, nl, nll);
        memcpy(d + pos + ll + nll, t->Data + pos, t->Len - pos);
        t->Len += ll + nll;
        d[t->Len] = 0;
        free(t->Data); t->Data = d;
        *appendedHeader = TRUE;
        return TRUE;
    }

    size_t extra = ll + 2 * strlen(nl) + (*appendedHeader ? 0 : strlen(hdr) + 2 * strlen(nl));
    char* d = (char*)malloc(t->Len + extra + 1);
    if (!d) return FALSE;
    size_t n = 0;
    if (t->Len && t->Data) { memcpy(d, t->Data, t->Len); n = t->Len; }
    if (n && d[n - 1] != '\n') { memcpy(d + n, nl, strlen(nl)); n += strlen(nl); }
    if (!*appendedHeader) {
        memcpy(d + n, nl, strlen(nl)); n += strlen(nl);
        memcpy(d + n, hdr, strlen(hdr)); n += strlen(hdr);
        memcpy(d + n, nl, strlen(nl)); n += strlen(nl);
        *appendedHeader = TRUE;
    }
    memcpy(d + n, line, ll); n += ll;
    memcpy(d + n, nl, strlen(nl)); n += strlen(nl);
    d[n] = 0;
    free(t->Data); t->Data = d; t->Len = n;
    return TRUE;
}

// Write via a temporary file + rename, so a failure never leaves half a cfg.
static DWORD TextSave(const WCHAR* path, const TEXT* t)
{
    WCHAR tmp[MAX_PATH];
    StringCchPrintfW(tmp, MAX_PATH, L"%s.tmp", path);
    HANDLE h = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return GetLastError();
    DWORD wr = 0;
    BOOL ok = WriteFile(h, t->Data, (DWORD)t->Len, &wr, NULL) && wr == t->Len;
    DWORD err = ok ? 0 : GetLastError();
    FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) { DeleteFileW(tmp); return err ? err : ERROR_WRITE_FAULT; }
    if (!MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        err = GetLastError(); DeleteFileW(tmp); return err;
    }
    return 0;
}

// ------------------------------------------------------------ devices
typedef BOOL (*DEVICE_FN)(HDEVINFO set, SP_DEVINFO_DATA* dev, void* ctx);

static BOOL HasIdPrefix(HDEVINFO set, SP_DEVINFO_DATA* dev, DWORD prop, const WCHAR* prefix)
{
    WCHAR ids[2048];
    DWORD type;
    if (!SetupDiGetDeviceRegistryPropertyW(set, dev, prop, &type, (BYTE*)ids, sizeof(ids) - 4, NULL))
        return FALSE;
    ids[_countof(ids) - 1] = ids[_countof(ids) - 2] = 0;
    size_t pl = wcslen(prefix);
    for (WCHAR* p = ids; *p; p += wcslen(p) + 1)
        if (_wcsnicmp(p, prefix, pl) == 0) return TRUE;
    return FALSE;
}

// Calls fn for every present device with a hardware/compatible ID starting
// with prefix; returns how many matched.
static ULONG ForEachDevice(const WCHAR* prefix, DEVICE_FN fn, void* ctx)
{
    HDEVINFO set = SetupDiGetClassDevsW(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE) return 0;
    ULONG count = 0;
    SP_DEVINFO_DATA dev;
    dev.cbSize = sizeof(dev);
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &dev); i++) {
        if (HasIdPrefix(set, &dev, SPDRP_HARDWAREID, prefix) ||
            HasIdPrefix(set, &dev, SPDRP_COMPATIBLEIDS, prefix)) {
            count++;
            if (fn && !fn(set, &dev, ctx)) break;
        }
    }
    SetupDiDestroyDeviceInfoList(set);
    return count;
}

typedef struct { ULONG Status, Problem; BOOL Found; } DEVSTATE;

static BOOL GetStateFn(HDEVINFO set, SP_DEVINFO_DATA* dev, void* ctx)
{
    (void)set;
    DEVSTATE* st = (DEVSTATE*)ctx;
    st->Found = TRUE;
    if (CM_Get_DevNode_Status(&st->Status, &st->Problem, dev->DevInst, 0) != CR_SUCCESS)
        st->Status = st->Problem = 0;
    return FALSE;                       // first one is enough
}

typedef struct { BOOL NeedReboot; DWORD Error; } RESTART;

// The "disable + enable" Device Manager does: DIF_PROPERTYCHANGE / DICS_PROPCHANGE.
static BOOL RestartFn(HDEVINFO set, SP_DEVINFO_DATA* dev, void* ctx)
{
    RESTART* r = (RESTART*)ctx;
    SP_PROPCHANGE_PARAMS pc;
    ZeroMemory(&pc, sizeof(pc));
    pc.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
    pc.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
    pc.StateChange = DICS_PROPCHANGE;
    pc.Scope = DICS_FLAG_CONFIGSPECIFIC;
    pc.HwProfile = 0;
    if (!SetupDiSetClassInstallParamsW(set, dev, &pc.ClassInstallHeader, sizeof(pc)) ||
        !SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, set, dev)) {
        r->Error = GetLastError();
        return TRUE;
    }
    SP_DEVINSTALL_PARAMS_W ip;
    ip.cbSize = sizeof(ip);
    if (SetupDiGetDeviceInstallParamsW(set, dev, &ip) && (ip.Flags & (DI_NEEDREBOOT | DI_NEEDRESTART)))
        r->NeedReboot = TRUE;
    return TRUE;
}

// Removes every line of key (the driver uses the first one it finds).
static void TextRemoveAll(TEXT* t, const char* key)
{
    while (TextRemoveKey(t, key)) { }
}

// Finds a line equal to text (CR/LF excluded) starting at or after from.
static BOOL TextFindLine(const TEXT* t, const char* text, size_t from, size_t* lineStart, size_t* next)
{
    size_t tl = strlen(text), i = from;
    while (t->Data && i < t->Len) {
        size_t s = i;
        while (i < t->Len && t->Data[i] != '\n' && t->Data[i] != '\r') i++;
        size_t e = i;
        while (i < t->Len && (t->Data[i] == '\n' || t->Data[i] == '\r')) i++;
        if (e - s == tl && memcmp(t->Data + s, text, tl) == 0) {
            *lineStart = s; *next = i;
            return TRUE;
        }
    }
    return FALSE;
}

// Cuts the "Custom Parameters" block (rule, title, rule, keys..., rule).
static void TextRemoveCustomBlock(TEXT* t)
{
    size_t ts, tn, rs, rn, start, end;
    if (!TextFindLine(t, CFG_CUSTOM_TITLE, 0, &ts, &tn)) return;
    start = ts;
    // the rule line right before the title belongs to the block
    if (ts > 0) {
        size_t p = ts;
        while (p > 0 && (t->Data[p - 1] == '\n' || t->Data[p - 1] == '\r')) p--;
        size_t ls = p;
        while (ls > 0 && t->Data[ls - 1] != '\n' && t->Data[ls - 1] != '\r') ls--;
        if (p - ls == strlen(CFG_CUSTOM_RULE) && memcmp(t->Data + ls, CFG_CUSTOM_RULE, p - ls) == 0)
            start = ls;
    }
    end = tn;
    if (TextFindLine(t, CFG_CUSTOM_RULE, tn, &rs, &rn) && rs == tn) {   // rule under the title
        end = rn;
        if (TextFindLine(t, CFG_CUSTOM_RULE, rn, &rs, &rn)) end = rn;   // closing rule
    }
    // and the blank line TextSetBoard put in front of it
    if (start >= 2 && t->Data[start - 1] == '\n' && t->Data[start - 2] == '\n') start--;
    else if (start >= 4 && memcmp(t->Data + start - 4, "\r\n\r\n", 4) == 0) start -= 2;
    memmove(t->Data + start, t->Data + end, t->Len - end + 1);
    t->Len -= end - start;
}

static BOOL TextAppend(TEXT* t, const char* s)
{
    size_t sl = strlen(s);
    char* d = (char*)malloc(t->Len + sl + 4);
    if (!d) return FALSE;
    size_t n = 0;
    if (t->Len && t->Data) { memcpy(d, t->Data, t->Len); n = t->Len; }
    const char* nl = (t->Data && strstr(t->Data, "\r\n")) ? "\r\n" : "\n";
    if (n && d[n - 1] != '\n') { memcpy(d + n, nl, strlen(nl)); n += strlen(nl); }
    memcpy(d + n, s, sl); n += sl;
    d[n] = 0;
    free(t->Data); t->Data = d; t->Len = n;
    return TRUE;
}

// Writes SoundParamDetect for the mode; Custom also replaces the block.
static BOOL TextSetBoard(TEXT* t, const BOARDUI* b, BOOL* hdr)
{
    if (b->Mode == MODE_TABLE) { TextRemoveAll(t, "SoundParamDetect"); return TRUE; }
    if (!TextSet(t, "SoundParamDetect", b->Mode == MODE_NHLT ? "Nhlt" : "Custom", hdr)) return FALSE;
    if (b->Mode != MODE_CUSTOM) return TRUE;

    TextRemoveCustomBlock(t);
    for (size_t i = 0; i < _countof(g_customKeys); i++) TextRemoveAll(t, g_customKeys[i]);

    const char* nl = (t->Data && strstr(t->Data, "\r\n")) ? "\r\n" : "\n";
    char blk[768];
    StringCchPrintfA(blk, sizeof(blk), "%s%s%s%s%s%s", nl, CFG_CUSTOM_RULE, nl, CFG_CUSTOM_TITLE, nl, CFG_CUSTOM_RULE);
    StringCchCatA(blk, sizeof(blk), nl);
    const LINKUI* l[2] = { &b->Spk, &b->Hs };
    const char* pre[2] = { "Speaker", "Headset" };
    for (int i = 0; i < 2; i++) {
        if (!l[i]->Ssp[0]) continue;            // part not used: no lines at all
        char line[160];
        StringCchPrintfA(line, sizeof(line), "%sCodec=%s%s%sSsp=%s%s%sTplg=%s%s",
            pre[i], l[i]->Codec, nl, pre[i], l[i]->Ssp, nl, pre[i], l[i]->Tplg, nl);
        StringCchCatA(blk, sizeof(blk), line);
        if (l[i]->Bits[0]) {
            StringCchPrintfA(line, sizeof(line), "%sBits=%s%s", pre[i], l[i]->Bits, nl);
            StringCchCatA(blk, sizeof(blk), line);
        }
    }
    StringCchCatA(blk, sizeof(blk), b->Dmic ? "DmicEnable=1" : "DmicEnable=0");
    StringCchCatA(blk, sizeof(blk), nl);
    if (b->Dmic && b->DmicBits[0]) {
        StringCchCatA(blk, sizeof(blk), "DmicBits="); StringCchCatA(blk, sizeof(blk), b->DmicBits);
        StringCchCatA(blk, sizeof(blk), nl);
    }
    if (b->Dmic && b->DmicCh[0]) {
        StringCchCatA(blk, sizeof(blk), "DmicChannels="); StringCchCatA(blk, sizeof(blk), b->DmicCh);
        StringCchCatA(blk, sizeof(blk), nl);
    }
    StringCchCatA(blk, sizeof(blk), CFG_CUSTOM_RULE);
    StringCchCatA(blk, sizeof(blk), nl);
    return TextAppend(t, blk);
}

// ------------------------------------------------------------ amps
typedef struct { const ULONG* Values; DWORD Error; } AMPWRITE;

static BOOL AmpWriteFn(HDEVINFO set, SP_DEVINFO_DATA* dev, void* ctx)
{
    AMPWRITE* w = (AMPWRITE*)ctx;
    HKEY key = SetupDiOpenDevRegKey(set, dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_SET_VALUE);
    if (key == INVALID_HANDLE_VALUE) { w->Error = GetLastError(); return TRUE; }
    for (int k = 0; k < K_COUNT; k++) {
        if (!g_keys[k].AmpValue) continue;
        DWORD v = w->Values[k];
        LONG rc = RegSetValueExW(key, g_keys[k].AmpValue, 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
        if (rc != ERROR_SUCCESS) w->Error = (DWORD)rc;
    }
    RegCloseKey(key);
    return TRUE;
}

typedef struct { ULONG* Values; BOOL Have[K_COUNT]; } AMPREAD;

static BOOL AmpReadFn(HDEVINFO set, SP_DEVINFO_DATA* dev, void* ctx)
{
    AMPREAD* r = (AMPREAD*)ctx;
    HKEY key = SetupDiOpenDevRegKey(set, dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_QUERY_VALUE);
    if (key == INVALID_HANDLE_VALUE) return TRUE;   // try the next amp
    BOOL any = FALSE;
    for (int k = 0; k < K_COUNT; k++) {
        if (!g_keys[k].AmpValue) continue;
        DWORD v, type, cb = sizeof(v);
        if (RegQueryValueExW(key, g_keys[k].AmpValue, NULL, &type, (BYTE*)&v, &cb) == ERROR_SUCCESS &&
            type == REG_DWORD) {
            r->Values[k] = v;
            r->Have[k] = TRUE;
            any = TRUE;
        }
    }
    RegCloseKey(key);
    return !any;                        // first amp with values is representative
}

// ------------------------------------------------------------ detected board
static void RegGetSzA(HKEY key, const WCHAR* name, char* out, size_t outLen)
{
    WCHAR w[128];
    DWORD type, cb = sizeof(w) - sizeof(WCHAR);
    out[0] = 0;
    if (RegQueryValueExW(key, name, NULL, &type, (BYTE*)w, &cb) != ERROR_SUCCESS || type != REG_SZ) return;
    w[cb / sizeof(WCHAR)] = 0;
    WideCharToMultiByte(CP_ACP, 0, w, -1, out, (int)outLen, NULL, NULL);
}

static DWORD RegGetDword(HKEY key, const WCHAR* name, DWORD def)
{
    DWORD v, type, cb = sizeof(v);
    if (RegQueryValueExW(key, name, NULL, &type, (BYTE*)&v, &cb) != ERROR_SUCCESS || type != REG_DWORD) return def;
    return v;
}

static void RegGetNum(HKEY key, const WCHAR* name, char* out, size_t outLen)
{
    DWORD v = RegGetDword(key, name, 0);
    if (v != 0 && v < 100) StringCchPrintfA(out, outLen, "%lu", v);
    else out[0] = 0;
}

static void RegGetLink(HKEY key, const WCHAR* pre, LINKUI* l)
{
    WCHAR n[24];
    StringCchPrintfW(n, 24, L"%sCodec", pre); RegGetSzA(key, n, l->Codec, sizeof(l->Codec));
    StringCchPrintfW(n, 24, L"%sTplg", pre);  RegGetSzA(key, n, l->Tplg, sizeof(l->Tplg));
    StringCchPrintfW(n, 24, L"%sBits", pre);  RegGetNum(key, n, l->Bits, sizeof(l->Bits));
    StringCchPrintfW(n, 24, L"%sSsp", pre);
    DWORD s = RegGetDword(key, n, 0xFFFFFFFF);
    if (s <= MAX_SSP) StringCchPrintfA(l->Ssp, sizeof(l->Ssp), "%lu", s);
    else l->Ssp[0] = 0;
}

static BOOL DetReadFn(HDEVINFO set, SP_DEVINFO_DATA* dev, void* ctx)
{
    DETECTED* d = (DETECTED*)ctx;
    HKEY key = SetupDiOpenDevRegKey(set, dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_QUERY_VALUE);
    if (key == INVALID_HANDLE_VALUE) return FALSE;
    DWORD type, cb = sizeof(d->Mode) - sizeof(WCHAR);
    if (RegQueryValueExW(key, L"DetectMode", NULL, &type, (BYTE*)d->Mode, &cb) == ERROR_SUCCESS && type == REG_SZ) {
        d->Mode[cb / sizeof(WCHAR)] = 0;
        cb = sizeof(d->Source) - sizeof(WCHAR);
        if (RegQueryValueExW(key, L"DetectSource", NULL, &type, (BYTE*)d->Source, &cb) == ERROR_SUCCESS && type == REG_SZ)
            d->Source[cb / sizeof(WCHAR)] = 0;
        else d->Source[0] = 0;
        RegGetLink(key, L"Speaker", &d->Spk);
        RegGetLink(key, L"Headset", &d->Hs);
        d->Dmic = RegGetDword(key, L"DmicEnable", 0) != 0;
        RegGetNum(key, L"DmicBits", d->DmicBits, sizeof(d->DmicBits));
        RegGetNum(key, L"DmicChannels", d->DmicCh, sizeof(d->DmicCh));
        RegGetSzA(key, L"SpeakerFormats", d->SpkFormats, sizeof(d->SpkFormats));
        RegGetSzA(key, L"HeadsetFormats", d->HsFormats, sizeof(d->HsFormats));
        RegGetSzA(key, L"DmicFormats", d->DmicFormats, sizeof(d->DmicFormats));
        // missing (older driver): assume the control is there
        d->SpkDspVol = RegGetDword(key, L"SpeakerDspVolume", 1) != 0;
        d->MicDspVol = RegGetDword(key, L"MicDspVolume", 1) != 0;
        d->Have = TRUE;
    }
    RegCloseKey(key);
    return FALSE;
}

static void LoadDetected(void)
{
    ZeroMemory(&g_det, sizeof(g_det));
    g_det.SpkDspVol = g_det.MicDspVol = TRUE;
    ForEachDevice(ADSP_ID_PREFIX, DetReadFn, &g_det);
}

// ------------------------------------------------------------ settings
static void LoadDefaults(void)
{
    TEXT t;
    for (int k = 0; k < K_COUNT; k++) g_defaults[k] = g_keys[k].Def;
    if (TextLoad(g_defPath, &t)) {
        for (int k = 0; k < K_COUNT; k++) {
            ULONG v;
            if (TextGetUlong(&t, g_keys[k].Key, &v)) g_defaults[k] = ClampKey(k, v);
        }
        free(t.Data);
    }
}

static void TextGetLink(const TEXT* t, const char* pre, LINKUI* l)
{
    char key[24];
    ZeroMemory(l, sizeof(*l));
    StringCchPrintfA(key, sizeof(key), "%sCodec", pre); TextGetString(t, key, l->Codec, sizeof(l->Codec));
    StringCchPrintfA(key, sizeof(key), "%sSsp", pre);   TextGetString(t, key, l->Ssp, sizeof(l->Ssp));
    StringCchPrintfA(key, sizeof(key), "%sTplg", pre);  TextGetString(t, key, l->Tplg, sizeof(l->Tplg));
    StringCchPrintfA(key, sizeof(key), "%sBits", pre);  TextGetString(t, key, l->Bits, sizeof(l->Bits));
}

// avswin.cfg -> g_applied / g_boardApplied; Amp* missing from the cfg come
// from the amp's registry (what the driver really uses), else the defaults.
static BOOL LoadApplied(void)
{
    TEXT t;
    BOOL have = TextLoad(g_cfgPath, &t);
    BOOL inCfg[K_COUNT] = { 0 };
    for (int k = 0; k < K_COUNT; k++) {
        ULONG v;
        g_applied[k] = g_defaults[k];
        if (have && TextGetUlong(&t, g_keys[k].Key, &v)) { g_applied[k] = ClampKey(k, v); inCfg[k] = TRUE; }
    }
    // avswin.sys: jack detection defaults to on with the headset codecs whose
    // driver reports the jack over HID (avs_jack.c AvsJackCodecs)
    if (!inCfg[K_JACK]) {
        const char* c = g_det.Hs.Codec;
        BOOL hidJack = !_stricmp(c, "DLGS7219") || !_stricmp(c, "10508825") || !_stricmp(c, "10EC5663");
        g_applied[K_JACK] = (g_det.Have && !hidJack) ? 0 : 1;
    }

    ZeroMemory(&g_boardApplied, sizeof(g_boardApplied));
    if (have) {
        char m[16];
        if (TextGetString(&t, "SoundParamDetect", m, sizeof(m))) {
            if (_stricmp(m, "Nhlt") == 0) g_boardApplied.Mode = MODE_NHLT;
            else if (_stricmp(m, "Custom") == 0) g_boardApplied.Mode = MODE_CUSTOM;
        }
        TextGetLink(&t, "Speaker", &g_boardApplied.Spk);
        TextGetLink(&t, "Headset", &g_boardApplied.Hs);
        ULONG d;
        g_boardApplied.Dmic = TextGetUlong(&t, "DmicEnable", &d) ? d != 0 : (g_det.Have ? g_det.Dmic : TRUE);
        TextGetString(&t, "DmicBits", g_boardApplied.DmicBits, sizeof(g_boardApplied.DmicBits));
        TextGetString(&t, "DmicChannels", g_boardApplied.DmicCh, sizeof(g_boardApplied.DmicCh));
        BoardNormalize(&g_boardApplied);
        free(t.Data);
    }

    AMPREAD ar;
    ZeroMemory(&ar, sizeof(ar));
    ULONG regVals[K_COUNT] = { 0 };
    ar.Values = regVals;
    ForEachDevice(AMP_ID_PREFIX, AmpReadFn, &ar);
    g_ampMod = ar.Have[K_AMPGAIN];      // created by opengmaxcodec-mod's INF
    for (int k = 0; k < K_COUNT; k++)
        if (g_keys[k].AmpValue && !inCfg[k] && ar.Have[k]) g_applied[k] = ClampKey(k, regVals[k]);
    return have;
}

// ------------------------------------------------------------ dialog
static double AmpDigDb(ULONG v) { return -16.0 + 0.25 * (double)v; }

static void SetText(int id, const WCHAR* s) { SetDlgItemTextW(g_dlg, id, s); }

static void SetTextA(int id, const char* s)
{
    WCHAR w[64];
    MultiByteToWideChar(CP_ACP, 0, s, -1, w, 64);
    SetText(id, w);
}

static void GetTextA(int id, char* out, int len)
{
    WCHAR w[64];
    GetDlgItemTextW(g_dlg, id, w, 64);
    WideCharToMultiByte(CP_ACP, 0, w, -1, out, len, NULL, NULL);
    // trim spaces both sides
    char* p = out; while (*p == ' ') p++;
    memmove(out, p, strlen(p) + 1);
    size_t n = strlen(out); while (n && out[n - 1] == ' ') out[--n] = 0;
}

static void Enable(int id, BOOL on) { EnableWindow(GetDlgItem(g_dlg, id), on); }

static BOOL g_warnIsNote;              // IDC_TXT_WARN holds a note, not a warning

static void UpdateLabels(void)
{
    WCHAR b[160];
    ULONG dsp = (ULONG)SendDlgItemMessageW(g_dlg, IDC_TRK_DSPVOL, TBM_GETPOS, 0, 0);
    ULONG dig = (ULONG)SendDlgItemMessageW(g_dlg, IDC_TRK_AMPDIG, TBM_GETPOS, 0, 0);
    ULONG mic = (ULONG)SendDlgItemMessageW(g_dlg, IDC_TRK_MICVOL, TBM_GETPOS, 0, 0);
    LRESULT gi = SendDlgItemMessageW(g_dlg, IDC_CMB_AMPGAIN, CB_GETCURSEL, 0, 0);
    ULONG gain = gi < 0 ? g_defaults[K_AMPGAIN] : (ULONG)gi + 1;

    if (!g_det.SpkDspVol) StringCchCopyW(b, 160, L"\x2014");
    else if (dsp == 0) StringCchPrintfW(b, 160, L"0 %% (%s)", T(S_MUTE));
    else StringCchPrintfW(b, 160, L"%lu %% (%+.1f %s)", dsp, 20.0 * log10(dsp / 100.0), T(S_DB));
    SetText(IDC_VAL_DSPVOL, b);

    StringCchPrintfW(b, 160, L"0x%02lX (%+.2f %s)", dig, AmpDigDb(dig), T(S_DB));
    SetText(IDC_VAL_AMPDIG, b);

    if (g_det.MicDspVol) StringCchPrintfW(b, 160, L"%lu %%", mic);
    else StringCchCopyW(b, 160, T(S_NO_MICVOL));
    SetText(IDC_VAL_MICVOL, b);

    g_warnIsNote = FALSE;
    if (!g_ampMod) {
        // grey notes: what this machine's speaker chain can't do
        SetText(IDC_TXT_TOTAL, T(S_AMP_NEEDMOD));
        SetText(IDC_TXT_WARN, g_det.SpkDspVol ? L"" : T(S_NO_DSPVOL));
        g_warnIsNote = TRUE;
        return;
    }
    double total = 3.0 * gain + AmpDigDb(dig);
    StringCchPrintfW(b, 160, T(S_TOTAL), total);
    SetText(IDC_TXT_TOTAL, b);

    if (dig > 0x40) SetText(IDC_TXT_WARN, T(S_WARN_CLIP));
    else if (total > 13.0 + 0.01) SetText(IDC_TXT_WARN, T(S_WARN_HOT));
    else SetText(IDC_TXT_WARN, L"");
}

// ---- Speakers expander: original client rects, collapse = hide the group
// and move everything below it up by the group's height.
#define MAX_CTL 96
static struct { HWND Wnd; RECT Rc; BOOL InSpk; } g_ctl[MAX_CTL];
static int  g_ctlCount;
static int  g_spkDelta;                // px the collapsed layout is shorter
static LONG g_spkBottom;               // bottom of IDC_GRP_SPK (client px)
static SIZE g_winFull;                 // window size, expanded

static BOOL CALLBACK CollectCtl(HWND w, LPARAM lp)
{
    (void)lp;
    if (g_ctlCount < MAX_CTL && GetParent(w) == g_dlg) {
        GetWindowRect(w, &g_ctl[g_ctlCount].Rc);
        MapWindowPoints(NULL, g_dlg, (POINT*)&g_ctl[g_ctlCount].Rc, 2);
        g_ctl[g_ctlCount].Wnd = w;
        g_ctlCount++;
    }
    return TRUE;
}

static void InitExpander(void)
{
    RECT hdr, grp, win;
    GetWindowRect(GetDlgItem(g_dlg, IDC_BTN_SPK), &hdr);
    GetWindowRect(GetDlgItem(g_dlg, IDC_GRP_SPK), &grp);
    MapWindowPoints(NULL, g_dlg, (POINT*)&hdr, 2);
    MapWindowPoints(NULL, g_dlg, (POINT*)&grp, 2);
    GetWindowRect(g_dlg, &win);
    g_winFull.cx = win.right - win.left;
    g_winFull.cy = win.bottom - win.top;
    g_spkBottom = grp.bottom;
    g_spkDelta = grp.bottom - hdr.bottom;
    g_ctlCount = 0;
    EnumChildWindows(g_dlg, CollectCtl, 0);
    for (int i = 0; i < g_ctlCount; i++) {
        RECT* r = &g_ctl[i].Rc;
        g_ctl[i].InSpk = r->top >= grp.top && r->bottom <= grp.bottom && g_ctl[i].Wnd != GetDlgItem(g_dlg, IDC_BTN_SPK);
    }
}

static void SetExpanded(BOOL on)
{
    WCHAR b[64];
    g_expanded = on;
    StringCchPrintfW(b, 64, L"%s  %s", on ? L"\x25BE" : L"\x25B8", T(S_GRP_SPK));
    SetText(IDC_BTN_SPK, b);

    int dy = on ? 0 : g_spkDelta;
    HDWP dwp = BeginDeferWindowPos(g_ctlCount);
    for (int i = 0; i < g_ctlCount && dwp; i++) {
        RECT* r = &g_ctl[i].Rc;
        if (g_ctl[i].InSpk) {
            ShowWindow(g_ctl[i].Wnd, on ? SW_SHOWNA : SW_HIDE);
        } else if (r->top >= g_spkBottom) {
            dwp = DeferWindowPos(dwp, g_ctl[i].Wnd, NULL, r->left, r->top - dy, 0, 0,
                SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    if (dwp) EndDeferWindowPos(dwp);
    SetWindowPos(g_dlg, NULL, 0, 0, g_winFull.cx, g_winFull.cy - dy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(g_dlg, NULL, TRUE);
}

// ---- Debug section
static int CurMode(void)
{
    LRESULT m = SendDlgItemMessageW(g_dlg, IDC_CMB_DETECT, CB_GETCURSEL, 0, 0);
    return m < 0 ? MODE_TABLE : (int)m;
}

// ---- format lists: "bits/ch,bits/ch,..." from the driver, first = the
// topology's default variant. The combos only offer what is there; a value
// equal to the default is stored as "" (no key in avswin.cfg).
#define MAX_FMT 16
typedef struct { int Bits[MAX_FMT], Ch[MAX_FMT]; int Count; } FMTLIST;

static void ParseFormats(const char* s, FMTLIST* f)
{
    f->Count = 0;
    while (s && *s && f->Count < MAX_FMT) {
        int b = atoi(s), c = 0;
        const char* sl = strchr(s, '/');
        const char* cm = strchr(s, ',');
        if (sl && (!cm || sl < cm)) c = atoi(sl + 1);
        if (b > 0) { f->Bits[f->Count] = b; f->Ch[f->Count] = c; f->Count++; }
        s = cm ? cm + 1 : NULL;
    }
}

static int ComboGet(int id)
{
    LRESULT i = SendDlgItemMessageW(g_dlg, id, CB_GETCURSEL, 0, 0);
    return i < 0 ? 0 : (int)SendDlgItemMessageW(g_dlg, id, CB_GETITEMDATA, (WPARAM)i, 0);
}

static void ComboAdd(int id, int v)
{
    LRESULT n = SendDlgItemMessageW(g_dlg, id, CB_GETCOUNT, 0, 0);
    for (LRESULT i = 0; i < n; i++)
        if ((int)SendDlgItemMessageW(g_dlg, id, CB_GETITEMDATA, (WPARAM)i, 0) == v) return;
    WCHAR t[8];
    StringCchPrintfW(t, 8, L"%d", v);
    LRESULT i = SendDlgItemMessageW(g_dlg, id, CB_ADDSTRING, 0, (LPARAM)t);
    SendDlgItemMessageW(g_dlg, id, CB_SETITEMDATA, (WPARAM)i, (LPARAM)v);
}

// select v, else the first item
static void ComboSelect(int id, int v)
{
    LRESULT n = SendDlgItemMessageW(g_dlg, id, CB_GETCOUNT, 0, 0), sel = n ? 0 : -1;
    for (LRESULT i = 0; i < n; i++)
        if ((int)SendDlgItemMessageW(g_dlg, id, CB_GETITEMDATA, (WPARAM)i, 0) == v) sel = i;
    SendDlgItemMessageW(g_dlg, id, CB_SETCURSEL, (WPARAM)sel, 0);
}

static int ComboCount(int id) { return (int)SendDlgItemMessageW(g_dlg, id, CB_GETCOUNT, 0, 0); }

// bit depths of a list (+ @extra when the list doesn't know it), select @want
static void FillBits(int id, const FMTLIST* f, int want)
{
    SendDlgItemMessageW(g_dlg, id, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < f->Count; i++) ComboAdd(id, f->Bits[i]);
    if (want && !f->Count) ComboAdd(id, want);
    ComboSelect(id, want);
}

// DMIC channel counts that go with @bits
static void FillDmicCh(const FMTLIST* f, int bits, int want)
{
    SendDlgItemMessageW(g_dlg, IDC_CMB_DMICCH, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < f->Count; i++)
        if (!bits || f->Bits[i] == bits) ComboAdd(IDC_CMB_DMICCH, f->Ch[i]);
    if (want && !f->Count) ComboAdd(IDC_CMB_DMICCH, want);
    ComboSelect(IDC_CMB_DMICCH, want);
}

static void ToStr(int v, char* out, size_t len)
{
    if (v > 0) StringCchPrintfA(out, len, "%d", v); else out[0] = 0;
}

// controls of one row: codec, SSP, topology, bits combo
typedef struct { int Codec, Ssp, Tplg, Bits; const char* Formats; } LINKCTL;

static void LinkToControls(const LINKUI* l, const LINKCTL* c)
{
    FMTLIST f;
    SetTextA(c->Codec, l->Codec);
    SetTextA(c->Ssp, l->Ssp);
    SetTextA(c->Tplg, l->Tplg);
    ParseFormats(c->Formats, &f);
    FillBits(c->Bits, &f, atoi(l->Bits));
}

static void LinkFromControls(LINKUI* l, const LINKCTL* c)
{
    FMTLIST f;
    GetTextA(c->Codec, l->Codec, sizeof(l->Codec));
    GetTextA(c->Ssp, l->Ssp, sizeof(l->Ssp));
    GetTextA(c->Tplg, l->Tplg, sizeof(l->Tplg));
    int bits = ComboGet(c->Bits);
    ParseFormats(c->Formats, &f);
    ToStr(f.Count && bits == f.Bits[0] ? 0 : bits, l->Bits, sizeof(l->Bits));
}

static LINKCTL SpkCtl(void)
{
    LINKCTL c = { IDC_EDT_SPKCODEC, IDC_EDT_SPKSSP, IDC_EDT_SPKTPLG, IDC_CMB_SPKBITS, g_det.SpkFormats };
    return c;
}

static LINKCTL HsCtl(void)
{
    LINKCTL c = { IDC_EDT_HSCODEC, IDC_EDT_HSSSP, IDC_EDT_HSTPLG, IDC_CMB_HSBITS, g_det.HsFormats };
    return c;
}

static void DmicToControls(const char* bits, const char* ch)
{
    FMTLIST f;
    ParseFormats(g_det.DmicFormats, &f);
    int b = atoi(bits);
    FillBits(IDC_CMB_DMICBITS, &f, b);
    FillDmicCh(&f, ComboGet(IDC_CMB_DMICBITS), atoi(ch));
}

static void DmicFromControls(char* bits, char* ch)
{
    FMTLIST f;
    ParseFormats(g_det.DmicFormats, &f);
    int b = ComboGet(IDC_CMB_DMICBITS), c = ComboGet(IDC_CMB_DMICCH);
    BOOL isDefault = f.Count && b == f.Bits[0] && c == f.Ch[0];
    ToStr(isDefault ? 0 : b, bits, 4);
    ToStr(isDefault ? 0 : c, ch, 4);
}

static void ShowDetectedLine(void)
{
    WCHAR b[300], spk[64], hs[64];
    if (!g_det.Have) { SetText(IDC_TXT_DETECTED, T(S_DETECTED_NONE)); return; }
    const LINKUI* l[2] = { &g_det.Spk, &g_det.Hs };
    WCHAR* out[2] = { spk, hs };
    for (int i = 0; i < 2; i++) {
        if (l[i]->Ssp[0]) StringCchPrintfW(out[i], 64, L"%S SSP%S", l[i]->Codec, l[i]->Ssp);
        else StringCchPrintfW(out[i], 64, L"%s", T(S_NONE));
    }
    StringCchPrintfW(b, 300, T(S_DETECTED), spk, hs, g_det.Dmic ? T(S_ON) : T(S_OFF), g_det.Source);
    SetText(IDC_TXT_DETECTED, b);
}

// Fields: Custom = editable, else what the driver detected (greyed out).
// A format combo with a single choice stays greyed out.
static void BoardShowMode(int mode, const BOARDUI* custom)
{
    static const int fields[] = {
        IDC_EDT_SPKCODEC, IDC_EDT_SPKSSP, IDC_EDT_SPKTPLG,
        IDC_EDT_HSCODEC, IDC_EDT_HSSSP, IDC_EDT_HSTPLG, IDC_CHK_DMIC };
    static const int combos[] = { IDC_CMB_SPKBITS, IDC_CMB_HSBITS, IDC_CMB_DMICBITS, IDC_CMB_DMICCH };
    BOOL edit = mode == MODE_CUSTOM;
    LINKCTL spk = SpkCtl(), hs = HsCtl();

    g_loading = TRUE;
    SendDlgItemMessageW(g_dlg, IDC_CMB_DETECT, CB_SETCURSEL, (WPARAM)mode, 0);
    if (edit && custom) {
        LinkToControls(&custom->Spk, &spk);
        LinkToControls(&custom->Hs, &hs);
        CheckDlgButton(g_dlg, IDC_CHK_DMIC, custom->Dmic ? BST_CHECKED : BST_UNCHECKED);
        DmicToControls(custom->DmicBits, custom->DmicCh);
    } else if (!edit) {
        LinkToControls(&g_det.Spk, &spk);
        LinkToControls(&g_det.Hs, &hs);
        CheckDlgButton(g_dlg, IDC_CHK_DMIC, g_det.Dmic ? BST_CHECKED : BST_UNCHECKED);
        DmicToControls(g_det.DmicBits, g_det.DmicCh);
    }
    for (size_t i = 0; i < _countof(fields); i++) Enable(fields[i], edit);
    for (size_t i = 0; i < _countof(combos); i++) Enable(combos[i], edit && ComboCount(combos[i]) > 1);
    Enable(IDC_BTN_EDITPARAMS, !edit);
    g_loading = FALSE;
    ShowDetectedLine();
}

// Custom values seeded from what is on screen (Edit) or from the cfg block.
static void BoardStartEdit(BOOL fromScreen)
{
    BOARDUI b = g_boardApplied;
    b.Mode = MODE_CUSTOM;
    if (fromScreen || (!b.Spk.Ssp[0] && !b.Hs.Ssp[0])) {
        b.Spk = g_det.Spk; b.Hs = g_det.Hs; b.Dmic = g_det.Dmic;
        memcpy(b.DmicBits, g_det.DmicBits, sizeof(b.DmicBits));
        memcpy(b.DmicCh, g_det.DmicCh, sizeof(b.DmicCh));
    }
    BoardShowMode(MODE_CUSTOM, &b);
}

static void BoardGet(BOARDUI* b)
{
    LINKCTL spk = SpkCtl(), hs = HsCtl();
    ZeroMemory(b, sizeof(*b));
    b->Mode = CurMode();
    if (b->Mode != MODE_CUSTOM) return;
    LinkFromControls(&b->Spk, &spk);
    LinkFromControls(&b->Hs, &hs);
    b->Dmic = IsDlgButtonChecked(g_dlg, IDC_CHK_DMIC) == BST_CHECKED;
    DmicFromControls(b->DmicBits, b->DmicCh);
}

// "" for a format equal to the topology's default, as BoardGet stores it
static void NormalizeBits(char* bits, const char* formats)
{
    FMTLIST f;
    ParseFormats(formats, &f);
    if (f.Count && atoi(bits) == f.Bits[0]) bits[0] = 0;
}

static void BoardNormalize(BOARDUI* b)
{
    FMTLIST f;
    NormalizeBits(b->Spk.Bits, g_det.SpkFormats);
    NormalizeBits(b->Hs.Bits, g_det.HsFormats);
    ParseFormats(g_det.DmicFormats, &f);
    if (f.Count) {
        int bits = b->DmicBits[0] ? atoi(b->DmicBits) : f.Bits[0];
        int ch = b->DmicCh[0] ? atoi(b->DmicCh) : f.Ch[0];
        if (bits == f.Bits[0] && ch == f.Ch[0]) b->DmicBits[0] = b->DmicCh[0] = 0;
    }
}

static BOOL BoardEqual(const BOARDUI* a, const BOARDUI* b)
{
    if (a->Mode != b->Mode) return FALSE;
    if (a->Mode != MODE_CUSTOM) return TRUE;
    const LINKUI* x[2] = { &a->Spk, &a->Hs };
    const LINKUI* y[2] = { &b->Spk, &b->Hs };
    for (int i = 0; i < 2; i++) {
        if (strcmp(x[i]->Ssp, y[i]->Ssp)) return FALSE;
        if (!x[i]->Ssp[0]) continue;
        if (_stricmp(x[i]->Codec, y[i]->Codec) || _stricmp(x[i]->Tplg, y[i]->Tplg) ||
            strcmp(x[i]->Bits, y[i]->Bits))
            return FALSE;
    }
    if (a->Dmic != b->Dmic) return FALSE;
    return !a->Dmic || (!strcmp(a->DmicBits, b->DmicBits) && !strcmp(a->DmicCh, b->DmicCh));
}

static BOOL ValidName(const char* s, size_t max, BOOL dots)
{
    size_t n = strlen(s);
    if (n == 0 || n > max) return FALSE;
    for (; *s; s++) {
        char c = *s;
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              (dots && (c == '.' || c == '-' || c == '_'))))
            return FALSE;
    }
    return TRUE;
}

static BOOL Complain(const WCHAR* text, int focus)
{
    MessageBoxW(g_dlg, text, T(S_TITLE), MB_ICONWARNING);
    if (focus) SetFocus(GetDlgItem(g_dlg, focus));
    return FALSE;
}

static BOOL BoardValidate(const BOARDUI* b)
{
    if (b->Mode != MODE_CUSTOM) return TRUE;
    WCHAR msg[400];
    const LINKUI* l[2] = { &b->Spk, &b->Hs };
    const int row[2] = { S_ROW_SPK, S_ROW_HS };
    const int ctl[2][3] = { { IDC_EDT_SPKCODEC, IDC_EDT_SPKSSP, IDC_EDT_SPKTPLG },
                            { IDC_EDT_HSCODEC, IDC_EDT_HSSSP, IDC_EDT_HSTPLG } };
    for (int i = 0; i < 2; i++) {
        if (!l[i]->Ssp[0]) continue;
        if (atoi(l[i]->Ssp) > MAX_SSP || strlen(l[i]->Ssp) > 1) {
            StringCchPrintfW(msg, 400, T(S_ERR_SSP), T(row[i]));
            return Complain(msg, ctl[i][1]);
        }
        if (!ValidName(l[i]->Codec, 15, FALSE)) {
            StringCchPrintfW(msg, 400, T(S_ERR_CODEC), T(row[i]));
            return Complain(msg, ctl[i][0]);
        }
        WCHAR path[MAX_PATH];
        StringCchPrintfW(path, MAX_PATH, L"%s%S", g_dataDir, l[i]->Tplg);
        if (!ValidName(l[i]->Tplg, 47, TRUE) || GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
            StringCchPrintfW(msg, 400, T(S_ERR_TPLG), T(row[i]), path + wcslen(g_dataDir), g_dataDir);
            return Complain(msg, ctl[i][2]);
        }
    }
    if (!b->Spk.Ssp[0] && !b->Hs.Ssp[0] && !b->Dmic) return Complain(T(S_ERR_NOROLE), IDC_EDT_SPKSSP);
    return TRUE;
}

// ---- the whole form
static void ControlsSet(const ULONG* v)
{
    g_loading = TRUE;
    SendDlgItemMessageW(g_dlg, IDC_TRK_DSPVOL, TBM_SETPOS, TRUE, (LPARAM)v[K_DSPVOL]);
    SendDlgItemMessageW(g_dlg, IDC_CMB_AMPGAIN, CB_SETCURSEL, (WPARAM)(v[K_AMPGAIN] - 1), 0);
    SendDlgItemMessageW(g_dlg, IDC_TRK_AMPDIG, TBM_SETPOS, TRUE, (LPARAM)v[K_AMPDIG]);
    SendDlgItemMessageW(g_dlg, IDC_CMB_BOOST, CB_SETCURSEL, (WPARAM)(v[K_AMPBOOST] >> 1), 0);
    SendDlgItemMessageW(g_dlg, IDC_TRK_MICVOL, TBM_SETPOS, TRUE, (LPARAM)v[K_MICVOL]);
    CheckDlgButton(g_dlg, IDC_CHK_JACK, v[K_JACK] ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_dlg, IDC_CHK_DBGSTREAM, v[K_DBGSTREAMS] ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_dlg, IDC_CHK_IPCDUMP, v[K_IPCDUMP] ? BST_CHECKED : BST_UNCHECKED);
    static const int amp[] = { IDC_LBL_AMPGAIN, IDC_CMB_AMPGAIN, IDC_LBL_AMPDIG, IDC_TRK_AMPDIG,
                               IDC_VAL_AMPDIG, IDC_LBL_BOOST, IDC_CMB_BOOST };
    for (size_t i = 0; i < _countof(amp); i++) Enable(amp[i], g_ampMod);
    Enable(IDC_LBL_DSPVOL, g_det.SpkDspVol);
    Enable(IDC_TRK_DSPVOL, g_det.SpkDspVol);
    Enable(IDC_LBL_MICVOL, g_det.MicDspVol);
    Enable(IDC_TRK_MICVOL, g_det.MicDspVol);
    g_loading = FALSE;
    UpdateLabels();
}

static void ControlsGet(ULONG* v)
{
    v[K_DSPVOL]  = (ULONG)SendDlgItemMessageW(g_dlg, IDC_TRK_DSPVOL, TBM_GETPOS, 0, 0);
    v[K_AMPGAIN] = (ULONG)SendDlgItemMessageW(g_dlg, IDC_CMB_AMPGAIN, CB_GETCURSEL, 0, 0) + 1;
    v[K_AMPDIG]  = (ULONG)SendDlgItemMessageW(g_dlg, IDC_TRK_AMPDIG, TBM_GETPOS, 0, 0);
    v[K_AMPBOOST] = (ULONG)SendDlgItemMessageW(g_dlg, IDC_CMB_BOOST, CB_GETCURSEL, 0, 0) << 1;
    v[K_MICVOL]  = (ULONG)SendDlgItemMessageW(g_dlg, IDC_TRK_MICVOL, TBM_GETPOS, 0, 0);
    v[K_JACK]    = IsDlgButtonChecked(g_dlg, IDC_CHK_JACK) == BST_CHECKED;
    v[K_DBGSTREAMS] = IsDlgButtonChecked(g_dlg, IDC_CHK_DBGSTREAM) == BST_CHECKED;
    v[K_IPCDUMP] = IsDlgButtonChecked(g_dlg, IDC_CHK_IPCDUMP) == BST_CHECKED;
    if (!g_det.SpkDspVol) v[K_DSPVOL] = g_applied[K_DSPVOL];
    if (!g_det.MicDspVol) v[K_MICVOL] = g_applied[K_MICVOL];
    if (!g_ampMod) {                    // greyed out: never written
        v[K_AMPGAIN] = g_applied[K_AMPGAIN];
        v[K_AMPDIG] = g_applied[K_AMPDIG];
        v[K_AMPBOOST] = g_applied[K_AMPBOOST];
    }
}

static void UpdateApplyButton(void)
{
    ULONG v[K_COUNT];
    BOARDUI b;
    ControlsGet(v);
    BoardGet(&b);
    BOOL dirty = memcmp(v, g_applied, sizeof(v)) != 0 || !BoardEqual(&b, &g_boardApplied);
    Enable(IDC_BTN_APPLY, dirty);
}

static int g_statusMsg = -1;               // extra status line (string id) or -1

static void ShowDeviceStatus(int msgId)
{
    const WCHAR* extra = msgId >= 0 ? T(msgId) : NULL;
    g_statusMsg = msgId;
    DEVSTATE st;
    ZeroMemory(&st, sizeof(st));
    ForEachDevice(ADSP_ID_PREFIX, GetStateFn, &st);

    // the codecs the driver picked, and how many of each Windows has
    WCHAR state[64], amp[64], hs[64], b[400];
    const char* codec[2] = { g_det.Spk.Codec, g_det.Hs.Codec };
    WCHAR* out[2] = { amp, hs };
    for (int i = 0; i < 2; i++) {
        if (!g_det.Have) { StringCchCopyW(out[i], 64, L"?"); continue; }
        if (!codec[i][0]) { StringCchCopyW(out[i], 64, T(S_NONE)); continue; }
        WCHAR id[32];
        StringCchPrintfW(id, 32, L"ACPI\\%S", codec[i]);
        ULONG n = ForEachDevice(id, NULL, NULL);
        StringCchPrintfW(out[i], 64, n ? T(S_ST_CODEC) : T(S_ST_NOTPRESENT), codec[i], n);
    }
    if (!st.Found) StringCchCopyW(state, 64, T(S_ST_NOTFOUND));
    else if (st.Status & DN_HAS_PROBLEM) StringCchPrintfW(state, 64, T(S_ST_PROBLEM), st.Problem);
    else StringCchCopyW(state, 64, T(S_ST_RUNNING));
    StringCchPrintfW(b, 400, T(S_ST_DEVICE), state, amp, hs);
    if (extra && *extra) { StringCchCatW(b, 400, L"\n"); StringCchCatW(b, 400, extra); }
    SetText(IDC_TXT_STATUS, b);
}

static void Apply(void)
{
    ULONG v[K_COUNT];
    BOARDUI board;
    WCHAR msg[400];
    ControlsGet(v);
    BoardGet(&board);
    if (!BoardValidate(&board)) return;

    BOOL ampChanged = FALSE, anyChanged = !BoardEqual(&board, &g_boardApplied);
    for (int k = 0; k < K_COUNT; k++) {
        if (v[k] != g_applied[k]) { anyChanged = TRUE; if (g_keys[k].AmpValue) ampChanged = TRUE; }
    }
    if (!anyChanged) { ShowDeviceStatus(S_ST_NOCHANGE); return; }

    HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT));
    ShowDeviceStatus(S_ST_APPLYING);
    UpdateWindow(g_dlg);

    // 1. avswin.cfg (re-read from disk: keeps edits made with "Edit file...")
    TEXT t;
    if (!TextLoad(g_cfgPath, &t)) { t.Data = NULL; t.Len = 0; }
    BOOL hdr = FALSE;
    for (int k = 0; k < K_COUNT; k++) {
        char val[24];
        size_t ls, le;
        if (g_keys[k].AmpValue && !g_ampMod) continue;
        if (k == K_JACK && v[k] == g_applied[k] && !TextFindKey(&t, g_keys[k].Key, &ls, &le))
            continue;                   // keep the driver's codec-dependent default
        if (g_keys[k].Hex) StringCchPrintfA(val, sizeof(val), "0x%02lX", v[k]);
        else StringCchPrintfA(val, sizeof(val), "%lu", v[k]);
        TextSet(&t, g_keys[k].Key, val, &hdr);
    }
    if (!TextSetBoard(&t, &board, &hdr)) { free(t.Data); SetCursor(old); return; }
    if (t.Len > CFG_MAX_SIZE) {
        free(t.Data);
        SetCursor(old);
        MessageBoxW(g_dlg, T(S_ERR_SIZE), T(S_TITLE), MB_ICONERROR);
        ShowDeviceStatus(-1);
        return;
    }
    CreateDirectoryW(g_dataDir, NULL);
    DWORD err = TextSave(g_cfgPath, &t);
    free(t.Data);
    if (err) {
        SetCursor(old);
        StringCchPrintfW(msg, 400, T(S_ERR_WRITE), g_cfgPath, err);
        MessageBoxW(g_dlg, msg, T(S_TITLE), MB_ICONERROR);
        ShowDeviceStatus(-1);
        return;
    }

    // 2. amps: registry + restart, 3. the AVS device (detects the board again)
    RESTART r;
    ZeroMemory(&r, sizeof(r));
    if (ampChanged && g_ampMod) {
        AMPWRITE w;
        w.Values = v; w.Error = 0;
        ForEachDevice(AMP_ID_PREFIX, AmpWriteFn, &w);
        if (w.Error) {
            StringCchPrintfW(msg, 400, T(S_ERR_REG), w.Error);
            MessageBoxW(g_dlg, msg, T(S_TITLE), MB_ICONWARNING);
        }
        ForEachDevice(AMP_ID_PREFIX, RestartFn, &r);
    }
    ULONG adsp = ForEachDevice(ADSP_ID_PREFIX, RestartFn, &r);

    memcpy(g_applied, v, sizeof(v));
    g_boardApplied = board;
    if (board.Mode != MODE_CUSTOM) {    // keep the cfg block's values for a later Edit
        TEXT t2;
        if (TextLoad(g_cfgPath, &t2)) {
            TextGetLink(&t2, "Speaker", &g_boardApplied.Spk);
            TextGetLink(&t2, "Headset", &g_boardApplied.Hs);
            free(t2.Data);
        }
    }
    LoadDetected();                     // what the restarted driver picked
    BoardNormalize(&g_boardApplied);
    BoardShowMode(board.Mode, &board);
    SetCursor(old);
    ShowDeviceStatus(r.NeedReboot || r.Error ? S_ST_REBOOT : adsp ? S_ST_APPLIED : S_ST_SAVED);
    UpdateApplyButton();
}

// Every language-dependent text of the dialog; safe to call again at any time.
static void ApplyLanguage(void)
{
    static const struct { int Id, Str; } texts[] = {
        { IDC_LBL_DSPVOL, S_LBL_DSPVOL }, { IDC_LBL_AMPGAIN, S_LBL_AMPGAIN },
        { IDC_LBL_AMPDIG, S_LBL_AMPDIG }, { IDC_LBL_BOOST, S_LBL_BOOST }, { IDC_GRP_MIC, S_GRP_MIC },
        { IDC_LBL_MICVOL, S_LBL_MICVOL }, { IDC_GRP_HP, S_GRP_HP }, { IDC_CHK_JACK, S_CHK_JACK },
        { IDC_GRP_DEBUG, S_GRP_DEBUG }, { IDC_LBL_DETECT, S_LBL_DETECT },
        { IDC_BTN_EDITPARAMS, S_BTN_EDITPARAMS }, { IDC_LBL_COL_CODEC, S_COL_CODEC },
        { IDC_LBL_COL_SSP, S_COL_SSP }, { IDC_LBL_COL_TPLG, S_COL_TPLG }, { IDC_LBL_COL_BITS, S_COL_BITS },
        { IDC_LBL_SPKROW, S_ROW_SPK }, { IDC_LBL_HSROW, S_ROW_HS }, { IDC_LBL_DMICROW, S_ROW_DMIC },
        { IDC_CHK_DMIC, S_CHK_DMIC }, { IDC_LBL_DMICCH, S_LBL_DMICCH },
        { IDC_CHK_DBGSTREAM, S_CHK_DBGSTREAM }, { IDC_CHK_IPCDUMP, S_CHK_IPCDUMP },
        { IDC_BTN_EDITFILE, S_BTN_EDITFILE }, { IDC_BTN_DEFAULTS, S_BTN_DEFAULTS },
        { IDC_BTN_APPLY, S_BTN_APPLY }, { IDC_BTN_CLOSE, S_BTN_CLOSE },
    };
    SetWindowTextW(g_dlg, T(S_TITLE));
    for (size_t i = 0; i < _countof(texts); i++) SetText(texts[i].Id, T(texts[i].Str));
    SetExpanded(g_expanded);            // header text with the arrow

    // amplifier gain items carry the "dB" unit: refill, keep the selection
    WCHAR b[64];
    LRESULT sel = SendDlgItemMessageW(g_dlg, IDC_CMB_AMPGAIN, CB_GETCURSEL, 0, 0);
    SendDlgItemMessageW(g_dlg, IDC_CMB_AMPGAIN, CB_RESETCONTENT, 0, 0);
    for (ULONG g = 1; g <= 6; g++) {
        StringCchPrintfW(b, 64, L"%lu   (+%lu %s)", g, 3 * g, T(S_DB));
        SendDlgItemMessageW(g_dlg, IDC_CMB_AMPGAIN, CB_ADDSTRING, 0, (LPARAM)b);
    }
    if (sel >= 0) SendDlgItemMessageW(g_dlg, IDC_CMB_AMPGAIN, CB_SETCURSEL, (WPARAM)sel, 0);

    g_loading = TRUE;
    sel = SendDlgItemMessageW(g_dlg, IDC_CMB_DETECT, CB_GETCURSEL, 0, 0);
    SendDlgItemMessageW(g_dlg, IDC_CMB_DETECT, CB_RESETCONTENT, 0, 0);
    SendDlgItemMessageW(g_dlg, IDC_CMB_DETECT, CB_ADDSTRING, 0, (LPARAM)T(S_MODE_TABLE));
    SendDlgItemMessageW(g_dlg, IDC_CMB_DETECT, CB_ADDSTRING, 0, (LPARAM)T(S_MODE_NHLT));
    SendDlgItemMessageW(g_dlg, IDC_CMB_DETECT, CB_ADDSTRING, 0, (LPARAM)T(S_MODE_CUSTOM));
    if (sel >= 0) SendDlgItemMessageW(g_dlg, IDC_CMB_DETECT, CB_SETCURSEL, (WPARAM)sel, 0);
    g_loading = FALSE;

    SendDlgItemMessageW(g_dlg, IDC_CMB_LANG, CB_SETCURSEL, (WPARAM)g_lang, 0);
    UpdateLabels();
    ShowDetectedLine();
    ShowDeviceStatus(g_statusMsg);
}

// Remembers the language in avswin.cfg: "Lang=EN|RU" only when it differs
// from the automatic one. Never creates the file (the installer does).
static void SaveLanguage(void)
{
    TEXT t;
    if (!TextLoad(g_cfgPath, &t)) return;
    BOOL changed, hdr = FALSE;
    if (g_lang == g_autoLang) {
        changed = TextRemoveKey(&t, "Lang");
        // drop our section header again if nothing is left under it
        // (TextSet appended: <newline> header <newline>)
        static const char* const tails[] = { "\r\n" CFG_ADDED_HDR "\r\n", "\n" CFG_ADDED_HDR "\n" };
        for (int i = 0; changed && i < 2; i++) {
            size_t n = strlen(tails[i]);
            if (t.Len >= n && memcmp(t.Data + t.Len - n, tails[i], n) == 0) {
                t.Len -= n;
                t.Data[t.Len] = 0;
                break;
            }
        }
    } else {
        char cur[8] = "";
        const char* want = g_lang ? "RU" : "EN";
        changed = !TextGetString(&t, "Lang", cur, sizeof(cur)) || _stricmp(cur, want) != 0;
        if (changed) TextSet(&t, "Lang", want, &hdr);
    }
    if (changed && t.Len <= CFG_MAX_SIZE) TextSave(g_cfgPath, &t);
    free(t.Data);
}

static void InitControls(HWND dlg)
{
    g_dlg = dlg;

    SendDlgItemMessageW(dlg, IDC_TRK_DSPVOL, TBM_SETRANGE, TRUE, MAKELPARAM(0, 200));
    SendDlgItemMessageW(dlg, IDC_TRK_DSPVOL, TBM_SETPAGESIZE, 0, 10);
    SendDlgItemMessageW(dlg, IDC_TRK_AMPDIG, TBM_SETRANGE, TRUE, MAKELPARAM(0, 0x7F));
    SendDlgItemMessageW(dlg, IDC_TRK_AMPDIG, TBM_SETPAGESIZE, 0, 4);
    SendDlgItemMessageW(dlg, IDC_TRK_MICVOL, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendDlgItemMessageW(dlg, IDC_TRK_MICVOL, TBM_SETPAGESIZE, 0, 10);
    SendDlgItemMessageW(dlg, IDC_EDT_SPKCODEC, EM_SETLIMITTEXT, 15, 0);
    SendDlgItemMessageW(dlg, IDC_EDT_HSCODEC, EM_SETLIMITTEXT, 15, 0);
    SendDlgItemMessageW(dlg, IDC_EDT_SPKSSP, EM_SETLIMITTEXT, 1, 0);
    SendDlgItemMessageW(dlg, IDC_EDT_HSSSP, EM_SETLIMITTEXT, 1, 0);
    SendDlgItemMessageW(dlg, IDC_EDT_SPKTPLG, EM_SETLIMITTEXT, 47, 0);
    SendDlgItemMessageW(dlg, IDC_EDT_HSTPLG, EM_SETLIMITTEXT, 47, 0);

    WCHAR b[64];
    for (ULONG c = 0; c < 32; c++) {   // MAX98927 R0042 bits 5:1, 1.00 A + 0.1 A per step
        StringCchPrintfW(b, 64, L"%.2f A", 1.0 + 0.1 * c);
        SendDlgItemMessageW(dlg, IDC_CMB_BOOST, CB_ADDSTRING, 0, (LPARAM)b);
    }

    HICON big = NULL, small = NULL;
    WCHAR icoPath[MAX_PATH];
    GetSystemDirectoryW(icoPath, MAX_PATH);
    StringCchCatW(icoPath, MAX_PATH, L"\\SndVol.exe");
    if (ExtractIconExW(icoPath, 0, &big, &small, 1) > 0) {
        if (big) SendMessageW(dlg, WM_SETICON, ICON_BIG, (LPARAM)big);
        if (small) SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)small);
    }

    // language names are shown in their own language, never translated
    SendDlgItemMessageW(dlg, IDC_CMB_LANG, CB_ADDSTRING, 0, (LPARAM)L"English");
    SendDlgItemMessageW(dlg, IDC_CMB_LANG, CB_ADDSTRING, 0, (LPARAM)L"Русский");

    InitExpander();                     // before anything is hidden or moved
    LoadDefaults();
    LoadDetected();
    BOOL haveCfg = LoadApplied();
    g_statusMsg = haveCfg ? -1 : S_ST_NOCFG;
    g_expanded = FALSE;
    ApplyLanguage();                    // texts, combo items, collapsed layout, status
    ControlsSet(g_applied);
    BoardShowMode(g_boardApplied.Mode, &g_boardApplied);
    UpdateApplyButton();
}

static INT_PTR CALLBACK DlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        InitControls(dlg);
        return TRUE;

    case WM_HSCROLL:
        UpdateLabels();
        if (!g_loading) UpdateApplyButton();
        return TRUE;

    case WM_CTLCOLORSTATIC:
        if ((HWND)lp == GetDlgItem(dlg, IDC_TXT_WARN) ||
            ((HWND)lp == GetDlgItem(dlg, IDC_TXT_TOTAL) && !g_ampMod)) {
            HDC dc = (HDC)wp;
            BOOL warn = (HWND)lp == GetDlgItem(dlg, IDC_TXT_WARN) && !g_warnIsNote;
            SetTextColor(dc, warn ? RGB(196, 32, 32) : GetSysColor(COLOR_GRAYTEXT));
            SetBkMode(dc, TRANSPARENT);
            return (INT_PTR)GetSysColorBrush(COLOR_BTNFACE);
        }
        break;

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_BTN_SPK:
            if (HIWORD(wp) == BN_CLICKED) SetExpanded(!g_expanded);
            return TRUE;
        case IDC_CMB_LANG:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                LRESULT l = SendDlgItemMessageW(dlg, IDC_CMB_LANG, CB_GETCURSEL, 0, 0);
                if (l >= 0 && (int)l != g_lang) {
                    g_lang = (int)l;
                    ApplyLanguage();
                    SaveLanguage();
                }
            }
            return TRUE;
        case IDC_CMB_DETECT:
            if (HIWORD(wp) == CBN_SELCHANGE && !g_loading) {
                int m = CurMode();
                if (m == MODE_CUSTOM) BoardStartEdit(FALSE);
                else BoardShowMode(m, NULL);
                UpdateApplyButton();
            }
            return TRUE;
        case IDC_BTN_EDITPARAMS:
            if (HIWORD(wp) == BN_CLICKED) {
                BoardStartEdit(TRUE);
                UpdateApplyButton();
                SetFocus(GetDlgItem(dlg, IDC_EDT_SPKCODEC));
            }
            return TRUE;
        case IDC_EDT_SPKCODEC: case IDC_EDT_SPKSSP: case IDC_EDT_SPKTPLG:
        case IDC_EDT_HSCODEC: case IDC_EDT_HSSSP: case IDC_EDT_HSTPLG:
            if (HIWORD(wp) == EN_CHANGE && !g_loading) UpdateApplyButton();
            return TRUE;
        case IDC_CMB_DMICBITS:            // channel choices depend on the bit depth
            if (HIWORD(wp) == CBN_SELCHANGE && !g_loading) {
                FMTLIST f;
                ParseFormats(g_det.DmicFormats, &f);
                int ch = ComboGet(IDC_CMB_DMICCH);
                g_loading = TRUE;
                FillDmicCh(&f, ComboGet(IDC_CMB_DMICBITS), ch);
                g_loading = FALSE;
                Enable(IDC_CMB_DMICCH, ComboCount(IDC_CMB_DMICCH) > 1);
                UpdateApplyButton();
            }
            return TRUE;
        case IDC_CMB_SPKBITS: case IDC_CMB_HSBITS: case IDC_CMB_DMICCH:
            if (HIWORD(wp) == CBN_SELCHANGE && !g_loading) UpdateApplyButton();
            return TRUE;
        case IDC_CMB_AMPGAIN:
        case IDC_CMB_BOOST:
            if (HIWORD(wp) == CBN_SELCHANGE) { UpdateLabels(); UpdateApplyButton(); }
            return TRUE;
        case IDC_CHK_JACK:
        case IDC_CHK_DMIC:
        case IDC_CHK_DBGSTREAM:
        case IDC_CHK_IPCDUMP:
            if (HIWORD(wp) == BN_CLICKED) UpdateApplyButton();
            return TRUE;
        case IDC_BTN_DEFAULTS:
            LoadDefaults();
            ControlsSet(g_defaults);
            BoardShowMode(MODE_TABLE, NULL);
            UpdateApplyButton();
            ShowDeviceStatus(S_ST_DEFAULTS);
            return TRUE;
        case IDC_BTN_APPLY:
            Apply();
            return TRUE;
        case IDC_BTN_EDITFILE:
            // Notepad inherits our elevation, so it can save the file.
            ShellExecuteW(dlg, L"open", L"notepad.exe", g_cfgPath, NULL, SW_SHOWNORMAL);
            return TRUE;
        case IDC_BTN_CLOSE:
        case IDCANCEL:
            EndDialog(dlg, 0);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static void InitPaths(void)
{
    WCHAR win[MAX_PATH];
    BOOL wow = FALSE;
    if (!GetWindowsDirectoryW(win, MAX_PATH)) StringCchCopyW(win, MAX_PATH, L"C:\\Windows");
    IsWow64Process(GetCurrentProcess(), &wow);       // a 32-bit build would see SysWOW64
    StringCchPrintfW(g_dataDir, MAX_PATH, L"%s\\%s\\drivers\\avs\\", win, wow ? L"Sysnative" : L"System32");
    StringCchPrintfW(g_cfgPath, MAX_PATH, L"%savswin.cfg", g_dataDir);
    StringCchPrintfW(g_defPath, MAX_PATH, L"%savswin.cfg.default", g_dataDir);
}

int WINAPI wWinMain(_In_ HINSTANCE inst, _In_opt_ HINSTANCE prev, _In_ PWSTR cmd, _In_ int show)
{
    (void)prev; (void)cmd; (void)show;
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    LANGID ui = GetUserDefaultUILanguage();
    WORD pl = PRIMARYLANGID(ui);
    g_autoLang = (pl == LANG_RUSSIAN || pl == LANG_UKRAINIAN || pl == LANG_BELARUSIAN) ? 1 : 0;
    g_lang = g_autoLang;

    InitPaths();
    TEXT t;
    if (TextLoad(g_cfgPath, &t)) {      // remembered choice ("Lang=EN|ENG|RU")
        char l[8];
        if (TextGetString(&t, "Lang", l, sizeof(l))) {
            if (_stricmp(l, "RU") == 0) g_lang = 1;
            else if (_stricmp(l, "EN") == 0 || _stricmp(l, "ENG") == 0) g_lang = 0;
        }
        free(t.Data);
    }
    DialogBoxParamW(inst, MAKEINTRESOURCEW(IDD_MAIN), NULL, DlgProc, 0);
    return 0;
}
