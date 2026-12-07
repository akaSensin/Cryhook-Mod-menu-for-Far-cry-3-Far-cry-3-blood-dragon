#include "config.h"
#include "logger.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace {
ModConfig g_cfg;
std::wstring g_iniPath;
std::wstring g_binDir;

std::string Trim(std::string s) {
    auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

std::string ToUpper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

const std::unordered_map<std::string, int>& KeyTable() {
    static const std::unordered_map<std::string, int> tbl = {
        {"INSERT", VK_INSERT}, {"INS", VK_INSERT},
        {"DELETE", VK_DELETE}, {"DEL", VK_DELETE},
        {"HOME", VK_HOME}, {"END", VK_END},
        {"PAGEUP", VK_PRIOR}, {"PGUP", VK_PRIOR},
        {"PAGEDOWN", VK_NEXT}, {"PGDN", VK_NEXT},
        {"BACKSPACE", VK_BACK}, {"TAB", VK_TAB},
        {"ENTER", VK_RETURN}, {"RETURN", VK_RETURN},
        {"SPACE", VK_SPACE}, {"ESC", VK_ESCAPE}, {"ESCAPE", VK_ESCAPE},
        {"UP", VK_UP}, {"UPARROW", VK_UP},
        {"DOWN", VK_DOWN}, {"DOWNARROW", VK_DOWN},
        {"LEFT", VK_LEFT}, {"LEFTARROW", VK_LEFT},
        {"RIGHT", VK_RIGHT}, {"RIGHTARROW", VK_RIGHT},
        {"SHIFT", VK_SHIFT}, {"LSHIFT", VK_LSHIFT}, {"RSHIFT", VK_RSHIFT},
        {"CTRL", VK_CONTROL}, {"CONTROL", VK_CONTROL}, {"LCTRL", VK_LCONTROL}, {"RCTRL", VK_RCONTROL},
        {"ALT", VK_MENU}, {"LALT", VK_LMENU}, {"RALT", VK_RMENU},
        {"CAPSLOCK", VK_CAPITAL}, {"PAUSE", VK_PAUSE}, {"PRINTSCREEN", VK_SNAPSHOT},
        {"F1", VK_F1}, {"F2", VK_F2}, {"F3", VK_F3}, {"F4", VK_F4},
        {"F5", VK_F5}, {"F6", VK_F6}, {"F7", VK_F7}, {"F8", VK_F8},
        {"F9", VK_F9}, {"F10", VK_F10}, {"F11", VK_F11}, {"F12", VK_F12},
        {"NUMPAD0", VK_NUMPAD0}, {"NUM0", VK_NUMPAD0},
        {"NUMPAD1", VK_NUMPAD1}, {"NUM1", VK_NUMPAD1},
        {"NUMPAD2", VK_NUMPAD2}, {"NUM2", VK_NUMPAD2},
        {"NUMPAD3", VK_NUMPAD3}, {"NUM3", VK_NUMPAD3},
        {"NUMPAD4", VK_NUMPAD4}, {"NUM4", VK_NUMPAD4},
        {"NUMPAD5", VK_NUMPAD5}, {"NUM5", VK_NUMPAD5},
        {"NUMPAD6", VK_NUMPAD6}, {"NUM6", VK_NUMPAD6},
        {"NUMPAD7", VK_NUMPAD7}, {"NUM7", VK_NUMPAD7},
        {"NUMPAD8", VK_NUMPAD8}, {"NUM8", VK_NUMPAD8},
        {"NUMPAD9", VK_NUMPAD9}, {"NUM9", VK_NUMPAD9},
        {"MULTIPLY", VK_MULTIPLY}, {"ADD", VK_ADD}, {"SUBTRACT", VK_SUBTRACT}, {"DIVIDE", VK_DIVIDE},
        {"TILDE", VK_OEM_3}, {"GRAVE", VK_OEM_3}, {"~", VK_OEM_3}, {"`", VK_OEM_3},
        {"MINUS", VK_OEM_MINUS}, {"-", VK_OEM_MINUS},
        {"EQUALS", VK_OEM_PLUS}, {"PLUS", VK_OEM_PLUS}, {"=", VK_OEM_PLUS},
        {"LBRACKET", VK_OEM_4}, {"[", VK_OEM_4},
        {"RBRACKET", VK_OEM_6}, {"]", VK_OEM_6},
        {"SEMICOLON", VK_OEM_1}, {";", VK_OEM_1},
        {"APOSTROPHE", VK_OEM_7}, {"'", VK_OEM_7},
        {"COMMA", VK_OEM_COMMA}, {",", VK_OEM_COMMA},
        {"PERIOD", VK_OEM_PERIOD}, {".", VK_OEM_PERIOD},
        {"SLASH", VK_OEM_2}, {"/", VK_OEM_2},
        {"BACKSLASH", VK_OEM_5}, {"\\", VK_OEM_5},
    };
    return tbl;
}
} // namespace

namespace Config {
int ParseKeyName(const std::string& name, int fallbackVk) {
    std::string k = ToUpper(Trim(name));
    if (k.empty()) return fallbackVk;
    if (k.size() == 1 && ((k[0] >= 'A' && k[0] <= 'Z') || (k[0] >= '0' && k[0] <= '9'))) {
        return static_cast<unsigned char>(k[0]);
    }
    const auto& tbl = KeyTable();
    auto it = tbl.find(k);
    if (it != tbl.end()) return it->second;

    // Optional numeric fallback (e.g. 0x76 or 118)
    try {
        size_t idx = 0;
        int val = std::stoi(k, &idx, 0);
        if (idx == k.size() && val > 0 && val < 256) return val;
    } catch (...) {}

    Logger::Warn("Unknown key name '%s' in fc3_mod_menu.ini, keeping fallback '%s'", name.c_str(), GetKeyName(fallbackVk).c_str());
    return fallbackVk;
}

std::string GetKeyName(int vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        return std::string(1, static_cast<char>(vk));
    }
    if (vk >= VK_F1 && vk <= VK_F12) {
        return "F" + std::to_string(vk - VK_F1 + 1);
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) {
        return "Numpad" + std::to_string(vk - VK_NUMPAD0);
    }
    switch (vk) {
        case VK_INSERT: return "Insert";
        case VK_DELETE: return "Delete";
        case VK_HOME: return "Home";
        case VK_END: return "End";
        case VK_PRIOR: return "PageUp";
        case VK_NEXT: return "PageDown";
        case VK_BACK: return "Backspace";
        case VK_TAB: return "Tab";
        case VK_RETURN: return "Enter";
        case VK_SPACE: return "Space";
        case VK_ESCAPE: return "Esc";
        case VK_UP: return "Up";
        case VK_DOWN: return "Down";
        case VK_LEFT: return "Left";
        case VK_RIGHT: return "Right";
        case VK_SHIFT:
        case VK_LSHIFT: return "LShift";
        case VK_RSHIFT: return "RShift";
        case VK_CONTROL:
        case VK_LCONTROL: return "LCtrl";
        case VK_RCONTROL: return "RCtrl";
        case VK_MENU:
        case VK_LMENU: return "LAlt";
        case VK_RMENU: return "RAlt";
        case VK_OEM_3: return "Tilde";
        default: break;
    }
    char buf[16]{};
    snprintf(buf, sizeof(buf), "0x%02X", vk);
    return buf;
}

void Init(HMODULE selfModule) {
    wchar_t modPath[MAX_PATH]{};
    GetModuleFileNameW(selfModule, modPath, MAX_PATH);
    std::wstring dir(modPath);
    size_t slash = dir.find_last_of(L"\\/");
    if (slash != std::wstring::npos) dir = dir.substr(0, slash + 1);
    g_binDir = dir;
    g_iniPath = dir + L"fc3_mod_menu.ini";

    std::ifstream in(g_iniPath);
    if (!in.is_open()) {
        Save();
        return;
    }

    std::string line;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = ToUpper(Trim(line.substr(0, eq)));
        std::string val = Trim(line.substr(eq + 1));

        if (key == "TOGGLE_MENU") g_cfg.keyToggleMenu = ParseKeyName(val, g_cfg.keyToggleMenu);
        else if (key == "NO_CLIP") g_cfg.keyNoClip = ParseKeyName(val, g_cfg.keyNoClip);
        else if (key == "PHOTO_MODE") g_cfg.keyPhotoMode = ParseKeyName(val, g_cfg.keyPhotoMode);
        else if (key == "PHOTO_CAPTURE") g_cfg.keyPhotoCapture = ParseKeyName(val, g_cfg.keyPhotoCapture);
        else if (key == "TELEPORT_MARKER") g_cfg.keyTeleportMarker = ParseKeyName(val, g_cfg.keyTeleportMarker);
        else if (key == "PHOTO_FORWARD") g_cfg.keyPhotoForward = ParseKeyName(val, g_cfg.keyPhotoForward);
        else if (key == "PHOTO_BACKWARD") g_cfg.keyPhotoBackward = ParseKeyName(val, g_cfg.keyPhotoBackward);
        else if (key == "PHOTO_LEFT") g_cfg.keyPhotoLeft = ParseKeyName(val, g_cfg.keyPhotoLeft);
        else if (key == "PHOTO_RIGHT") g_cfg.keyPhotoRight = ParseKeyName(val, g_cfg.keyPhotoRight);
        else if (key == "PHOTO_UP") g_cfg.keyPhotoUp = ParseKeyName(val, g_cfg.keyPhotoUp);
        else if (key == "PHOTO_DOWN") g_cfg.keyPhotoDown = ParseKeyName(val, g_cfg.keyPhotoDown);
        else if (key == "FOV_OVERRIDE" || key == "FOV_WALK_FPS") g_cfg.fovOverride = std::stof(val);
        else if (key == "PHOTO_FOV") g_cfg.photoFov = std::stof(val);
        else if (key == "PHOTO_SPEED") g_cfg.photoSpeed = std::stof(val);
        else if (key == "SCREENSHOT_FOLDER" && !val.empty()) g_cfg.screenshotSubdir = val;
        else if (key == "LANGUAGE" && !val.empty()) g_cfg.language = val;
    }

    auto isArrow = [](int vk) {
        return vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT;
    };
    if (isArrow(g_cfg.keyPhotoUp)) g_cfg.keyPhotoUp = VK_SPACE;
    if (isArrow(g_cfg.keyPhotoDown)) g_cfg.keyPhotoDown = 'C';

    Save();
}

void Save() {
    std::ofstream out(g_iniPath, std::ios::trunc);
    if (!out.is_open()) return;
    out << "; CryHook (Far Cry 3 & Blood Dragon) Configuration\n";
    out << "; Made by sensin or akasensin on GitHub\n";
    out << "; Use friendly key names like: Insert, F1-F12, Home, End, Up, Down, Left, Right, Space, W, A, S, D, C, Numpad0\n\n";
    out << "[Hotkeys]\n";
    out << "Toggle_Menu=" << GetKeyName(g_cfg.keyToggleMenu) << "\n";
    out << "No_Clip=" << GetKeyName(g_cfg.keyNoClip) << "\n";
    out << "Photo_Mode=" << GetKeyName(g_cfg.keyPhotoMode) << "\n";
    out << "Photo_Capture=" << GetKeyName(g_cfg.keyPhotoCapture) << "\n";
    out << "Teleport_Marker=" << GetKeyName(g_cfg.keyTeleportMarker) << "\n\n";

    out << "[PhotoModeControls]\n";
    out << "Photo_Forward=" << GetKeyName(g_cfg.keyPhotoForward) << "\n";
    out << "Photo_Backward=" << GetKeyName(g_cfg.keyPhotoBackward) << "\n";
    out << "Photo_Left=" << GetKeyName(g_cfg.keyPhotoLeft) << "\n";
    out << "Photo_Right=" << GetKeyName(g_cfg.keyPhotoRight) << "\n";
    out << "Photo_Up=" << GetKeyName(g_cfg.keyPhotoUp) << "\n";
    out << "Photo_Down=" << GetKeyName(g_cfg.keyPhotoDown) << "\n";
    out << "Photo_FOV=" << g_cfg.photoFov << "\n";
    out << "Photo_Speed=" << g_cfg.photoSpeed << "\n\n";

    out << "[FOV]\n";
    out << "FOV_Override=" << g_cfg.fovOverride << "\n\n";

    out << "[Paths]\n";
    out << "Screenshot_Folder=" << g_cfg.screenshotSubdir << "\n\n";

    out << "[UI]\n";
    out << "Language=" << g_cfg.language << "\n";
}

ModConfig& Get() { return g_cfg; }

std::wstring GetGameScreenshotDir() {
    std::wstring sub(g_cfg.screenshotSubdir.begin(), g_cfg.screenshotSubdir.end());
    std::wstring raw = g_binDir + sub;
    wchar_t full[MAX_PATH]{};
    if (GetFullPathNameW(raw.c_str(), MAX_PATH, full, nullptr)) {
        return std::wstring(full);
    }
    return raw;
}
} // namespace Config
