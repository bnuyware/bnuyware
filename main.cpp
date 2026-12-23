#define NOMINMAX
#define IMGUI_DEFINE_MATH_OPERATORS
#include <d3d11.h>
#include <commdlg.h>
#include <compressapi.h>
#include <mmsystem.h>
#include <wincrypt.h>
#include <wincodec.h>
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "cabinet.lib")

struct SkinCfg { bool on = false; int paintKit = 0; float wear = 0.01f, seed = 0.f; bool stattrak = false; float kills = 0.f; char tag[32] = ""; };
struct Bind { int key = 0, mode = 1; bool toggled = false; };
struct AimCfg {
    bool  on = false, drawFov = false, usePriority = false;
    Bind  bind;
    int   priority = 0;
    bool  hitbox[6] = { true, true, false, false, false, false };
    bool  checks[5] = { true, true, false, false, false };
    float fov = 5.f, smooth = 4.f, hitchance = 70.f;
};
struct TrigCfg {
    bool  on = false;
    Bind  bind;
    bool  hitbox[6] = { true, true, true, true, false, false };
    bool  checks[4] = { true, true, true, false };
    float delay = 30.f, burst = 0.f, hitchance = 60.f, minDamage = 1.f;
};
enum { SIDE_L, SIDE_R, SIDE_T, SIDE_B };
enum { ESP_NAME, ESP_HEALTH, ESP_ARMOR, ESP_WEAPON, ESP_DIST, ESP_FLAGS, ESP_N };

enum { BOX_AIMBOT, BOX_ACCURACY, BOX_SILENT, BOX_TRIGGER, BOX_ESP, BOX_WORLD, BOX_PREVIEW, BOX_CHAMS, BOX_SKINS, BOX_PAINT,
       BOX_THIRDPERSON, BOX_HITS, BOX_VIEWMODEL, BOX_MOVEMENT, BOX_MENU, BOX_CONFIG,
       BOX_ANTIAIM, BOX_AAPREVIEW, BOX_ARROWS, BOX_REMOVALS, BOX_GRENADE, BOX_SHOTS, BOX_CROSSHAIR, BOX_WIDGETS, BOX_CHAT, BOX_SPEED, BOX_N };

enum { FLAT = -1, FOLD_AIM, FOLD_SILENT, FOLD_TRIGGER, FOLD_ESP, FOLD_WORLD, FOLD_CHAMS, FOLD_SKIN, FOLD_STATTRAK, FOLD_TP,
       FOLD_HITSOUND, FOLD_NOTES, FOLD_VIEWMODEL, FOLD_EDGEBUG, FOLD_WAVE,
       FOLD_RECOIL, FOLD_BACKTRACK, FOLD_ANTIAIM, FOLD_SPIN, FOLD_JITTER, FOLD_ARROWS, FOLD_GRENADE, FOLD_TRACERS, FOLD_MARKER, FOLD_CROSSHAIR,
       FOLD_RADAR, FOLD_CLAN, FOLD_KILLMSG, FOLD_STRAFE, FOLD_SPEED, FOLD_N };
static_assert(FOLD_N <= 32 && BOX_N < 32, "one bit each");

enum { HUD_BOMB, HUD_SPECTATORS, HUD_RADAR, HUD_SPEED, HUD_WATERMARK, HUD_KEYS, HUD_NOTES, HUD_EB, HUD_N };
static bool Fits(int box);
static bool HudFits(int hud);
static bool IsRoblox();
static const float HUD_MID = 20000.f;

static struct {
    bool  menuOpen = true;
    bool  unusedTabOn[5] = {};
    AimCfg aim, silentAim;
    TrigCfg trigger;
    bool  nospread = false;
    bool  esp = false, espTeam = false;
    bool  espBox = true, espSkeleton = false, espHeadDot = false, espSnap = false;
    float boxCol[4] = { 1, 1, 1, 1 }, skelCol[4] = { 1, 1, 1, 1 }, headCol[4] = { 1, .4f, .4f, 1 }, snapCol[4] = { 1, 1, 1, .6f };
    bool  espOn[ESP_N] = { true, true, false, true, false, false };
    int   espSide[ESP_N] = { SIDE_T, SIDE_L, SIDE_B, SIDE_B, SIDE_B, SIDE_R };
    float espCol[ESP_N][4] = { {1,1,1,1}, {.3f,.9f,.4f,1}, {.35f,.6f,1,1}, {1,1,1,1}, {.8f,.8f,.8f,1}, {1,.85f,.3f,1} };
    bool  espFree[ESP_N] = {};
    float espOff[ESP_N][2] = {};
    bool  chams = false; int chamsMat = 0; float chamsCol[4] = { 0.8f, 0.4f, 1.f, 1.f };
    bool  worldMod = false; float worldCol[4] = { 0.5f, 0.5f, 0.65f, 1.f };
    int   skinWeapon = 0, knifeModel = 0;
    SkinCfg skins[8];
    bool  thirdperson = false; Bind tpBind; float tpDist = 120.f;
    bool  vmOverride = false, vmStatic = false; float vmFov = 68.f, vmX = 0.f, vmY = 0.f, vmZ = 0.f;
    bool  hitsound = false; int hitsoundType = 0; float hitVolume = 60.f;
    bool  hitNotes = false; float noteDuration = 4.f;
    bool  bhop = false, edgebug = false, ebIndicator = true;
    Bind  ebBind;
    float ebCol[4] = { 0.796f, 0.651f, 0.969f, 1.f };
    float ebTimer = 0.f;
    char  title[64] = "bnuyware >.<";
    bool  titleWave = true, watermark = true, keybindList = true;
    float waveSpeed = 4.f, waveHeight = 2.f, waveCol[3] = { 0.796f, 0.651f, 0.969f };
    bool  waveCustom = false;
    int   theme = 1;
    float accent[3] = { 0.796f, 0.651f, 0.969f };
    int   oldOrder[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    int   oldSide[16] = { 0, 0, 1, 0, 0, 0, 1, 1, 0, 1, 0, 0, 1, 0, 0, 1 };
    unsigned folded = 0;
    int   boxStyle = 0, snapFrom = 0;
    float boxThick = 1.f, skelThick = 1.5f, headSize = 18.f;
    bool  headFill = false;
    float barWidth[ESP_N] = { 4, 4, 4, 4, 4, 4 };
    bool  barNumber[ESP_N] = {}, textShadow[ESP_N] = { true, true, true, true, true, true }, textBack[ESP_N] = {};
    float custom[7][3] = { {.075f,.075f,.075f}, {.094f,.094f,.094f}, {.145f,.145f,.145f}, {.196f,.196f,.196f}, {.859f,.859f,.859f}, {.502f,.502f,.502f}, {.969f,.714f,.824f} };
    bool  companion = true;
    int   aimGroup = 0;
    bool  aimOwn[3] = {};
    AimCfg aimWeapon[3];
    bool  recoil = false; float recoilY = 100.f, recoilX = 100.f;
    bool  autoStop = false, autoScope = false, autoFire = false;
    bool  backtrack = false; float backtrackMs = 200.f;
    bool  antiAim = false; Bind aaBind; int aaPitch = 1, aaYaw = 1; float aaOffset = 0.f;
    bool  aaSpin = false, aaJitter = false; float aaSpinSpeed = 360.f, aaJitterRange = 60.f;
    bool  arrows = false; float arrowCol[4] = { 1, .35f, .4f, 1 }, arrowSize = 14.f, arrowDist = 180.f;
    bool  noFlash = false, noSmoke = false, noScope = false;
    bool  grenade = false, grenadeLand = true; float grenadeCol[4] = { 1, 1, 1, 1 }, grenadeBounces = 2.f;
    bool  tracers = false, hitMarker = false; float tracerCol[4] = { .5f, .8f, 1, 1 }, tracerTime = 1.5f, markerCol[4] = { 1, 1, 1, 1 }, markerSize = 8.f;
    bool  crosshair = false, crossDot = false, crossOutline = true; float crossCol[4] = { .3f, 1, .4f, 1 }, crossSize = 6.f, crossGap = 4.f, crossThick = 2.f;
    bool  bombTimer = false, specList = false, radar = false; float radarSize = 140.f;
    bool  clanTag = false, killMsg = false; int clanStyle = 1; char clanText[16] = "bnuy", killText[48] = "sit down >.<";
    bool  jumpbug = false, longjump = false, edgejump = false; Bind jbBind, ljBind, ejBind;
    bool  strafe = false; float strafeSmooth = 50.f;
    bool  speed = false, speedGraph = true; float speedCol[4] = { 1, 1, 1, 1 };
    float hudPos[HUD_WATERMARK][2] = { { 715, 90 }, { 1080, 330 }, { 715, 160 }, { 715, 600 } };
    int   boxOrder[BOX_N] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25 };
    int   boxSide[BOX_N] = { 0, 0, 1, 0, 0, 0, 1, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 1, 0, 1, 1, 1 };
    bool  aaMouse = false; Bind aaMouseBind;
    float hudTop[HUD_NOTES - HUD_WATERMARK][2] = { { -12, 12 }, { -12, 56 } };
    bool  wmPic = true, wmUser = true, wmFps = true, wmTime = true;
    bool  keysHide = false;
    float hudAlpha = 100.f;
    float hudMore[HUD_N - HUD_NOTES][2] = { { 16, -16 }, { HUD_MID, -160 } };
    float hitPitch = 100.f;
    int   unused = 0;
    bool  jelly = true;
    float jellyStrength = 100.f, jellyWobble = 70.f, jellySpeed = 100.f;
    bool  rbSpeed = false, rbJump = false, rbFly = false, rbNoclip = false;
    float rbWalk = 32.f, rbJumpPower = 100.f, rbFlySpeed = 50.f;
    Bind  rbFlyBind, rbNoclipBind;
    bool  motionBlur = false;
    float blurStrength = 100.f, blurSamples = 6.f, blurOpacity = 50.f;
    bool  shadow = true;
    float shadowSize = 24.f, shadowOpacity = 50.f, shadowX = 0.f, shadowY = 0.f, shadowCol[3] = { 0, 0, 0 };
} c;
static float* HudPos(int id, decltype(c)& t = c) { return id < HUD_WATERMARK ? t.hudPos[id] : id < HUD_NOTES ? t.hudTop[id - HUD_WATERMARK] : t.hudMore[id - HUD_NOTES]; }
static decltype(c) DEF;

static ID3D11ShaderResourceView* g_bg = nullptr;
static int g_bgW = 0, g_bgH = 0;
static ID3D11ShaderResourceView* g_bnuy = nullptr;
static int g_bnuyW = 0, g_bnuyH = 0;
static ImVec4 g_bnuyUV = { 0, 0, 1, 1 };
static ID3D11ShaderResourceView* g_pet = nullptr;
static ImVec4 g_petUV = { 0, 0, 1, 1 };
static int g_petW = 0, g_petH = 0;
struct Ledge { ImGuiID id; float x0, x1, y; };
static std::vector<Ledge> g_ledges;
static ImVec2 g_espSlotA, g_espSlotB;
static int g_espSlotFrame = -1;
static int g_petSlot = 0;
static bool g_petHot = false;
static bool g_overResults = false;
static ID3D11ShaderResourceView* g_pfp[2] = {};
static int g_pfpJob = 0;
static char g_user[24] = "";
static ImFont* g_bold = nullptr;
static ImFont* g_small = nullptr;
static ImFont* g_icons = nullptr;
static ImFont* g_ebFont = nullptr;

enum { BG, PANEL, FRAME, BORDER, TEXT, DIM, ACCENT, PAL_N };
static const char* THEME_NAMES[] = { "dark", "catppuccin", "nord", "gruvbox", "dracula", "tokyo night", "rose pine", "one dark", "monokai", "everforest", "solarized", "kanagawa", "ayu", "synthwave", "crimson", "mint", "custom", "claude", "codex", "gemini", "chatgpt", "opencode", "antigravity", "freebuff" };
static const int THEME_N = IM_ARRAYSIZE(THEME_NAMES), CUSTOM = 16;
static const int THEME_ORDER[THEME_N] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18, 19, 20, 21, 22, 23, 16 };
static ImVec4 Hex(unsigned v) { return { (v >> 16 & 255) / 255.f, (v >> 8 & 255) / 255.f, (v & 255) / 255.f, 1.f }; }
static const ImVec4 THEMES[][PAL_N] = {
    { Hex(0x131313), Hex(0x181818), Hex(0x252525), Hex(0x323232), Hex(0xdbdbdb), Hex(0x808080), Hex(0xf7b6d2) },
    { Hex(0x181825), Hex(0x1e1e2e), Hex(0x313244), Hex(0x45475a), Hex(0xcdd6f4), Hex(0xa6adc8), Hex(0xcba6f7) },
    { Hex(0x242933), Hex(0x2e3440), Hex(0x3b4252), Hex(0x4c566a), Hex(0xeceff4), Hex(0x9eabbf), Hex(0x88c0d0) },
    { Hex(0x1d2021), Hex(0x282828), Hex(0x3c3836), Hex(0x504945), Hex(0xebdbb2), Hex(0xa89984), Hex(0xfe8019) },
    { Hex(0x1e1f29), Hex(0x282a36), Hex(0x343746), Hex(0x44475a), Hex(0xf8f8f2), Hex(0x9ea6c7), Hex(0xbd93f9) },
    { Hex(0x16161e), Hex(0x1a1b26), Hex(0x24283b), Hex(0x414868), Hex(0xc0caf5), Hex(0xa9b1d6), Hex(0x7aa2f7) },
    { Hex(0x191724), Hex(0x1f1d2e), Hex(0x26233a), Hex(0x403d52), Hex(0xe0def4), Hex(0x908caa), Hex(0xebbcba) },
    { Hex(0x21252b), Hex(0x282c34), Hex(0x323842), Hex(0x3e4451), Hex(0xd7dae0), Hex(0x9098a6), Hex(0x61afef) },
    { Hex(0x1e1f1c), Hex(0x272822), Hex(0x34352d), Hex(0x49483e), Hex(0xf8f8f2), Hex(0xa6a28c), Hex(0xa6e22e) },
    { Hex(0x232a2e), Hex(0x2d353b), Hex(0x3a454a), Hex(0x475258), Hex(0xd3c6aa), Hex(0x9da9a0), Hex(0xa7c080) },
    { Hex(0x00212b), Hex(0x002b36), Hex(0x073642), Hex(0x1f4b57), Hex(0xeee8d5), Hex(0x93a1a1), Hex(0x2aa198) },
    { Hex(0x16161d), Hex(0x1f1f28), Hex(0x2a2a37), Hex(0x3b3b4d), Hex(0xdcd7ba), Hex(0xa09f95), Hex(0xe6c384) },
    { Hex(0x0b0e14), Hex(0x10141c), Hex(0x1a1f29), Hex(0x2a313d), Hex(0xd1cec2), Hex(0x8a919c), Hex(0xffb454) },
    { Hex(0x1b1429), Hex(0x241b2f), Hex(0x322544), Hex(0x4a3865), Hex(0xf4eeff), Hex(0xa99bc4), Hex(0xff7edb) },
    { Hex(0x0d0a0b), Hex(0x151011), Hex(0x211819), Hex(0x35272a), Hex(0xf0e4e5), Hex(0x9e8a8d), Hex(0xe5484d) },
    { Hex(0x0c1110), Hex(0x121918), Hex(0x1b2523), Hex(0x2b3a37), Hex(0xe1efeb), Hex(0x8aa39c), Hex(0x7ee0c0) },
    {},
    { Hex(0x1f1e1d), Hex(0x262624), Hex(0x30302e), Hex(0x45443f), Hex(0xfaf9f5), Hex(0xa6a39b), Hex(0xd97757) },
    { Hex(0x0d0d0d), Hex(0x141414), Hex(0x1f1f1f), Hex(0x2e2e2e), Hex(0xf2f2f2), Hex(0x8f8f8f), Hex(0xffffff) },
    { Hex(0x131314), Hex(0x1e1f20), Hex(0x282a2c), Hex(0x3c4043), Hex(0xe3e3e3), Hex(0x9aa0a6), Hex(0x4c8df6) },
    { Hex(0x171717), Hex(0x212121), Hex(0x2f2f2f), Hex(0x424242), Hex(0xececec), Hex(0xb4b4b4), Hex(0x10a37f) },
    { Hex(0x0a0a0a), Hex(0x141414), Hex(0x1e1e1e), Hex(0x303030), Hex(0xeeeeee), Hex(0x808080), Hex(0xfab283) },
    { Hex(0x0e1116), Hex(0x151a21), Hex(0x1f2630), Hex(0x2f3a48), Hex(0xe8eaed), Hex(0x9aa4b1), Hex(0x8ab4f8) },
    { Hex(0x0b100d), Hex(0x111a14), Hex(0x1a261e), Hex(0x2a3b2f), Hex(0xe6f2ea), Hex(0x8ca595), Hex(0x4ade80) },
};
static_assert(IM_ARRAYSIZE(THEMES) == THEME_N && THEME_N > CUSTOM, "one palette per theme name");
static ImVec4 ThemeCol(int i) { return c.theme == CUSTOM ? ImVec4(c.custom[i][0], c.custom[i][1], c.custom[i][2], 1.f) : THEMES[c.theme][i]; }
static ImVec4 P[PAL_N];

static ImVec4 Mix(ImVec4 a, ImVec4 b, float t) { return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t }; }
static ImVec4 Alpha(ImVec4 v, float a) { v.w *= a; return v; }
static ImU32  Col(ImVec4 v) { return ImGui::GetColorU32(v); }
static ImVec4 Dark(ImVec4 v) { return Mix(v, { 0, 0, 0, v.w }, 0.4f); }
static float  EaseOut(float t) { t = std::clamp(t, 0.f, 1.f); return 1.f - (1.f - t) * (1.f - t) * (1.f - t); }

static float g_type = 0.f;
static const ImGuiID GENIE_X = 1, GENIE_Y = 2;
static const float TYPE_TIME = 0.35f, UNTYPE_TIME = 0.18f;
static const char* Typed(const char* s) {
    size_t len = strlen(s), n = std::min(len, (size_t)(len * g_type + 0.5f));
    while (n < len && (s[n] & 0xC0) == 0x80) n++;
    return s + n;
}

static void Gradient(ImDrawList* dl, ImVec2 a, ImVec2 b, ImVec4 top) {
    ImU32 t = Col(top), d = Col(Dark(top));
    dl->AddRectFilledMultiColor(a, b, t, t, d, d);
}

static void Panel(ImDrawList* dl, ImVec2 a, ImVec2 b, float alpha = 1.f) {
    dl->AddRectFilled(a - ImVec2(1, 1), b + ImVec2(1, 1), Col(Alpha({ 0, 0, 0, 1 }, alpha)));
    dl->AddRectFilled(a, b, Col(Alpha(P[PANEL], alpha)));
    ImU32 l = Col(Alpha(P[ACCENT], alpha)), d = Col(Alpha(Dark(P[ACCENT]), alpha));
    dl->AddRectFilledMultiColor(a, { b.x, a.y + 2.f }, l, d, d, l);
}

static float Anim(ImGuiID id, float target, float speed = 12.f) {
    static std::unordered_map<ImGuiID, float> m;
    auto it = m.find(id);
    if (it == m.end()) it = m.emplace(id, target).first;
    it->second += (target - it->second) * (1.f - std::exp(-speed * ImGui::GetIO().DeltaTime));
    return it->second;
}
static float Anim(const char* key, float target, float speed = 12.f) { return Anim(ImGui::GetID(key), target, speed); }

static void UpdateTheme() {
    float k = 1.f - std::exp(-8.f * ImGui::GetIO().DeltaTime);
    for (int i = 0; i < 6; i++) P[i] = Mix(P[i], ThemeCol(i), k);
    P[ACCENT] = Mix(P[ACCENT], { c.accent[0], c.accent[1], c.accent[2], 1 }, k);

    ImVec4* s = ImGui::GetStyle().Colors;
    s[ImGuiCol_WindowBg] = P[BG];      s[ImGuiCol_ChildBg] = P[PANEL];   s[ImGuiCol_PopupBg] = P[PANEL];
    s[ImGuiCol_Border] = P[BORDER];    s[ImGuiCol_Text] = P[TEXT];       s[ImGuiCol_TextDisabled] = P[DIM];
    s[ImGuiCol_FrameBg] = P[FRAME];
    s[ImGuiCol_FrameBgHovered] = Mix(P[FRAME], P[BORDER], .6f);
    s[ImGuiCol_FrameBgActive] = Mix(P[FRAME], P[ACCENT], .25f);
    s[ImGuiCol_Button] = P[FRAME];
    s[ImGuiCol_ButtonHovered] = Mix(P[FRAME], P[BORDER], .8f);
    s[ImGuiCol_ButtonActive] = Mix(P[FRAME], P[ACCENT], .4f);
    s[ImGuiCol_Header] = Mix(P[FRAME], P[ACCENT], .35f);
    s[ImGuiCol_HeaderHovered] = Mix(P[FRAME], P[BORDER], .8f);
    s[ImGuiCol_HeaderActive] = Mix(P[FRAME], P[ACCENT], .5f);
    s[ImGuiCol_CheckMark] = s[ImGuiCol_SliderGrab] = s[ImGuiCol_SliderGrabActive] = P[ACCENT];
    s[ImGuiCol_TextSelectedBg] = Alpha(P[ACCENT], .35f);
    s[ImGuiCol_ScrollbarBg] = { 0, 0, 0, 0 };
    s[ImGuiCol_ScrollbarGrab] = s[ImGuiCol_ScrollbarGrabHovered] = s[ImGuiCol_ScrollbarGrabActive] = { 0, 0, 0, 0 };
    s[ImGuiCol_ResizeGrip] = s[ImGuiCol_ResizeGripHovered] = s[ImGuiCol_ResizeGripActive] = { 0, 0, 0, 0 };
}

struct SearchHit { std::string label, box; int tab, sub; unsigned folds; std::string gear; };
static char g_search[64] = "";
static bool g_collect = false;
static int  g_curTab = 0;
static int  g_curSub = 0;
static unsigned g_curFolds = 0;
static const char* g_curGear = "";
static std::string g_openGear;
static const char* g_boxName = "";
static std::vector<SearchHit> g_hits;
static std::string g_flashBox;
static const float FLASH_TIME = 1.6f;
static float g_flashT = 0.f;
static bool  g_scrollToFlash = false;
static bool  g_relayout = false;
static ImVec2 g_menuMin, g_menuMax;
static ImVec2 g_contentMin, g_contentMax;

static bool Match(const char* label) {
    if (!g_search[0]) return false;
    std::string a = label, b = g_search;
    for (auto& ch : a) ch = (char)std::tolower((unsigned char)ch);
    for (auto& ch : b) ch = (char)std::tolower((unsigned char)ch);
    return a.find(b) != std::string::npos;
}
static bool Item(const char* label) {
    if (!g_collect) return true;
    if (Match(label)) g_hits.push_back({ label, g_boxName, g_curTab, g_curSub, g_curFolds, g_curGear });
    return false;
}

static void DrawPfp(ImDrawList* dl, ImVec2 center, float rad, ID3D11ShaderResourceView* tex, float alpha) {
    ImVec2 d = { rad, rad };
    dl->AddCircleFilled(center, rad, Col(Alpha(P[FRAME], alpha)), 48);
    if (tex) dl->AddImageRounded((ImTextureID)(intptr_t)tex, center - d, center + d, { 0, 0 }, { 1, 1 }, Col({ 1, 1, 1, alpha }), rad);
    dl->AddCircle(center, rad, Col(Alpha(P[ACCENT], alpha)), 48, rad > 20.f ? 2.f : 1.f);
}

static void PfpButton(ImVec2 center) {
    if (!Item("profile picture")) return;
    const float rad = 32.f;
    ImGui::SetCursorScreenPos(center - ImVec2(rad, rad));
    if (ImGui::InvisibleButton("##pfp", { rad * 2.f, rad * 2.f })) g_pfpJob = 1;
    const bool hov = ImGui::IsItemHovered();
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    const float h = Anim(ImGui::GetItemID(), hov ? 1.f : 0.f, 14.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    DrawPfp(dl, center, rad, g_pfp[0], 1.f);
    if (h < 0.01f) return;
    dl->AddCircleFilled(center, rad - 1.f, Col({ 0, 0, 0, 0.7f * h }), 48);
    static const char* LINES[] = { "choose", "profile", "picture" };
    const float lh = ImGui::GetTextLineHeight() - 1.f;
    for (int i = 0; i < 3; i++)
        dl->AddText({ std::floor(center.x - ImGui::CalcTextSize(LINES[i]).x * 0.5f), std::floor(center.y + (i - 1.5f) * lh) }, Col({ 1, 1, 1, h }), LINES[i]);
}

static const char* HITSOUNDS[] = { "ding", "click", "pop", "hitsound", "hitsound 2", "xp gain", "skeet", "half-life button" };
static const wchar_t* SOUND_FILES[] = { L"hitsound.wav", L"hitsound2.wav", L"xp.wav", L"skeet.wav", L"halflife.wav" };
static const int SYNTH_N = 3, HITSOUND_N = IM_ARRAYSIZE(HITSOUNDS);
static std::vector<int16_t> g_soundPcm[IM_ARRAYSIZE(SOUND_FILES)];

static std::vector<int16_t> LoadWav(const wchar_t* path) {
    std::vector<int16_t> out;
    FILE* f = _wfopen(path, L"rb");
    if (!f) return out;
    std::vector<char> d;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) d.insert(d.end(), buf, buf + n);
    fclose(f);
    if (d.size() < 12 || memcmp(d.data(), "RIFF", 4) || memcmp(d.data() + 8, "WAVE", 4)) return out;
    for (size_t p = 12; p + 8 <= d.size();) {
        uint32_t sz; memcpy(&sz, &d[p + 4], 4);
        if (!memcmp(&d[p], "data", 4)) {
            size_t n = std::min<size_t>(sz, d.size() - p - 8) / 2;
            out.resize(n);
            memcpy(out.data(), &d[p + 8], n * 2);
            break;
        }
        p += 8 + sz + (sz & 1);
    }
    return out;
}

static void PlayHitsound() {
    static std::vector<char> wav;
    PlaySoundA(nullptr, nullptr, 0);
    const int sr = 44100;
    const int type = c.hitsoundType;
    const float vol = c.hitVolume / 100.f;
    std::vector<int16_t> pcm;
    if (type >= SYNTH_N) {
        pcm = g_soundPcm[type - SYNTH_N];
        for (auto& v : pcm) v = (int16_t)(v * vol);
    } else {
        int n = (int)(sr * (type == 1 ? 0.04f : 0.2f));
        float phase = 0.f;
        for (int i = 0; i < n; i++) {
            float t = (float)i / sr, s = 0.f;
            switch (type) {
            case 0: s = (std::sin(6.2832f * 1320.f * t) + 0.4f * std::sin(6.2832f * 2640.f * t)) * std::exp(-t * 16.f) * 0.7f; break;
            case 1: s = ((rand() / (float)RAND_MAX) * 2.f - 1.f) * std::exp(-t * 150.f); break;
            case 2: phase += 6.2832f * (900.f - 3500.f * t) / sr; s = std::sin(phase) * std::exp(-t * 25.f); break;
            }
            pcm.push_back((int16_t)(std::clamp(s * vol, -1.f, 1.f) * 32767.f));
        }
    }
    if (pcm.empty()) return;
    const uint32_t bytes = (uint32_t)pcm.size() * 2, rate = (uint32_t)(sr * c.hitPitch / 100.f);
    wav.assign(44 + bytes, 0);
    auto put = [&](size_t off, uint32_t v, int b) { memcpy(&wav[off], &v, b); };
    memcpy(&wav[0], "RIFF", 4); put(4, 36 + bytes, 4); memcpy(&wav[8], "WAVEfmt ", 8);
    put(16, 16, 4); put(20, 1, 2); put(22, 1, 2); put(24, rate, 4); put(28, rate * 2, 4); put(32, 2, 2); put(34, 16, 2);
    memcpy(&wav[36], "data", 4); put(40, bytes, 4);
    memcpy(&wav[44], pcm.data(), bytes);
    PlaySoundA(wav.data(), nullptr, SND_MEMORY | SND_ASYNC);
}

struct HitNote { std::string text; float age = 0.f, y = -1.f, dur = 0.f; };
static std::vector<HitNote> g_notes;

static void AddNote(const std::string& text, float dur = 0.f) {
    g_notes.push_back({ text, 0.f, -1.f, dur });
    if (g_notes.size() > 3) g_notes.erase(g_notes.begin());
}

static void AddDummyHit() {
    static const char* NAMES[] = { "bot Bob", "bot Crusher", "bot Dennis", "bot Moe", "bot Wolf" };
    static const char* PARTS[] = { "head", "neck", "chest", "stomach", "arm", "leg" };
    int dmg = 10 + rand() % 90, left = std::max(0, 100 - dmg - rand() % 20);
    char buf[128];
    snprintf(buf, sizeof buf, "hit %s in the %s for %d (%d remaining)", NAMES[rand() % 5], PARTS[rand() % 6], dmg, left);
    AddNote(buf);
}

namespace ui {

static const float INDENT = 16.f, ROW_ICON = 16.f;

static void Icon(ImDrawList* dl, ImVec2 center, ImWchar code, ImU32 col) {
    char u[5] = { (char)(0xE0 | (code >> 12)), (char)(0x80 | ((code >> 6) & 63)), (char)(0x80 | (code & 63)), 0 };
    ImFont* f = g_icons ? g_icons : ImGui::GetFont();
    const char* txt = g_icons ? u : "*";
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, txt);
    dl->AddText(f, f->FontSize, { std::floor(center.x - ts.x * 0.5f), std::floor(center.y - ts.y * 0.5f) }, col, txt);
}

static bool RowIcon(const char* id, ImVec2* center, float* hover) {
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    ImVec2 pos = win->DC.CursorPos, maxPos = win->DC.CursorMaxPos;
    *center = { pos.x + ImGui::GetContentRegionAvail().x - 6.f, std::floor((ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f) };
    ImGui::SetCursorScreenPos(*center - ImVec2(8, 8));
    bool pressed = ImGui::InvisibleButton(id, { 15, 16 });
    *hover = Anim(ImGui::GetItemID(), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
    win->DC.CursorPos = pos; win->DC.CursorMaxPos = maxPos;
    return pressed;
}

struct Dim {
    bool live;
    int  fold;
    unsigned outer = 0;
    float open = 1.f;
    ImVec2 top, maxPos;
    Dim(const void* key, bool on, int foldId) : live(!g_collect), fold(foldId) {
        if (!live) { outer = g_curFolds; if (fold != FLAT) g_curFolds |= 1u << fold; return; }
        if (fold != FLAT) {
            ImGui::PushID(fold);
            ImVec2 cc; float hov;
            if (RowIcon("##fold", &cc, &hov)) c.folded ^= 1u << fold;
            open = Anim("##open", c.folded >> fold & 1 ? 0.f : 1.f, 14.f);
            ImGui::PopID();
            if (open < 0.005f) open = 0.f;
            if (open > 0.995f) open = 1.f;
            float an = (1.f - open) * 1.5708f, cs = std::cos(an), sn = std::sin(an);
            auto rot = [&](float x, float y) { return cc + ImVec2(x * cs - y * sn + 0.5f, x * sn + y * cs + 0.5f); };
            ImVec2 pts[] = { rot(-3.5f, -2.f), rot(0, 2.f), rot(3.5f, -2.f) };
            ImGui::GetWindowDrawList()->AddPolyline(pts, 3, Col(Mix(P[DIM], P[ACCENT], hov)), 0, 1.5f);
            top = ImGui::GetCursorScreenPos();
            maxPos = ImGui::GetCurrentWindow()->DC.CursorMaxPos;
            if (open < 1.f) {
                ImVec2 wp = ImGui::GetWindowPos();
                ImGui::PushClipRect({ wp.x, top.y - 4.f }, { wp.x + ImGui::GetWindowSize().x, top.y - 4.f + Height() * open }, true);
            }
            ImGui::Indent(INDENT);
        }
        float a = Anim(ImGui::GetID(key), on ? 1.f : 0.35f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * a);
        ImGui::BeginDisabled(!on);
    }
    ~Dim() {
        if (!live) { g_curFolds = outer; return; }
        if (fold != FLAT) {
            float gap = ImGui::GetStyle().ItemSpacing.y, bottom = ImGui::GetCursorScreenPos().y - gap;
            float x = top.x + 5.f, y1 = std::floor(std::min((ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f, bottom - 4.f));
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled({ x, top.y - 3.f }, { x + 1.f, y1 }, Col(P[BORDER]));
            dl->AddRectFilled({ x - 1.f, y1 - 1.f }, { x + 2.f, y1 + 2.f }, Col(Mix(P[BORDER], P[DIM], 0.7f)));
            ImGui::Unindent(INDENT);
            Height() = bottom + gap - top.y;
            if (open < 1.f) {
                ImGui::PopClipRect();
                ImGuiWindow* win = ImGui::GetCurrentWindow();
                win->DC.CursorPos.y = std::floor(top.y + Height() * open);
                win->DC.CursorMaxPos.y = std::max(maxPos.y, win->DC.CursorPos.y - gap);
            }
        }
        ImGui::EndDisabled();
        ImGui::PopStyleVar();
    }
    float& Height() { static float h[FOLD_N]; return h[fold]; }
};

static int DropList(const char* popup, ImVec2 pos, float w, float t, const char* const* items, int n, int cur) {
    const float rh = ImGui::GetTextLineHeight() + 6.f;
    ImVec2 d = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({ std::min(pos.x, d.x - w - 4.f), std::min(pos.y, d.y - rh * n - 8.f) });
    ImGui::SetNextWindowSize({ w, 4.f + rh * n * EaseOut(t / 0.22f) });
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0, 0 });
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, { 1, 1 });
    bool open = ImGui::BeginPopup(popup, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);
    if (!open) return -1;
    int picked = -1;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    ImU32 l = Col(P[ACCENT]), dk = Col(Dark(P[ACCENT]));
    dl->AddRectFilledMultiColor(wp, { wp.x + w, wp.y + 2.f }, l, dk, dk, l);
    for (int i = 0; i < n; i++) {
        float e = EaseOut((t - i * 0.06f) / 0.16f);
        ImVec2 r0 = wp + ImVec2(0, 3.f + i * rh);
        ImGui::SetCursorScreenPos(r0);
        if (ImGui::InvisibleButton(items[i], { w, rh })) { picked = i; ImGui::CloseCurrentPopup(); }
        float rhv = Anim(ImGui::GetItemID(), ImGui::IsItemHovered() ? 1.f : 0.f, 18.f);
        ImVec2 tp = r0 + ImVec2(8.f + 3.f * rhv, 3.f - (1.f - e) * 8.f);
        dl->AddRectFilled(r0, r0 + ImVec2(w, rh), Col(Alpha(P[FRAME], rhv * e)));
        ImVec4 col = cur == i ? P[ACCENT] : Mix(P[DIM], P[TEXT], rhv);
        dl->AddText(tp, Col(Alpha(col, e)), items[i]);
    }
    ImGui::EndPopup();
    return picked;
}

static bool ParseColor(const char* s, float* col, int n) {
    if (!s) return false;
    while (*s == ' ' || *s == '#') s++;
    size_t len = strspn(s, "0123456789abcdefABCDEF");
    if ((len != 6 && len != 8) || s[len + strspn(s + len, " \r\n")]) return false;
    unsigned v[4] = { 0, 0, 0, 255 };
    sscanf(s, "%2x%2x%2x%2x", &v[0], &v[1], &v[2], &v[3]);
    for (int i = 0; i < n; i++) col[i] = v[i] / 255.f;
    return true;
}

static void RowMenu(void* v, size_t size, bool hovered, int colorN = 0) {
    static const char* ITEMS[] = { "reset", "copy color", "paste color" };
    static double openedAt = 0.0;
    static ImVec2 at;
    size_t off = (size_t)((char*)v - (char*)&c);
    if (off >= sizeof c) return;
    ImGui::PushID(v);
    if (hovered && ImGui::IsMouseClicked(1)) { ImGui::OpenPopup("##row"); openedAt = ImGui::GetTime(); at = ImGui::GetIO().MousePos; }
    int pick = DropList("##row", at, colorN ? 92.f : 60.f, (float)(ImGui::GetTime() - openedAt), ITEMS, colorN ? 3 : 1, -1);
    ImGui::PopID();
    float* col = (float*)v;
    if (pick == 0) {
        const void* def = (char*)&DEF + off;
        if (v == c.accent && c.theme != CUSTOM) def = &THEMES[c.theme][ACCENT];
        if (v == c.accent && c.theme == CUSTOM) def = DEF.custom[ACCENT];
        if (v == c.waveCol) def = c.accent;
        memcpy(v, def, size);
    } else if (pick == 1) {
        char hex[16];
        auto b = [&](int i) { return i < colorN ? (int)(std::clamp(col[i], 0.f, 1.f) * 255.f + 0.5f) : 255; };
        snprintf(hex, sizeof hex, "#%02X%02X%02X%02X", b(0), b(1), b(2), b(3));
        ImGui::SetClipboardText(hex);
    } else if (pick == 2 && !ParseColor(ImGui::GetClipboardText(), col, colorN)) AddNote("copy a color first");
}

static bool SameI(const char* a, const char* b) {
    for (; *a && *b; a++, b++) if (std::tolower((unsigned char)*a) != std::tolower((unsigned char)*b)) return false;
    return *a == *b;
}

static std::unordered_map<const bool*, std::pair<ImVec2, int>> g_boxAt;
static bool Checkbox(const char* label, bool* v) {
    if (!Item(label)) return false;
    const float box = 11.f;
    const char* shown = SameI(label, g_boxName) ? "enabled" : label;
    ImVec2 ts = ImGui::CalcTextSize(shown);
    float  rowH = std::max(box, ts.y);
    ImVec2 p = ImGui::GetCursorScreenPos();

    bool pressed = ImGui::InvisibleButton(label, { box + 8.f + ts.x, rowH });
    if (pressed) *v = !*v;
    ImGuiID id = ImGui::GetItemID();
    float on = Anim(id, *v ? 1.f : 0.f, 14.f);
    float hov = Anim(id + 1, ImGui::IsItemHovered() ? 1.f : 0.f, 14.f);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 b = p + ImVec2(0, (rowH - box) * 0.5f);
    if (ImGui::IsItemVisible()) g_boxAt[v] = { b + ImVec2(box, box) * 0.5f, ImGui::GetFrameCount() };
    dl->AddRectFilled(b, b + ImVec2(box, box), Col(Mix(P[FRAME], P[BORDER], hov)));
    if (on > 0.01f) {
        float pad = 1.f + (box * 0.5f - 1.f) * (1.f - on);
        Gradient(dl, b + ImVec2(pad, pad), b + ImVec2(box - pad, box - pad), Alpha(P[ACCENT], on));
    }
    dl->AddRect(b - ImVec2(1, 1), b + ImVec2(box + 1, box + 1), Col({ 0, 0, 0, 1 }));
    dl->AddText(p + ImVec2(box + 8.f, (rowH - ts.y) * 0.5f), Col(Mix(P[DIM], P[TEXT], std::max(on, hov * 0.7f))), shown, Typed(shown));
    RowMenu(v, sizeof *v, ImGui::IsItemHovered());
    return pressed;
}

static bool SliderNumber(ImVec2 right, float* v, float mn, float mx, const char* shown) {
    static ImGuiID editing = 0, next = 0;
    static int     opened = 0, seen = 0;
    static char    text[24], was[24];
    const ImGuiID id = ImGui::GetID("##number");
    const int     frame = ImGui::GetFrameCount();
    const float   tw = ImGui::CalcTextSize(shown).x, lh = ImGui::GetTextLineHeight(), w = 58.f;
    if (editing && frame - seen > 1) editing = 0;
    if (editing != id) {
        const bool disabled = ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled;
        const bool hov = !disabled && ImGui::IsWindowHovered() && (editing || !ImGui::IsAnyItemActive()) && ImGui::IsMouseHoveringRect(right - ImVec2(tw + 4.f, 1.f), right + ImVec2(2.f, lh - 2.f));
        const float h = Anim(id, hov ? 1.f : 0.f, 16.f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddText({ right.x - tw, right.y }, Col(Mix(P[TEXT], P[ACCENT], h)), shown, Typed(shown));
        if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
        if (ImGui::IsMouseClicked(0)) next = hov ? id : next == id ? 0 : next;
        if (next != id || editing) return false;
        next = 0;
        const size_t n = std::min(strspn(shown, "-.0123456789"), sizeof text - 1);
        memcpy(text, shown, n); text[n] = 0;
        memcpy(was, text, sizeof was);
        editing = id; opened = seen = frame;
        return false;
    }
    seen = frame;
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    const ImVec2 pos = win->DC.CursorPos, maxPos = win->DC.CursorMaxPos;
    ImGui::SetCursorScreenPos({ right.x - w, right.y - 1.f });
    ImGui::SetNextItemWidth(w);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, { 4, 0 });
    if (frame == opened + 1) ImGui::SetKeyboardFocusHere();
    ImGui::InputText("##number", text, sizeof text, ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll);
    ImGui::PopStyleVar();
    const bool done = !ImGui::IsItemActive() && frame > opened + 3;
    win->DC.CursorPos = pos; win->DC.CursorMaxPos = maxPos;
    if (!done) return false;
    editing = 0;
    char* end;
    const float to = std::strtof(text, &end);
    if (end == text || !strcmp(text, was)) return false;
    *v = std::clamp(to, mn, mx);
    return true;
}

static bool Slider(const char* label, float* v, float mn, float mx, const char* fmt = "%.0f") {
    if (!Item(label)) return false;
    ImGui::PushID(label);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x;
    char buf[32];
    snprintf(buf, sizeof buf, fmt, *v);

    ImVec2 p = ImGui::GetCursorScreenPos();
    dl->AddText(p, Col(P[DIM]), label, Typed(label));
    bool changed = SliderNumber({ p.x + w, p.y }, v, mn, mx, buf);
    ImGui::Dummy({ w, ImGui::GetTextLineHeight() - 2.f });

    ImVec2 t = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##track", { w, 9.f });
    if (ImGui::IsItemActive()) {
        float f = std::clamp((ImGui::GetIO().MousePos.x - t.x) / w, 0.f, 1.f);
        *v = mn + f * (mx - mn);
        changed = true;
    }
    ImGuiID id = ImGui::GetItemID();
    float shown = Anim(id, (*v - mn) / (mx - mn), 20.f);
    float k = Anim(id + 1, ImGui::IsItemActive() ? 1.f : ImGui::IsItemHovered() ? 0.5f : 0.f, 16.f);

    ImVec2 a = t + ImVec2(0, 2), b = t + ImVec2(w, 5);
    dl->AddRectFilled(a, b, Col(Mix(P[FRAME], P[BORDER], k * 0.5f)));
    if (shown > 0.001f) Gradient(dl, a, { a.x + (b.x - a.x) * shown, b.y }, Mix(P[ACCENT], { 1, 1, 1, 1 }, k * 0.15f));
    dl->AddRect(a - ImVec2(1, 1), b + ImVec2(1, 1), Col({ 0, 0, 0, 1 }));
    ImGui::PopID();
    bool disabled = ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled;
    RowMenu(v, sizeof *v, !disabled && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(p, t + ImVec2(w, 9.f)));
    return changed;
}

static bool Button(const char* label, float width = 0.f) {
    if (!Item(label)) return false;
    ImVec2 ts = ImGui::CalcTextSize(label);
    ImVec2 sz = { width > 0 ? width : ts.x + 24.f, ImGui::GetFrameHeight() };
    ImVec2 p = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton(label, sz);
    float h = Anim(ImGui::GetItemID(), ImGui::IsItemActive() ? 1.f : ImGui::IsItemHovered() ? 0.5f : 0.f, 16.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    Gradient(dl, p, p + sz, Mix(Mix(P[FRAME], P[BORDER], std::min(h * 2.f, 1.f)), P[ACCENT], std::max(0.f, h - 0.5f) * 0.6f));
    dl->AddRect(p - ImVec2(1, 1), p + sz + ImVec2(1, 1), Col({ 0, 0, 0, 1 }));
    dl->AddText(p + (sz - ts) * 0.5f, Col(Mix(P[DIM], P[TEXT], 0.6f + h * 0.4f)), label, Typed(label));
    return pressed;
}

static bool BeginFadeCombo(const char* label, const char* preview) {
    ImGuiID animId = ImGui::GetID(label) + 1;
    float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight();
    ImGui::SetNextItemWidth(w);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos(), fb = p + ImVec2(w, h);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, P[BORDER]);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, Mix(P[BORDER], P[ACCENT], 0.6f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, P[ACCENT]);
    bool open = ImGui::BeginCombo((std::string("##") + label).c_str(), "", ImGuiComboFlags_NoArrowButton);
    ImGui::PopStyleColor(3);
    float a = Anim(animId, open ? 1.f : 0.f, 14.f);
    float pad = ImGui::GetStyle().FramePadding.x, ty = p.y + (h - ImGui::GetTextLineHeight()) * 0.5f, left = p.x + pad;
    if (label[0] != '#') { dl->AddText({ left, ty }, Col(P[DIM]), label, Typed(label)); left += ImGui::CalcTextSize(label).x + 10.f; }
    std::string val = preview;
    float room = fb.x - h - left;
    if (ImGui::CalcTextSize(val.c_str()).x > room) {
        while (!val.empty() && ImGui::CalcTextSize((val + "..").c_str()).x > room) val.pop_back();
        val += "..";
    }
    dl->AddText({ std::floor(fb.x - h - ImGui::CalcTextSize(val.c_str()).x), ty }, Col(P[TEXT]), val.c_str(), Typed(val.c_str()));
    ImVec2 cc = { std::floor(fb.x - h * 0.5f) + 0.5f, std::floor(p.y + h * 0.5f) + 0.5f };
    float sx = 3.5f, sy = 2.f * (1.f - 2.f * a);
    ImVec2 chev[] = { { cc.x - sx, cc.y - sy }, { cc.x, cc.y + sy }, { cc.x + sx, cc.y - sy } };
    dl->AddPolyline(chev, 3, Col(Mix(P[DIM], P[ACCENT], a)), 0, 1.5f);
    if (open) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * a);
    return open;
}
static void EndFadeCombo() { ImGui::PopStyleVar(); ImGui::EndCombo(); }

static void Combo(const char* label, int* cur, const char* const* items, int n, const int* order = nullptr) {
    if (!Item(label)) return;
    if (BeginFadeCombo(label, items[*cur])) {
        for (int k = 0; k < n; k++)
            if (const int i = order ? order[k] : k; ImGui::Selectable(items[i], *cur == i)) *cur = i;
        EndFadeCombo();
    }
    RowMenu(cur, sizeof *cur, ImGui::IsItemHovered());
}

static void MultiCombo(const char* label, bool* sel, const char* const* items, int n) {
    if (!Item(label)) return;
    std::string prev;
    for (int i = 0; i < n; i++)
        if (sel[i]) { if (!prev.empty()) prev += ", "; prev += items[i]; }
    if (BeginFadeCombo(label, prev.empty() ? "none" : prev.c_str())) {
        for (int i = 0; i < n; i++)
            ImGui::Selectable(items[i], &sel[i], ImGuiSelectableFlags_NoAutoClosePopups);
        EndFadeCombo();
    }
    RowMenu(sel, n * sizeof *sel, ImGui::IsItemHovered());
}

static void Swatch(const char* label, float* col, float right, ImGuiColorEditFlags flags) {
    float y = ImGui::GetItemRectMin().y, rowH = ImGui::GetItemRectSize().y;
    ImGui::SameLine();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, { 0, 0 });
    float sw = ImGui::GetFrameHeight();
    ImGui::SetCursorScreenPos({ right - sw, y + (rowH - sw) * 0.5f });
    ImGui::PushID(label);
    ImGui::ColorEdit4("##col", col, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoOptions | flags);
    const int n = flags & ImGuiColorEditFlags_NoAlpha ? 3 : 4;
    RowMenu(col, n * sizeof *col, ImGui::IsItemHovered(), n);
    ImGui::PopID();
    ImGui::PopStyleVar();
}

static void Color(const char* label, float* col, bool alpha = true) {
    if (!Item(label)) return;
    float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    ImVec2 ls = ImGui::CalcTextSize(label);
    ImGui::GetWindowDrawList()->AddText(ImGui::GetCursorScreenPos(), Col(P[DIM]), label, Typed(label));
    ImGui::Dummy(ls);
    Swatch(label, col, right, alpha ? ImGuiColorEditFlags_AlphaBar : ImGuiColorEditFlags_NoAlpha);
}

static bool CheckColor(const char* label, bool* v, float* col, bool gear = false) {
    if (!Item(label)) return false;
    float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    bool pressed = Checkbox(label, v);
    Swatch(label, col, gear ? right - ROW_ICON - 2.f : right, ImGuiColorEditFlags_AlphaBar);
    return pressed;
}

static bool BeginGear(const char* label) {
    if (g_collect) { g_curGear = label; return true; }
    std::string id = std::string("##gear") + label;
    ImVec2 cc; float hov;
    bool pressed = RowIcon((id + "btn").c_str(), &cc, &hov);
    if (pressed || g_openGear == label) { g_openGear.clear(); ImGui::OpenPopup(id.c_str()); }
    float on = ImGui::IsPopupOpen(id.c_str()) ? 1.f : hov;
    Icon(ImGui::GetWindowDrawList(), cc, 0xE713, Col(Mix(P[DIM], P[ACCENT], on)));
    const float w = 200.f;
    ImGui::SetNextWindowPos({ std::min(cc.x + 14.f, ImGui::GetIO().DisplaySize.x - w - 4.f), std::min(cc.y - 10.f, ImGui::GetIO().DisplaySize.y - 130.f) });
    ImGui::SetNextWindowSize({ w, 0 });
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1.f);
    const bool open = ImGui::BeginPopup(id.c_str());
    ImGui::PopStyleVar();
    if (!open) return false;
    ImGui::GetStateStorage()->SetFloat(GENIE_X, cc.x);
    ImGui::GetStateStorage()->SetFloat(GENIE_Y, cc.y);
    ImVec2 wp = ImGui::GetWindowPos();
    ImU32 l = Col(P[ACCENT]), d = Col(Dark(P[ACCENT]));
    ImGui::GetWindowDrawList()->AddRectFilledMultiColor(wp, { wp.x + w, wp.y + 2.f }, l, d, d, l);
    ImGui::PushFont(g_bold);
    ImGui::TextUnformatted(label);
    ImGui::PopFont();
    return true;
}
static void EndGear() {
    if (g_collect) { g_curGear = ""; return; }
    ImGui::EndPopup();
}

static ImGuiID g_bindListening = 0;

static std::string KeyName(int k) {
    switch (k) {
    case 0: return "-";
    case ImGuiKey_MouseRight: return "M2";
    case ImGuiKey_MouseMiddle: return "M3";
    case ImGuiKey_MouseX1: return "M4";
    case ImGuiKey_MouseX2: return "M5";
    }
    std::string s = ImGui::GetKeyName((ImGuiKey)k);
    for (auto& ch : s) ch = (char)std::toupper((unsigned char)ch);
    return s;
}

static void KeyBind(const char* label, Bind* b, float right, float y, float rowH) {
    static const char* MODES[] = { "none", "hold", "toggle" };
    ImGuiID& listening = g_bindListening;
    static double openedAt = 0.0;
    ImGuiIO& io = ImGui::GetIO();
    ImGui::PushID(label);
    ImGuiID id = ImGui::GetID("##bind");
    bool listen = listening == id;
    bool wasListening = listen;
    if (listen) {
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; k++) {
            if (k == ImGuiKey_MouseLeft || k == ImGuiKey_MouseWheelX || k == ImGuiKey_MouseWheelY) continue;
            if (k >= ImGuiKey_ReservedForModCtrl && k <= ImGuiKey_ReservedForModSuper) continue;
            if (!ImGui::IsKeyPressed((ImGuiKey)k, false)) continue;
            b->key = k == ImGuiKey_Escape ? 0 : k;
            listening = 0; listen = false;
            break;
        }
    }
    std::string txt = "[" + (listen ? std::string("...") : KeyName(b->key)) + "]";
    ImVec2 ts = ImGui::CalcTextSize(txt.c_str());
    ImVec2 p = { right - ts.x, y + (rowH - ts.y) * 0.5f };
    ImGui::SetCursorScreenPos(p);
    if (ImGui::InvisibleButton("##bind", ts)) listening = listen ? 0 : id;
    bool hov = ImGui::IsItemHovered();
    if (listen && ImGui::IsMouseClicked(0) && !hov) listening = 0;
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && !wasListening) { ImGui::OpenPopup("##modes"); openedAt = ImGui::GetTime(); }
    float h = Anim(id + 1, hov ? 1.f : 0.f, 16.f);
    float pulse = listen ? 0.5f + 0.5f * std::sin((float)ImGui::GetTime() * 8.f) : 0.f;
    ImVec4 tc = Mix(Mix(P[DIM], P[TEXT], h), P[ACCENT], listen ? 0.4f + 0.6f * pulse : 0.f);
    ImGui::GetWindowDrawList()->AddText(p, Col(tc), txt.c_str(), Typed(txt.c_str()));

    int m = DropList("##modes", { p.x + ts.x - 74.f, p.y + ts.y + 4.f }, 74.f, (float)(ImGui::GetTime() - openedAt), MODES, 3, b->mode);
    if (m >= 0) b->mode = m;
    ImGui::PopID();
}

static bool CheckKey(const char* label, bool* v, Bind* b) {
    if (!Item(label)) return false;
    float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    bool pressed = Checkbox(label, v);
    float y = ImGui::GetItemRectMin().y, rowH = ImGui::GetItemRectSize().y;
    ImGui::SameLine();
    KeyBind(label, b, right - ROW_ICON, y, rowH);
    return pressed;
}

static void Input(const char* label, char* buf, size_t size, ImGuiInputTextFlags flags = 0) {
    if (!Item(label)) return;
    float w = ImGui::GetContentRegionAvail().x, x = ImGui::GetCursorPosX();
    ImGui::AlignTextToFramePadding();
    ImVec2 lp = ImGui::GetCursorScreenPos() + ImVec2(0, ImGui::GetStyle().FramePadding.y);
    ImGui::GetWindowDrawList()->AddText(lp, Col(P[DIM]), label, Typed(label));
    ImGui::Dummy({ ImGui::CalcTextSize(label).x, ImGui::GetFrameHeight() });
    ImGui::SameLine(x + w * 0.4f);
    ImGui::SetNextItemWidth(w * 0.6f);
    ImGui::InputText((std::string("##") + label).c_str(), buf, size, flags);
    RowMenu(buf, size, ImGui::IsItemHovered());
}

static ImVec2 PerimPt(ImVec2 a, ImVec2 b, float d) {
    float W = b.x - a.x, H = b.y - a.y;
    if (d < W) return { a.x + d, a.y };         d -= W;
    if (d < H) return { b.x, a.y + d };         d -= H;
    if (d < W) return { b.x - d, b.y };         d -= W;
    return { a.x, b.y - std::min(d, H) };
}
static void PerimLine(ImDrawList* dl, ImVec2 a, ImVec2 b, float d0, float d1, ImU32 col, float thick) {
    if (d1 - d0 < 0.5f) return;
    float W = b.x - a.x, H = b.y - a.y;
    const float corners[] = { W, W + H, 2 * W + H };
    ImVec2 pts[5];
    int n = 0;
    pts[n++] = PerimPt(a, b, d0);
    for (float cd : corners) if (cd > d0 && cd < d1) pts[n++] = PerimPt(a, b, cd);
    pts[n++] = PerimPt(a, b, d1);
    dl->AddPolyline(pts, n, col, 0, thick);
}

static const float TITLE_H = 8.f;
static void BeginBox(const char* name, float w) {
    g_boxName = name;
    if (g_scrollToFlash && g_flashBox == name) { ImGui::SetScrollHereY(0.1f); g_scrollToFlash = false; }
    ImGui::BeginChild(name, { w, 0 }, ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 f0 = ImGui::GetWindowPos() + ImVec2(0, TITLE_H), f1 = ImGui::GetWindowPos() + ImGui::GetWindowSize();
    dl->PushClipRect(g_contentMin, g_contentMax, false);
    dl->AddRectFilled(f0, f1, Col(P[PANEL]));
    dl->PopClipRect();
}
static void EndBox(bool titleHot) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos() + ImVec2(0, TITLE_H), ws = ImGui::GetWindowSize() - ImVec2(0, TITLE_H);
    ImVec2 e = wp + ws, ts = g_bold->CalcTextSizeA(g_bold->FontSize, FLT_MAX, 0.f, g_boxName);
    dl->PushClipRect(g_contentMin, g_contentMax, false);
    float hov = Anim(ImGui::GetID("##boxHover"), ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) ? 1.f : 0.f, 10.f);
    float hot = Anim(ImGui::GetID("##boxHot"), titleHot ? 1.f : 0.f, 14.f);
    ImU32 bc = Col(Mix(P[BORDER], P[ACCENT], 0.3f * hov + 0.4f * hot));
    dl->AddRectFilled({ wp.x, wp.y }, { wp.x + 1.f, e.y }, bc);
    dl->AddRectFilled({ e.x - 1.f, wp.y }, e, bc);
    dl->AddRectFilled({ wp.x, e.y - 1.f }, e, bc);
    dl->AddRectFilled(wp, { wp.x + 6.f, wp.y + 1.f }, bc);
    dl->AddText(g_bold, g_bold->FontSize, { wp.x + 10.f, std::floor(wp.y - ts.y * 0.5f) }, Col(Mix(P[TEXT], P[ACCENT], hot)), g_boxName, Typed(g_boxName));
    if (wp.y > g_contentMin.y && wp.y < g_contentMax.y) g_ledges.push_back({ ImGui::GetID("##ledge"), wp.x + 15.f + ts.x, e.x, wp.y - 1.f });
    ImU32 l0 = Col(Mix(P[ACCENT], P[TEXT], 0.4f)), l1 = Col(P[ACCENT]);
    dl->AddRectFilledMultiColor({ std::floor(wp.x + 10.f + ts.x + 5.f), wp.y - 1.f }, { e.x, wp.y + 1.f }, l0, l1, l1, l0);
    if (g_flashBox == g_boxName && g_flashT > 0.f) {
        const float loop = 0.9f, el = FLASH_TIME - g_flashT;
        ImVec2 r0 = wp - ImVec2(1, 1), r1 = wp + ws + ImVec2(1, 1);
        float per = 2.f * ((r1.x - r0.x) + (r1.y - r0.y));
        const float fade = std::max(0.f, 1.f - (el - loop) / (FLASH_TIME - loop));
        if (el >= loop) dl->AddRectFilled(wp, wp + ws, Col(Alpha(P[ACCENT], 0.06f * fade)));
        const float x0 = wp.x + 7.f, x1 = std::floor(wp.x + 10.f + ts.x + 3.f), y0 = wp.y + std::ceil(ts.y * 0.5f);
        const ImVec4 strips[] = { { r0.x - 4.f, r0.y - 4.f, x0, r1.y + 4.f }, { x0, y0, x1, r1.y + 4.f }, { x1, r0.y - 4.f, r1.x + 4.f, r1.y + 4.f } };
        for (const ImVec4& s : strips) {
            dl->PushClipRect({ s.x, s.y }, { s.z, s.w }, true);
            if (el < loop) {
                float t = el / loop, head = t * t * (3.f - 2.f * t) * per, tail = per * 0.3f;
                PerimLine(dl, r0, r1, 0.f, head, Col(Alpha(P[ACCENT], 0.35f)), 1.f);
                const int segs = 16;
                for (int k = 0; k < segs; k++) {
                    float d1 = head - tail * k / segs, d0 = std::max(0.f, head - tail * (k + 1) / segs);
                    float a = 1.f - (float)k / segs;
                    PerimLine(dl, r0, r1, d0, d1, Col(Alpha(P[ACCENT], 0.3f * a)), 5.f);
                    PerimLine(dl, r0, r1, d0, d1, Col(Alpha(P[ACCENT], a)), 2.f);
                }
            } else dl->AddRect(r0, r1, Col(Alpha(P[ACCENT], fade)), 0.f, 0, 2.f);
            dl->PopClipRect();
        }
    }
    dl->PopClipRect();
    ImGui::EndChild();
}

static void WaveText(ImDrawList* dl, ImVec2 p, const char* s) {
    static float t = 0.f;
    t += ImGui::GetIO().DeltaTime * c.waveSpeed / 4.f;
    float amp = Anim("##wave", c.titleWave ? 1.f : 0.f, 8.f);
    ImVec4 wc = { c.waveCol[0], c.waveCol[1], c.waveCol[2], 1.f };
    const char* end = Typed(s);
    for (int i = 0; s < end; i++) {
        const char* e = s + 1;
        while ((*e & 0xC0) == 0x80) e++;
        float y = std::sin(t * 4.f - i * 0.45f) * c.waveHeight * amp;
        float k = (0.5f + 0.5f * std::sin(t * 3.f - i * 0.35f)) * amp;
        dl->AddText({ p.x, p.y + y }, Col(Mix(P[TEXT], wc, k)), s, e);
        p.x += ImGui::CalcTextSize(s, e).x;
        s = e;
    }
    if (g_type > 0.f && g_type < 1.f) dl->AddRectFilled({ p.x + 1.f, p.y + 1.f }, { p.x + 7.f, p.y + ImGui::GetTextLineHeight() }, Col(P[ACCENT]));
}

}

static const char* HITBOXES[] = { "head", "neck", "chest", "stomach", "pelvis", "limbs" };

static AimCfg& ShownAim() { return c.aimGroup ? c.aimWeapon[c.aimGroup - 1] : c.aim; }
static bool ShownAimOn() { return !c.aimGroup || c.aimOwn[c.aimGroup - 1]; }

static void AimSettings(AimCfg& main, bool silent) {
    static const char* CHECKS[] = { "teamcheck", "wallcheck", "flashcheck", "smokecheck", "jumpcheck" };
    static const char* PRIORITY[] = { "closest to crosshair", "lowest health", "closest distance" };
    ui::CheckKey(silent ? "silent aim" : "aimbot", &main.on, &main.bind);
    ui::Dim d(&main.on, main.on, silent ? FOLD_SILENT : FOLD_AIM);
    if (!silent) {
        static const char* GROUPS[] = { "all weapons", "pistols", "rifles", "snipers" };
        ui::Combo("settings for", &c.aimGroup, GROUPS, 4);
        if (g_collect || c.aimGroup) ui::Checkbox("own settings", &c.aimOwn[std::max(c.aimGroup - 1, 0)]);
    }
    AimCfg& a = silent ? main : ShownAim();
    ui::Dim own(&main.fov, silent || ShownAimOn(), FLAT);
    ui::MultiCombo("target", a.hitbox, HITBOXES, 6);
    ui::Checkbox("priority", &a.usePriority);
    if (!g_collect) {
        float k = Anim(ImGui::GetID(&a.priority), a.usePriority ? 1.f : 0.f, 14.f);
        if (k > 0.01f) {
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() - (1.f - k) * ImGui::GetStyle().ItemSpacing.y);
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * k);
            ImGui::Indent(ui::INDENT);
            ImGui::BeginChild("##prio", { 0, ImGui::GetFrameHeight() * k }, ImGuiChildFlags_None,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);
            ImGui::BeginDisabled(!a.usePriority);
            if (ui::BeginFadeCombo("##priority", PRIORITY[a.priority])) {
                for (int i = 0; i < 3; i++)
                    if (ImGui::Selectable(PRIORITY[i], a.priority == i)) a.priority = i;
                ui::EndFadeCombo();
            }
            ImGui::EndDisabled();
            ImGui::EndChild();
            ImGui::Unindent(ui::INDENT);
            ImGui::PopStyleVar();
        }
    }
    for (int i = 0; i < 5; i++) ui::Checkbox(CHECKS[i], &a.checks[i]);
    ui::Checkbox("draw fov", &a.drawFov);
    ui::Slider("fov", &a.fov, 1.f, 30.f);
    if (silent) ui::Slider("hit chance", &a.hitchance, 0.f, 100.f, "%.0f%%");
    else        ui::Slider("smoothing", &a.smooth, 1.f, 20.f, "%.1f");
}

static void TriggerSettings(TrigCfg& t) {
    static const char* CHECKS[] = { "teamcheck", "flashcheck", "smokecheck", "scoped only" };
    ui::CheckKey("triggerbot", &t.on, &t.bind);
    ui::Dim d(&t.on, t.on, FOLD_TRIGGER);
    ui::MultiCombo("hitboxes", t.hitbox, HITBOXES, 6);
    for (int i = 0; i < 4; i++) ui::Checkbox(CHECKS[i], &t.checks[i]);
    ui::Slider("delay", &t.delay, 0.f, 300.f, "%.0fms");
    ui::Slider("burst", &t.burst, 0.f, 500.f, "%.0fms");
    ui::Slider("hit chance", &t.hitchance, 0.f, 100.f, "%.0f%%");
    ui::Slider("min damage", &t.minDamage, 1.f, 100.f);
}

static void BoxAimbot() {
    AimSettings(c.aim, false);
}

static void BoxAccuracy() {
    ui::Checkbox("nospread", &c.nospread);
    ui::Checkbox("recoil control", &c.recoil);
    {
        ui::Dim d(&c.recoil, c.recoil, FOLD_RECOIL);
        ui::Slider("up and down", &c.recoilY, 0.f, 100.f, "%.0f%%");
        ui::Slider("left and right", &c.recoilX, 0.f, 100.f, "%.0f%%");
    }
    ui::Checkbox("auto stop", &c.autoStop);
    ui::Checkbox("auto scope", &c.autoScope);
    ui::Checkbox("auto fire", &c.autoFire);
    ui::Checkbox("backtrack", &c.backtrack);
    { ui::Dim d(&c.backtrack, c.backtrack, FOLD_BACKTRACK); ui::Slider("backtrack time", &c.backtrackMs, 0.f, 200.f, "%.0fms"); }
}

static void CanvasBg(ImDrawList* dl, ImVec2 a, ImVec2 b) {
    dl->AddRectFilled(a, b, Col(Mix(P[PANEL], { 0, 0, 0, 1 }, 0.3f)));
    dl->AddRect(a - ImVec2(1, 1), b + ImVec2(1, 1), Col({ 0, 0, 0, 1 }));
}
static ImDrawList* BeginCanvas(float h, ImVec2* a, ImVec2* b) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    *a = ImGui::GetCursorScreenPos();
    *b = *a + ImVec2(ImGui::GetContentRegionAvail().x, h);
    CanvasBg(dl, *a, *b);
    ImGui::Dummy(*b - *a);
    dl->PushClipRect(*a, *b, true);
    return dl;
}
static ImVec4 V4(const float* f) { return { f[0], f[1], f[2], f[3] }; }

static void BoxAntiAim() {
    static const char* PITCH[] = { "none", "down", "up", "zero" };
    static const char* YAW[] = { "forward", "backward", "left", "right" };
    ui::CheckKey("anti-aim", &c.antiAim, &c.aaBind);
    ui::Dim d(&c.antiAim, c.antiAim, FOLD_ANTIAIM);
    ui::Combo("pitch", &c.aaPitch, PITCH, 4);
    ui::Combo("yaw", &c.aaYaw, YAW, 4);
    ui::Slider("yaw offset", &c.aaOffset, -180.f, 180.f);
    ui::Checkbox("spin", &c.aaSpin);
    { ui::Dim s(&c.aaSpin, c.aaSpin, FOLD_SPIN); ui::Slider("spin speed", &c.aaSpinSpeed, 30.f, 1440.f); }
    ui::Checkbox("jitter", &c.aaJitter);
    { ui::Dim j(&c.aaJitter, c.aaJitter, FOLD_JITTER); ui::Slider("jitter range", &c.aaJitterRange, 0.f, 180.f); }
    ui::CheckKey("mouse override", &c.aaMouse, &c.aaMouseBind);
}


static void BoxSilentAim() {
    AimSettings(c.silentAim, true);
}

static void BoxTriggerbot() {
    TriggerSettings(c.trigger);
}

static const char* ESP_NAMES[ESP_N] = { "name", "health bar", "armor bar", "weapon", "distance", "flags" };

static int DropSide(ImVec2 m, ImVec2 a, ImVec2 b) {
    ImVec2 d = m - (a + b) * 0.5f, s = b - a;
    if (std::fabs(d.x) / s.x > std::fabs(d.y) / s.y) return d.x < 0 ? SIDE_L : SIDE_R;
    return d.y < 0 ? SIDE_T : SIDE_B;
}

static void EspPreview(float w) {
    if (g_collect) return;
    static const char* TEXT[ESP_N] = { "bnuy", nullptr, nullptr, "AK-47", "12m", "HK $2400" };
    static const float BAR[ESP_N] = { 0, 0.72f, 0.45f, 0, 0, 0 };
    static int dragging = -1;
    static ImVec2 grab;
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float h = 270.f;
    ImVec2 p = ImGui::GetCursorScreenPos(), area = { w, h };
    CanvasBg(dl, p, p + area);

    float imgAspect = g_bnuy ? (g_bnuyUV.z - g_bnuyUV.x) * g_bnuyW / ((g_bnuyUV.w - g_bnuyUV.y) * g_bnuyH) : 0.9f;
    const ImVec2 bs = { 120.f * imgAspect, 120.f };
    ImVec2 a = p + (area - bs) * 0.5f, b = a + bs;
    float cx = (a.x + b.x) * 0.5f;
    g_espSlotA = a; g_espSlotB = b;
    if (ImGui::IsRectVisible(a, b)) g_espSlotFrame = ImGui::GetFrameCount();
    auto N = [&](float x, float y) { return ImVec2(a.x + bs.x * x, a.y + bs.y * y); };
    if (c.espSnap) dl->AddLine({ p.x + w * (c.snapFrom == 1 ? 0.f : 0.5f), p.y + h * (1.f - c.snapFrom * 0.5f) }, c.snapFrom == 0 ? ImVec2(cx, b.y) : c.snapFrom == 1 ? ImVec2(a.x, (a.y + b.y) * 0.5f) : ImVec2(cx, a.y), Col(V4(c.snapCol)));
    if (g_bnuy) { if (g_petSlot != 1) dl->AddImage((ImTextureID)(intptr_t)g_bnuy, a, b, { g_bnuyUV.x, g_bnuyUV.y }, { g_bnuyUV.z, g_bnuyUV.w }, Col({ 1, 1, 1, 1 })); }
    else dl->AddRectFilled(a, b, Col(Alpha(P[DIM], 0.25f)));
    if (c.espSkeleton) {
        ImVec2 ear = N(.44f, .02f), earBase = N(.38f, .24f), head = N(.2f, .36f), nose = N(.05f, .42f), neck = N(.34f, .52f);
        ImVec2 body = N(.66f, .6f), front = N(.44f, .96f), back = N(.62f, .97f), rump = N(.97f, .66f);
        ImVec2 bones[][2] = { { ear, earBase }, { earBase, head }, { nose, head }, { head, neck }, { neck, body }, { neck, front }, { body, back }, { body, rump } };
        for (auto& bn : bones) dl->AddLine(bn[0], bn[1], Col(V4(c.skelCol)), c.skelThick);
    }
    if (c.espHeadDot) {
        if (c.headFill) dl->AddCircleFilled(N(.22f, .38f), c.headSize, Col(V4(c.headCol)));
        else dl->AddCircle(N(.22f, .38f), c.headSize, Col(V4(c.headCol)), 0, 1.5f);
    }
    if (c.espBox) {
        const ImVec2 A = { std::floor(a.x), std::floor(a.y) }, B = { std::floor(b.x), std::floor(b.y) };
        const float tk = std::round(c.boxThick);
        const ImU32 col = Col(V4(c.boxCol)), edge = Col({ 0, 0, 0, c.boxCol[3] });
        if (c.boxStyle == 0) {
            const ImVec2 t = { tk, tk }, o = { 1, 1 };
            dl->AddRect(A + t * 0.5f - ImVec2(0.5f, 0.5f), B - t * 0.5f + ImVec2(0.5f, 0.5f), col, 0.f, 0, tk);
            dl->AddRect(A - o, B + o, edge);
            dl->AddRect(A + t, B - t, edge);
        } else for (int k = 0; k < 4; k++) {
            const ImVec2 o = { k & 1 ? B.x : A.x, k & 2 ? B.y : A.y }, d = { k & 1 ? -1.f : 1.f, k & 2 ? -1.f : 1.f };
            const float lx = std::floor(bs.x * 0.25f), ly = std::floor(bs.y * 0.25f);
            auto L = [&](float x, float y) { return ImVec2(o.x + d.x * x, o.y + d.y * y); };
            auto fill = [&](ImVec2 p0, ImVec2 p1) { dl->AddRectFilled(ImMin(p0, p1), ImMax(p0, p1), col); };
            fill(L(0, 0), L(lx, tk));
            fill(L(0, tk), L(tk, ly));
            const ImVec2 pts[] = { L(-.5f, -.5f), L(lx + .5f, -.5f), L(lx + .5f, tk + .5f), L(tk + .5f, tk + .5f), L(tk + .5f, ly + .5f), L(-.5f, ly + .5f) };
            dl->AddPolyline(pts, 6, edge, ImDrawFlags_Closed, 1.f);
        }
    }

    const float g = 3.f;
    float barOff[4] = {}, textOff[4] = {};
    ImVec2 pos[ESP_N], size[ESP_N];
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < ESP_N; i++) {
            bool bar = BAR[i] > 0;
            if (!c.espOn[i] || bar != (pass == 0)) continue;
            int s = c.espSide[i];
            bool vert = s == SIDE_L || s == SIDE_R;
            float bw = std::round(c.barWidth[i]);
            ImVec2 sz = bar ? (vert ? ImVec2(bw, bs.y) : ImVec2(bs.x, bw)) : ImGui::CalcTextSize(TEXT[i]);
            size[i] = sz;
            if (c.espFree[i]) { pos[i] = a + ImVec2(c.espOff[i][0], c.espOff[i][1]); continue; }
            ImVec2 q;
            if (bar) {
                if (s == SIDE_L) q = { a.x - barOff[s] - g - sz.x, a.y };
                if (s == SIDE_R) q = { b.x + barOff[s] + g, a.y };
                if (s == SIDE_T) q = { a.x, a.y - barOff[s] - g - sz.y };
                if (s == SIDE_B) q = { a.x, b.y + barOff[s] + g };
                barOff[s] += g + (vert ? sz.x : sz.y);
            } else {
                if (s == SIDE_L) q = { a.x - barOff[s] - g - sz.x, a.y + textOff[s] };
                if (s == SIDE_R) q = { b.x + barOff[s] + g, a.y + textOff[s] };
                if (s == SIDE_T) q = { cx - sz.x * 0.5f, a.y - barOff[s] - g - textOff[s] - sz.y };
                if (s == SIDE_B) q = { cx - sz.x * 0.5f, b.y + barOff[s] + g + textOff[s] };
                textOff[s] += sz.y;
            }
            pos[i] = q;
        }

    for (int i = 0; i < ESP_N; i++) {
        if (!c.espOn[i]) continue;
        ImGui::PushID(i);
        ImGuiID id = ImGui::GetID("##elem");
        bool drag = dragging == i;
        ImVec2 target = pos[i];
        if (drag) {
            target = io.MousePos - grab;
            target.x = std::clamp(target.x, p.x, p.x + area.x - size[i].x);
            target.y = std::clamp(target.y, p.y, p.y + area.y - size[i].y);
        }
        float sp = drag ? 40.f : 14.f;
        ImVec2 sz = { Anim(id + 2, size[i].x, 14.f), Anim(id + 3, size[i].y, 14.f) };
        ImVec2 q = a + ImVec2(Anim(id, target.x - a.x, sp), Anim(id + 1, target.y - a.y, sp));

        ImVec2 hit = { std::max(sz.x, 10.f), std::max(sz.y, 10.f) };
        ImGui::SetCursorScreenPos(q - (hit - sz) * 0.5f);
        ImGui::InvisibleButton("##elem", hit);
        if (ImGui::IsItemActivated()) { dragging = i; grab = io.MousePos - q; }
        if (ImGui::IsItemDeactivated()) {
            if (io.KeyShift) { c.espFree[i] = true; c.espOff[i][0] = target.x - a.x; c.espOff[i][1] = target.y - a.y; }
            else { c.espFree[i] = false; c.espSide[i] = DropSide(io.MousePos, a, b); }
            dragging = -1;
        }
        bool hov = ImGui::IsItemHovered();
        if (hov || drag) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);

        if (drag && !io.KeyShift) {
            const ImVec2 hl[4][2] = { { { a.x - 3, a.y }, { a.x - 1, b.y } }, { { b.x + 1, a.y }, { b.x + 3, b.y } },
                                      { { a.x, a.y - 3 }, { b.x, a.y - 1 } }, { { a.x, b.y + 1 }, { b.x, b.y + 3 } } };
            int s = DropSide(io.MousePos, a, b);
            dl->AddRectFilled(hl[s][0], hl[s][1], Col(P[ACCENT]));
        }
        ImVec4 col = V4(c.espCol[i]);
        if (BAR[i] > 0) {
            dl->AddRectFilled(q - ImVec2(1, 1), q + sz + ImVec2(1, 1), Col({ 0, 0, 0, 1 }));
            if (sz.y > sz.x) dl->AddRectFilled({ q.x, q.y + sz.y * (1 - BAR[i]) }, q + sz, Col(col));
            else             dl->AddRectFilled(q, { q.x + sz.x * BAR[i], q.y + sz.y }, Col(col));
            if (c.barNumber[i]) {
                char num[8]; snprintf(num, sizeof num, "%.0f", BAR[i] * 100.f);
                ImVec2 ns = ImGui::CalcTextSize(num), at = sz.y > sz.x ? ImVec2(q.x + sz.x * 0.5f, q.y + sz.y * (1 - BAR[i])) : ImVec2(q.x + sz.x * BAR[i], q.y + sz.y * 0.5f);
                ImVec2 np = { std::floor(at.x - ns.x * 0.5f), std::floor(at.y - ns.y * 0.5f) };
                dl->AddText(np + ImVec2(1, 1), Col({ 0, 0, 0, 1 }), num);
                dl->AddText(np, Col({ 1, 1, 1, 1 }), num);
            }
        } else {
            if (c.textBack[i]) dl->AddRectFilled(q - ImVec2(3, 0), q + sz + ImVec2(3, 0), Col({ 0, 0, 0, 0.6f }));
            if (c.textShadow[i]) dl->AddText(q + ImVec2(1, 1), Col({ 0, 0, 0, 1 }), TEXT[i]);
            dl->AddText(q, Col(col), TEXT[i]);
        }
        float hl = Anim(id + 4, drag ? 1.f : hov ? 0.5f : 0.f, 16.f);
        float fr = Anim(id + 5, drag && io.KeyShift ? 1.f : 0.f, 16.f);
        if (hl > 0.01f) dl->AddRect(q - ImVec2(3, 3), q + sz + ImVec2(3, 3), Col(Alpha(P[ACCENT], hl)));
        if (fr > 0.01f) dl->AddRect(q - ImVec2(5, 5), q + sz + ImVec2(5, 5), Col(Alpha(P[ACCENT], fr * 0.4f)));
        ImGui::PopID();
    }
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy(area);
}

static void BoxEsp() {
    ui::Checkbox("esp", &c.esp);
    {
        ui::Dim d(&c.esp, c.esp, FOLD_ESP);
        ui::Checkbox("teammates", &c.espTeam);
        static const char* STYLES[] = { "full", "corners" };
        static const char* FROM[] = { "bottom", "middle", "top" };
        ui::CheckColor("box", &c.espBox, c.boxCol, true);
        if (ui::BeginGear("box")) {
            ui::Combo("box style", &c.boxStyle, STYLES, 2);
            ui::Slider("box thickness", &c.boxThick, 1.f, 4.f);
            ui::EndGear();
        }
        ui::CheckColor("skeleton", &c.espSkeleton, c.skelCol, true);
        if (ui::BeginGear("skeleton")) { ui::Slider("bone thickness", &c.skelThick, 1.f, 4.f, "%.1f"); ui::EndGear(); }
        ui::CheckColor("head dot", &c.espHeadDot, c.headCol, true);
        if (ui::BeginGear("head dot")) {
            ui::Slider("head dot size", &c.headSize, 6.f, 30.f);
            ui::Checkbox("filled head dot", &c.headFill);
            ui::EndGear();
        }
        ui::CheckColor("snaplines", &c.espSnap, c.snapCol, true);
        if (ui::BeginGear("snaplines")) { ui::Combo("line start", &c.snapFrom, FROM, 3); ui::EndGear(); }
        for (int i = 0; i < ESP_N; i++) {
            ui::CheckColor(ESP_NAMES[i], &c.espOn[i], c.espCol[i], true);
            if (!ui::BeginGear(ESP_NAMES[i])) continue;
            std::string n = ESP_NAMES[i];
            if (i == ESP_HEALTH || i == ESP_ARMOR) {
                ui::Slider((n + " width").c_str(), &c.barWidth[i], 2.f, 10.f);
                ui::Checkbox((n + " number").c_str(), &c.barNumber[i]);
            } else {
                ui::Checkbox((n + " shadow").c_str(), &c.textShadow[i]);
                ui::Checkbox((n + " background").c_str(), &c.textBack[i]);
            }
            ui::EndGear();
        }
    }
}

static void BoxWorld() {
    ui::Checkbox("world modulation", &c.worldMod);
    { ui::Dim d(&c.worldMod, c.worldMod, FOLD_WORLD); ui::Color("world color", c.worldCol); }
}

static void BoxEspPreview() {
    { ui::Dim d(&c.esp, c.esp, FLAT); EspPreview(g_collect ? 0.f : ImGui::GetContentRegionAvail().x); }
}

static void BoxChams() {
    static const char* MATS[] = { "flat", "textured", "glow", "wireframe" };
    ui::Checkbox("chams", &c.chams);
    { ui::Dim d(&c.chams, c.chams, FOLD_CHAMS); ui::Combo("material", &c.chamsMat, MATS, 4); ui::Color("chams color", c.chamsCol); }
}

static void DrawArrows(ImDrawList* dl, ImVec2 m, float dist, float size, float alpha) {
    const float t = (float)ImGui::GetTime();
    for (int i = 0; i < 3; i++) {
        const float an = i * 2.1f + std::sin(t * (0.35f + i * 0.13f)) * 0.8f, cs = std::cos(an), sn = std::sin(an);
        auto at = [&](float out, float side) { return m + ImVec2(cs * out - sn * side, sn * out + cs * side); };
        const float pulse = 0.65f + 0.35f * std::sin(t * 3.f + i * 2.f);
        dl->AddTriangleFilled(at(dist + size, 0), at(dist, size * 0.6f), at(dist, -size * 0.6f), Col(Alpha(V4(c.arrowCol), alpha * pulse)));
    }
}
static void BoxArrows() {
    ui::CheckColor("off-screen arrows", &c.arrows, c.arrowCol, true);
    ui::Dim d(&c.arrows, c.arrows, FOLD_ARROWS);
    ui::Slider("arrow size", &c.arrowSize, 6.f, 30.f);
    ui::Slider("arrow distance", &c.arrowDist, 60.f, 350.f);
    if (g_collect) return;
    ImVec2 a, b;
    ImDrawList* dl = BeginCanvas(110.f, &a, &b);
    DrawArrows(dl, (a + b) * 0.5f, 10.f + c.arrowDist * 0.05f, c.arrowSize, 1.f);
    dl->PopClipRect();
}

static void BoxRemovals() {
    ui::Checkbox("no flash", &c.noFlash);
    ui::Checkbox("no smoke", &c.noSmoke);
    ui::Checkbox("no scope lines", &c.noScope);
}

static void BoxGrenade() {
    ui::CheckColor("grenade line", &c.grenade, c.grenadeCol, true);
    ui::Dim d(&c.grenade, c.grenade, FOLD_GRENADE);
    ui::Slider("bounces", &c.grenadeBounces, 0.f, 4.f);
    ui::Checkbox("landing circle", &c.grenadeLand);
}

struct Tracer { ImVec2 from, to; float age; };
static std::vector<Tracer> g_tracers;
static const float MARKER_TIME = 0.6f;
static void DrawShots(ImDrawList* dl) {
    for (Tracer& t : g_tracers) {
        t.age += ImGui::GetIO().DeltaTime;
        const float a = std::clamp(1.f - t.age / c.tracerTime, 0.f, 1.f), m = std::clamp(1.f - t.age / MARKER_TIME, 0.f, 1.f);
        if (c.tracers) {
            dl->AddLine(t.from, t.to, Col(Alpha(V4(c.tracerCol), a * 0.25f)), 5.f);
            dl->AddLine(t.from, t.to, Col(Alpha(V4(c.tracerCol), a)), 1.5f);
        }
        if (c.hitMarker) for (float x : { -1.f, 1.f }) for (float y : { -1.f, 1.f })
            dl->AddLine(t.to + ImVec2(x, y) * 4.f, t.to + ImVec2(x, y) * (4.f + c.markerSize), Col(Alpha(V4(c.markerCol), m)), 2.f);
    }
    g_tracers.erase(std::remove_if(g_tracers.begin(), g_tracers.end(), [](const Tracer& t) { return t.age > std::max(c.tracerTime, MARKER_TIME); }), g_tracers.end());
}
static void ShootDummy() {
    const ImVec2 d = ImGui::GetIO().DisplaySize;
    ImVec2 to;
    for (int i = 0; i < 30; i++) {
        to = { d.x * (0.05f + 0.9f * rand() / RAND_MAX), d.y * (0.1f + 0.7f * rand() / RAND_MAX) };
        if (!ImRect(g_menuMin - ImVec2(20, 20), g_menuMax + ImVec2(20, 20)).Contains(to)) break;
    }
    g_tracers.push_back({ { d.x * 0.62f, d.y }, to, 0.f });
    if (g_tracers.size() > 30) g_tracers.erase(g_tracers.begin());
    if (c.hitsound) PlayHitsound();
}
static void BoxShots() {
    ui::CheckColor("bullet tracers", &c.tracers, c.tracerCol, true);
    { ui::Dim d(&c.tracers, c.tracers, FOLD_TRACERS); ui::Slider("tracer time", &c.tracerTime, 0.3f, 5.f, "%.1fs"); }
    ui::CheckColor("hit marker", &c.hitMarker, c.markerCol, true);
    { ui::Dim d(&c.hitMarker, c.hitMarker, FOLD_MARKER); ui::Slider("hit marker size", &c.markerSize, 3.f, 20.f); }
    ui::Dim d(&c.tracerTime, c.tracers || c.hitMarker, FLAT);
    if (ui::Button("shoot a dummy bullet", g_collect ? 0.f : ImGui::GetContentRegionAvail().x)) ShootDummy();
}

static void DrawCrosshair(ImDrawList* dl, ImVec2 m, float alpha) {
    m = { std::floor(m.x), std::floor(m.y) };
    const float s = std::round(c.crossSize), g = std::round(c.crossGap), w = std::round(c.crossThick), h = std::floor(w * 0.5f);
    const ImU32 col = Col(Alpha(V4(c.crossCol), alpha)), edge = Col({ 0, 0, 0, c.crossCol[3] * alpha });
    auto bar = [&](float x, float y, float bw, float bh) {
        const ImVec2 a = m + ImVec2(x - h, y - h), b = a + ImVec2(bw, bh);
        if (c.crossOutline) dl->AddRectFilled(a - ImVec2(1, 1), b + ImVec2(1, 1), edge);
        dl->AddRectFilled(a, b, col);
    };
    if (s > 0.f) { bar(-g - s, 0, s, w); bar(g + w, 0, s, w); bar(0, -g - s, w, s); bar(0, g + w, w, s); }
    if (c.crossDot) bar(0, 0, w, w);
}
static void BoxCrosshair() {
    ui::CheckColor("crosshair", &c.crosshair, c.crossCol, true);
    ui::Dim d(&c.crosshair, c.crosshair, FOLD_CROSSHAIR);
    ui::Slider("crosshair size", &c.crossSize, 0.f, 30.f);
    ui::Slider("crosshair gap", &c.crossGap, 0.f, 20.f);
    ui::Slider("crosshair thickness", &c.crossThick, 1.f, 6.f);
    ui::Checkbox("center dot", &c.crossDot);
    ui::Checkbox("outline", &c.crossOutline);
    if (g_collect) return;
    ImVec2 a, b;
    ImDrawList* dl = BeginCanvas(120.f, &a, &b);
    DrawCrosshair(dl, (a + b) * 0.5f, 1.f);
    dl->PopClipRect();
}

static const char* WEAPONS[] = { "AK-47", "M4A4", "M4A1-S", "AWP", "Desert Eagle", "USP-S", "Glock-18", "Knife" };
static const std::vector<const char*> KITS[] = {
    { "default", "Redline", "Vulcan", "Fire Serpent", "Asiimov", "Neon Rider", "Bloodsport", "The Empress", "Case Hardened", "Fuel Injector", "Head Shot", "Inheritance", "Wild Lotus", "Gold Arabesque", "Slate", "Ice Coaled" },
    { "default", "Howl", "Asiimov", "Neo-Noir", "The Emperor", "Desolate Space", "Buzz Kill", "Hellfire", "Temukau", "In Living Color", "The Coalition", "Royal Paladin", "Dragon King" },
    { "default", "Printstream", "Hyper Beast", "Golden Coil", "Chantico's Fire", "Player Two", "Decimator", "Hot Rod", "Knight", "Welcome to the Jungle", "Black Lotus", "Emphorosaur-S", "Mecha Industries" },
    { "default", "Dragon Lore", "Asiimov", "Hyper Beast", "Lightning Strike", "Medusa", "Gungnir", "Fade", "Containment Breach", "Wildfire", "Neo-Noir", "Chromatic Aberration", "Duality", "The Prince" },
    { "default", "Blaze", "Printstream", "Code Red", "Kumicho Dragon", "Mecha Industries", "Golden Koi", "Ocean Drive", "Hypnotic", "Conspiracy", "Trigger Discipline" },
    { "default", "Kill Confirmed", "Neo-Noir", "Printstream", "The Traitor", "Cortex", "Orion", "Caiman", "Whiteout", "Jawbreaker", "Ticket to Hell" },
    { "default", "Fade", "Gamma Doppler", "Water Elemental", "Wasteland Rebel", "Neo-Noir", "Bullet Queen", "Vogue", "Dragon Tattoo", "Twilight Galaxy", "Snack Attack" },
    { "default", "Fade", "Doppler", "Gamma Doppler", "Marble Fade", "Tiger Tooth", "Crimson Web", "Slaughter", "Case Hardened", "Lore", "Autotronic", "Black Laminate", "Bright Water", "Freehand", "Ultraviolet", "Damascus Steel", "Night Stripe" },
};
static const char* KNIVES[] = { "default", "Bayonet", "Bowie Knife", "Butterfly Knife", "Classic Knife", "Falchion Knife", "Flip Knife", "Gut Knife",
    "Huntsman Knife", "Karambit", "Kukri Knife", "M9 Bayonet", "Navaja Knife", "Nomad Knife", "Paracord Knife", "Shadow Daggers",
    "Skeleton Knife", "Stiletto Knife", "Survival Knife", "Talon Knife", "Ursus Knife" };
static_assert(IM_ARRAYSIZE(WEAPONS) == IM_ARRAYSIZE(c.skins) && IM_ARRAYSIZE(WEAPONS) == IM_ARRAYSIZE(KITS), "one skin slot and kit list per weapon");
static const int KNIFE_SLOT = IM_ARRAYSIZE(WEAPONS) - 1;

static void BoxSkinChanger() {
    ui::Combo("weapon", &c.skinWeapon, WEAPONS, IM_ARRAYSIZE(WEAPONS));
    { ui::Dim d2(&c.knifeModel, c.skinWeapon == KNIFE_SLOT, FLAT); ui::Combo("knife model", &c.knifeModel, KNIVES, IM_ARRAYSIZE(KNIVES)); }
    ui::Button("force update", g_collect ? 0.f : ImGui::GetContentRegionAvail().x);
}

static void BoxPaintKit() {
    SkinCfg& s = c.skins[c.skinWeapon];
    {
        ui::Checkbox("override skin", &s.on);
        ui::Dim d2(&s.on, s.on, FOLD_SKIN);
        const auto& kits = KITS[c.skinWeapon];
        ui::Combo("paint kit", &s.paintKit, kits.data(), (int)kits.size());
        ui::Slider("wear", &s.wear, 0.f, 1.f, "%.3f");
        ui::Slider("seed", &s.seed, 0.f, 1000.f);
        ui::Checkbox("stattrak", &s.stattrak);
        { ui::Dim d3(&s.stattrak, s.stattrak, FOLD_STATTRAK); ui::Slider("kills", &s.kills, 0.f, 9999.f); }
        ui::Input("name tag", s.tag, sizeof s.tag);
    }
}

static void BoxThirdperson() {
    ui::CheckKey("thirdperson", &c.thirdperson, &c.tpBind);
    { ui::Dim d(&c.thirdperson, c.thirdperson, FOLD_TP); ui::Slider("distance", &c.tpDist, 50.f, 300.f); }
}

static void BoxHitFeedback() {
    float bw = g_collect ? 0.f : ImGui::GetContentRegionAvail().x;
    ui::Checkbox("hitsound", &c.hitsound);
    {
        ui::Dim d(&c.hitsound, c.hitsound, FOLD_HITSOUND);
        ui::Combo("sound", &c.hitsoundType, HITSOUNDS, HITSOUND_N);
        ui::Slider("volume", &c.hitVolume, 0.f, 100.f);
        ui::Slider("pitch", &c.hitPitch, 50.f, 200.f, "%.0f%%");
    }
    if (ui::Button("preview hitsound", bw)) PlayHitsound();
    ui::Checkbox("hit notifications", &c.hitNotes);
    { ui::Dim d(&c.hitNotes, c.hitNotes, FOLD_NOTES); ui::Slider("duration", &c.noteDuration, 1.f, 8.f, "%.1fs"); }
    if (ui::Button("preview hit notification", bw)) { AddDummyHit(); if (c.hitsound) PlayHitsound(); }
}

static void BoxViewmodel() {
    ui::Checkbox("viewmodel override", &c.vmOverride);
    {
        ui::Dim d(&c.vmOverride, c.vmOverride, FOLD_VIEWMODEL);
        ui::Slider("viewmodel fov", &c.vmFov, 54.f, 120.f);
        ui::Slider("offset x", &c.vmX, -10.f, 10.f, "%.1f");
        ui::Slider("offset y", &c.vmY, -10.f, 10.f, "%.1f");
        ui::Slider("offset z", &c.vmZ, -10.f, 10.f, "%.1f");
    }
    ui::Checkbox("static viewmodel", &c.vmStatic);
}

static std::string ClanTag(const char* text, int style, double time) {
    const std::string s = text;
    const size_t len = s.size();
    if (!len) return s;
    auto whole = [&](size_t n) { while (n < len && (s[n] & 0xC0) == 0x80) n++; return n; };
    const size_t step = (size_t)(time * 4.0);
    if (style == 1) { size_t k = step % (len * 2 + 4); return s.substr(0, whole(std::min(k < len + 4 ? k : len * 2 + 4 - k, len))); }
    if (style == 2) { size_t k = whole(step % (len + 1)); return s.substr(k) + " " + s.substr(0, k); }
    if (style == 3) return step / 2 % 2 ? "" : s;
    return s;
}
static void BoxChat() {
    static const char* STYLES[] = { "still", "typewriter", "scroll", "blink" };
    if (!IsRoblox()) {
        ui::Checkbox("clan tag", &c.clanTag);
        ui::Dim d(&c.clanTag, c.clanTag, FOLD_CLAN);
        ui::Input("tag", c.clanText, sizeof c.clanText);
        ui::Combo("tag style", &c.clanStyle, STYLES, 4);
        if (!g_collect) {
            const std::string t = "[" + ClanTag(c.clanText, c.clanStyle, ImGui::GetTime()) + "] ";
            ImVec2 a, b;
            ImDrawList* dl = BeginCanvas(24.f, &a, &b);
            dl->AddText(a + ImVec2(8, 5), Col(P[ACCENT]), t.c_str(), Typed(t.c_str()));
            dl->AddText(a + ImVec2(8.f + ImGui::CalcTextSize(t.c_str()).x, 5), Col(P[TEXT]), g_user, Typed(g_user));
            dl->PopClipRect();
        }
    }
    ui::Checkbox("kill messages", &c.killMsg);
    ui::Dim d(&c.killMsg, c.killMsg, FOLD_KILLMSG);
    ui::Input("message", c.killText, sizeof c.killText);
    if (ui::Button("preview kill message", g_collect ? 0.f : ImGui::GetContentRegionAvail().x))
        AddNote((c.clanTag && !IsRoblox() && c.clanText[0] ? std::string("[") + c.clanText + "] " : std::string()) + g_user + ": " + c.killText);
}

static void BoxMovement() {
    if (IsRoblox()) {
        ui::Checkbox("speed", &c.rbSpeed);
        { ui::Dim d(&c.rbSpeed, c.rbSpeed, FLAT); ui::Slider("walk speed", &c.rbWalk, 16.f, 200.f); }
        ui::Checkbox("jump power", &c.rbJump);
        { ui::Dim d(&c.rbJump, c.rbJump, FLAT); ui::Slider("power", &c.rbJumpPower, 50.f, 300.f); }
        ui::CheckKey("fly", &c.rbFly, &c.rbFlyBind);
        { ui::Dim d(&c.rbFly, c.rbFly, FLAT); ui::Slider("fly speed", &c.rbFlySpeed, 10.f, 200.f); }
        ui::CheckKey("noclip", &c.rbNoclip, &c.rbNoclipBind);
        return;
    }
    ui::Checkbox("autobunnyhop", &c.bhop);
    ui::Checkbox("auto strafe", &c.strafe);
    { ui::Dim d(&c.strafe, c.strafe, FOLD_STRAFE); ui::Slider("strafe smoothness", &c.strafeSmooth, 0.f, 100.f, "%.0f%%"); }
    ui::CheckKey("jumpbug", &c.jumpbug, &c.jbBind);
    ui::CheckKey("longjump", &c.longjump, &c.ljBind);
    ui::CheckKey("edge jump", &c.edgejump, &c.ejBind);
    if (HudFits(HUD_EB)) {
        ui::CheckKey("edgebug", &c.edgebug, &c.ebBind);
        ui::Dim d(&c.edgebug, c.edgebug, FOLD_EDGEBUG);
        ui::CheckColor("edgebug indicator", &c.ebIndicator, c.ebCol);
        if (ui::Button("simulate edgebug", g_collect ? 0.f : ImGui::GetContentRegionAvail().x)) c.ebTimer = 0.8f;
    }
}

struct BindSlot { const char* name; bool* on; Bind* bind; bool active; };
static BindSlot g_binds[] = {
    { "aimbot", &c.aim.on, &c.aim.bind }, { "silent aim", &c.silentAim.on, &c.silentAim.bind },
    { "triggerbot", &c.trigger.on, &c.trigger.bind }, { "thirdperson", &c.thirdperson, &c.tpBind },
    { "edgebug", &c.edgebug, &c.ebBind }, { "anti-aim", &c.antiAim, &c.aaBind }, { "jumpbug", &c.jumpbug, &c.jbBind },
    { "longjump", &c.longjump, &c.ljBind }, { "edge jump", &c.edgejump, &c.ejBind },
    { "mouse override", &c.aaMouse, &c.aaMouseBind }, { "fly", &c.rbFly, &c.rbFlyBind }, { "noclip", &c.rbNoclip, &c.rbNoclipBind },
};
enum { BIND_AIM, BIND_SILENT, BIND_TRIGGER, BIND_TP, BIND_EB, BIND_AA, BIND_JUMPBUG, BIND_LONGJUMP, BIND_EDGEJUMP, BIND_AAMOUSE, BIND_FLY, BIND_NOCLIP, BIND_N };
static_assert(IM_ARRAYSIZE(g_binds) == BIND_N, "one name per bind, same order");

static void UpdateBinds() {
    bool typing = ui::g_bindListening || ImGui::GetIO().WantTextInput;
    for (auto& s : g_binds) {
        Bind& b = *s.bind;
        bool key = true;
        if (b.mode != 0 && b.key != 0) {
            if (b.mode == 1) key = !typing && ImGui::IsKeyDown((ImGuiKey)b.key);
            else { if (!typing && ImGui::IsKeyPressed((ImGuiKey)b.key, false)) b.toggled = !b.toggled; key = b.toggled; }
        }
        s.active = *s.on && key;
    }
    if (!c.antiAim) g_binds[BIND_AAMOUSE].active = false;
    static const int BOX_OF[] = { BOX_AIMBOT, BOX_SILENT, BOX_TRIGGER, BOX_THIRDPERSON, BOX_MOVEMENT, BOX_ANTIAIM, BOX_MOVEMENT, BOX_MOVEMENT, BOX_MOVEMENT, BOX_ANTIAIM, BOX_MOVEMENT, BOX_MOVEMENT };
    static_assert(IM_ARRAYSIZE(BOX_OF) == BIND_N, "one box per bind");
    for (int i = 0; i < BIND_N; i++) if (!Fits(BOX_OF[i])) g_binds[i].active = false;
    if (!HudFits(HUD_EB)) g_binds[BIND_EB].active = false;
    for (int i : { BIND_JUMPBUG, BIND_LONGJUMP, BIND_EDGEJUMP }) if (IsRoblox()) g_binds[i].active = false;
    for (int i : { BIND_FLY, BIND_NOCLIP }) if (!IsRoblox()) g_binds[i].active = false;
}

struct Widget { const char* name; bool* on; ImVec2 size, off; bool shown; float t; ImVec2 from; };
static Widget g_hud[HUD_N] = {
    { "bomb", &c.bombTimer, { 180, 38 } }, { "spec", &c.specList, { 150, 82 } }, { "radar", &c.radar, { 140, 162 } },
    { "speed", &c.speed, { 190, 120 } }, { "watermark", &c.watermark, { 260, 28 } }, { "keys", &c.keybindList, { 170, 28 } },
    { "hits", &c.hitNotes, { 300, 90 } }, { "eb", &c.ebIndicator, { 46, 36 } },
};
static bool HudOn(int i) { return *g_hud[i].on && HudFits(i); }
static ImDrawList* g_hudDl = nullptr;
static ImGuiWindow* g_hudWin[HUD_NOTES] = {};
static bool   HudMoving(int id) { return g_hud[id].t > 0.f && g_hud[id].t < 1.f; }
static int    g_hudDrag = -1, g_hudHot = -1;
static bool   g_hudMoved = false;
static bool   g_hudMini = false;
static ImVec2 g_hudGrab, g_hudHeld, g_miniOrg;
static float  g_miniScale = 1.f;
static int    g_miniFrame = -9;
static bool   HudEditing() { return c.menuOpen && ImGui::GetFrameCount() - g_miniFrame < 3; }

static ImVec2 HudMid(ImVec2 screen, ImVec2 size) { return ImFloor((screen - size) * 0.5f); }
static ImRect HudRest(int id) {
    const ImVec2 screen = ImGui::GetIO().DisplaySize, size = g_hud[id].size;
    ImVec2 p;
    for (int ax = 0; ax < 2; ax++) {
        const float v = HudPos(id)[ax];
        p[ax] = std::floor(std::clamp(v == HUD_MID ? HudMid(screen, size)[ax] : v < 0.f ? screen[ax] - size[ax] + v : v, 0.f, std::max(screen[ax] - size[ax], 0.f)));
    }
    return { p, p + size };
}
static void SetHudPos(int id, ImVec2 p) {
    const ImVec2 screen = ImGui::GetIO().DisplaySize, size = g_hud[id].size;
    for (int ax = 0; ax < 2; ax++)
        HudPos(id)[ax] = p[ax] == HudMid(screen, size)[ax] ? HUD_MID : p[ax] + size[ax] * 0.5f > screen[ax] * 0.5f ? std::min(p[ax] + size[ax] - screen[ax], -1.f) : p[ax];
}
static ImVec2 HudAt(int id) { return g_hudDrag == id ? g_hudHeld : HudRest(id).Min + ImFloor(g_hud[id].off); }

static ImVec2 SnapSpot(ImVec2 p, ImVec2 size, ImVec2 screen, const std::vector<ImRect>& others) {
    const float edge = 12.f, gap = 8.f, reach = 20.f;
    const ImVec2 mid = HudMid(screen, size);
    const int line = std::fabs(p.x - mid.x) <= reach ? 0 : std::fabs(p.y - mid.y) <= reach ? 1 : -1;
    std::vector<float> at[2];
    for (int ax = 0; ax < 2; ax++) {
        at[ax] = { edge, mid[ax], screen[ax] - edge - size[ax] };
        for (const ImRect& o : others) for (float v : { o.Min[ax], o.Max[ax] - size[ax], o.Max[ax] + gap, o.Min[ax] - gap - size[ax] }) at[ax].push_back(v);
    }
    if (line >= 0 && std::none_of(at[!line].begin(), at[!line].end(), [&](float v) { return std::fabs(v - p[!line]) <= reach; })) at[!line].push_back(p[!line]);
    float best = FLT_MAX;
    ImVec2 out = p;
    for (int pass = line < 0; pass < 2 && best == FLT_MAX; pass++) for (float x : at[0]) for (float y : at[1]) {
        const ImRect r = { x, y, x + size.x, y + size.y };
        const float d = ImLengthSqr(r.Min - p);
        if ((!pass && r.Min[line] != mid[line]) || d >= best || x < 0.f || y < 0.f || r.Max.x > screen.x || r.Max.y > screen.y) continue;
        bool open = true;
        for (const ImRect& o : others) open &= !r.Overlaps({ o.Min - ImVec2(gap - 1.f, gap - 1.f), o.Max + ImVec2(gap - 1.f, gap - 1.f) });
        if (open) { best = d; out = r.Min; }
    }
    return out;
}
static ImVec2 HudDrop(int id) {
    if (ImGui::GetIO().KeyShift) return g_hudHeld;
    std::vector<ImRect> others;
    for (int i = 0; i < HUD_N; i++) if (i != id && HudOn(i)) others.push_back(HudRest(i));
    return SnapSpot(g_hudHeld, g_hud[id].size, ImGui::GetIO().DisplaySize, others);
}

static void UpdateHudDrag() {
    ImGuiIO& io = ImGui::GetIO();
    for (Widget& w : g_hud) {
        w.off = w.off * std::exp(-14.f * io.DeltaTime);
        if (ImLengthSqr(w.off) < 1.f) w.off = {};
    }
    g_hudHot = -1;
    const ImGuiWindow* over = ImGui::GetCurrentContext()->HoveredWindow;
    if (!g_overResults) for (int i = 0; i < HUD_N; i++)
        if (g_hud[i].shown && (i < HUD_NOTES ? over && over == g_hudWin[i] : !io.WantCaptureMouse && !g_petHot) && ImRect(HudAt(i), HudAt(i) + g_hud[i].size).Contains(io.MousePos)) g_hudHot = i;
    if (g_hudDrag < 0 && g_hudHot >= 0 && ImGui::IsMouseClicked(0)) { g_hudGrab = io.MousePos - HudAt(g_hudHot); g_hudHeld = HudAt(g_hudHot); g_hudMini = g_hudMoved = false; g_hudDrag = g_hudHot; }
    if (g_hudDrag >= 0) {
        const int id = g_hudDrag;
        const ImVec2 before = g_hudHeld;
        if (g_hudMini && !c.menuOpen) { g_hudDrag = -1; g_hud[id].off = before - HudRest(id).Min; }
        else if (ImGui::IsMouseDown(0)) {
            const ImVec2 m = g_hudMini ? (io.MousePos - g_miniOrg) / g_miniScale : io.MousePos;
            g_hudHeld = ImFloor(ImClamp(m - g_hudGrab, ImVec2(0, 0), ImMax(io.DisplaySize - g_hud[id].size, ImVec2(0, 0))));
            g_hudMoved |= g_hudHeld != before;
        } else {
            if (g_hudMoved) SetHudPos(id, HudDrop(id));
            g_hudDrag = -1;
            g_hud[id].off = before - HudRest(id).Min;
        }
    }
    if (g_hudDrag >= 0) g_hudHot = g_hudDrag;
    if (g_hudHot >= 0) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    for (Widget& w : g_hud) w.shown = false;
}

static void DrawHudDrop(ImDrawList* dl, ImVec2 org, float scale) {
    if (g_hudDrag < 0) return;
    const ImVec2 to = HudDrop(g_hudDrag), size = g_hud[g_hudDrag].size * scale, a = org + to * scale;
    const float o = ImGui::GetIO().KeyShift ? 3.f : 0.f;
    const ImVec2 screen = ImGui::GetIO().DisplaySize, mid = HudMid(screen, g_hud[g_hudDrag].size), end = org + screen * scale, half = ImFloor(org + screen * scale * 0.5f);
    if (!o) {
        dl->AddRectFilled({ half.x, org.y }, { half.x + 1.f, end.y }, Col(Alpha(P[ACCENT], to.x == mid.x ? 1.f : 0.25f)));
        dl->AddRectFilled({ org.x, half.y }, { end.x, half.y + 1.f }, Col(Alpha(P[ACCENT], to.y == mid.y ? 1.f : 0.25f)));
    }
    if (!o) dl->AddRectFilled(a, a + size, Col(Alpha(P[ACCENT], 0.15f)));
    dl->AddRect(a - ImVec2(o, o), a + size + ImVec2(o, o), Col(Alpha(P[ACCENT], 0.6f)));
}

static ImVec2 HudPlace(int id, ImVec2 size, bool shown) {
    g_hud[id].size = size;
    g_hud[id].shown = shown;
    return HudAt(id);
}
static ImDrawList* HudEditList(int id) { return g_hudDrag == id ? ImGui::GetForegroundDrawList() : ImGui::GetBackgroundDrawList(); }
static void HudOutline(ImDrawList* dl, int id, ImVec2 p, float a, float idle = 0.f) {
    const float hl = std::max(idle, Anim(ImGui::GetID("##hud") + id, g_hudDrag == id ? 1.f : g_hudHot == id ? 0.5f : 0.f, 16.f));
    if (hl > 0.01f) dl->AddRect(p - ImVec2(1, 1), p + g_hud[id].size + ImVec2(1, 1), Col(Alpha(P[ACCENT], hl * a)));
}
static ImVec2 HudPanel(int id, const char* title, ImVec2 size, float a = 1.f) {
    ImDrawList* dl = g_hudDl;
    const ImVec2 p = HudPlace(id, size, a > 0.5f && !HudMoving(id));
    Panel(dl, p, p + size, a);
    HudOutline(dl, id, p, a);
    if (title) dl->AddText({ std::floor(p.x + (size.x - ImGui::CalcTextSize(title).x) * 0.5f), p.y + 5.f }, Col(Alpha(P[TEXT], a)), title);
    return p;
}

static void DrawNotes() {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const float slide = 0.3f, h = 26.f, gap = 6.f, wrap = 276.f;
    const float k = 1.f - std::exp(-14.f * io.DeltaTime);
    auto life = [](const HitNote& n) { return n.dur > 0.f ? n.dur : c.noteDuration; };
    for (auto& n : g_notes) n.age += io.DeltaTime;
    g_notes.erase(std::remove_if(g_notes.begin(), g_notes.end(), [&](const HitNote& n) { return n.age >= life(n); }), g_notes.end());

    const bool editing = HudEditing() && c.hitNotes;
    const ImVec2 area = { 300.f, 3.f * h + 2.f * gap }  , at = HudPlace(HUD_NOTES, area, editing || !g_notes.empty()), mid = at + area * 0.5f;
    const float e = Anim("##notesEdit", editing || g_hudDrag == HUD_NOTES ? 1.f : 0.f, 14.f);
    if (e > 0.01f) {
        ImDrawList* bg = HudEditList(HUD_NOTES);
        bg->AddRectFilled(at, at + area, Col(Alpha(P[PANEL], 0.45f * e)));
        HudOutline(bg, HUD_NOTES, at, e, 0.3f);
        const char* name = "hit notifications";
        bg->AddText(ImFloor(mid - ImGui::CalcTextSize(name) * 0.5f), Col(Alpha(P[DIM], e)), name);
    }
    const bool up = mid.y > io.DisplaySize.y * 0.5f;
    const float side = std::fabs(mid.x - io.DisplaySize.x * 0.5f) < 2.f ? 0.5f : mid.x < io.DisplaySize.x * 0.5f ? 0.f : 1.f;
    float stack = 0.f;
    for (int i = (int)g_notes.size() - 1; i >= 0; i--) {
        HitNote& n = g_notes[i];
        n.y = n.y < 0 ? stack : n.y + (stack - n.y) * k;
        const float dur = life(n);
        float s = std::min(EaseOut(n.age / slide), EaseOut((dur - n.age) / slide));
        ImVec2 ts = ImGui::CalcTextSize(n.text.c_str(), nullptr, false, wrap);
        const float w = ts.x + 24.f, nh = std::max(h, std::floor(ts.y) + 13.f);
        stack += nh + gap;
        ImVec2 a = { std::floor(at.x + (area.x - w) * side) + (1.f - s) * (w + 24.f) * (side * 2.f - 1.f), up ? at.y + area.y - nh - n.y : at.y + n.y }, b = a + ImVec2(w, nh);

        dl->AddRectFilled(a - ImVec2(1, 1), b + ImVec2(1, 1), Col(Alpha({ 0, 0, 0, 1 }, s)));
        dl->AddRectFilled(a, b, Col(Alpha(P[PANEL], s)));
        dl->AddRectFilled(a, { a.x + 2.f, b.y }, Col(Alpha(P[ACCENT], s)));
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), { a.x + 12.f, std::floor(a.y + (nh - 3.f - ts.y) * 0.5f) }, Col(Alpha(P[TEXT], s)), n.text.c_str(), nullptr, wrap);
        float left = 1.f - n.age / dur;
        dl->AddRectFilled({ a.x, b.y - 3.f }, b, Col(Alpha(P[FRAME], s)));
        dl->AddRectFilledMultiColor({ a.x, b.y - 3.f }, { a.x + w * left, b.y },
            Col(Alpha(P[ACCENT], s)), Col(Alpha(Dark(P[ACCENT]), s)), Col(Alpha(Dark(P[ACCENT]), s)), Col(Alpha(P[ACCENT], s)));
    }
}

static void DrawEb() {
    c.ebTimer = std::max(0.f, c.ebTimer - ImGui::GetIO().DeltaTime);
    const bool editing = (HudEditing() && HudOn(HUD_EB)) || g_hudDrag == HUD_EB;
    const float e = Anim("##ebEdit", editing ? 1.f : 0.f, 14.f), hit = Anim("##eb", c.ebTimer > 0.f && g_binds[BIND_EB].active && HudOn(HUD_EB) ? 1.f : 0.f, 14.f);
    const float a = std::max(hit, e * 0.6f);
    ImFont* f = g_ebFont ? g_ebFont : ImGui::GetFont();
    const ImVec2 size = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, "eb"), p = HudPlace(HUD_EB, ImFloor(size), a > 0.5f);
    if (a < 0.01f) return;
    if (e > 0.01f) HudOutline(HudEditList(HUD_EB), HUD_EB, p, e, 0.3f);
    ImDrawList* dl = hit > 0.01f ? ImGui::GetForegroundDrawList() : HudEditList(HUD_EB);
    const ImVec2 pos = { p.x, std::floor(p.y - (1.f - std::max(hit, e)) * 12.f) };
    dl->AddText(f, f->FontSize, pos + ImVec2(1, 1), Col({ 0, 0, 0, a * c.ebCol[3] }), "eb");
    dl->AddText(f, f->FontSize, pos, Col({ c.ebCol[0], c.ebCol[1], c.ebCol[2], a * c.ebCol[3] }), "eb");
}

static void DrawKeybindList() {
    static const char* MODES[] = { "", "hold", "toggle" };
    ImDrawList* dl = g_hudDl;
    const float w = 170.f, rh = ImGui::GetTextLineHeight() + 4.f, head = rh + 6.f;
    float rows[IM_ARRAYSIZE(g_binds)], total = 0.f;
    for (int i = 0; i < IM_ARRAYSIZE(g_binds); i++) {
        const BindSlot& s = g_binds[i];
        rows[i] = Anim(ImGui::GetID("##kbRow") + i, (s.active && s.bind->key && s.bind->mode) ? 1.f : 0.f, 14.f);
        total += rows[i];
    }
    float a = std::min(1.f, std::max(total, Anim("##menuA", c.menuOpen || !c.keysHide ? 1.f : 0.f, 14.f)));
    if (a < 0.01f) return;
    const ImVec2 size = { w, head + total * rh + 4.f }, p = HudPanel(HUD_KEYS, "keybinds", size, a), b = p + size;
    dl->PushClipRect(p, b, true);
    float y = p.y + head;
    for (int i = 0; i < IM_ARRAYSIZE(g_binds); i++) {
        float r = rows[i];
        if (r < 0.01f) continue;
        const BindSlot& s = g_binds[i];
        float x = (1.f - r) * -20.f;
        dl->AddText({ p.x + 8.f + x, y }, Col(Alpha(P[TEXT], a * r)), s.name);
        std::string m = "[" + ui::KeyName(s.bind->key) + "] " + MODES[s.bind->mode];
        ImVec2 ms = ImGui::CalcTextSize(m.c_str());
        dl->AddText({ b.x - 8.f - ms.x - x, y }, Col(Alpha(P[DIM], a * r)), m.c_str());
        y += rh * r;
    }
    dl->PopClipRect();
}

static void DrawBomb() {
    ImDrawList* dl = g_hudDl;
    const float dt = std::min(ImGui::GetIO().DeltaTime, 1.f / 30.f), lh = ImGui::GetTextLineHeight();
    static float bomb = 40.f;
    bomb -= dt;
    if (bomb < -2.f || (HudMoving(HUD_BOMB) && c.bombTimer)) bomb = 40.f;
    char t[32] = "boom >.<";
    if (bomb > 0.f) snprintf(t, sizeof t, "bomb A  %.1fs", bomb);
    const ImVec2 size = { 180, lh + 24.f }, p = HudPanel(HUD_BOMB, t, size);
    const ImVec2 b0 = p + ImVec2(8, lh + 11.f), b1 = p + size - ImVec2(8, 7);
    const ImVec4 col = Mix({ .95f, .3f, .35f, 1 }, P[ACCENT], std::clamp((bomb - 5.f) / 5.f, 0.f, 1.f));
    dl->AddRectFilled(b0, b1, Col(P[FRAME]));
    if (bomb > 0.f) Gradient(dl, b0, { b0.x + (b1.x - b0.x) * bomb / 40.f, b1.y }, col);
    dl->AddRect(b0 - ImVec2(1, 1), b1 + ImVec2(1, 1), Col({ 0, 0, 0, 1 }));
}

static void DrawSpectators() {
    ImDrawList* dl = g_hudDl;
    const float now = (float)ImGui::GetTime(), lh = ImGui::GetTextLineHeight();
    static const char* NAMES[] = { "bot Bob", "bot Moe", "bot Wolf", "bot Dennis" };
    float rows[4], total = 0.f;
    for (int i = 0; i < 4; i++) total += rows[i] = Anim(ImGui::GetID("##specRow") + i, std::sin(now * (0.25f + 0.07f * i) + i * 1.7f) > -0.2f ? 1.f : 0.f, 10.f);
    const ImVec2 p = HudPanel(HUD_SPECTATORS, "spectators", { 150, lh + 14.f + total * (lh + 4.f) });
    float y = p.y + lh + 10.f;
    for (int i = 0; i < 4; i++) {
        if (rows[i] > 0.01f) dl->AddText({ p.x + 8.f - (1.f - rows[i]) * 12.f, y }, Col(Alpha(P[DIM], rows[i] * rows[i])), NAMES[i]);
        y += (lh + 4.f) * rows[i];
    }
}

static void DrawRadar() {
    ImDrawList* dl = g_hudDl;
    const float now = (float)ImGui::GetTime(), lh = ImGui::GetTextLineHeight();
    const float s = Anim("##radarSize", std::round(c.radarSize), 16.f);
    const ImVec2 p = HudPanel(HUD_RADAR, "radar", { s, s + lh + 8.f }), r0 = p + ImVec2(6, lh + 10.f), r1 = p + ImVec2(s - 6.f, s + lh + 2.f), m = (r0 + r1) * 0.5f;
    dl->AddRectFilled(r0, r1, Col(Mix(P[PANEL], { 0, 0, 0, 1 }, 0.35f)));
    dl->AddLine({ m.x, r0.y }, { m.x, r1.y }, Col(P[BORDER]));
    dl->AddLine({ r0.x, m.y }, { r1.x, m.y }, Col(P[BORDER]));
    const float reach = (r1.x - r0.x) * 0.5f - 6.f;
    for (int i = 0; i < 6; i++) {
        const ImVec2 q = m + ImVec2(std::sin(now * (0.21f + i * 0.05f) + i * 2.f), std::cos(now * (0.17f + i * 0.04f) + i * 1.3f)) * reach;
        dl->AddCircleFilled(q, 3.f, Col(i < 4 ? ImVec4(.95f, .3f, .35f, 1) : ImVec4(.4f, .7f, 1, 1)));
    }
    dl->AddTriangleFilled(m + ImVec2(0, -5), m + ImVec2(4, 4), m + ImVec2(-4, 4), Col(P[ACCENT]));
}

static void DrawSpeed() {
    ImDrawList* dl = g_hudDl;
    const float now = (float)ImGui::GetTime(), dt = std::min(ImGui::GetIO().DeltaTime, 1.f / 30.f), lh = ImGui::GetTextLineHeight();
    static float speed = 0.f, hist[90] = {}, tick = 0.f;
    const float top = 240.f + (c.bhop ? 60.f + 40.f * std::sin(now * 4.5f) : 0.f) + (c.bhop && c.strafe ? 90.f : 0.f);
    speed += (top * (0.85f + 0.15f * std::sin(now * 0.9f)) - speed) * (1.f - std::exp(-1.5f * dt));
    for (tick += dt; tick > 1.f / 30.f; tick -= 1.f / 30.f) { memmove(hist, hist + 1, sizeof hist - sizeof *hist); hist[89] = speed; }
    const float g = Anim("##speedGraph", c.speedGraph ? 1.f : 0.f, 14.f);
    const ImVec2 size = { 190, lh + 50.f + 56.f * g }, p = HudPanel(HUD_SPEED, "speed", size);
    char t[16];
    snprintf(t, sizeof t, "%.0f", speed);
    ImFont* f = g_ebFont ? g_ebFont : ImGui::GetFont();
    const ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, t), tp = { std::floor(p.x + (size.x - ts.x) * 0.5f), p.y + lh + 10.f };
    dl->AddText(f, f->FontSize, tp + ImVec2(1, 1), Col({ 0, 0, 0, 1 }), t);
    dl->AddText(f, f->FontSize, tp, Col(V4(c.speedCol)), t);
    if (g > 0.01f) {
        ImVec2 pts[90];
        for (int i = 0; i < 90; i++) pts[i] = { p.x + 8.f + (size.x - 16.f) * i / 89.f, p.y + size.y - 8.f - 48.f * g * std::min(hist[i] / 450.f, 1.f) };
        dl->AddPolyline(pts, 90, Col(Alpha(P[ACCENT], g)), 0, 1.5f);
    }
}

static void DrawHud() {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImVec2 mid = io.DisplaySize * 0.5f;

    float a = Anim("##arrows", c.arrows ? 1.f : 0.f);
    if (a > 0.01f) DrawArrows(dl, mid, c.arrowDist, c.arrowSize, a);
    DrawShots(dl);
    static int side = 1;
    if (g_binds[BIND_AAMOUSE].active && ImGui::IsMousePosValid()) { const float d = io.MousePos.x - mid.x; side = d < -60.f ? 0 : d > 60.f ? 2 : 1; }
    a = Anim("##aaMouse", g_binds[BIND_AA].active && c.aaMouse ? 1.f : 0.f);
    if (a > 0.01f) for (int i = 0; i < 3; i++) {
        const ImVec2 out = i == 0 ? ImVec2(-1, 0) : i == 1 ? ImVec2(0, 1) : ImVec2(1, 0), across = { -out.y, out.x };
        const float on = Anim(ImGui::GetID("##aaSide") + i, side == i ? 1.f : 0.f, 16.f);
        const ImVec2 tip = mid + out * (58.f + 4.f * on), base = tip - out * 14.f;
        dl->AddTriangleFilled(tip + out * 2.f, base - across * 11.f - out, base + across * 11.f - out, Col({ 0, 0, 0, 0.6f * a }));
        dl->AddTriangleFilled(tip, base - across * 9.f, base + across * 9.f, Col(Alpha(Mix(P[DIM], P[ACCENT], on), a * (0.5f + 0.5f * on))));
    }
    a = Anim("##cross", c.crosshair ? 1.f : 0.f);
    if (a > 0.01f) DrawCrosshair(dl, mid, a);
}

using Config = std::remove_reference_t<decltype(c)>;
static_assert(offsetof(Config, oldOrder) == 1100, "an option was added or changed above oldOrder: saved configs would load scrambled");
static_assert(offsetof(Config, hitPitch) == 2168, "an option was added or changed above hitPitch: saved configs would load scrambled");
static_assert(std::is_trivially_copyable_v<Config>, "config is saved as raw bytes");
static std::wstring g_exeDir;
static std::vector<std::string> g_cfgList;
static const char CFG_MAGIC[4] = { 'B', 'N', 'U', 'Y' };

static void ResetLayout(Config& t) {
    const Config d;
    memcpy(t.boxOrder, d.boxOrder, sizeof t.boxOrder);
    memcpy(t.boxSide, d.boxSide, sizeof t.boxSide);
    g_relayout = true;
}

static void Sanitize(Config& t) {
    auto cl = [](int& v, int n) { if (v < 0 || v >= n) v = 0; };
    auto bind = [](Bind& b) {
        if (b.mode < 0 || b.mode > 2) b.mode = 1;
        if (b.key != 0 && (b.key < ImGuiKey_NamedKey_BEGIN || b.key >= ImGuiKey_NamedKey_END)) b.key = 0;
        b.toggled = false;
    };
    cl(t.theme, THEME_N); cl(t.hitsoundType, HITSOUND_N); cl(t.chamsMat, 4);
    cl(t.skinWeapon, IM_ARRAYSIZE(WEAPONS)); cl(t.knifeModel, IM_ARRAYSIZE(KNIVES));
    for (int i = 0; i < IM_ARRAYSIZE(t.skins); i++) { cl(t.skins[i].paintKit, (int)KITS[i].size()); t.skins[i].tag[sizeof t.skins[i].tag - 1] = 0; }
    for (int& side : t.espSide) cl(side, 4);
    for (int& side : t.boxSide) cl(side, 2);
    cl(t.boxStyle, 2); cl(t.snapFrom, 3);
    unsigned seen = 0;
    for (int id : t.boxOrder) if (id >= 0 && id < BOX_N) seen |= 1u << id;
    if (seen != (1u << BOX_N) - 1) ResetLayout(t);
    cl(t.aim.priority, 3); cl(t.silentAim.priority, 3);
    auto fl = [&](float& v, float lo, float hi) { if (!(v >= lo && v <= hi)) v = *(float*)((char*)&DEF + ((char*)&v - (char*)&t)); };
    auto cols = [&](float* v, int n) { for (int i = 0; i < n; i++) fl(v[i], 0.f, 1.f); };
    for (AimCfg* a : { &t.aim, &t.silentAim }) { fl(a->fov, 1, 30); fl(a->smooth, 1, 20); fl(a->hitchance, 0, 100); }
    fl(t.trigger.delay, 0, 300); fl(t.trigger.burst, 0, 500); fl(t.trigger.hitchance, 0, 100); fl(t.trigger.minDamage, 1, 100);
    for (float* v : { t.boxCol, t.skelCol, t.headCol, t.snapCol, t.chamsCol, t.worldCol, t.ebCol }) cols(v, 4);
    cols(t.espCol[0], ESP_N * 4); cols(t.waveCol, 3); cols(t.accent, 3); cols(t.custom[0], 21);
    for (auto& o : t.espOff) { fl(o[0], -2000, 2000); fl(o[1], -2000, 2000); }
    for (SkinCfg& s : t.skins) { fl(s.wear, 0, 1); fl(s.seed, 0, 1000); fl(s.kills, 0, 9999); }
    fl(t.tpDist, 50, 300); fl(t.vmFov, 54, 120); fl(t.vmX, -10, 10); fl(t.vmY, -10, 10); fl(t.vmZ, -10, 10);
    fl(t.hitVolume, 0, 100); fl(t.hitPitch, 50, 200); fl(t.jellyStrength, 20, 200); fl(t.jellyWobble, 0, 100); fl(t.jellySpeed, 50, 200); fl(t.rbWalk, 16, 200); fl(t.rbJumpPower, 50, 300); fl(t.rbFlySpeed, 10, 200); fl(t.blurStrength, 20, 300); fl(t.blurSamples, 2, 12); fl(t.blurOpacity, 10, 100);
    fl(t.shadowSize, 2, 60); fl(t.shadowOpacity, 0, 100); fl(t.shadowX, -30, 30); fl(t.shadowY, -30, 30); cols(t.shadowCol, 3); fl(t.noteDuration, 1, 8); fl(t.waveSpeed, .5f, 12); fl(t.waveHeight, 0, 5);
    fl(t.boxThick, 1, 4); fl(t.skelThick, 1, 4); fl(t.headSize, 6, 30);
    for (float& bw : t.barWidth) fl(bw, 2, 10);
    for (Bind* b : { &t.aim.bind, &t.silentAim.bind, &t.trigger.bind, &t.tpBind, &t.ebBind, &t.aaBind, &t.jbBind, &t.ljBind, &t.ejBind, &t.aaMouseBind, &t.rbFlyBind, &t.rbNoclipBind }) bind(*b);
    cl(t.aimGroup, 4); cl(t.aaPitch, 4); cl(t.aaYaw, 4); cl(t.clanStyle, 4);
    for (AimCfg& a : t.aimWeapon) { cl(a.priority, 3); fl(a.fov, 1, 30); fl(a.smooth, 1, 20); fl(a.hitchance, 0, 100); }
    for (float* v : { t.arrowCol, t.grenadeCol, t.tracerCol, t.markerCol, t.crossCol, t.speedCol }) cols(v, 4);
    fl(t.recoilX, 0, 100); fl(t.recoilY, 0, 100); fl(t.backtrackMs, 0, 200);
    fl(t.aaOffset, -180, 180); fl(t.aaSpinSpeed, 30, 1440); fl(t.aaJitterRange, 0, 180);
    fl(t.arrowSize, 6, 30); fl(t.arrowDist, 60, 350); fl(t.grenadeBounces, 0, 4); fl(t.tracerTime, .3f, 5); fl(t.markerSize, 3, 20);
    fl(t.crossSize, 0, 30); fl(t.crossGap, 0, 20); fl(t.crossThick, 1, 6); fl(t.radarSize, 100, 220); fl(t.strafeSmooth, 0, 100);
    for (int i = 0; i < HUD_N; i++) for (int ax = 0; ax < 2; ax++) fl(HudPos(i, t)[ax], -HUD_MID, HUD_MID);
    fl(t.hudAlpha, 20, 100);
    t.clanText[sizeof t.clanText - 1] = 0; t.killText[sizeof t.killText - 1] = 0;
    t.title[sizeof t.title - 1] = 0;
}

static bool ValidCfgName(const char* n) {
    if (!*n) return false;
    for (; *n; n++) if (!std::isalnum((unsigned char)*n) && *n != '-' && *n != '_' && *n != ' ') return false;
    return true;
}
static std::wstring CfgPath(const char* name) {
    std::wstring p = g_exeDir + L"configs\\";
    for (const char* n = name; *n; n++) p += (wchar_t)*n;
    return p + L".cfg";
}

static void RefreshConfigs() {
    g_cfgList.clear();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((g_exeDir + L"configs\\*.cfg").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring w = fd.cFileName;
        w.resize(w.size() - 4);
        std::string n;
        bool ascii = true;
        for (wchar_t ch : w) { ascii &= ch < 128; n += (char)(ch & 0x7F); }
        if (ascii && ValidCfgName(n.c_str())) g_cfgList.push_back(n);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static std::string PackConfig() {
    uint32_t size = sizeof(Config);
    return std::string(CFG_MAGIC, 4) + std::string((char*)&size, 4) + std::string((char*)&c, sizeof c);
}
static bool UnpackConfig(const std::string& d) {
    uint32_t size = 0;
    if (d.size() < 8 || memcmp(d.data(), CFG_MAGIC, 4)) return false;
    memcpy(&size, &d[4], 4);
    if (size < offsetof(Config, oldOrder) || size > sizeof(Config) || size > d.size() - 8) return false;
    Config t;
    memcpy(&t, &DEF, sizeof t);
    memcpy(&t, &d[8], size);
    if (size <= offsetof(Config, boxOrder)) {
        memcpy(t.boxOrder, t.oldOrder, sizeof t.oldOrder);
        memcpy(t.boxSide, t.oldSide, sizeof t.oldSide);
    }
    t.menuOpen = c.menuOpen; t.ebTimer = 0.f;
    Sanitize(t);
    memcpy(&c, &t, sizeof c);
    g_relayout = true;
    return true;
}

static bool WriteWhole(const std::wstring& path, const std::string& d) {
    const std::wstring tmp = path + L".tmp";
    FILE* f = _wfopen(tmp.c_str(), L"wb");
    bool ok = f && fwrite(d.data(), d.size(), 1, f) == 1;
    if (f && fclose(f) != 0) ok = false;
    ok = ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFileW(tmp.c_str());
    return ok;
}

static void SaveConfig(const char* name) {
    if (!ValidCfgName(name)) { AddNote("config name: letters, digits, space, - and _ only"); return; }
    CreateDirectoryW((g_exeDir + L"configs").c_str(), nullptr);
    const bool ok = WriteWhole(CfgPath(name), PackConfig());
    AddNote(ok ? std::string("saved config ") + name : std::string("could not save ") + name);
    RefreshConfigs();
}

static void LoadConfig(const char* name) {
    if (!ValidCfgName(name)) { AddNote("config name: letters, digits, space, - and _ only"); return; }
    FILE* f = _wfopen(CfgPath(name).c_str(), L"rb");
    if (!f) { AddNote(std::string("no config named ") + name); return; }
    std::string d(sizeof(Config) + 8, 0);
    d.resize(fread(&d[0], 1, d.size(), f));
    fclose(f);
    AddNote(UnpackConfig(d) ? std::string("loaded config ") + name : std::string(name) + " is broken or from another version");
}

static const char ZIP_MAGIC[4] = { 'B', 'N', 'U', 'Z' };
static std::string ConfigToText() {
    const std::string d = PackConfig();
    std::string zip(d.size() * 2 + 256, 0);
    memcpy(&zip[0], ZIP_MAGIC, 4);
    COMPRESSOR_HANDLE h = nullptr;
    SIZE_T got = 0;
    bool ok = CreateCompressor(COMPRESS_ALGORITHM_MSZIP, nullptr, &h) && Compress(h, d.data(), d.size(), &zip[4], zip.size() - 4, &got);
    if (h) CloseCompressor(h);
    if (ok) zip.resize(4 + got); else zip = d;
    std::string out(zip.size() * 2, 0);
    DWORD n = (DWORD)out.size();
    if (!CryptBinaryToStringA((const BYTE*)zip.data(), (DWORD)zip.size(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, &out[0], &n)) n = 0;
    out.resize(n);
    return out;
}
static bool ConfigFromText(const char* s) {
    DWORD n = 0;
    if (!s || !CryptStringToBinaryA(s, 0, CRYPT_STRING_BASE64, nullptr, &n, nullptr, nullptr) || n > 1 << 16) return false;
    std::string d(n, 0);
    if (!CryptStringToBinaryA(s, 0, CRYPT_STRING_BASE64, (BYTE*)&d[0], &n, nullptr, nullptr)) return false;
    if (n <= 4 || memcmp(d.data(), ZIP_MAGIC, 4)) return UnpackConfig(d);
    std::string raw(sizeof(Config) + 8, 0);
    DECOMPRESSOR_HANDLE h = nullptr;
    SIZE_T got = 0;
    bool ok = CreateDecompressor(COMPRESS_ALGORITHM_MSZIP, nullptr, &h) && Decompress(h, &d[4], n - 4, &raw[0], raw.size(), &got);
    if (h) CloseDecompressor(h);
    raw.resize(ok ? got : 0);
    return UnpackConfig(raw);
}

struct Game { const char* name; const char* tag; ImVec4 col; const wchar_t* icon; unsigned hideBoxes, hideHuds; bool roblox = false; };
static const Game GAMES[] = {
#define B(x) (1u << BOX_##x)
#define H(x) (1u << HUD_##x)
    { "Counter-Strike 2", "CS2", { .87f, .61f, .21f, 1 }, L"games\\cs2.png", 0, 0 },
    { "Counter-Strike: Source", "CSS", { .36f, .55f, .78f, 1 }, L"games\\css.png", B(SKINS) | B(PAINT), 0 },
    { "Sven Co-op", "SC", { .42f, .68f, .36f, 1 }, L"games\\svencoop.png", B(SKINS) | B(PAINT) | B(ANTIAIM) | B(GRENADE), H(BOMB) | H(SPECTATORS) | H(EB) },
    { "Roblox", "RBX", { .85f, .30f, .32f, 1 }, L"games\\roblox.png", B(SKINS) | B(PAINT), H(BOMB) | H(SPECTATORS) | H(EB), true },
#undef B
#undef H
};
static int g_game = 0;
static bool Fits(int box) { return !(GAMES[g_game].hideBoxes >> box & 1); }
static bool HudFits(int hud) { return !(GAMES[g_game].hideHuds >> hud & 1); }
static bool IsRoblox() { return GAMES[g_game].roblox; }
static ID3D11ShaderResourceView* g_gameIcon[IM_ARRAYSIZE(GAMES)] = {};
static std::string g_autoload;
static std::string g_startNote;
static bool g_welcomed = false;
static void SaveProfile() {
    char d[160];
    const int n = snprintf(d, sizeof d, "%s\n%s\n%d\n%d\n", g_user, g_autoload.c_str(), g_game, (int)g_welcomed);
    if (!WriteWhole(g_exeDir + L"profile.txt", std::string(d, std::clamp(n, 0, (int)sizeof d - 1)))) AddNote("could not save the profile");
}
static void LoadProfile() {
    FILE* f = _wfopen((g_exeDir + L"profile.txt").c_str(), L"rb");
    if (!f) return;
    char line[4][64] = {};
    for (auto& l : line) { if (!fgets(l, sizeof l, f)) break; l[strcspn(l, "\r\n")] = 0; }
    fclose(f);
    snprintf(g_user, sizeof g_user, "%s", line[0]);
    if (ValidCfgName(line[1])) g_autoload = line[1];
    g_game = std::clamp(atoi(line[2]), 0, IM_ARRAYSIZE(GAMES) - 1);
    g_welcomed = atoi(line[3]) != 0;
    if (g_autoload.empty()) return;
    LoadConfig(g_autoload.c_str());
    g_startNote = g_notes.back().text;
    g_notes.pop_back();
}

static std::vector<Config> g_undo;
static void CopyRuntime(Config& to, const Config& from) {
    to.menuOpen = from.menuOpen; to.ebTimer = from.ebTimer; to.folded = from.folded;
    to.aim.bind.toggled = from.aim.bind.toggled; to.silentAim.bind.toggled = from.silentAim.bind.toggled;
    to.trigger.bind.toggled = from.trigger.bind.toggled; to.tpBind.toggled = from.tpBind.toggled; to.ebBind.toggled = from.ebBind.toggled;
    to.aaBind.toggled = from.aaBind.toggled; to.jbBind.toggled = from.jbBind.toggled; to.ljBind.toggled = from.ljBind.toggled; to.ejBind.toggled = from.ejBind.toggled; to.aaMouseBind.toggled = from.aaMouseBind.toggled;
}
static bool Undo() {
    if (g_undo.empty()) return false;
    Config t;
    memcpy(&t, &g_undo.back(), sizeof t);
    g_undo.pop_back();
    CopyRuntime(t, c);
    memcpy(&c, &t, sizeof c);
    g_relayout = true;
    return true;
}
static void UpdateUndo() {
    if (!c.waveCustom) memcpy(c.waveCol, c.accent, sizeof c.waveCol);
    if (c.theme == CUSTOM) memcpy(c.custom[ACCENT], c.accent, sizeof c.accent);
    static Config last;
    static bool first = true;
    ImGuiIO& io = ImGui::GetIO();
    bool busy = ImGui::IsAnyItemActive() || g_hudDrag >= 0;
    bool undone = c.menuOpen && !busy && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z) && Undo();
    if (undone) AddNote("undo");
    Config now;
    memcpy(&now, &c, sizeof now);
    CopyRuntime(now, DEF);
    if (!first && !undone) {
        if (busy || !memcmp(&now, &last, sizeof now)) return;
        g_undo.push_back(last);
        if (g_undo.size() > 100) g_undo.erase(g_undo.begin());
    }
    first = false;
    memcpy(&last, &now, sizeof last);
}

#ifndef NDEBUG
static void ConfigSelfTest() {
    Config t = c;
    t.theme = 99; t.skins[7].paintKit = -5; t.espSide[0] = 7; t.aim.bind.key = 1 << 20; t.trigger.bind.mode = 9; t.boxOrder[0] = t.boxOrder[1]; t.boxStyle = 9; t.snapFrom = -1;
    memset(t.title, 'x', sizeof t.title);
    Sanitize(t);
    IM_ASSERT(t.theme == 0 && t.skins[7].paintKit == 0 && t.espSide[0] == 0 && t.aim.bind.key == 0 && t.trigger.bind.mode == 1 && t.boxOrder[0] == 0 && t.boxOrder[1] == 1 && t.boxStyle == 0 && t.snapFrom == 0 && t.title[sizeof t.title - 1] == 0);
    t.waveSpeed = std::nanf(""); t.aim.fov = 1e30f; t.custom[2][1] = -3.f;
    Sanitize(t);
    IM_ASSERT(t.waveSpeed == DEF.waveSpeed && t.aim.fov == DEF.aim.fov && t.custom[2][1] == DEF.custom[2][1]);
    Config before;
    memcpy(&before, &c, sizeof c);
    c.vmFov = 99.f; c.theme = CUSTOM;
    std::string text = ConfigToText();
    IM_ASSERT(text.size() > 100 && text.size() < 2000);
    memcpy(&c, &before, sizeof c);
    IM_ASSERT(!ConfigFromText("hello") && !ConfigFromText("") && !ConfigFromText(text.substr(0, text.size() / 2).c_str()) && !memcmp(&c, &before, sizeof c));
    IM_ASSERT(ConfigFromText(text.c_str()) && c.vmFov == 99.f && c.theme == CUSTOM);
    memcpy(&c, &before, sizeof c);
    std::swap(c.oldOrder[0], c.oldOrder[15]); c.oldSide[0] = 1; c.boxOrder[0] = 7; c.crossGap = 9.f;
    std::string old = PackConfig();
    const uint32_t oldSize = offsetof(Config, aimGroup);
    memcpy(&old[4], &oldSize, 4); old.resize(8 + oldSize);
    std::string b64(old.size() * 2, 0);
    DWORD bn = (DWORD)b64.size();
    IM_ASSERT(CryptBinaryToStringA((const BYTE*)old.data(), (DWORD)old.size(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, &b64[0], &bn));
    IM_ASSERT(ConfigFromText(b64.c_str()) && c.boxOrder[0] == 15 && c.boxOrder[15] == 0 && c.boxOrder[16] == 16 && c.boxSide[0] == 1 && c.boxSide[17] == 1 && c.crossGap == DEF.crossGap);
    memcpy(&c, &before, sizeof c);
    const ImVec2 scr = { 1000, 800 }, sz = { 100, 40 };
    IM_ASSERT(SnapSpot({ 60, 90 }, sz, scr, {}) == ImVec2(12, 12) && SnapSpot({ 500, 700 }, sz, scr, {}) == ImVec2(450, 748));
    IM_ASSERT(SnapSpot({ 20, 30 }, sz, scr, { { 12, 12, 112, 52 } }) == ImVec2(12, 60));
    IM_ASSERT(SnapSpot({ 465, 200 }, sz, scr, {}) == ImVec2(450, 200) && SnapSpot({ 200, 370 }, sz, scr, {}) == ImVec2(200, 380) && SnapSpot({ 440, 390 }, sz, scr, {}) == ImVec2(450, 380));
    IM_ASSERT(SnapSpot({ 455, 200 }, sz, scr, { { 450, 190, 550, 230 } }) == ImVec2(450, 238) && SnapSpot({ 471, 100 }, sz, scr, {}) == ImVec2(450, 12));
    IM_ASSERT(SnapSpot({ 455, 200 }, sz, scr, { { 400, 0, 600, 800 } }) == ImVec2(608, 200));
    const ImVec2 screenWas = ImGui::GetIO().DisplaySize;
    ImGui::GetIO().DisplaySize = scr;
    for (ImVec2 p : { ImVec2(30, 40), ImVec2(700, 600), ImVec2(415, 386) }) {
        SetHudPos(HUD_KEYS, p); IM_ASSERT(HudRest(HUD_KEYS).Min == p); }
    IM_ASSERT(HudPos(HUD_KEYS)[0] == HUD_MID && HudPos(HUD_KEYS)[1] == HUD_MID);
    ImGui::GetIO().DisplaySize = screenWas;
    memcpy(&c, &before, sizeof c);
    IM_ASSERT(ClanTag("bnuy", 0, 9.0) == "bnuy" && ClanTag("bnuy", 1, 0.5) == "bn" && ClanTag("bnuy", 1, 1.5) == "bnuy" && ClanTag("bnuy", 2, 0.25) == "nuy b" && ClanTag("", 1, 3.0).empty());
    g_undo.push_back(before);
    c.menuOpen = !before.menuOpen;
    IM_ASSERT(Undo() && c.vmFov == before.vmFov && c.menuOpen != before.menuOpen && !Undo());
    memcpy(&c, &before, sizeof c);
    const std::wstring tf = g_exeDir + L"selftest.txt";
    IM_ASSERT(WriteWhole(tf, "a long first version") && WriteWhole(tf, "b"));
    FILE* rf = _wfopen(tf.c_str(), L"rb"); char rb[32] = {}; const size_t rn = rf ? fread(rb, 1, sizeof rb, rf) : 0; if (rf) fclose(rf);
    IM_ASSERT(rn == 1 && rb[0] == 'b' && GetFileAttributesW((tf + L".tmp").c_str()) == INVALID_FILE_ATTRIBUTES);
    DeleteFileW(tf.c_str());
    float col[4];
    IM_ASSERT(ui::ParseColor("#FF0000", col, 4) && col[0] == 1.f && col[1] == 0.f && col[3] == 1.f && ui::ParseColor("00ff0080\r\n", col, 4) && col[1] == 1.f);
    IM_ASSERT(!ui::ParseColor("#12345", col, 4) && !ui::ParseColor("hello", col, 4) && !ui::ParseColor(nullptr, col, 4) && !ui::ParseColor("#112233 x", col, 4));
}
#endif

static const char* TABS[] = { "Combat", "Visuals", "Skins", "Misc", "Movement", "Settings" };
static constexpr int TAB_N = IM_ARRAYSIZE(TABS);
struct HelpTopic { int tab; const char* name; const char* what; const char* how; int roblox = 0; };
static const HelpTopic HELP[] = {
    { 0, "Aimbot", "Moves your crosshair onto an enemy that is inside the fov circle.",
      "- Pick a key on [KEY]. Right-click it for none (always on), hold or toggle.\n"
      "- settings for: pistols, rifles and snipers can have their own setup. Pick one and tick own settings.\n"
      "- target: the body parts it may aim at. Head hits hardest, chest is easier to hit.\n"
      "- priority: who it picks first when there are more enemies.\n"
      "- teamcheck skips teammates. wallcheck only aims at enemies you can see. The flash, smoke and jump checks pause it while you are flashed, behind smoke or in the air.\n"
      "- fov: how far from your crosshair it looks. 2 to 5 looks natural, a big fov grabs everyone on the screen. draw fov shows the circle.\n"
      "- smoothing: how slowly it moves. 1 is a snap, 5 to 10 looks human." },
    { 0, "Silent aim", "Your view doesn't move. Only your shots go to the target, so it looks like you aim normally.",
      "- target, priority and the checks work like in the aimbot.\n"
      "- Keep the fov small, 1 to 3, so shots only bend a little.\n"
      "- hit chance: how many shots it redirects. 100% is every shot, lower looks more natural.\n"
      "- Don't mix it with a big aimbot fov, or both fight over the same enemy." },
    { 0, "Triggerbot", "Shoots for you the moment your crosshair is on an enemy.",
      "- hitboxes: the body parts that make it shoot.\n"
      "- scoped only: only while you look through a sniper scope.\n"
      "- delay: wait before the shot. 0 is instant, 50 to 150ms looks human.\n"
      "- burst: keeps shooting this long after the first shot.\n"
      "- hit chance: skips shots that would probably miss.\n"
      "- min damage: only shoots when the hit does at least this much." },
    { 0, "Accuracy", "Makes your shots land where you aim.",
      "- nospread: bullets go exactly to the crosshair.\n"
      "- recoil control: pulls the spray back. 100% removes it all, 60 to 80% looks natural.\n"
      "- auto stop stops you before a shot, auto scope scopes in, auto fire shoots when a target is good.\n"
      "- backtrack: lets you hit where an enemy was a moment ago. 100 to 200ms works well." },
    { 0, "Anti-aim", "Turns your player model so enemies have a harder time hitting your head. Your own view stays the same.",
      "- pitch: where your model looks up or down. yaw: which way it faces, plus a yaw offset.\n"
      "- spin turns it all the time, jitter shakes it around the yaw.\n"
      "- mouse override: hold its key and move the mouse left or right to pick a side. Arrows on the screen show the side." },
    { 1, "ESP", "Shows players through walls.",
      "- box: a frame around each player. Pick the style and thickness in its gear.\n"
      "- head dot, skeleton and snaplines can each have their own color.\n"
      "- teammates also shows your team. outline adds a dark edge, so it is easy to see on bright maps.\n"
      "- ESP preview: drag the name, bars and texts to a side of the bunny. Hold Shift to place them freely." },
    { 1, "Chams", "Colors the player models, also through walls.",
      "- material: how the color looks, flat or shiny.\n"
      "- Pick a color that is easy to see on most maps, like pink or cyan." },
    { 1, "Off-screen arrows", "Arrows at the edge of your screen point to enemies you can't see.",
      "- arrow distance: how far from the middle they are.\n"
      "- arrow size: bigger is easier to notice, smaller is cleaner." },
    { 1, "World", "Changes how the map looks.",
      "- world modulation tints the whole map in one color. A dark tint makes the ESP stand out.\n"
      "- Removals: no flash, no smoke and no scope lines take those effects away." },
    { 1, "Grenade line", "Shows where your grenade flies and lands before you throw it.",
      "- bounces: how many bounces it draws.\n"
      "- landing circle marks where it stops." },
    { 1, "Shots", "Shows where your bullets go.",
      "- bullet tracers draw a line for each shot, tracer time is how long it stays.\n"
      "- hit marker shows a small cross when you hit.\n"
      "- Click shoot a dummy bullet to try it." },
    { 1, "Crosshair", "Draws your own crosshair, also while you are scoped.",
      "- size, gap and thickness shape it. center dot adds a dot in the middle." },
    { 1, "Thirdperson", "Thirdperson moves the camera behind you, viewmodel changes how your weapon sits on the screen.",
      "- Thirdperson: give it a key and set the distance.\n"
      "- viewmodel fov makes the weapon look smaller or bigger. offset x, y and z move it.\n"
      "- static viewmodel stops the weapon from swaying." },
    { 2, "Skin changer", "Gives your weapons and knife any skin. Only you can see it.",
      "- Pick the weapon, tick override skin and pick a paint kit.\n"
      "- wear: 0 is factory new, 1 is battle-scarred.\n"
      "- seed changes the pattern. stattrak adds a kill counter.\n"
      "- Click force update to see the new skin right away." },
    { 3, "Hit feedback", "Tells you when you hit someone.",
      "- hitsound plays a sound. Pick it, then set the volume and pitch. Try it with preview hitsound.\n"
      "- hit notifications show who you hit and where, for as long as the duration.\n"
      "- kill messages write your message in the chat after a kill." },
    { 3, "Chat", "Shows a clan tag next to your name.",
      "- Type the tag and pick a tag style, like scrolling or blinking. The preview shows what others see.", -1 },
    { 4, "Movement", "Helps you move faster and do jumps that are hard to time.",
      "- autobunnyhop jumps again the moment you land. auto strafe turns for you in the air, strafe smoothness keeps it calm.\n"
      "- edge jump jumps at the very edge of a ledge, jumpbug and longjump time special jumps for you.", -1 },
    { 4, "Edgebug", "Lands you on an edge without fall damage.",
      "- Pick a key on [KEY] for edgebug.\n"
      "- The edgebug indicator shows eb on your screen when it works. Drag it in Settings > Widgets.\n"
      "- Click simulate edgebug to see it.", -1 },
    { 4, "Movement", "Lets you move in ways the game normally doesn't allow.",
      "- speed makes you walk faster. walk speed sets how fast: 16 is normal.\n"
      "- jump power makes you jump higher. 50 is normal.\n"
      "- fly lets you fly where you look. Pick a key on [KEY], fly speed sets how fast.\n"
      "- noclip lets you walk through walls. Pick a key on [KEY].", 1 },
    { 5, "About bnuyware", "bnuyware is a demo menu: every option is only a setting, and nothing here touches a game.",
      "- Type in the search box at the top to find any option. Click a result to jump to it.\n"
      "- Right-click an option to reset it. On colors you can also copy and paste.\n"
      "- Drag a group box by its title to move it. reset box layout puts them back." },
    { 5, "Keybinds", "Any option with [KEY] can be turned on and off with a key.",
      "- Click [KEY] and press a key. Escape removes the key.\n"
      "- Right-click [KEY] to pick the mode: none is always on, hold is only while you hold the key, toggle switches on every press.\n"
      "- The keybind list widget shows the binds that are on." },
    { 5, "Configs", "Saves all your settings in a file, so you can load them later.",
      "- Type a name and click save config. load config loads it again.\n"
      "- copy config as text puts it in your clipboard, so you can send it to a friend. paste config text loads one.\n"
      "- load at start loads a config every time you open bnuyware." },
    { 5, "Widgets", "Small windows on your screen, like the watermark, the keybind list and the radar. They stay when the menu is closed.",
      "- Turn them on with their checkboxes. Their gear has more options.\n"
      "- Drag them on the screen or in the small screen. They snap to the edges, the middle lines and next to each other. Hold Shift to place them freely.\n"
      "- widget opacity makes them see-through. reset widget places puts them back." },
    { 5, "Menu", "Makes the menu yours.",
      "- Click the circle to choose a profile picture. Your user name shows in the watermark.\n"
      "- window title and title wave change the title. theme and accent color change the colors, edit this theme lets you change every color.\n"
      "- jelly makes the menu wobble like jelly when you drag it sideways. In its gear: strength is how far it bends, wobble how long it keeps swinging, speed how fast it swings.\n"
      "- motion blur leaves faded copies behind the menu while you drag it. strength is how long the trail is, copies how many, opacity how strong.\n"
      "- shadow draws a soft shadow behind the menu. You can change its size, opacity, offset and color.\n"
      "- companion is the little bnuy. Click him for a hop, hold to carry him around." },
};
static ImVec2 g_helpFrom;
static bool HelpFits(int topic);
static void HelpWindow() {
    if (g_collect) return;
    static int tab = 0, topic = 0;
    static float scroll = 0.f;
    static ImVec2 at = { -1, -1 };
    const ImVec2 size = { 580, 390 }, screen = ImGui::GetIO().DisplaySize;
    if (at.x < 0.f) at = (screen - size) * 0.5f;
    at = ImFloor(ImClamp(at, ImVec2(0, 0), ImMax(screen - size, ImVec2(0, 0))));
    ImGui::SetNextWindowPos(at);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0, 0 });
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1.f);
    const bool open = ImGui::BeginPopup("##help");
    ImGui::PopStyleVar(2);
    if (!open) return;
    if (!HelpFits(topic)) for (int i = 0; i < IM_ARRAYSIZE(HELP); i++) if (HelpFits(i)) { tab = HELP[i].tab; topic = i; scroll = 0.f; break; }
    int vis[TAB_N], nv = 0, pos = 0;
    for (int t = 0; t < TAB_N; t++) for (int i = 0; i < IM_ARRAYSIZE(HELP); i++) if (HELP[i].tab == t && HelpFits(i)) { if (t == tab) pos = nv; vis[nv++] = t; break; }
    ImGui::GetStateStorage()->SetFloat(GENIE_X, g_helpFrom.x);
    ImGui::GetStateStorage()->SetFloat(GENIE_Y, g_helpFrom.y);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 wp = ImGui::GetWindowPos(), lh = { 0, ImGui::GetTextLineHeight() };
    ImGui::Dummy(size);
    ImGui::SetCursorScreenPos(wp);
    ImGui::InvisibleButton("##drag", { size.x - 34.f, 30.f });
    if (ImGui::IsItemActive()) at = ImMax(at + ImGui::GetIO().MouseDelta, ImVec2(0, 0));
    ImU32 l = Col(P[ACCENT]), d = Col(Dark(P[ACCENT]));
    dl->AddRectFilledMultiColor(wp, { wp.x + size.x, wp.y + 2.f }, l, d, d, l);
    ImGui::PushFont(g_bold);
    dl->AddText(wp + ImVec2(12, 10), Col(P[TEXT]), "I need help");
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(wp + ImVec2(size.x - 30.f, 6.f));
    if (ImGui::InvisibleButton("##close", { 22, 22 })) ImGui::CloseCurrentPopup();
    const ImVec2 xc = wp + ImVec2(size.x - 19.f, 17.f);
    const ImU32 xcol = Col(Mix(P[DIM], P[ACCENT], Anim(ImGui::GetItemID(), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f)));
    dl->AddLine(xc - ImVec2(4, 4), xc + ImVec2(5, 5), xcol, 1.5f);
    dl->AddLine(xc + ImVec2(-4, 4), xc + ImVec2(5, -5), xcol, 1.5f);

    auto pick = [&](int t, int i) { if (tab != t || topic != i) { tab = t; topic = i; scroll = 0.f; } };
    const float tw = (size.x - 24.f) / nv, ty = wp.y + 34.f;
    for (int j = 0; j < nv; j++) {
        const int t = vis[j];
        const ImVec2 a = { wp.x + 12.f + tw * j, ty }, ts = ImGui::CalcTextSize(TABS[t]);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(t);
        if (ImGui::InvisibleButton("##tab", { tw, 22.f })) for (int i = 0; i < IM_ARRAYSIZE(HELP); i++) if (HELP[i].tab == t && HelpFits(i)) { pick(t, i); break; }
        const float k = Anim(ImGui::GetItemID(), tab == t ? 1.f : ImGui::IsItemHovered() ? 0.5f : 0.f, 14.f);
        ImGui::PopID();
        dl->AddText({ std::floor(a.x + (tw - ts.x) * 0.5f), a.y + 3.f }, Col(Mix(P[DIM], P[TEXT], k)), TABS[t]);
    }
    dl->AddRectFilled({ wp.x + 12.f, ty + 21.f }, { wp.x + size.x - 12.f, ty + 22.f }, Col(P[BORDER]));
    const float bar = wp.x + 12.f + tw * Anim("##helpTab", (float)pos, 14.f);
    dl->AddRectFilled({ bar, ty + 20.f }, { bar + tw, ty + 22.f }, Col(P[ACCENT]));

    const float top = ty + 32.f, listW = 150.f;
    float y = top;
    for (int i = 0; i < IM_ARRAYSIZE(HELP); i++) {
        if (HELP[i].tab != tab || !HelpFits(i)) continue;
        const ImVec2 a = { wp.x + 12.f, y }, b = a + ImVec2(listW, 24.f);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##topic", b - a)) pick(tab, i);
        const float sel = Anim(ImGui::GetItemID(), topic == i ? 1.f : 0.f, 14.f), hov = Anim(ImGui::GetItemID() + 1, ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
        ImGui::PopID();
        dl->AddRectFilled(a, b, Col(Alpha(P[FRAME], std::max(sel, hov * 0.6f))));
        dl->AddRectFilled(a, { a.x + 2.f * sel, b.y }, Col(P[ACCENT]));
        dl->AddText({ a.x + 8.f + 3.f * sel, a.y + 5.f }, Col(Mix(P[DIM], P[TEXT], std::max(sel, hov))), HELP[i].name);
        y += 26.f;
    }

    const HelpTopic& h = HELP[topic];
    const ImVec2 pa = { wp.x + 12.f + listW + 14.f, top }, pb = wp + size - ImVec2(14, 12);
    const float wrap = pb.x - pa.x - 10.f;
    ImFont* f = ImGui::GetFont();
    const float fs = ImGui::GetFontSize();
    auto height = [&](const char* t) { return f->CalcTextSizeA(fs, FLT_MAX, wrap, t).y; };
    const float gap = 10.f, total = lh.y + 8.f + 2.f * (lh.y + 4.f) + height(h.what) + height(h.how) + 2.f * gap;
    const float most = std::max(0.f, total - (pb.y - pa.y));
    if (ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(pa, pb)) scroll -= ImGui::GetIO().MouseWheel * 40.f;
    scroll = std::clamp(scroll, 0.f, most);
    const float sy = Anim("##helpScroll", scroll, 18.f);
    dl->PushClipRect(pa, pb, true);
    float py = pa.y - sy;
    auto text = [&](const char* t, ImVec4 col) { dl->AddText(f, fs, { pa.x, py }, Col(col), t, nullptr, wrap); py += height(t); };
    ImGui::PushFont(g_bold);
    dl->AddText({ pa.x, py }, Col(P[ACCENT]), h.name);
    ImGui::PopFont();
    py += lh.y + 8.f;
    text("What it does", P[DIM]); py += 4.f;
    text(h.what, P[TEXT]); py += gap;
    text("How to set it up", P[DIM]); py += 4.f;
    text(h.how, P[TEXT]); py += gap;
    dl->PopClipRect();
    if (most > 0.f) {
        const float vh = pb.y - pa.y, th = std::max(20.f, vh * vh / total), t0 = pa.y + (vh - th) * sy / most;
        dl->AddRectFilled({ pb.x + 4.f, t0 }, { pb.x + 6.f, t0 + th }, Col(Alpha(P[ACCENT], 0.6f)));
    }
    ImGui::EndPopup();
}
static_assert(IM_ARRAYSIZE(HELP) > 0, "the help window needs a page");

static void BoxMenu() {
    float bw = g_collect ? 0.f : ImGui::GetContentRegionAvail().x;
    PfpButton(g_collect ? ImVec2() : ImGui::GetCursorScreenPos() + ImVec2(std::floor(bw * 0.5f), 34.f));
    ui::Input("user name", g_user, sizeof g_user);
    if (!g_collect && ImGui::IsItemDeactivatedAfterEdit()) SaveProfile();
    {
        const char* names[IM_ARRAYSIZE(GAMES)];
        for (int i = 0; i < IM_ARRAYSIZE(GAMES); i++) names[i] = GAMES[i].name;
        const int was = g_game;
        ui::Combo("game", &g_game, names, IM_ARRAYSIZE(GAMES));
        if (g_game != was) SaveProfile();
    }
    if (ui::Button("remove picture", bw)) g_pfpJob = 2;
    ui::Input("window title", c.title, sizeof c.title);
    ui::Checkbox("title wave", &c.titleWave);
    {
        ui::Dim d(&c.titleWave, c.titleWave, FOLD_WAVE);
        ui::Slider("wave speed", &c.waveSpeed, 0.5f, 12.f, "%.1f");
        ui::Slider("wave height", &c.waveHeight, 0.f, 5.f, "%.1fpx");
        float before[3] = { c.waveCol[0], c.waveCol[1], c.waveCol[2] };
        ui::Color("wave color", c.waveCol, false);
        if (memcmp(before, c.waveCol, sizeof before)) c.waveCustom = memcmp(c.waveCol, c.accent, sizeof before) != 0;
    }
    int prevTheme = c.theme;
    ui::Combo("theme", &c.theme, THEME_NAMES, THEME_N, THEME_ORDER);
    if (c.theme != prevTheme) {
        const ImVec4 a = ThemeCol(ACCENT);
        c.accent[0] = a.x; c.accent[1] = a.y; c.accent[2] = a.z;
    }
    ui::Color("accent color", c.accent, false);
    if (g_collect || c.theme == CUSTOM) {
        static const char* PARTS[] = { "background color", "panel color", "frame color", "border color", "text color", "dim text color" };
        for (int i = 0; i < 6; i++) ui::Color(PARTS[i], c.custom[i], false);
    }
    if ((g_collect || c.theme != CUSTOM) && ui::Button("edit this theme", bw)) {
        for (int i = 0; i < 6; i++) { ImVec4 v = ThemeCol(i); c.custom[i][0] = v.x; c.custom[i][1] = v.y; c.custom[i][2] = v.z; }
        c.theme = CUSTOM;
    }
    ui::Checkbox("companion", &c.companion);
    ui::Checkbox("jelly", &c.jelly);
    if (ui::BeginGear("jelly")) {
        ui::Slider("strength", &c.jellyStrength, 20.f, 200.f, "%.0f%%");
        ui::Slider("wobble", &c.jellyWobble, 0.f, 100.f, "%.0f%%");
        ui::Slider("speed", &c.jellySpeed, 50.f, 200.f, "%.0f%%");
        ui::EndGear();
    }
    ui::Checkbox("motion blur", &c.motionBlur);
    if (ui::BeginGear("motion blur")) {
        ui::Slider("strength", &c.blurStrength, 20.f, 300.f, "%.0f%%");
        ui::Slider("copies", &c.blurSamples, 2.f, 12.f, "%.0f");
        ui::Slider("opacity", &c.blurOpacity, 10.f, 100.f, "%.0f%%");
        ui::EndGear();
    }
    ui::Checkbox("shadow", &c.shadow);
    if (ui::BeginGear("shadow")) {
        ui::Slider("size", &c.shadowSize, 2.f, 60.f, "%.0fpx");
        ui::Slider("opacity", &c.shadowOpacity, 0.f, 100.f, "%.0f%%");
        ui::Slider("offset x", &c.shadowX, -30.f, 30.f, "%.0fpx");
        ui::Slider("offset y", &c.shadowY, -30.f, 30.f, "%.0fpx");
        ui::Color("shadow color", c.shadowCol, false);
        ui::EndGear();
    }
    if (ui::Button("reset box layout", bw)) ResetLayout(c);
    if (ui::Button("I need help", bw)) { ImGui::OpenPopup("##help"); g_helpFrom = ImGui::GetItemRectMin() + ImGui::GetItemRectSize() * 0.5f; }
    HelpWindow();
}

static void BoxConfig() {
    {
        static char name[32] = "default";
        static int pick = -1;
        ui::Input("config name", name, sizeof name);
        if (!g_cfgList.empty()) {
            std::vector<const char*> names;
            for (auto& n : g_cfgList) names.push_back(n.c_str());
            int prev = pick;
            if (pick < 0 || pick >= (int)names.size()) pick = 0;
            ui::Combo("saved configs", &pick, names.data(), (int)names.size());
            if (pick != prev && prev >= 0) snprintf(name, sizeof name, "%s", names[pick]);
        }
        float bw = g_collect ? 0.f : ImGui::GetContentRegionAvail().x;
        if (ui::Button("save config", bw)) SaveConfig(name);
        if (ui::Button("load config", bw)) LoadConfig(name);
        if (ui::Button("refresh list", bw)) RefreshConfigs();
        if (ui::Button("copy config as text", bw)) { ImGui::SetClipboardText(ConfigToText().c_str()); AddNote("config copied, paste it to a friend"); }
        if (ui::Button("paste config text", bw)) AddNote(ConfigFromText(ImGui::GetClipboardText()) ? "config pasted" : "copy a config text first");
        std::vector<const char*> starts = { "none" };
        int start = 0;
        for (auto& n : g_cfgList) { if (n == g_autoload) start = (int)starts.size(); starts.push_back(n.c_str()); }
        const int was = start;
        ui::Combo("load at start", &start, starts.data(), (int)starts.size());
        if (start != was) { g_autoload = start ? starts[start] : ""; SaveProfile(); }
    }
}

static void WidgetScreen() {
    if (g_collect) return;
    const ImVec2 screen = ImMax(ImGui::GetIO().DisplaySize, ImVec2(1, 1));
    const float scale = ImGui::GetContentRegionAvail().x / screen.x;
    ImVec2 a, b;
    ImDrawList* dl = BeginCanvas(std::floor(screen.y * scale), &a, &b);
    const ImVec2 after = ImGui::GetCursorScreenPos();
    g_miniOrg = a; g_miniScale = scale; g_miniFrame = ImGui::GetFrameCount();
    if (g_bg) {
        const float s = std::max(screen.x / g_bgW, screen.y / g_bgH) * scale;
        const ImVec2 half = ImVec2(g_bgW * s, g_bgH * s) * 0.5f, m = (a + b) * 0.5f;
        dl->AddImage((ImTextureID)(intptr_t)g_bg, m - half, m + half, { 0, 0 }, { 1, 1 }, Col({ .4f, .4f, .4f, 1 }));
    }
    dl->AddRectFilled(a + g_menuMin * scale, a + g_menuMax * scale, Col(Alpha(P[BG], 0.5f)));
    dl->AddRect(a + g_menuMin * scale, a + g_menuMax * scale, Col(Alpha(P[DIM], 0.4f)));
    for (int i = HUD_N - 1; i >= 0; i--) {
        if (!HudFits(i)) continue;
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos(a + HudAt(i) * scale);
        ImGui::InvisibleButton("##widget", ImMax(g_hud[i].size * scale, ImVec2(8, 8)));
        if (ImGui::IsItemActivated()) { g_hudGrab = (ImGui::GetIO().MousePos - a) / scale - HudAt(i); g_hudHeld = HudAt(i); g_hudMini = true; g_hudMoved = false; g_hudDrag = i; }
        if (ImGui::IsItemHovered() || g_hudDrag == i) { g_hudHot = i; ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll); }
        ImGui::PopID();
    }
    for (int i = 0; i < HUD_N; i++) {
        if (!HudFits(i)) continue;
        const float on = Anim(ImGui::GetID("##widgetOn") + i, *g_hud[i].on ? 1.f : 0.35f), hot = Anim(ImGui::GetID("##widgetHot") + i, g_hudHot == i ? 1.f : 0.f, 16.f);
        const ImVec2 p = a + HudAt(i) * scale, q = p + g_hud[i].size * scale;
        dl->AddRectFilled(p, q, Col(Alpha(P[PANEL], on)));
        dl->AddRect(p, q, Col(Alpha(Mix(P[DIM], P[ACCENT], std::max(hot, *g_hud[i].on ? 0.5f : 0.f)), on)));
        ImFont* f = g_small ? g_small : ImGui::GetFont();
        const ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, g_hud[i].name);
        const float x = std::clamp((p.x + q.x - ts.x) * 0.5f, a.x + 1.f, b.x - ts.x - 1.f), y = std::clamp((p.y + q.y - ts.y) * 0.5f, a.y, b.y - ts.y);
        dl->AddText(f, f->FontSize, { std::floor(x) + 1.f, std::floor(y) + 1.f }, Col({ 0, 0, 0, on }), g_hud[i].name);
        dl->AddText(f, f->FontSize, { std::floor(x), std::floor(y) }, Col(Alpha(Mix(P[TEXT], P[ACCENT], hot), on)), g_hud[i].name);
    }
    DrawHudDrop(dl, a, scale);
    dl->PopClipRect();
    ImGui::SetCursorScreenPos(after);
}
static void BoxWidgets() {
    WidgetScreen();
    ui::Checkbox("watermark", &c.watermark);
    if (ui::BeginGear("watermark")) {
        ui::Checkbox("show picture", &c.wmPic);
        ui::Checkbox("show user name", &c.wmUser);
        ui::Checkbox("show fps", &c.wmFps);
        ui::Checkbox("show time", &c.wmTime);
        ui::EndGear();
    }
    ui::Checkbox("keybind list", &c.keybindList);
    if (ui::BeginGear("keybind list")) { ui::Checkbox("hide when empty", &c.keysHide); ui::EndGear(); }
    if (HudFits(HUD_SPECTATORS)) ui::Checkbox("spectator list", &c.specList);
    if (HudFits(HUD_BOMB)) ui::Checkbox("bomb timer", &c.bombTimer);
    if (HudFits(HUD_RADAR)) {
        ui::Checkbox("radar", &c.radar);
        if (ui::BeginGear("radar")) { ui::Slider("radar size", &c.radarSize, 100.f, 220.f); ui::EndGear(); }
    }
    ui::CheckColor("speed display", &c.speed, c.speedCol, true);
    if (ui::BeginGear("speed display")) { ui::Checkbox("speed graph", &c.speedGraph); ui::EndGear(); }
    ui::Checkbox("hit notifications", &c.hitNotes);
    if (HudFits(HUD_EB)) ui::CheckColor("edgebug indicator", &c.ebIndicator, c.ebCol);
    ui::Slider("widget opacity", &c.hudAlpha, 20.f, 100.f, "%.0f%%");
    if (ui::Button("reset widget places", g_collect ? 0.f : ImGui::GetContentRegionAvail().x))
        for (int i = 0; i < HUD_N; i++) {
            const ImVec2 was = HudAt(i);
            memcpy(HudPos(i), HudPos(i, DEF), sizeof(float) * 2);
            g_hud[i].off = was - HudRest(i).Min;
        }
}

struct SubTab { const char* name; ImWchar icon; };
static const SubTab SUBS[][3] = { { { "Aim", 0xF272 }, { "Trigger", 0xE945 }, { "Anti-aim", 0xE7AD } }, { { "Player", 0xE77B }, { "World", 0xE774 }, { "Local", 0xE890 } }, {}, {}, {}, {} };
static_assert(IM_ARRAYSIZE(SUBS) == TAB_N, "one row per tab");
static int g_sub[TAB_N] = {};

struct BoxDef { int tab, sub; const char* name; void (*fn)(); };
static const BoxDef BOXES[] = {
    { 0, 0, "Aimbot", BoxAimbot }, { 0, 0, "Accuracy", BoxAccuracy }, { 0, 0, "Silent aim", BoxSilentAim }, { 0, 1, "Triggerbot", BoxTriggerbot },
    { 1, 0, "ESP", BoxEsp }, { 1, 1, "World", BoxWorld }, { 1, 0, "ESP preview", BoxEspPreview }, { 1, 0, "Chams", BoxChams },
    { 2, 0, "Skin changer", BoxSkinChanger }, { 2, 0, "Paint kit", BoxPaintKit },
    { 1, 2, "Thirdperson", BoxThirdperson }, { 3, 0, "Hit feedback", BoxHitFeedback }, { 1, 2, "Viewmodel", BoxViewmodel },
    { 4, 0, "Movement", BoxMovement }, { 5, 0, "Menu", BoxMenu }, { 5, 0, "Config", BoxConfig },
    { 0, 2, "Anti-aim", BoxAntiAim }, { -1, 0, "", nullptr }  , { 1, 0, "Off-screen arrows", BoxArrows },
    { 1, 1, "Removals", BoxRemovals }, { 1, 1, "Grenade line", BoxGrenade }, { 1, 1, "Shots", BoxShots }, { 1, 2, "Crosshair", BoxCrosshair },
    { 5, 0, "Widgets", BoxWidgets }, { 3, 0, "Chat", BoxChat }, { -1, 0, "", nullptr }  ,
};
static_assert(IM_ARRAYSIZE(BOXES) == BOX_N, "one definition per box");
static bool SubFits(int t, int s) { for (int i = 0; i < BOX_N; i++) if (BOXES[i].tab == t && BOXES[i].sub == s && Fits(i)) return true; return false; }
static bool HelpFits(int topic) {
    if (HELP[topic].roblox && (HELP[topic].roblox > 0) != IsRoblox()) return false;
    if (!strcmp(HELP[topic].name, "Edgebug")) return Fits(BOX_MOVEMENT) && HudFits(HUD_EB);
    for (int i = 0; i < BOX_N; i++) if (!strcmp(BOXES[i].name, HELP[topic].name)) return Fits(i);
    IM_ASSERT(HELP[topic].tab == TAB_N - 1 && "outside Settings a topic needs a box with its name"); return true; }
static bool TabFits(int t) { return SubFits(t, 0) || SubFits(t, 1) || SubFits(t, 2); }

static void MoveBox(int box, int col, int before) {
    int order[BOX_N], n = 0;
    for (int id : c.boxOrder) {
        if (id == before) order[n++] = box;
        if (id != box) order[n++] = id;
    }
    if (before < 0) order[n++] = box;
    if (c.boxSide[box] == col && !memcmp(order, c.boxOrder, sizeof order)) return;
    memcpy(c.boxOrder, order, sizeof order);
    c.boxSide[box] = col;
    g_relayout = true;
}

static void DrawBoxes(int t, float colW) {
    if (g_collect) {
        g_curTab = t;
        for (const BoxDef& b : BOXES) {
            if (b.tab != t || !Fits(int(&b - BOXES))) continue;
            g_boxName = b.name; g_curSub = b.sub;
            if (Match(b.name)) g_hits.push_back({ b.name, b.name, t, b.sub, 0, "" });
            b.fn();
        }
        g_curSub = 0;
        return;
    }
    auto here = [&](int id) { return BOXES[id].tab == t && BOXES[id].sub == g_sub[t] && Fits(id); };
    static float  height[BOX_N];
    static ImVec2 off[BOX_N], drawn[BOX_N];
    static ImVec2 grab;
    static int    drag = -1;
    ImGuiIO& io = ImGui::GetIO();
    const float gapX = ImGui::GetStyle().ItemSpacing.x, gapY = 6.f;
    const ImVec2 org = ImGui::GetCursorScreenPos();
    const bool dragging = drag >= 0 && here(drag);

    ImVec2 want = io.MousePos - grab - org;
    if (dragging) {
        want.x = std::clamp(want.x, 0.f, colW + gapX);
        int col = want.x > (colW + gapX) * 0.5f ? 1 : 0, before = -1;
        float y = 0.f;
        for (int id : c.boxOrder) {
            if (!here(id) || id == drag || c.boxSide[id] != col) continue;
            if (want.y < y + height[id] * 0.5f) { before = id; break; }
            y += height[id] + gapY;
        }
        MoveBox(drag, col, before);
        float dir = io.MousePos.y < g_contentMin.y + 24.f ? -1.f : io.MousePos.y > g_contentMax.y - 24.f ? 1.f : 0.f;
        if (dir != 0.f) ImGui::SetScrollY(std::clamp(ImGui::GetScrollY() + dir * 500.f * io.DeltaTime, 0.f, ImGui::GetScrollMaxY()));
    }

    ImVec2 slot[BOX_N];
    float colY[2] = { 0.f, 0.f };
    const float decay = std::exp(-14.f * io.DeltaTime);
    for (int id : c.boxOrder) {
        if (!here(id)) continue;
        int col = c.boxSide[id];
        slot[id] = { col * (colW + gapX), colY[col] };
        colY[col] += height[id] + gapY;
        if (g_relayout) off[id] = drawn[id] - slot[id];
        if (dragging && id == drag) off[id] = want - slot[id];
        else off[id] = off[id] * decay;
    }
    g_relayout = false;

    if (dragging) {
        ImVec2 a = org + slot[drag] + ImVec2(0, ui::TITLE_H), b = org + slot[drag] + ImVec2(colW, height[drag]);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(a, b, Col(Alpha(P[ACCENT], 0.07f)));
        dl->AddRect(a, b, Col(Alpha(P[ACCENT], 0.5f)));
    }
    auto draw = [&](int id, bool held) {
        drawn[id] = slot[id] + off[id];
        ImGui::SetCursorScreenPos(org + ImVec2(std::floor(drawn[id].x), std::floor(drawn[id].y)));
        if (held) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.9f);
        ui::BeginBox(BOXES[id].name, colW);
        ImVec2 wp = ImGui::GetWindowPos(), start = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(wp);
        ImGui::InvisibleButton("##move", { colW, ui::TITLE_H + 10.f });
        bool active = ImGui::IsItemActive(), hot = active || ImGui::IsItemHovered();
        if (ImGui::IsItemActivated()) grab = io.MousePos - wp;
        if (active && ImGui::IsMouseDragging(0, 4.f)) drag = id;
        if (!active && drag == id) drag = -1;
        if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SetCursorScreenPos(start + ImVec2(0, ui::TITLE_H + 4.f));
        BOXES[id].fn();
        height[id] = ImGui::GetWindowSize().y;
        ui::EndBox(hot);
        if (held) ImGui::PopStyleVar();
    };
    for (int id : c.boxOrder) if (here(id) && !(dragging && id == drag)) draw(id, false);
    if (dragging) draw(drag, true);
    ImGui::SetCursorScreenPos(org);
    ImGui::Dummy({ colW * 2.f + gapX, std::max(colY[0], colY[1]) });
}

static void DrawBackground() {
    if (!g_bg) return;
    ImVec2 d = ImGui::GetIO().DisplaySize;
    float s = std::max(d.x / g_bgW, d.y / g_bgH);
    ImVec2 sz = { g_bgW * s, g_bgH * s }, p = (d - sz) * 0.5f;
    ImGui::GetBackgroundDrawList()->AddImage((ImTextureID)(intptr_t)g_bg, p, p + sz);
}

static void DrawWatermark() {
    ImGuiIO& io = ImGui::GetIO();
    SYSTEMTIME t; GetLocalTime(&t);
    char part[32];
    std::string text = c.wmUser && g_user[0] ? std::string(g_user) + " | " + c.title : std::string(c.title);
    if (c.wmFps) { snprintf(part, sizeof part, " | %.0f fps", io.Framerate); text += part; }
    if (c.wmTime) { snprintf(part, sizeof part, " | %02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond); text += part; }
    ImVec2 ts = ImGui::CalcTextSize(text.c_str());
    const float pic = c.wmPic ? 26.f : 0.f;
    const ImVec2 size = { ts.x + pic + 16.f, ts.y + 14.f }, p = HudPanel(HUD_WATERMARK, nullptr, size), b = p + size;
    ImDrawList* dl = g_hudDl;
    if (c.wmPic) DrawPfp(dl, { p.x + 17.f, std::floor((p.y + b.y) * 0.5f) + 1.f }, 10.f, g_pfp[1], 1.f);
    dl->AddText(p + ImVec2(8.f + pic, 8.f), Col(P[TEXT]), text.c_str());
}

static const float GENIE_TIME = 0.5f;
static float GenieDt() { return std::min(ImGui::GetIO().DeltaTime, 1.f / 30.f) * (ImGui::GetIO().KeyShift ? 0.15f : 1.f); }
static void DrawWidgets() {
    UpdateHudDrag();
    static void (*const DRAW[])() = { DrawBomb, DrawSpectators, DrawRadar, DrawSpeed, DrawWatermark, DrawKeybindList };
    static_assert(IM_ARRAYSIZE(DRAW) == HUD_NOTES, "one per widget");
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * c.hudAlpha / 100.f);
    for (int i = 0; i < HUD_NOTES; i++) {
        Widget& w = g_hud[i];
        if (!HudMoving(i)) w.from = { screen.x * 0.5f, screen.y };
        const auto box = ui::g_boxAt.find(w.on);
        if (box != ui::g_boxAt.end() && ImGui::GetFrameCount() - box->second.second < 3) w.from = box->second.first;
        w.t = std::clamp(w.t + (HudOn(i) ? GenieDt() : -GenieDt()) / GENIE_TIME, 0.f, 1.f);
        if (w.t <= 0.f) continue;
        ImGui::SetNextWindowPos(HudAt(i));
        ImGui::SetNextWindowSize(w.size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, { 1, 1 });
        ImGui::Begin((std::string("##widget ") + w.name).c_str(), nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
            | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav | (HudMoving(i) ? ImGuiWindowFlags_NoInputs : 0));
        ImGui::PopStyleVar(2);
        g_hudWin[i] = ImGui::GetCurrentWindow();
        g_hudDl = ImGui::GetWindowDrawList();
        g_hudDl->PushClipRectFullScreen();
        DRAW[i]();
        g_hudDl->PopClipRect();
        ImGui::End();
    }
    DrawNotes();
    DrawEb();
    ImGui::PopStyleVar();
    DrawHudDrop(ImGui::GetForegroundDrawList(), { 0, 0 }, 1.f);
}

static void DrawOverlay() {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 center = io.DisplaySize * 0.5f;

    auto fovCircle = [&](const char* key, const AimCfg& a, bool active, float alpha) {
        float fa = Anim(key, (active && a.drawFov) ? 1.f : 0.f);
        float fr = Anim(ImGui::GetID(key) + 1, a.fov * 10.f, 16.f);
        if (fa > 0.01f) dl->AddCircle(center, fr, Col(Alpha(P[ACCENT], fa * alpha)), 64, 1.5f);
    };
    fovCircle("##fovAim", ShownAimOn() ? ShownAim() : c.aim, g_binds[BIND_AIM].active, 1.f);
    fovCircle("##fovSilent", c.silentAim, g_binds[BIND_SILENT].active, 0.45f);

}

static float  g_genie = 0.f;
static ImVec2 g_blur;
static float  g_blurJ = 0.f;
static float  g_jelly = 0.f, g_jellyV = 0.f;
static void UpdateJelly(float dx) {
    if (!c.jelly) { g_jelly = g_jellyV = 0.f; return; }
    const float dt = std::min(ImGui::GetIO().DeltaTime, 1.f / 30.f), s = c.jellyStrength / 100.f;
    const float k = 120.f * c.jellySpeed / 100.f, damp = 12.f - c.jellyWobble * 0.1f;
    g_jelly = std::clamp(g_jelly - dx * 1.2f * s, -60.f * s, 60.f * s);
    g_jellyV += (-k * g_jelly - damp * g_jellyV) * dt;
    g_jelly += g_jellyV * dt;
    if (std::fabs(g_jelly) > 90.f * s) { g_jelly = std::copysign(90.f * s, g_jelly); g_jellyV = 0.f; }
    if (std::fabs(g_jelly) < 0.05f && std::fabs(g_jellyV) < 0.5f) g_jelly = g_jellyV = 0.f;
}
static float  g_headerH = 0.f;

static float JellyBend(float v) { return v * v; }
static float Smooth(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static void GenieRow(ImVec2 mn, ImVec2 mx, ImVec2 target, float hide, float v, ImVec2* l, ImVec2* r) {
    float bend = Smooth(hide / 0.45f), slide = Smooth((hide - 0.2f) / 0.8f);
    float drop = std::max(target.y - mn.y, 1.f);
    float y = std::min(mn.y + v * (mx.y - mn.y) + slide * drop, std::max(target.y, mn.y + v * (mx.y - mn.y)));
    float k = bend * Smooth((y - mn.y) / drop);
    *l = { mn.x + (target.x - 10.f - mn.x) * k, y };
    *r = { mx.x + (target.x + 10.f - mx.x) * k, y };
}
static void DotRow(ImVec2 mn, ImVec2 mx, ImVec2 target, float shown, float v, ImVec2* l, ImVec2* r) {
    const float lag = std::clamp((mx.y - mn.y) / std::max(target.y - mn.y, 1.f), 0.12f, 0.75f);
    const float along = Smooth(shown * (1.f + lag) - lag * v), across = Smooth(along);
    const float y = target.y + (mn.y + v * (mx.y - mn.y) - target.y) * along;
    const float x = target.x + ((mn.x + mx.x) * 0.5f - target.x) * across, half = 1.f + ((mx.x - mn.x) * 0.5f - 1.f) * across;
    *l = { x - half, y }; *r = { x + half, y };
}
static ImVec2 Turn(int dir, ImVec2 p)     { return dir == 0 ? p : dir == 1 ? ImVec2(p.x, -p.y) : dir == 2 ? ImVec2(p.y, p.x) : ImVec2(p.y, -p.x); }
static ImVec2 TurnBack(int dir, ImVec2 p) { return dir == 0 ? p : dir == 1 ? ImVec2(p.x, -p.y) : dir == 2 ? ImVec2(p.y, p.x) : ImVec2(-p.y, p.x); }
static int GenieDir(ImVec2 mn, ImVec2 mx, ImVec2 target) {
    const float gap[] = { target.y - mx.y, mn.y - target.y, target.x - mx.x, mn.x - target.x };
    return (int)(std::max_element(gap, gap + 4) - gap);
}
static ImVec2 PetArc(ImVec2 a, ImVec2 b, float height, float t) { return a + (b - a) * t - ImVec2(0, 4.f * height * t * (1.f - t)); }
static void GenieSelfTest() {
    IM_ASSERT(PetArc({ 1, 2 }, { 9, 8 }, 30.f, 0.f).y == 2.f && PetArc({ 1, 2 }, { 9, 8 }, 30.f, 1.f).x == 9.f && PetArc({ 0, 0 }, { 0, 0 }, 30.f, 0.5f).y == -30.f);
    ImVec2 mn = { 73, 73 }, mx = { 687, 727 }, target = { 640, 800 }, l, r;
    for (float v : { 0.f, 0.5f, 1.f }) {
        DotRow(mn, mx, target, 1.f, v, &l, &r);
        IM_ASSERT(l.x == mn.x && r.x == mx.x && l.y == mn.y + v * (mx.y - mn.y));
        DotRow(mn, mx, target, 0.f, v, &l, &r);
        IM_ASSERT(l.x == 639.f && r.x == 641.f && l.y == 800.f);
    }
    for (int d = 0; d < 4; d++) IM_ASSERT(TurnBack(d, Turn(d, { 3, 7 })) == ImVec2(3, 7));
    IM_ASSERT(GenieDir(mn, mx, { 400, 760 }) == 0 && GenieDir(mn, mx, { 400, 10 }) == 1 && GenieDir(mn, mx, { 800, 400 }) == 2 && GenieDir(mn, mx, { 10, 400 }) == 3);
    IM_ASSERT(Turn(3, { 10, 0 }).y > Turn(3, { 73, 0 }).y && Turn(2, { 800, 0 }).y > Turn(2, { 687, 0 }).y && Turn(1, { 0, 10 }).y > Turn(1, { 0, 73 }).y);
    for (float v : { 0.f, 0.5f, 1.f }) {
        GenieRow(mn, mx, target, 0.f, v, &l, &r);
        IM_ASSERT(l.x == mn.x && r.x == mx.x && l.y == mn.y + v * (mx.y - mn.y));
        GenieRow(mn, mx, target, 1.f, v, &l, &r);
        IM_ASSERT(std::fabs(l.x - 630.f) < 0.1f && std::fabs(r.x - 650.f) < 0.1f && std::fabs(l.y - 800.f) < 0.1f);
    }
}

static void WindowFrame(ImDrawList* dl, ImVec2 wp, ImVec2 ws) {
    dl->PushClipRectFullScreen();
    dl->AddRect(wp - ImVec2(3.5f, 3.5f), wp + ws + ImVec2(3.5f, 3.5f), Col(Mix(P[BG], P[BORDER], 0.6f)), 0.f, 0, 6.f);
    dl->AddRect(wp - ImVec2(7, 7), wp + ws + ImVec2(7, 7), Col({ 0, 0, 0, 1 }));
    dl->AddRect(wp - ImVec2(1, 1), wp + ws + ImVec2(1, 1), Col({ 0, 0, 0, 1 }));
    dl->PopClipRect();
    ImU32 a = Col(P[ACCENT]), d = Col(Dark(P[ACCENT]));
    dl->AddRectFilledMultiColor(wp, { wp.x + ws.x, wp.y + 2.f }, a, d, d, a);
}

static bool CloseX(ImDrawList* dl, ImVec2 p, float s) {
    ImGui::SetCursorScreenPos(p);
    const bool hit = ImGui::InvisibleButton("##close", { s, s });
    const ImU32 xc = Col(Mix(P[DIM], { 0.95f, 0.35f, 0.42f, 1 }, Anim(ImGui::GetItemID(), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f)));
    const ImVec2 xo = { std::floor(p.x + (s - 8.f) * 0.5f), std::floor(p.y + (s - 7.f) * 0.5f) };
    for (int i = 0; i < 7; i++) {
        float l = (float)i, r = 6.f - i, y = xo.y + i;
        dl->AddRectFilled({ xo.x + l, y }, { xo.x + l + 2.f, y + 1.f }, xc);
        if (i != 3) dl->AddRectFilled({ xo.x + r, y }, { xo.x + r + 2.f, y + 1.f }, xc);
    }
    return hit;
}

static bool g_loggedIn = false;
static void DrawLoader() {
    static const char* quotes[] = {
        "bribing the bnuy with carrots...", "teaching the bnuy to bhop...", "looking for the bnuy...", "brushing the bnuy...",
        "the bnuy stole your password...", "counting carrots...", "warming up the ears...", "asking the bnuy for permission...",
        "hiding from the easter bunny...", "blaming the ping...", "blaming the teammates...", "missing every shot...",
        "rushing b, no stop...", "planting the carrot...", "defusing the carrot...", "saving for an awp...",
        "dropping the bomb in spawn...", "flashing the whole team...", "buying skins, not food...", "opening one last case...",
        "it was a gold, i swear...", "one more game, then sleep...", "touching grass... failed", "pretending to load...",
        "making the bar look busy...", "adding more pink...", "turning it off and on again...", "reading your mind... it's empty",
    };
    static const char* DONE[] = { "ready >.<", "the bnuy says hi >.<", "hop in >.<", "have fun >.<" };
    static int done = 0;
    static int page = 0;
    static bool in = false;
    static float pageT = 1.f;
    static char pass[64] = "";
    static bool focus = true;
    static float fade = 0.f, shake = 0.f, load = -1.f;
    ImGuiIO& io = ImGui::GetIO();
    const float dt = std::min(io.DeltaTime, 1.f / 30.f);
    shake = std::max(0.f, shake - dt / 0.4f);
    if (load >= 0.f) load += dt / 3.f;
    fade = std::clamp(fade + (load < 1.15f ? dt : -dt) / 0.25f, 0.f, 1.f);
    g_type = std::min(1.f, g_type + dt / TYPE_TIME);
    if (load >= 1.15f && fade <= 0.f) {
        g_loggedIn = true; g_type = 0.f;
        if (!g_welcomed) { g_welcomed = true; SaveProfile(); AddNote("Welcome to bnuyware >.< If you ever need help with a feature, or want to know what it does and how it works, just head over to Settings and click the \"I need help\" button.", 12.f); }
        if (!g_startNote.empty()) AddNote(g_startNote);
        return;
    }

    static ImVec2 at = { -1, -1 };
    const ImVec2 size = { 250, 236 };
    if (at.x < 0.f) at = (io.DisplaySize - size) * 0.5f;
    at = ImFloor(ImClamp(at, ImVec2(0, 0), ImMax(io.DisplaySize - size, ImVec2(0, 0))));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, fade);
    ImGui::SetNextWindowSize(size);
    ImGui::SetNextWindowPos({ std::floor(at.x + std::sin(shake * 25.f) * shake * 10.f), at.y });
    ImGui::Begin("##loader", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
    WindowFrame(dl, wp, ws);
    static const char* NAMES[] = { "memento mori", "the loader", "bnuyware", ">.<" };
    static const char* name = NAMES[rand() % IM_ARRAYSIZE(NAMES)];
    ui::WaveText(dl, { std::floor(wp.x + (ws.x - ImGui::CalcTextSize(name).x) * 0.5f), wp.y + 12.f }, name);
    ImGui::SetCursorScreenPos(wp);
    ImGui::InvisibleButton("##drag", { ws.x - 30.f, 30.f });
    if (ImGui::IsItemActive()) at = ImMax(at + io.MouseDelta, ImVec2(0, 0));
    if (CloseX(dl, wp + ImVec2(ws.x - 28.f, 6.f), 20.f)) PostQuitMessage(0);
    auto turn = [&](int to) { if (page == to) return; page = to; pageT = 0.f; focus = to == 0; };
    if (load < 0.f) {
        static const char* PAGES[] = { "login", "games" };
        const float tw = (ws.x - 24.f) * 0.5f, y = wp.y + 32.f;
        for (int i = 0; i < 2; i++) {
            const ImVec2 a = { wp.x + 12.f + tw * i, y }, ts = ImGui::CalcTextSize(PAGES[i]);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton(PAGES[i], { tw, 22.f })) turn(i);
            const float k = Anim(ImGui::GetItemID(), page == i ? 1.f : ImGui::IsItemHovered() ? 0.5f : 0.f, 14.f);
            dl->AddText({ std::floor(a.x + (tw - ts.x) * 0.5f), a.y + 3.f }, Col(Mix(P[DIM], P[TEXT], k)), PAGES[i]);
        }
        dl->AddRectFilled({ wp.x + 12.f, y + 21.f }, { wp.x + ws.x - 12.f, y + 22.f }, Col(P[BORDER]));
        const float x = wp.x + 12.f + tw * Anim("##loaderTab", (float)page, 14.f);
        dl->AddRectFilled({ x, y + 20.f }, { x + tw, y + 22.f }, Col(P[ACCENT]));
    }
    pageT += (1.f - pageT) * (1.f - std::exp(-9.f * dt));
    const float dy = std::floor((1.f - pageT) * 18.f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * pageT);
    if (load >= 0.f || page == 0) {
        ImGui::BeginDisabled(load >= 0.f);
        PfpButton({ wp.x + ws.x * 0.5f, wp.y + 98.f + dy });
        focus |= g_pfpJob != 0;
        ImGui::EndDisabled();
    }
    const bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    const float w = ImGui::GetContentRegionAvail().x;
    if (load < 0.f && page == 0) {
        ImGui::SetCursorPosY(142.f + dy);
        if (focus && !g_user[0]) { ImGui::SetKeyboardFocusHere(); focus = false; }
        ui::Input("user", g_user, sizeof g_user);
        if (focus) { ImGui::SetKeyboardFocusHere(); focus = false; }
        ui::Input("password", pass, sizeof pass, ImGuiInputTextFlags_Password);
        if (ui::Button("log in", w) || enter) {
            if (g_user[0] && pass[0]) {
                in = true;
                ImGui::ClearActiveID();
                SecureZeroMemory(pass, sizeof pass);
                SaveProfile();
                turn(1);
            } else { shake = 1.f; focus = true; AddNote("type a user and a password"); }
        }
    } else if (load < 0.f) {
        const float rh = 29.f;
        for (int i = 0; i < IM_ARRAYSIZE(GAMES); i++) {
            const Game& g = GAMES[i];
            const ImVec2 a = { wp.x + 12.f, wp.y + 64.f + rh * i + dy }, b = a + ImVec2(ws.x - 24.f, rh - 3.f);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton(g.name, b - a)) g_game = i;
            const ImGuiID id = ImGui::GetItemID();
            const float sel = Anim(id, g_game == i ? 1.f : 0.f, 14.f), k = std::max(sel, 0.5f * Anim(id + 1, ImGui::IsItemHovered() ? 1.f : 0.f, 14.f));
            dl->AddRectFilled(a, b, Col(Mix(P[PANEL], P[FRAME], k)));
            dl->AddRect(a, b, Col(Mix(P[BORDER], P[ACCENT], sel)));
            const ImVec2 t = a + ImVec2(4, 4), ts = ImGui::CalcTextSize(g.tag);
            if (g_gameIcon[i]) dl->AddImage((ImTextureID)(intptr_t)g_gameIcon[i], a + ImVec2(8, 2), a + ImVec2(30, 24), { 0, 0 }, { 1, 1 }, Col({ 1, 1, 1, 0.6f + 0.4f * k }));
            else {
                dl->AddRectFilled(t, t + ImVec2(32, 18), Col(Alpha(g.col, 0.45f + 0.55f * k)));
                dl->AddText({ std::floor(t.x + (32.f - ts.x) * 0.5f), std::floor(t.y + (18.f - ts.y) * 0.5f) }, Col({ 1, 1, 1, 1 }), g.tag);
            }
            dl->AddText({ a.x + 44.f, std::floor((a.y + b.y - ts.y) * 0.5f) }, Col(Mix(P[DIM], P[TEXT], k)), g.name, Typed(g.name));
        }
        ImGui::SetCursorPos({ ImGui::GetStyle().WindowPadding.x, 64.f + rh * IM_ARRAYSIZE(GAMES) + 8.f + dy });
        if (ui::Button("load", w) || enter) {
            if (in && g_user[0]) {
                load = 0.f; pageT = 0.f;
                SaveProfile();
                const int n = IM_ARRAYSIZE(quotes);
                for (int i = 0; i < 3; i++) std::swap(quotes[i], quotes[i + rand() % (n - i)]);
                for (const char* q : quotes) IM_ASSERT(ImGui::CalcTextSize(q).x < ws.x - 20.f && "this quote is too long for the loader");
                done = rand() % IM_ARRAYSIZE(DONE);
            } else { shake = 1.f; turn(0); AddNote("log in first"); }
        }
    } else {
        const float k = std::min(load, 1.f);
        const char* step = k < 1.f ? quotes[(int)(k * 3.f)] : DONE[done];
        std::string hi = std::string("welcome, ") + g_user;
        auto center = [&](const char* s, float y, ImVec4 col) { dl->AddText({ std::floor(wp.x + (ws.x - ImGui::CalcTextSize(s).x) * 0.5f), wp.y + y + dy }, Col(col), s, Typed(s)); };
        center(hi.c_str(), 142.f, P[TEXT]);
        center(GAMES[g_game].name, 158.f, P[ACCENT]);
        center(step, 180.f, P[DIM]);
        ImVec2 a = { wp.x + 20.f, wp.y + 204.f + dy }, b = { wp.x + ws.x - 20.f, a.y + 6.f };
        dl->AddRectFilled(a, b, Col(P[FRAME]));
        float e = k * k * (3.f - 2.f * k);
        if (e > 0.f) Gradient(dl, a, { a.x + (b.x - a.x) * e, b.y }, P[ACCENT]);
        dl->AddRect(a - ImVec2(1, 1), b + ImVec2(1, 1), Col({ 0, 0, 0, 1 }));
    }
    ImGui::PopStyleVar();
    ImGui::End();
    ImGui::PopStyleVar();
}

static void DrawPet(bool show) {
    enum { SIT, WALK, AIR, HELD, INSIDE };
    static int     state = SIT;
    static ImGuiID ledge = 0;
    static float   x = 0.f, goal = 0.f;
    static float   timer = 1.f, face = -1.f;
    static float   t = 0.f, dur = 1.f, height = 0.f, squash = 0.f;
    static ImVec2  from, pos;
    static bool    pressed = false;
    static float   heldFor = 0.f, speed = 0.f;
    static float   tilt = 0.f, tiltV = 0.f;
    static ImVec2  grab;
    static float   grow = 1.f, growFrom = 1.f, growTo = 1.f;
    static bool    intoSlot = false;
    const ImVec2 org = ImGui::GetWindowPos();
    const float  dt = std::min(ImGui::GetIO().DeltaTime, 1.f / 30.f);
    const float  h = 30.f, w = h * (g_petUV.z - g_petUV.x) * g_petW / std::max((g_petUV.w - g_petUV.y) * g_petH, 1.f);
    auto rnd = [](float a, float b) { return a + (b - a) * rand() / RAND_MAX; };
    auto find = [&](ImGuiID id) -> const Ledge* { for (const Ledge& l : g_ledges) if (l.id == id) return &l; return nullptr; };
    auto fit = [&](const Ledge& l, float v) { return std::clamp(v, std::min(w * 0.5f, (l.x1 - l.x0) * 0.5f), std::max(l.x1 - l.x0 - w * 0.5f, (l.x1 - l.x0) * 0.5f)); };
    auto jump = [&](const Ledge& l, float toX) {
        ledge = l.id; x = fit(l, toX); from = pos; t = 0.f; state = AIR;
        intoSlot = false; growFrom = grow; growTo = 1.f;
        ImVec2 d = ImVec2(l.x0 + x, l.y) - org - from;
        float dist = std::sqrt(d.x * d.x + d.y * d.y);
        dur = std::clamp(dist / 380.f, 0.5f, 1.f);
        height = 34.f + dist * 0.12f;
        if (std::fabs(d.x) > 2.f) face = d.x > 0.f ? 1.f : -1.f;
    };

    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const ImGuiID grabId = ImGui::GetID("##petGrab");
    if (pressed && (!show || !ImGui::IsMouseDown(0))) {
        if (ImGui::GetActiveID() == grabId) ImGui::ClearActiveID();
        pressed = false;
        const Ledge* to = nullptr;
        const ImVec2 at = org + pos;
        float best = FLT_MAX;
        for (const Ledge& l : g_ledges) {
            const float dx = at.x - std::clamp(at.x, l.x0, l.x1), dy = (l.y - at.y) * (l.y < at.y - 4.f ? 2.f : 1.f), d = dx * dx + dy * dy;
            if (d < best) { best = d; to = &l; }
        }
        if (state == HELD) {
            state = SIT;
            if (to) { jump(*to, at.x - to->x0); height = 8.f; }
        } else if (const Ledge* l = find(ledge); l && show && state != AIR) jump(*l, x);
    }
    const bool slot = show && g_pet && g_espSlotFrame == ImGui::GetFrameCount();
    const ImVec2 slotFeet = ImVec2((g_espSlotA.x + g_espSlotB.x) * 0.5f, g_espSlotB.y) - org;
    const float slotGrow = (g_espSlotB.y - g_espSlotA.y) / h;
    if (slot && !pressed && state != HELD && state != INSIDE && !intoSlot) {
        from = pos; t = 0.f; state = AIR; intoSlot = true; growFrom = grow; growTo = slotGrow;
        const ImVec2 d = slotFeet - from;
        face = d.x > 2.f ? 1.f : -1.f;
        const float dist = std::sqrt(d.x * d.x + d.y * d.y);
        dur = std::clamp(dist / 380.f, 0.5f, 1.f); height = 34.f + dist * 0.12f;
        g_petSlot = 1;
    }
    if (!slot && (state == INSIDE || intoSlot)) {
        g_petSlot = 0; intoSlot = false; state = SIT;
        if (!g_ledges.empty()) { const Ledge& l = g_ledges[rand() % g_ledges.size()]; jump(l, rnd(0.f, l.x1 - l.x0)); }
        else grow = 1.f;
    }
    const bool wasHot = g_petHot;
    g_petHot = false;
    float size = Anim("##petSize", show && (!g_ledges.empty() || state == HELD || slot) ? 1.f : 0.f, 14.f) * (1.f + 0.25f * Anim("##petHeld", state == HELD ? 1.f : 0.f, 14.f));
    if (!g_pet || size < 0.01f) return;
    const Ledge* on = find(ledge);
    const bool walks = state != HELD && state != INSIDE && !intoSlot;
    if (!on && !g_ledges.empty() && walks) {
        const Ledge& l = g_ledges[rand() % g_ledges.size()];
        if (!ledge) pos = ImVec2(l.x0 + 40.f, l.y) - org;
        jump(l, rnd(0.f, l.x1 - l.x0));
        on = &l;
    }
    if (!on && walks) return;
    if (state == INSIDE) { pos = slotFeet; grow = growTo = slotGrow; return; }

    speed += (ImGui::GetIO().MouseDelta.x / std::max(ImGui::GetIO().DeltaTime, 0.001f) - speed) * (1.f - std::exp(-14.f * dt));
    tiltV += ((state == HELD ? std::clamp(speed * 0.0016f, -1.1f, 1.1f) - tilt : -tilt) * 170.f - tiltV * 11.f) * dt;
    tilt += tiltV * dt;
    float angle = 0.f, hop = 0.f;
    squash = std::max(0.f, squash - dt / 0.18f);
    if (state == HELD) {
        if (std::fabs(speed) > 60.f) face = speed > 0.f ? 1.f : -1.f;
        grab = grab * std::exp(-16.f * dt);
        const float sh = h * size;
        pos = mouse + grab + ImVec2(-std::sin(tilt), std::cos(tilt)) * sh * 0.32f + ImVec2(0, sh * 0.5f) - org;
    } else if (state == AIR) {
        t = std::min(t + dt / dur, 1.f);
        if (intoSlot) growTo = slotGrow;
        pos = PetArc(from, intoSlot ? slotFeet : ImVec2(on->x0 + fit(*on, x), on->y) - org, height, t);
        grow = growFrom + (growTo - growFrom) * t * t * (3.f - 2.f * t);
        angle = (t - 0.5f) * 0.5f * face * (intoSlot ? std::min(1.f, (1.f - t) * 4.f) : 1.f);
        if (t >= 1.f && intoSlot) { state = INSIDE; intoSlot = false; g_petSlot = 2; angle = 0.f; face = -1.f; }
        else if (t >= 1.f) { state = SIT; squash = 1.f; timer = rnd(0.6f, 2.f); }
    } else {
        x = fit(*on, x);
        if (state == WALK) {
            goal = fit(*on, goal);
            float d = goal - x, step = 45.f * dt;
            if (std::fabs(d) <= step) { x = goal; state = SIT; timer = rnd(0.5f, 2.5f); }
            else { face = d > 0.f ? 1.f : -1.f; x += face * step; t += dt; }
            hop = std::fabs(std::sin(t * 11.f)) * 4.f;
            angle = std::cos(t * 22.f) * 0.08f * face;
        } else if ((timer -= dt) <= 0.f) {
            const int what = rand() % 10;
            const Ledge& other = g_ledges[rand() % g_ledges.size()];
            timer = rnd(0.5f, 2.f);
            pos = ImVec2(on->x0 + x, on->y) - org;
            if (what < 4) { goal = rnd(0.f, on->x1 - on->x0); t = 0.f; state = WALK; }
            else if (what < 8) jump(other, rnd(0.f, other.x1 - other.x0));
            else face = -face;
        }
        if (state != AIR) pos = ImVec2(on->x0 + x, on->y) - org;
    }

    angle += tilt;
    const float look = state == AIR && intoSlot && face > 0.f ? std::cos(3.14159f * std::clamp((t - 0.7f) / 0.3f, 0.f, 1.f)) : face;
    const float sw = w * size * grow * std::max(std::fabs(look), 0.05f) * (1.f + 0.25f * squash), sh = h * size * grow * (1.f - 0.25f * squash), cs = std::cos(angle), sn = std::sin(angle);
    const ImVec2 mid = org + pos - ImVec2(0, sh * 0.5f + hop);
    auto corner = [&](float cx, float cy) { ImVec2 d = { cx * sw * 0.5f, cy * sh * 0.5f }; return mid + ImVec2(d.x * cs - d.y * sn, d.x * sn + d.y * cs); };
    const float u0 = look < 0.f ? g_petUV.x : g_petUV.z, u1 = look < 0.f ? g_petUV.z : g_petUV.x;
    ImGui::SetCursorScreenPos(org + ImGui::GetStyle().WindowPadding);
    ImGui::BeginChild("##pet", { 8, 8 }, ImGuiChildFlags_None, ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
    ImDrawList* dl = state == HELD || state == AIR ? ImGui::GetForegroundDrawList() : ImGui::GetWindowDrawList();
    dl->PushClipRectFullScreen();
    dl->AddImageQuad((ImTextureID)(intptr_t)g_pet, corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1),
        { u0, g_petUV.y }, { u1, g_petUV.y }, { u1, g_petUV.w }, { u0, g_petUV.w }, Col({ 1, 1, 1, 1 }));
    dl->PopClipRect();
    ImGui::EndChild();
    if (pressed) {
        ImGui::KeepAliveID(grabId);
        heldFor += dt;
        if (state != HELD && (ImGui::IsMouseDragging(0, 4.f) || heldFor > 0.2f)) { state = HELD; squash = 0.f; grab = mid - mouse - ImVec2(0, sh * 0.32f); }
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        return;
    }
    const ImGuiWindow* over = ImGui::GetCurrentContext()->HoveredWindow;
    g_petHot = show && !intoSlot && !g_overResults && !ImGui::IsAnyItemActive() && (!over || over->RootWindow == ImGui::GetCurrentWindow()) && ImGui::IsMouseHoveringRect(mid - ImVec2(sw, sh) * 0.5f, mid + ImVec2(sw, sh) * 0.5f, false);
    if (!g_petHot) return;
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (ImGui::IsMouseClicked(0) && (wasHot || !ImGui::IsAnyItemHovered())) {
        pressed = true; heldFor = speed = 0.f;
        ImGui::SetActiveID(grabId, ImGui::GetCurrentWindow());
    }
}

static void DrawMenu() {
    ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsKeyPressed(ImGuiKey_Insert, false)) c.menuOpen = !c.menuOpen;
    const float dt = std::min(io.DeltaTime, 1.f / 30.f);
    if (c.menuOpen || g_type <= 0.f) g_genie = std::clamp(g_genie + (c.menuOpen ? GenieDt() : -GenieDt()) / GENIE_TIME, 0.f, 1.f);
    if (!c.menuOpen) g_type = std::max(0.f, g_type - dt / UNTYPE_TIME);
    else if (g_genie > 0.7f) g_type = std::min(1.f, g_type + dt / TYPE_TIME);
    if (g_genie <= 0.f) return;
    const bool moving = g_genie < 1.f || !c.menuOpen;
    if (moving && !c.menuOpen) { ImGui::ClosePopupsExceptModals(); ImGui::ClearActiveID(); }

    static int    tab = 0;
    static float  tabT = 1.f;
    static bool   showResults = false;
    static ImVec2 resMin, resMax;
    g_flashT = std::max(0.f, g_flashT - io.DeltaTime);

    ImGui::BeginDisabled(moving);
    ImGui::SetNextWindowSize({ 600, 640 }, ImGuiCond_Once);
    ImGui::SetNextWindowPos({ 80, 80 }, ImGuiCond_Once);
    ImGui::SetNextWindowSizeConstraints({ 480, 360 }, { 4096, 4096 });
    ImGui::Begin("##menu", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoCollapse | (moving ? ImGuiWindowFlags_NoInputs : 0)
        | (io.MousePos.y < g_menuMin.y + 7.f + g_headerH ? 0 : ImGuiWindowFlags_NoMove));
    ImGui::BringWindowToDisplayBack(ImGui::GetCurrentWindow());
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImGuiStyle& st = ImGui::GetStyle();
    ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();

    g_menuMin = wp - ImVec2(7, 7); g_menuMax = wp + ws + ImVec2(7, 7);
    { static float lastX = wp.x; UpdateJelly(ImGui::GetCurrentContext()->MovingWindow == ImGui::GetCurrentWindow() ? wp.x - lastX : 0.f); lastX = wp.x; }
    {
        static ImVec2 last = wp;
        static float lastJ = g_jelly;
        g_blur = c.motionBlur ? ImLerp(g_blur, wp - last, 0.5f) : ImVec2();
        g_blurJ = c.motionBlur ? ImLerp(g_blurJ, g_jelly - lastJ, 0.5f) : 0.f;
        lastJ = g_jelly;
        if (ImLengthSqr(g_blur) + g_blurJ * g_blurJ < 0.25f) { g_blur = {}; g_blurJ = 0.f; }
        last = wp;
    }
    if (c.shadow) {
        const int N = 12;
        const ImVec2 o = { c.shadowX, c.shadowY };
        const float a = c.shadowOpacity / 100.f * g_genie * g_genie * 2.f / N;
        ImDrawList* bl = ImGui::GetBackgroundDrawList();
        bl->ChannelsSetCurrent(0);
        const ImU32 col = Col({ c.shadowCol[0], c.shadowCol[1], c.shadowCol[2], a });
        const float h = std::max(1.f, g_menuMax.y - g_menuMin.y);
        for (int i = N; i >= 1; i--) {
            const float e = c.shadowSize * i / N;
            bl->PathRect(g_menuMin + o - ImVec2(e, e), g_menuMax + o + ImVec2(e, e), e);
            if (g_jelly == 0.f) { bl->PathFillConvex(col); continue; }
            ImVector<ImVec2> outline; outline.swap(bl->_Path);
            for (int k = 0; k < outline.Size; k++) {
                const ImVec2 p = outline[k], q = outline[(k + 1) % outline.Size];
                const int steps = std::max(1, (int)(std::fabs(q.y - p.y) / 16.f));
                for (int s = 0; s < steps; s++) {
                    ImVec2 t = ImLerp(p, q, (float)s / steps);
                    const float v = ImClamp((t.y - o.y - g_menuMin.y) / h, 0.f, 1.f);
                    t.x += g_jelly * JellyBend(v);
                    bl->_Path.push_back(t);
                }
            }
            bl->PathFillConcave(col);
        }
        bl->ChannelsSetCurrent(1);
    }

    WindowFrame(dl, wp, ws);
    {
        ImVec2 br = wp + ws;
        float gh = Anim("##grip", ImGui::IsMouseHoveringRect(br - ImVec2(16, 16), br, false) ? 1.f : 0.f, 16.f);
        ImU32 gc = Col(Mix(P[BORDER], P[ACCENT], gh));
        dl->AddLine({ br.x - 4.f, br.y - 9.f }, { br.x - 4.f, br.y - 3.f }, gc);
        dl->AddLine({ br.x - 9.f, br.y - 4.f }, { br.x - 3.f, br.y - 4.f }, gc);
    }

    ImVec2 searchMin, searchMax;
    bool searchActive, searchHovered;
    {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, { 6, 1 });
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 3.f);
        ImVec2 tp = ImGui::GetCursorScreenPos();
        ImVec2 ts = ImGui::CalcTextSize(c.title);
        ui::WaveText(dl, { tp.x, tp.y + (ImGui::GetFrameHeight() - ts.y) * 0.5f }, c.title);
        ImGui::Dummy({ ts.x, ImGui::GetFrameHeight() });

        float xs = ImGui::GetFrameHeight();
        {
            const std::string full = std::string("| ") + GAMES[g_game].name, tag = std::string("| ") + GAMES[g_game].tag;
            const float x = tp.x + ts.x + 8.f, end = wp.x + ws.x - st.WindowPadding.x - xs - 196.f;
            const std::string& game = x + ImGui::CalcTextSize(full.c_str()).x <= end ? full : tag;
            if (x + ImGui::CalcTextSize(game.c_str()).x <= end)
                dl->AddText({ x, std::floor(tp.y + (xs - ts.y) * 0.5f) }, Col(P[DIM]), game.c_str(), Typed(game.c_str()));
        }
        ImGui::SameLine(ws.x - st.WindowPadding.x - xs - 8.f - 180.f);
        ImGui::SetNextItemWidth(180);
        if (ImGui::InputTextWithHint("##search", "search", g_search, sizeof g_search)) showResults = true;
        searchMin = ImGui::GetItemRectMin(); searchMax = ImGui::GetItemRectMax();
        searchActive = ImGui::IsItemActive(); searchHovered = ImGui::IsItemHovered();
        if (searchActive && g_search[0]) showResults = true;

        ImGui::SameLine(ws.x - st.WindowPadding.x - xs);
        if (CloseX(dl, ImGui::GetCursorScreenPos(), xs)) PostQuitMessage(0);
        ImGui::PopStyleVar();
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 3.f);
    }

    g_hits.clear();
    if (g_search[0]) {
        g_collect = true;
        for (int t = 0; t < TAB_N; t++) DrawBoxes(t, 0.f);
        g_collect = false;
    }
    bool resultsUp = showResults && g_search[0] && !moving;
    g_overResults = resultsUp && ImGui::IsMouseHoveringRect(resMin, resMax, false);
    ImGui::BeginDisabled(g_overResults || (g_petHot && !ImGui::IsAnyItemActive()));

    {
        const float th = 25.f, w = ws.x - 14.f;
        ImVec2 start = { wp.x + 7.f, ImGui::GetCursorScreenPos().y }, end = start + ImVec2(w, th);
        g_headerH = start.y - wp.y;
        const float bottom = wp.y + ws.y - 7.f;
        if (!TabFits(tab)) tab = TAB_N - 1;
        for (int t = 0; t < TAB_N; t++) for (int s = 0; s < 3 && !SubFits(t, g_sub[t]); s++) if (SubFits(t, s)) g_sub[t] = s;
        int vis[TAB_N], nv = 0, pos = 0;
        for (int t = 0; t < TAB_N; t++) if (TabFits(t)) { if (t == tab) pos = nv; vis[nv++] = t; }
        auto edge = [&](float i) { return std::floor(start.x + (w - 1.f) * i / nv); };
        float at = Anim("##tabbar", (float)pos, 14.f), x0 = edge(at), x1 = edge(at + 1.f) + 1.f;
        ImU32 line = Col(P[BORDER]);
        Gradient(dl, start, end, Mix(P[PANEL], P[FRAME], 0.5f));
        dl->AddRectFilled({ x0, start.y }, { x1, end.y }, Col(P[BG]));
        dl->AddRectFilled(start, { end.x, start.y + 1.f }, line);
        for (int j = 0; j < nv; j++) {
            const int i = vis[j];
            ImVec2 a = { edge((float)j), start.y }, b = { edge(j + 1.f), end.y };
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton(TABS[i], b - a) && tab != i) { tab = i; tabT = 0.f; }
            ImGuiID id = ImGui::GetItemID();
            float sel = Anim(id, tab == i ? 1.f : 0.f, 14.f), hov = Anim(id + 1, ImGui::IsItemHovered() ? 1.f : 0.f, 14.f);
            if (j) dl->AddRectFilled(a, { a.x + 1.f, b.y }, line);
            ImVec2 ts = g_bold->CalcTextSizeA(g_bold->FontSize, FLT_MAX, 0.f, TABS[i]);
            ImVec2 tp = { std::floor((a.x + b.x - ts.x) * 0.5f), std::floor(a.y + (th - ts.y) * 0.5f - sel) };
            dl->AddText(g_bold, g_bold->FontSize, tp, Col(Mix(P[DIM], P[TEXT], std::max(sel, hov * 0.6f))), TABS[i], Typed(TABS[i]));
        }
        dl->AddRectFilled({ start.x, end.y - 1.f }, { x0 + 1.f, end.y }, line);
        dl->AddRectFilled({ x1 - 1.f, end.y - 1.f }, end, line);
        dl->AddRectFilled({ x0, start.y }, { x0 + 1.f, end.y }, line);
        dl->AddRectFilled({ x1 - 1.f, start.y }, { x1, end.y }, line);
        dl->AddRectFilledMultiColor({ x0, start.y - 1.f }, { x1, start.y + 1.f }, Col(P[ACCENT]), Col(Mix(P[ACCENT], P[TEXT], 0.4f)), Col(Mix(P[ACCENT], P[TEXT], 0.4f)), Col(P[ACCENT]));
        dl->AddRectFilled({ start.x, start.y }, { start.x + 1.f, bottom }, line);
        dl->AddRectFilled({ end.x - 1.f, start.y }, { end.x, bottom }, line);
        dl->AddRectFilled({ start.x, bottom - 1.f }, { end.x, bottom }, line);

        int vs[3], subs = 0;
        for (int s = 0; s < 3 && SUBS[tab][s].name; s++) if (SubFits(tab, s)) vs[subs++] = s;
        const float sh = 22.f, open = Anim("##subRow", subs ? 1.f : 0.f, 14.f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, st.Alpha * open);
        for (int j = 0; j < subs; j++) {
            const int i = vs[j];
            float cw = (w - 2.f) / subs;
            ImVec2 a = { std::floor(start.x + 1.f + cw * j), end.y + 2.f };
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(tab);
            if (ImGui::InvisibleButton(SUBS[tab][i].name, { cw, sh }) && g_sub[tab] != i) { g_sub[tab] = i; tabT = 0.f; }
            ImGui::PopID();
            ImGuiID id = ImGui::GetItemID();
            float k = std::max(Anim(id, g_sub[tab] == i ? 1.f : 0.f, 14.f), 0.5f * Anim(id + 1, ImGui::IsItemHovered() ? 1.f : 0.f, 14.f));
            ImFont* fnt = g_sub[tab] == i ? g_bold : ImGui::GetFont();
            ImVec2 ts = fnt->CalcTextSizeA(fnt->FontSize, FLT_MAX, 0.f, SUBS[tab][i].name);
            float x = std::floor(a.x + (cw - ts.x - 20.f) * 0.5f), cy = a.y + sh * 0.5f;
            ui::Icon(dl, { x + 7.f, cy }, SUBS[tab][i].icon, Col(Mix(P[DIM], P[ACCENT], k)));
            dl->AddText(fnt, fnt->FontSize, { x + 20.f, std::floor(cy - ts.y * 0.5f) }, Col(Mix(P[DIM], P[TEXT], k)), SUBS[tab][i].name, Typed(SUBS[tab][i].name));
        }
        ImGui::PopStyleVar();
        ImGui::SetCursorScreenPos({ wp.x + st.WindowPadding.x, end.y + 6.f + std::floor((sh - 2.f) * open) });
    }

    tabT += (1.f - tabT) * (1.f - std::exp(-10.f * io.DeltaTime));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, st.Alpha * tabT);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (1.f - tabT) * 14.f);
    ImGui::BeginChild("##content", { 0, 0 }, ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);
    g_contentMin = ImGui::GetWindowDrawList()->GetClipRectMin();
    g_contentMax = ImGui::GetWindowDrawList()->GetClipRectMax();
    {
        static float target = 0.f, last = 0.f;
        float cur = ImGui::GetScrollY(), maxY = ImGui::GetScrollMaxY();
        if (std::fabs(cur - last) > 0.5f) target = cur;
        if (io.MouseWheel != 0.f && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_NoPopupHierarchy))
            target -= io.MouseWheel * 70.f;
        target = std::clamp(target, 0.f, maxY);
        float next = cur + (target - cur) * (1.f - std::exp(-14.f * io.DeltaTime));
        if (std::fabs(target - next) < 0.5f) next = target;
        if (next != cur) ImGui::SetScrollY(next);
        last = next;
    }
    float colW = (ImGui::GetContentRegionAvail().x - st.ItemSpacing.x) * 0.5f;
    DrawBoxes(tab, colW);
    if (ImGuiWindow* cw = ImGui::GetCurrentWindow(); cw->ScrollbarY) {
        ImRect r = ImGui::GetWindowScrollbarRect(cw, ImGuiAxis_Y);
        ImGuiID sid = ImGui::GetWindowScrollbarID(cw, ImGuiAxis_Y);
        bool active = ImGui::GetActiveID() == sid;
        float k = Anim(sid, active ? 1.f : ImGui::IsMouseHoveringRect(r.Min, r.Max, false) ? 0.6f : 0.f, 14.f);
        float view = cw->InnerRect.GetHeight(), maxY = std::max(ImGui::GetScrollMaxY(), 1.f);
        float gh = std::max(r.GetHeight() * view / (view + maxY), ImGui::GetStyle().GrabMinSize);
        float gy = r.Min.y + (r.GetHeight() - gh) * std::clamp(ImGui::GetScrollY() / maxY, 0.f, 1.f);
        float bw = 2.f + 2.f * k, x1 = r.Max.x - 2.f, x0 = x1 - bw;
        ImDrawList* sdl = ImGui::GetWindowDrawList();
        sdl->PushClipRect(r.Min, r.Max, false);
        sdl->AddRectFilled({ x0, r.Min.y }, { x1, r.Max.y }, Col(Alpha(P[FRAME], 0.4f + 0.6f * k)));
        sdl->AddRectFilled({ x0, gy }, { x1, gy + gh }, Col(Mix(P[BORDER], P[ACCENT], k)));
        sdl->PopClipRect();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::EndDisabled();

    if (g_menuMin.y > 34.f) g_ledges.push_back({ ImGui::GetID("##menuTop"), g_menuMin.x, g_menuMax.x, g_menuMin.y });
    DrawPet(c.companion && !moving);
    g_ledges.clear();

    float ra = Anim("##resA", resultsUp ? 1.f : 0.f, 16.f);
    resMin = resMax = { 0, 0 };
    if (ra > 0.01f && g_search[0]) {
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        const int   shown = std::min((int)g_hits.size(), 12);
        const float rowH = ImGui::GetTextLineHeight() + 8.f, rw = 300.f;
        ImVec2 p = { searchMax.x - rw, searchMax.y + 4.f - (1.f - ra) * 6.f };
        resMin = p; resMax = p + ImVec2(rw, std::max(shown, 1) * rowH + 6.f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, st.Alpha * ra);
        Panel(fg, resMin, resMax);
        if (!shown) fg->AddText(p + ImVec2(8, 7), Col(P[DIM]), "no results");
        for (int i = 0; i < shown; i++) {
            const SearchHit& hit = g_hits[i];
            ImVec2 r0 = p + ImVec2(0, 4.f + i * rowH), r1 = r0 + ImVec2(rw, rowH);
            bool hov = resultsUp && ImGui::IsMouseHoveringRect(r0, r1, false);
            float h = Anim(ImGui::GetID("##res") + i, hov ? 1.f : 0.f, 18.f);
            fg->AddRectFilled(r0 + ImVec2(1, 0), r1 - ImVec2(1, 0), Col(Alpha(P[FRAME], h)));
            fg->AddRectFilled(r0 + ImVec2(1, 0), { r0.x + 1.f + 2.f * h, r1.y }, Col(P[ACCENT]));
            fg->AddText(r0 + ImVec2(8.f + 3.f * h, 4.f), Col(Mix(P[TEXT], P[ACCENT], h * 0.5f)), hit.label.c_str());
            std::string path = (hit.label == hit.box) ? std::string(TABS[hit.tab]) : std::string(TABS[hit.tab]) + " > " + hit.box;
            ImVec2 pts = ImGui::CalcTextSize(path.c_str());
            fg->AddText({ r1.x - pts.x - 8.f, r0.y + 4.f }, Col(P[DIM]), path.c_str());
            if (hov && ImGui::IsMouseClicked(0)) {
                if (g_sub[hit.tab] != hit.sub) { g_sub[hit.tab] = hit.sub; tabT = 0.f; }
                c.folded &= ~hit.folds;
                if (tab != hit.tab) { tab = hit.tab; tabT = 0.f; }
                g_flashBox = hit.box; g_flashT = FLASH_TIME; g_scrollToFlash = true; g_openGear = hit.gear;
                showResults = false;
            }
        }
        ImGui::PopStyleVar();
        if (ImGui::IsMouseClicked(0) && !searchHovered && !ImGui::IsMouseHoveringRect(resMin, resMax, false)) showResults = false;
    }

    ImGui::End();
    ImGui::EndDisabled();
}

static ID3D11Device*           g_device = nullptr;
static ID3D11DeviceContext*    g_ctx = nullptr;
static IDXGISwapChain*         g_swap = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;
static UINT g_resizeW = 0, g_resizeH = 0;

static ID3D11ShaderResourceView* LoadTexture(const wchar_t* path, int* outW, int* outH, ImVec4* opaqueUV = nullptr, UINT fit = 0) {
    IWICImagingFactory* fac = nullptr; IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* frame = nullptr; IWICFormatConverter* conv = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    UINT w = 0, h = 0;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac));
    if (SUCCEEDED(hr)) hr = fac->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec);
    if (SUCCEEDED(hr)) hr = dec->GetFrame(0, &frame);
    if (SUCCEEDED(hr)) hr = fac->CreateFormatConverter(&conv);
    if (SUCCEEDED(hr)) hr = conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr)) hr = conv->GetSize(&w, &h);
    IWICBitmapSource* src = conv; IWICBitmapClipper* clip = nullptr; IWICBitmapScaler* scale = nullptr; IWICFormatConverter* rgba = nullptr;
    if (SUCCEEDED(hr) && fit) {
        const int side = (int)std::min(w, h);
        WICRect mid = { ((int)w - side) / 2, ((int)h - side) / 2, side, side };
        hr = fac->CreateBitmapClipper(&clip);
        if (SUCCEEDED(hr)) hr = clip->Initialize(conv, &mid);
        if (SUCCEEDED(hr)) hr = fac->CreateBitmapScaler(&scale);
        if (SUCCEEDED(hr)) hr = scale->Initialize(clip, fit, fit, WICBitmapInterpolationModeFant);
        if (SUCCEEDED(hr)) hr = fac->CreateFormatConverter(&rgba);
        if (SUCCEEDED(hr)) hr = rgba->Initialize(scale, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
        src = rgba; w = h = fit;
    }
    std::vector<BYTE> px;
    if (SUCCEEDED(hr)) { px.resize((size_t)w * h * 4); hr = src->CopyPixels(nullptr, w * 4, (UINT)px.size(), px.data()); }
    if (SUCCEEDED(hr) && opaqueUV) {
        UINT x0 = w, y0 = h, x1 = 0, y1 = 0;
        for (UINT y = 0; y < h; y++)
            for (UINT x = 0; x < w; x++)
                if (px[((size_t)y * w + x) * 4 + 3] > 8) { x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y); }
        if (x0 <= x1) *opaqueUV = { (float)x0 / w, (float)y0 / h, (float)(x1 + 1) / w, (float)(y1 + 1) / h };
    }
    if (SUCCEEDED(hr)) {
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = w; d.Height = h; d.MipLevels = 1; d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sub = { px.data(), w * 4, 0 };
        ID3D11Texture2D* tex = nullptr;
        hr = g_device->CreateTexture2D(&d, &sub, &tex);
        if (SUCCEEDED(hr)) {
            D3D11_SHADER_RESOURCE_VIEW_DESC sv = {};
            sv.Format = d.Format; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sv.Texture2D.MipLevels = 1;
            hr = g_device->CreateShaderResourceView(tex, &sv, &srv);
            tex->Release();
        }
    }
    if (rgba) rgba->Release();
    if (scale) scale->Release();
    if (clip) clip->Release();
    if (conv) conv->Release();
    if (frame) frame->Release();
    if (dec) dec->Release();
    if (fac) fac->Release();
    if (SUCCEEDED(hr)) { *outW = (int)w; *outH = (int)h; }
    return SUCCEEDED(hr) ? srv : nullptr;
}

static bool SetPfp(const std::wstring& path) {
    int w, h;
    ID3D11ShaderResourceView* big = LoadTexture(path.c_str(), &w, &h, nullptr, 64);
    ID3D11ShaderResourceView* small_ = big ? LoadTexture(path.c_str(), &w, &h, nullptr, 20) : nullptr;
    if (!small_) { if (big) big->Release(); return false; }
    for (auto* t : g_pfp) if (t) t->Release();
    g_pfp[0] = big; g_pfp[1] = small_;
    return true;
}
static void LoadPfp() { if (!SetPfp(g_exeDir + L"pfp")) SetPfp(g_exeDir + L"bnuy.png"); }

static void DoPfpJob(HWND hwnd) {
    if (g_pfpJob == 2) { DeleteFileW((g_exeDir + L"pfp").c_str()); LoadPfp(); }
    if (g_pfpJob == 1) {
        wchar_t file[MAX_PATH] = L"";
        OPENFILENAMEW o = { sizeof o };
        o.hwndOwner = hwnd; o.lpstrFile = file; o.nMaxFile = MAX_PATH;
        o.lpstrFilter = L"Pictures\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.webp\0";
        o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
        if (GetOpenFileNameW(&o)) {
            if (!SetPfp(file)) AddNote("could not open that picture");
            else if (!CopyFileW(file, (g_exeDir + L"pfp").c_str(), FALSE)) AddNote("picture set, but it could not be saved");
        }
    }
    g_pfpJob = 0;
}

static void CreateRenderTarget() {
    ID3D11Texture2D* back = nullptr;
    g_swap->GetBuffer(0, IID_PPV_ARGS(&back));
    g_device->CreateRenderTargetView(back, nullptr, &g_rtv);
    back->Release();
}
static void CleanupRenderTarget() { if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; } }

struct GenieTex {
    ID3D11RenderTargetView*   rtv = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    UINT w = 0, h = 0;
    void Free() {
        if (rtv) { rtv->Release(); rtv = nullptr; }
        if (srv) { srv->Release(); srv = nullptr; }
    }
    bool Fit(ImVec2 size) {
        if (srv && w == (UINT)size.x && h == (UINT)size.y) return true;
        Free();
        w = (UINT)size.x; h = (UINT)size.y;
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = w; d.Height = h; d.MipLevels = 1; d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        ID3D11Texture2D* tex = nullptr;
        if (FAILED(g_device->CreateTexture2D(&d, nullptr, &tex))) return false;
        bool ok = SUCCEEDED(g_device->CreateRenderTargetView(tex, nullptr, &rtv)) && SUCCEEDED(g_device->CreateShaderResourceView(tex, nullptr, &srv));
        tex->Release();
        if (!ok) Free();
        return ok;
    }
    void Draw(ImDrawData* dd) {
        const float none[4] = {};
        g_ctx->OMSetRenderTargets(1, &rtv, nullptr);
        g_ctx->ClearRenderTargetView(rtv, none);
        ImGui_ImplDX11_RenderDrawData(dd);
    }
};
static GenieTex g_menuTex, g_hudTex;
struct PopupGenie { ImGuiWindow* win = nullptr; float t = 0.f; bool open = false; ImVec2 mn, mx, from; GenieTex tex; };
static PopupGenie g_popups[3];
static const float POPUP_TIME = 0.32f;

static ID3D11BlendState* g_picBlend = nullptr;
static void UsePicBlend(const ImDrawList*, const ImDrawCmd*) {
    if (!g_picBlend) {
        D3D11_BLEND_DESC d = {};
        auto& t = d.RenderTarget[0];
        t.BlendEnable = TRUE; t.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        t.SrcBlend = t.SrcBlendAlpha = D3D11_BLEND_ONE; t.DestBlend = t.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        t.BlendOp = t.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        if (FAILED(g_device->CreateBlendState(&d, &g_picBlend))) return;
    }
    g_ctx->OMSetBlendState(g_picBlend, nullptr, 0xffffffff);
}

static void GenieMesh(ImDrawList* mesh, const GenieTex& tex, ImVec2 mn, ImVec2 mx, ImVec2 target, float shown, int dir, bool dot = false, float lag = 0.f, ImVec2 shift = {}, float alpha = 1.f, bool keep = false) {
    const ImVec2 screen = { (float)tex.w, (float)tex.h }, p = Turn(dir, mn), q = Turn(dir, mx), a = ImMin(p, q), b = ImMax(p, q), to = Turn(dir, target);
    if (!keep) mesh->_ResetForNewFrame();
    mesh->PushClipRect({ 0, 0 }, screen);
    mesh->PushTextureID((ImTextureID)(intptr_t)tex.srv);
    const int ROWS = 80;
    const int fade = (int)(255.f * alpha * std::min(1.f, shown / (dot ? 0.04f : 0.12f)));
    const ImU32 col = IM_COL32(fade, fade, fade, fade);
    mesh->AddCallback(UsePicBlend, nullptr);
    mesh->PrimReserve(ROWS * 6, (ROWS + 1) * 2);
    const unsigned base = mesh->_VtxCurrentIdx;
    for (int i = 0; i <= ROWS; i++) {
        const float v = (float)i / ROWS, y = a.y + (b.y - a.y) * v;
        ImVec2 l, r;
        if (dot) DotRow(a, b, to, shown, v, &l, &r); else GenieRow(a, b, to, 1.f - shown, v, &l, &r);
        l.x += lag * JellyBend(v); r.x += lag * JellyBend(v);
        mesh->PrimWriteVtx(TurnBack(dir, l) + shift, TurnBack(dir, { a.x, y }) / screen, col);
        mesh->PrimWriteVtx(TurnBack(dir, r) + shift, TurnBack(dir, { b.x, y }) / screen, col);
    }
    for (int i = 0; i < ROWS; i++)
        for (int k : { 0, 1, 3, 0, 3, 2 }) mesh->PrimWriteIdx((ImDrawIdx)(base + i * 2 + k));
    mesh->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
}

static bool RenderGenie(ImDrawData* dd) {
    if (dd->DisplaySize.x < 1.f || dd->DisplaySize.y < 1.f) return false;
    ImDrawList* bg = ImGui::GetBackgroundDrawList(); ImDrawList* fg = ImGui::GetForegroundDrawList();
    auto start = [&](ImDrawData& t) { t.Valid = true; t.DisplayPos = dd->DisplayPos; t.DisplaySize = dd->DisplaySize; t.FramebufferScale = dd->FramebufferScale; t.OwnerViewport = dd->OwnerViewport; };
    auto widget = [](const ImDrawList* l) { for (int i = 0; i < HUD_NOTES; i++) if (g_hudWin[i] && g_hudWin[i]->DrawList == l) return i; return -1; };
    const bool menuMoves = g_genie > 0.f && (g_genie < 1.f || g_jelly != 0.f || g_blur.x != 0.f || g_blur.y != 0.f || g_blurJ != 0.f) && g_menuTex.Fit(dd->DisplaySize);

    for (PopupGenie& g : g_popups) g.open = false;
    for (const ImGuiPopupData& pop : ImGui::GetCurrentContext()->OpenPopupStack) {
        ImGuiWindow* w = pop.Window;
        if (!w || (w->Flags & ImGuiWindowFlags_NoScrollbar) || !strncmp(w->Name, "##Combo", 7) || !dd->CmdLists.contains(w->DrawList)) continue;
        PopupGenie* g = nullptr;
        for (PopupGenie& o : g_popups) if (o.win == w) g = &o;
        if (!g) for (PopupGenie& o : g_popups) if (!o.open && (!g || o.t < g->t)) g = &o;
        if (!g || !g->tex.Fit(dd->DisplaySize)) continue;
        if (g->win != w) { g->win = w; g->t = 0.f; }
        g->open = true;
        g->mn = w->Pos; g->mx = w->Pos + w->Size;
        g->from = { w->StateStorage.GetFloat(GENIE_X, pop.OpenMousePos.x), w->StateStorage.GetFloat(GENIE_Y, pop.OpenMousePos.y) };
        ImDrawData one; start(one);
        one.AddDrawList(w->DrawList);
        g->tex.Draw(&one);
    }
    bool any = menuMoves;
    for (PopupGenie& g : g_popups) {
        g.t = std::clamp(g.t + (g.open ? GenieDt() : -GenieDt()) / POPUP_TIME, 0.f, 1.f);
        any |= g.t > 0.f && g.t < 1.f;
    }
    for (int i = 0; i < HUD_NOTES; i++) any |= HudMoving(i);
    if (menuMoves) {
        ImDrawData menu; start(menu);
        for (ImDrawList* l : dd->CmdLists) if (l != bg && l != fg && widget(l) < 0) menu.AddDrawList(l);
        g_menuTex.Draw(&menu);
    }
    g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
    if (!any) return false;

    ImDrawList mesh(ImGui::GetDrawListSharedData()), m0(ImGui::GetDrawListSharedData()), m1(ImGui::GetDrawListSharedData()), m2(ImGui::GetDrawListSharedData());
    ImDrawList* bent[] = { &m0, &m1, &m2 };
    static_assert(IM_ARRAYSIZE(g_popups) == IM_ARRAYSIZE(bent), "one mesh per popup");
    for (int i = 0; i < 3; i++) {
        const PopupGenie& g = g_popups[i];
        if (g.t > 0.f && g.t < 1.f) GenieMesh(bent[i], g.tex, g.mn, g.mx, g.from, g.t, GenieDir(g.mn, g.mx, g.from));
    }
    ImDrawData out; start(out);
    for (ImDrawList* l : dd->CmdLists) if (l == bg) out.AddDrawList(l);
    if (menuMoves) {
        const ImVec2 to = { dd->DisplaySize.x * 0.5f, dd->DisplaySize.y };
        const int n = (int)c.blurSamples;
        const ImVec2 trail = g_blur * (2.f * c.blurStrength / 100.f);
        const float len = std::sqrt(ImLengthSqr(trail)), most = 150.f;
        const ImVec2 tr = len > most ? trail * (most / len) : trail;
        const float trJ = std::clamp(g_blurJ * (2.f * c.blurStrength / 100.f), -most, most);
        bool keep = false;
        if (g_blur.x != 0.f || g_blur.y != 0.f || g_blurJ != 0.f)
            for (int k = n; k >= 1; k--, keep = true)
                GenieMesh(&mesh, g_menuTex, g_menuMin, g_menuMax, to, g_genie, 0, false, g_jelly - trJ * k / n, tr * (-(float)k / n), c.blurOpacity / 100.f * (1.f - (float)k / (n + 1)), keep);
        GenieMesh(&mesh, g_menuTex, g_menuMin, g_menuMax, to, g_genie, 0, false, g_jelly, {}, 1.f, keep);
        out.AddDrawList(&mesh);
    }
    for (ImDrawList* l : dd->CmdLists) {
        const int id = widget(l);
        if (l == bg || l == fg || (menuMoves && id < 0)) continue;
        if (id >= 0 && HudMoving(id) && g_hudTex.Fit(dd->DisplaySize)) {
            ImGui_ImplDX11_RenderDrawData(&out);
            ImDrawData one; start(one);
            one.AddDrawList(l);
            g_hudTex.Draw(&one);
            g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
            const ImVec2 mn = HudAt(id) - ImVec2(1, 1), mx = HudAt(id) + g_hud[id].size + ImVec2(1, 1);
            GenieMesh(&mesh, g_hudTex, mn, mx, g_hud[id].from, g_hud[id].t, GenieDir(mn, mx, g_hud[id].from), true);
            ImDrawData bentOne; start(bentOne);
            bentOne.AddDrawList(&mesh);
            ImGui_ImplDX11_RenderDrawData(&bentOne);
            out.Clear(); start(out);
            continue;
        }
        for (int i = 0; i < 3; i++) if (g_popups[i].open && g_popups[i].t < 1.f && l == g_popups[i].win->DrawList) l = bent[i];
        out.AddDrawList(l);
    }
    for (int i = 0; i < 3; i++) if (!g_popups[i].open && g_popups[i].t > 0.f) out.AddDrawList(bent[i]);
    for (ImDrawList* l : dd->CmdLists) if (l == fg) out.AddDrawList(l);
    ImGui_ImplDX11_RenderDrawData(&out);
    return true;
}

static bool CreateDeviceD3D(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate = { 60, 1 };
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL got;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &sd, &g_swap, &g_device, &got, &g_ctx);
    if (hr == DXGI_ERROR_UNSUPPORTED)
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &sd, &g_swap, &g_device, &got, &g_ctx);
    if (hr != S_OK) return false;
    CreateRenderTarget();
    return true;
}
static void CleanupDeviceD3D() {
    g_menuTex.Free(); g_hudTex.Free();
    if (g_picBlend) { g_picBlend->Release(); g_picBlend = nullptr; }
    for (PopupGenie& g : g_popups) g.tex.Free();
    CleanupRenderTarget();
    if (g_swap) { g_swap->Release(); g_swap = nullptr; }
    if (g_ctx) { g_ctx->Release(); g_ctx = nullptr; }
    if (g_device) { g_device->Release(); g_device = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
static LRESULT WINAPI WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return true;
    switch (msg) {
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) return 0;
        g_resizeW = LOWORD(lp); g_resizeH = HIWORD(lp);
        return 0;
    case WM_SYSCOMMAND:
        if ((wp & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int main() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, L"bnuyware", nullptr };
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"bnuyware >.<", WS_OVERLAPPEDWINDOW, 100, 100, 1280, 800, nullptr, nullptr, wc.hInstance, nullptr);
    if (!CreateDeviceD3D(hwnd)) { CleanupDeviceD3D(); UnregisterClassW(wc.lpszClassName, wc.hInstance); return 1; }
    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    wchar_t bgPath[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, bgPath, MAX_PATH);
    if (len && len < MAX_PATH) {
        wchar_t* slash = wcsrchr(bgPath, L'\\');
        if (slash && (size_t)(slash - bgPath) + 16 < MAX_PATH) {
            size_t room = MAX_PATH - (slash + 1 - bgPath);
            g_exeDir.assign(bgPath, slash + 1);
            wcscpy_s(slash + 1, room, L"background.jpg"); g_bg = LoadTexture(bgPath, &g_bgW, &g_bgH);
            wcscpy_s(slash + 1, room, L"bnuy.png");       g_bnuy = LoadTexture(bgPath, &g_bnuyW, &g_bnuyH, &g_bnuyUV);
            g_pet = LoadTexture(bgPath, &g_petW, &g_petH, &g_petUV, 64);
            int iw, ih;
            for (int i = 0; i < IM_ARRAYSIZE(GAMES); i++) g_gameIcon[i] = LoadTexture((g_exeDir + GAMES[i].icon).c_str(), &iw, &ih, nullptr, 22);
            for (int i = 0; i < IM_ARRAYSIZE(SOUND_FILES); i++) {
                std::wstring p = std::wstring(bgPath, slash + 1) + L"sounds\\" + SOUND_FILES[i];
                g_soundPcm[i] = LoadWav(p.c_str());
                IM_ASSERT(!g_soundPcm[i].empty());
            }
        }
    }

    LoadPfp();
    srand(GetTickCount());
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    if (GetFileAttributesA("C:\\Windows\\Fonts\\tahoma.ttf") != INVALID_FILE_ATTRIBUTES)
        io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", 14.f);
    else
        io.Fonts->AddFontDefault();
    if (GetFileAttributesA("C:\\Windows\\Fonts\\tahomabd.ttf") != INVALID_FILE_ATTRIBUTES)
        g_bold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahomabd.ttf", 14.f);
    if (!g_bold) g_bold = io.Fonts->Fonts[0];
    if (GetFileAttributesA("C:\\Windows\\Fonts\\tahoma.ttf") != INVALID_FILE_ATTRIBUTES)
        g_small = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", 10.f);
    static const ImWchar ICONS[] = { 0xE713, 0xE713, 0xE774, 0xE774, 0xE77B, 0xE77B, 0xE890, 0xE890, 0xE945, 0xE945, 0xF272, 0xF272, 0xE7AD, 0xE7AD, 0 };
    if (GetFileAttributesA("C:\\Windows\\Fonts\\segmdl2.ttf") != INVALID_FILE_ATTRIBUTES)
        g_icons = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segmdl2.ttf", 13.f, nullptr, ICONS);
    if (GetFileAttributesA("C:\\Windows\\Fonts\\verdanab.ttf") != INVALID_FILE_ATTRIBUTES)
        g_ebFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\verdanab.ttf", 30.f);

    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = st.ChildRounding = st.FrameRounding = st.PopupRounding = st.GrabRounding = st.ScrollbarRounding = 0.f;
    st.ScrollbarSize = 10.f; st.WindowPadding = { 12, 10 }; st.FramePadding = { 6, 3 }; st.ItemSpacing = { 8, 7 };
    st.WindowBorderSize = st.ChildBorderSize = st.PopupBorderSize = st.FrameBorderSize = 1.f;
    st.DisabledAlpha = 1.f;
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_device, g_ctx);
#ifndef NDEBUG
    ConfigSelfTest();
    GenieSelfTest();
    for (g_game = 0; g_game < IM_ARRAYSIZE(GAMES); g_game++) IM_ASSERT(TabFits(TAB_N - 1) && "every game keeps Settings: it is where a hidden tab falls back to");
    g_game = 0;
#endif
    RefreshConfigs();
    LoadProfile();
    for (int i = 0; i < 6; i++) P[i] = ThemeCol(i);
    P[ACCENT] = { c.accent[0], c.accent[1], c.accent[2], 1 };

    for (bool done = false; !done;) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;
        if (g_resizeW && g_resizeH) {
            CleanupRenderTarget();
            g_swap->ResizeBuffers(0, g_resizeW, g_resizeH, DXGI_FORMAT_UNKNOWN, 0);
            g_resizeW = g_resizeH = 0;
            CreateRenderTarget();
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        UpdateTheme();
        DrawBackground();
        ImDrawList* bgList = ImGui::GetBackgroundDrawList();
        bgList->ChannelsSplit(2);
        bgList->ChannelsSetCurrent(1);
        if (g_loggedIn) {
            UpdateBinds();
            DrawHud();
            DrawWidgets();
            DrawOverlay();
            DrawMenu();
            UpdateUndo();
        } else {
            DrawLoader();
            DrawNotes();
        }
        bgList->ChannelsMerge();
        ImGui::Render();

        const float clear[4] = { 0.03f, 0.03f, 0.035f, 1.f };
        g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
        g_ctx->ClearRenderTargetView(g_rtv, clear);
        if (!RenderGenie(ImGui::GetDrawData())) ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        if (g_swap->Present(1, 0) == DXGI_STATUS_OCCLUDED) Sleep(10);
        if (g_pfpJob) DoPfpJob(hwnd);
    }

    PlaySoundA(nullptr, nullptr, 0);
    if (g_bg) g_bg->Release();
    if (g_bnuy) g_bnuy->Release();
    if (g_pet) g_pet->Release();
    for (auto* t : g_gameIcon) if (t) t->Release();
    for (auto* t : g_pfp) if (t) t->Release();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    CoUninitialize();
    return 0;
}
