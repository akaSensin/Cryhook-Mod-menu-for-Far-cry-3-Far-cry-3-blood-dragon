#include "menu_ui.h"
#include "localization.h"
#include "../core/config.h"
#include "../core/feature_tracker.h"
#include "../core/logger.h"
#include "../engine/fc3_engine.h"

#include "imgui.h"
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <cstring>

namespace {
void OpenUrl(const char* url) {
    ShellExecuteA(nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL);
}

void SectionHeader(const char* label) {
    ImGui::Spacing();
    ImVec4 hdrCol = FC3Engine::State().isBloodDragon
                      ? ImVec4(0.024f, 0.714f, 0.831f, 1.0f)   // #06B6D4 cyber cyan
                      : ImVec4(0.85f, 0.47f, 0.02f, 1.0f);     // #D97706 amber
    ImGui::TextColored(hdrCol, "%s", label);
    ImGui::Separator();
}

void HotkeyInput(const char* label, int& vkTarget) {
    char buf[32]{};
    std::string cur = Config::GetKeyName(vkTarget);
    snprintf(buf, sizeof(buf), "%s", cur.c_str());
    ImGui::SetNextItemWidth(140.0f);
    if (ImGui::InputText(label, buf, sizeof(buf), ImGuiInputTextFlags_EnterReturnsTrue)) {
        vkTarget = Config::ParseKeyName(buf, vkTarget);
        Config::Save();
        FeatureTracker::Record("Hotkeys", label, Config::GetKeyName(vkTarget).c_str());
    }
}

void DrawPlayerSurvivalSubTab(ModState& st, ModConfig& cfg) {
    SectionHeader(Loc::T("hdr_survival_stealth"));
    if (ImGui::Checkbox(Loc::T("god_mode"), &st.godMode)) {
        FC3Engine::ExecLua(st.godMode ? "if EnableGodMode then EnableGodMode(1) end" : "if EnableGodMode then EnableGodMode(0) end");
        FC3Engine::ExecConsole(st.godMode ? "cheat_GodMode 1" : "cheat_GodMode 0");
        FeatureTracker::Record("Player", "God Mode", st.godMode ? "ON" : "OFF");
    }
    bool hidden = st.hiddenFromEnemies;
    if (ImGui::Checkbox(Loc::T("hidden_zombie"), &hidden)) {
        FC3Engine::SetHiddenFromEnemies(hidden);
    }
    if (ImGui::Checkbox(Loc::T("freeze_money"), &st.infiniteMoneyFreeze)) {
        if (st.infiniteMoneyFreeze) FC3Engine::ExecLua("local p=GetPlayerId(0); if p and SetPlayerMoney then SetPlayerMoney(p, 999999) end");
        FeatureTracker::Record("Player", "Freeze Max Money", st.infiniteMoneyFreeze ? "ON" : "OFF");
    }
    if (ImGui::Button(Loc::T("add_money"))) FC3Engine::AddMoney(10000);
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("full_armor"))) FC3Engine::GiveArmor(100.0f);
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("medkit"))) FC3Engine::GiveMedkits(5);
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("add_xp"))) FC3Engine::AddXP(5000);
    ImGui::TextDisabled("%s", Loc::T("wallet_note"));

    SectionHeader(Loc::T("hdr_movement"));
#if 0 // No-Clip disabled for now (kept in codebase)
    bool nc = st.noClip;
    if (ImGui::Checkbox("No-Clip (Free-Cam -> Teleports Player on Exit)", &nc)) {
        FC3Engine::ToggleNoClip(nc);
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(Hotkey: %s)", Config::GetKeyName(cfg.keyNoClip).c_str());
#endif
    (void)cfg;

    if (ImGui::Checkbox(Loc::T("inf_oxygen"), &st.infiniteOxygen)) {
        FeatureTracker::Record("Player", "Infinite Oxygen", st.infiniteOxygen ? "ON" : "OFF");
    }
    if (ImGui::Checkbox(Loc::T("fire_immunity"), &st.fireImmunity)) {
        FC3Engine::ExecLua(st.fireImmunity
                               ? "local p=GetPlayerId(0); if p and SetCanCatchOnFire then SetCanCatchOnFire(p,false) end"
                               : "local p=GetPlayerId(0); if p and SetCanCatchOnFire then SetCanCatchOnFire(p,true) end");
        FeatureTracker::Record("Player", "Fire Immunity", st.fireImmunity ? "ON" : "OFF");
    }
    if (ImGui::Checkbox(Loc::T("always_slide"), &st.alwaysSlide)) {
        FC3Engine::ExecLua(st.alwaysSlide
                               ? "local p=GetPlayerId(0); if p and SetAlwaysSliding then SetAlwaysSliding(p,true) end"
                               : "local p=GetPlayerId(0); if p and SetAlwaysSliding then SetAlwaysSliding(p,false) end");
        FeatureTracker::Record("Player", "Always Slide", st.alwaysSlide ? "ON" : "OFF");
    }
}

void DrawWeaponsSubTab(ModState& st) {
    SectionHeader(Loc::T("hdr_ammo"));
    if (ImGui::Checkbox(Loc::T("inf_ammo"), &st.unlimitedAmmo)) {
        FC3Engine::ExecLua(st.unlimitedAmmo ? "if EnableUnlimitedAmmo then EnableUnlimitedAmmo(true) end" : "if EnableUnlimitedAmmo then EnableUnlimitedAmmo(false) end");
        FC3Engine::ExecConsole(st.unlimitedAmmo ? "cheat_UnlimitedAmmo 1" : "cheat_UnlimitedAmmo 0");
        if (st.unlimitedAmmo) FC3Engine::RefillAllAmmoAndGadgets();
        FeatureTracker::Record("Weapons", "Unlimited Ammo", st.unlimitedAmmo ? "ON" : "OFF");
    }
    if (ImGui::Checkbox(Loc::T("inf_rel"), &st.unlimitedReliability)) {
        FC3Engine::ExecConsole(st.unlimitedReliability ? "cheat_UnlimitedReliability 1" : "cheat_UnlimitedReliability 0");
        FeatureTracker::Record("Weapons", "Unlimited Reliability", st.unlimitedReliability ? "ON" : "OFF");
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Prevents weapons (such as rusty enemy pickups) from jamming or degrading over time.");
    }
    if (ImGui::Checkbox(Loc::T("ohk_arrows"), &st.oneHitKillArrows)) {
        FC3Engine::ExecConsole(st.oneHitKillArrows ? "arrow_instant_kill 1" : "arrow_instant_kill 0");
        FeatureTracker::Record("Weapons", "One-Hit Kill Arrows", st.oneHitKillArrows ? "ON" : "OFF");
    }

    if (ImGui::Button(Loc::T("refill_ammo"))) {
        FC3Engine::RefillAllAmmoAndGadgets();
        FeatureTracker::Record("Weapons", "Refill All Ammo", "Clicked");
    }
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("unlock_shop"))) {
        FC3Engine::UnlockAllWeaponsAndSlots();
        FeatureTracker::Record("Weapons", "Unlock All Shop Weapons", "Clicked");
    }
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("best_loadout"))) {
        FC3Engine::EquipBestLoadout();
    }

    SectionHeader(Loc::T("hdr_wep_custom"));
    const auto& catalog = FC3Engine::GetWeaponCatalog();
    if (ImGui::BeginCombo("Weapon", catalog[st.selectedWeaponIdx].displayName)) {
        for (int i = 0; i < static_cast<int>(catalog.size()); ++i) {
            bool sel = (st.selectedWeaponIdx == i);
            char label[128]{};
            snprintf(label, sizeof(label), "[%s] %s", catalog[i].category, catalog[i].displayName);
            if (ImGui::Selectable(label, sel)) st.selectedWeaponIdx = i;
            if (sel) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    const auto& curWep = catalog[st.selectedWeaponIdx];
    if (curWep.supportsSuppressor) ImGui::Checkbox("Mod: Suppressor / Silencer", &st.modSuppressor);
    if (curWep.supportsOptic) ImGui::Checkbox("Mod: Optical / Red-Dot Sight", &st.modOptic);
    if (curWep.supportsExtMag) ImGui::Checkbox("Mod: Extended Magazine", &st.modExtMag);
    ImGui::Checkbox(Loc::T("replace_wep"), &st.replaceHeldWeapon);
    if (ImGui::Button(Loc::T("give_wep"))) {
        FC3Engine::EquipSelectedWeaponWithMods();
    }

    SectionHeader(Loc::T("hdr_fp_offset"));
    ImGui::SliderFloat3("FP Camera Offset (X/Y/Z)", st.fpCamOffset, -0.5f, 0.5f, "%.2f");
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        FeatureTracker::Record("Weapons", "FP Camera Offset", "Adjusted");
    }
    if (ImGui::Button(Loc::T("reset_fp_off"))) {
        st.fpCamOffset[0] = st.fpCamOffset[1] = st.fpCamOffset[2] = 0.0f;
        FeatureTracker::Record("Weapons", "FP Camera Offset", "Reset 0.00");
    }
}

void DrawCameraFOVSubTab(ModState& st, ModConfig& cfg) {
    SectionHeader(Loc::T("hdr_fov"));
    if (ImGui::Checkbox(Loc::T("enable_fov"), &st.overrideFov)) {
        FeatureTracker::Record("Camera & FOV", "Custom FOV Override", st.overrideFov ? "ON" : "OFF");
    }

    if (ImGui::SliderFloat(Loc::T("fov_slider"), &cfg.fovOverride, 55.0f, 130.0f, "%.1f")) {
        st.overrideFov = true; Config::Save();
        FeatureTracker::Record("Camera & FOV", "On-Foot + Vehicles FOV", "Adjusted");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset##fov")) {
        st.overrideFov = false;
        cfg.fovOverride = 90.0f;
        Config::Save();
        FeatureTracker::Record("Camera & FOV", "On-Foot + Vehicles FOV", "Reset 90.0");
    }

    ImGui::Spacing();
    ImGui::TextDisabled("Note: Far Cry 3 uses a single global FOV override for both on-foot and vehicles.");
    ImGui::TextDisabled("3rd-person camera was removed because Far Cry 3 is not designed for 3rd-person.");
}

void DrawPhotoModeSubTab(ModState& st, ModConfig& cfg) {
    SectionHeader(Loc::T("sub_photo"));
    bool pm = st.photoMode;
    if (ImGui::Checkbox(Loc::T("enable_photo"), &pm)) {
        FC3Engine::TogglePhotoMode(pm);
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(Hotkey: %s)", Config::GetKeyName(cfg.keyPhotoMode).c_str());

    if (ImGui::SliderFloat(Loc::T("photo_speed"), &cfg.photoSpeed, 1.0f, 60.0f, "%.1f")) Config::Save();
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset##photospeed")) {
        cfg.photoSpeed = 12.0f;
        Config::Save();
    }

    if (ImGui::SliderFloat(Loc::T("photo_fov"), &cfg.photoFov, 25.0f, 130.0f, "%.1f")) Config::Save();
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset##photofov")) {
        cfg.photoFov = 75.0f;
        Config::Save();
    }

    if (ImGui::Button(Loc::T("capture_png"))) {
        FC3Engine::RequestScreenshotCapture();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(Hotkey: %s -> Far Cry 3\\Screenshots\\)", Config::GetKeyName(cfg.keyPhotoCapture).c_str());

    SectionHeader(Loc::T("hdr_photo_controls"));
    ImGui::BulletText("%s: %s / %s", Loc::T("pm_fwd_back"), Config::GetKeyName(cfg.keyPhotoForward).c_str(), Config::GetKeyName(cfg.keyPhotoBackward).c_str());
    ImGui::BulletText("%s: %s / %s", Loc::T("pm_strafe"), Config::GetKeyName(cfg.keyPhotoLeft).c_str(), Config::GetKeyName(cfg.keyPhotoRight).c_str());
    ImGui::BulletText("%s", Loc::T("pm_angle"));
    ImGui::BulletText("%s: %s / %s", Loc::T("pm_alt"), Config::GetKeyName(cfg.keyPhotoUp).c_str(), Config::GetKeyName(cfg.keyPhotoDown).c_str());
    ImGui::BulletText("%s", Loc::T("pm_mouse"));
    ImGui::BulletText("%s", Loc::T("pm_speed"));
}

void DrawTeleportMapSubTab(ModState& st, ModConfig& cfg) {
    SectionHeader(Loc::T("hdr_pos_marker"));
    ImGui::Text("Live Camera Pos: (%.1f, %.1f, %.1f)", st.liveCamPos.x, st.liveCamPos.y, st.liveCamPos.z);
    if (st.hasMapMarker) {
        ImGui::TextColored(ImVec4(0.1f, 0.85f, 0.45f, 1.0f), "Map Marker Active: (%.1f, %.1f, %.1f)",
                           st.mapMarkerPos.x, st.mapMarkerPos.y, st.mapMarkerPos.z);
    } else {
        ImGui::TextDisabled("No custom map marker detected yet.");
    }
    if (ImGui::Button(Loc::T("tp_marker"))) FC3Engine::TeleportToMapMarker();
    ImGui::SameLine();
    ImGui::TextDisabled("(Hotkey: %s)", Config::GetKeyName(cfg.keyTeleportMarker).c_str());
    if (st.hasPrevTeleportPos) {
        if (ImGui::Button(Loc::T("tp_back"))) FC3Engine::TeleportBack();
        ImGui::SameLine();
        ImGui::TextDisabled("(%.1f, %.1f, %.1f)", st.prevTeleportPos.x, st.prevTeleportPos.y, st.prevTeleportPos.z);
    }

    SectionHeader(Loc::T("hdr_custom_xyz"));
    static float customXYZ[3] = {0.0f, 0.0f, 100.0f};
    ImGui::InputFloat3("Custom (X, Y, Z)", customXYZ);
    if (ImGui::Button(Loc::T("tp_xyz"))) {
        FC3Engine::TeleportToCoords(customXYZ[0], customXYZ[1], customXYZ[2]);
    }
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("copy_pos"))) {
        customXYZ[0] = st.liveCamPos.x;
        customXYZ[1] = st.liveCamPos.y;
        customXYZ[2] = st.liveCamPos.z;
    }
}

void DrawTimeWeatherSubTab(ModState& st) {
    SectionHeader(Loc::T("hdr_tod"));
    ImGui::SliderFloat("Hour (0 - 24)", &st.timeOfDay, 0.0f, 23.99f, "%.2f");
    bool todApplied = ImGui::IsItemDeactivatedAfterEdit();
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset##tod")) {
        st.timeOfDay = 12.0f;
        st.lockTime = false;
        FC3Engine::ApplyTimeOfDay(st.timeOfDay, st.lockTime);
    }
    bool lockChanged = ImGui::Checkbox(Loc::T("lock_time"), &st.lockTime);
    if (todApplied || lockChanged) {
        FC3Engine::ApplyTimeOfDay(st.timeOfDay, st.lockTime);
    }

    SectionHeader(Loc::T("hdr_weather"));
    if (ImGui::Checkbox(Loc::T("storm_active"), &st.stormActive)) FC3Engine::ApplyWeather();
    ImGui::SliderFloat("Storm Intensity", &st.stormFactor, 0.0f, 1.0f, "%.2f");
    if (ImGui::IsItemDeactivatedAfterEdit()) FC3Engine::ApplyWeather();
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset##storm")) {
        st.stormFactor = 0.0f;
        FC3Engine::ApplyWeather();
    }

    ImGui::SliderFloat("Sun Yaw", &st.sunYaw, -3.14f, 3.14f, "%.2f");
    if (ImGui::IsItemDeactivatedAfterEdit()) FC3Engine::ApplyWeather();
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset##sunyaw")) {
        st.sunYaw = 0.0f;
        FC3Engine::ApplyWeather();
    }

    if (ImGui::Button(Loc::T("reset_weather"))) {
        FC3Engine::ResetWeatherToNatural();
    }
}

void DrawWorldGraphicsSubTab(ModState& st) {
    SectionHeader(Loc::T("hdr_render_hud"));
    if (ImGui::Checkbox(Loc::T("hide_hud"), &st.hudHidden)) {
        FC3Engine::ExecLua(st.hudHidden ? "if SetHudVisible then SetHudVisible(false) end" : "if SetHudVisible then SetHudVisible(true) end");
        FC3Engine::ExecConsole(st.hudHidden ? "g_keepHUDHidden 1" : "g_keepHUDHidden 0");
        FeatureTracker::Record("World & Graphics", "Hide Game HUD", st.hudHidden ? "ON" : "OFF");
    }
    if (ImGui::Checkbox(Loc::T("hide_tags"), &st.hideTagIcons)) {
        FC3Engine::ExecConsole(st.hideTagIcons ? "g_disableTagIcon 1" : "g_disableTagIcon 0");
        FeatureTracker::Record("World & Graphics", "Hide Tag Icons", st.hideTagIcons ? "ON" : "OFF");
    }
    if (ImGui::Checkbox(Loc::T("dis_dof"), &st.disableDOF)) {
        FC3Engine::ExecConsole(st.disableDOF ? "gfx_disable_DOF 1" : "gfx_disable_DOF 0");
        FeatureTracker::Record("World & Graphics", "Disable DOF", st.disableDOF ? "ON" : "OFF");
    }
    if (ImGui::Checkbox(Loc::T("dis_mblur"), &st.disableMotionBlur)) {
        FC3Engine::ExecConsole(st.disableMotionBlur ? "gfx_disable_motion_blur 1" : "gfx_disable_motion_blur 0");
        FeatureTracker::Record("World & Graphics", "Disable Motion Blur", st.disableMotionBlur ? "ON" : "OFF");
    }
    if (ImGui::Checkbox(Loc::T("dis_ssao"), &st.disableSSAO)) {
        FC3Engine::ExecConsole(st.disableSSAO ? "gfx_disable_ssao 1" : "gfx_disable_ssao 0");
        FeatureTracker::Record("World & Graphics", "Disable SSAO", st.disableSSAO ? "ON" : "OFF");
    }
    if (ImGui::Checkbox(Loc::T("show_fps"), &st.showFPS)) {
        FeatureTracker::Record("World & Graphics", "Show FPS", st.showFPS ? "ON" : "OFF");
    }
}

void DrawUpdateTab() {
    SectionHeader(Loc::T("hdr_updates"));
    ImGui::Text("CryHook - Made by sensin or akasensin on GitHub");
    ImGui::Spacing();
    if (ImGui::Button(Loc::T("upd_nexus"), ImVec2(260.0f, 0.0f))) {
        OpenUrl("https://www.nexusmods.com/profile/Itssensin/mods");
    }
    if (ImGui::Button(Loc::T("upd_github"), ImVec2(260.0f, 0.0f))) {
        OpenUrl("https://github.com/akaSensin");
    }
    if (ImGui::Button(Loc::T("upd_links"), ImVec2(260.0f, 0.0f))) {
        OpenUrl("https://bio.site/Sensin.mod");
    }
}

void DrawProgressionSubTab() {
    SectionHeader(Loc::T("hdr_prog"));
    if (ImGui::Button(Loc::T("add_xp"))) FC3Engine::AddXP(5000);
    ImGui::SameLine();
    if (ImGui::Button("+10 Skill Points")) FC3Engine::AddSkillPoints(10);
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("unlock_all_skills"))) FC3Engine::UnlockAllSkillsAndCrafting();
    if (ImGui::Button(Loc::T("unlock_tattoo"))) {
        FC3Engine::ExecLua("local p=GetPlayerId(0); if p and EnableWholeTattoo then EnableWholeTattoo(p,true) end");
        FeatureTracker::Record("Progression", "Unlock Whole Tattoo", "Clicked");
    }
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("quick_save"))) {
        FC3Engine::ExecLua("if SaveOpenWorld then SaveOpenWorld() end");
        FeatureTracker::Record("Progression", "Quick Save Open World", "Clicked");
    }
}

void DrawHotkeysSubTab(ModConfig& cfg) {
    SectionHeader(Loc::T("hdr_hotkeys"));
    HotkeyInput(Loc::T("hk_toggle_menu"), cfg.keyToggleMenu);
#if 0 // No-Clip disabled for now (kept in codebase)
    HotkeyInput("Toggle No-Clip", cfg.keyNoClip);
#endif
    HotkeyInput(Loc::T("hk_toggle_photo"), cfg.keyPhotoMode);
    HotkeyInput(Loc::T("hk_capture"), cfg.keyPhotoCapture);
    HotkeyInput(Loc::T("hk_tp_marker"), cfg.keyTeleportMarker);

    SectionHeader(Loc::T("hdr_photo_keys"));
    HotkeyInput(Loc::T("hk_p_fwd"), cfg.keyPhotoForward);
    HotkeyInput(Loc::T("hk_p_back"), cfg.keyPhotoBackward);
    HotkeyInput(Loc::T("hk_p_left"), cfg.keyPhotoLeft);
    HotkeyInput(Loc::T("hk_p_right"), cfg.keyPhotoRight);
    HotkeyInput(Loc::T("hk_p_up"), cfg.keyPhotoUp);
    HotkeyInput(Loc::T("hk_p_down"), cfg.keyPhotoDown);
}

void DrawDiagnosticsSubTab() {
    SectionHeader("Feature Tracker (Saves to fc3_feature_report.txt)");
    ImGui::TextDisabled("Every option you click is recorded. Mark [Worked] or [Broken] to export an exact bug report.");
    auto items = FeatureTracker::GetAll();
    ImGui::BeginChild("FeatureReportScroll", ImVec2(0, 150), true);
    for (size_t i = 0; i < items.size(); ++i) {
        const auto& f = items[i];
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::SmallButton("Worked")) FeatureTracker::SetStatus(i, FeatureStatus::Worked);
        ImGui::SameLine();
        if (ImGui::SmallButton("Broken")) FeatureTracker::SetStatus(i, FeatureStatus::Broken);
        ImGui::SameLine();

        ImVec4 col(0.8f, 0.8f, 0.8f, 1.0f);
        const char* stLbl = "UNTESTED";
        if (f.status == FeatureStatus::Worked) { col = ImVec4(0.15f, 0.85f, 0.45f, 1.0f); stLbl = "WORKED"; }
        else if (f.status == FeatureStatus::Broken) { col = ImVec4(0.95f, 0.30f, 0.30f, 1.0f); stLbl = "BROKEN"; }

        ImGui::TextColored(col, "[%s] %s -> %s (%s)", stLbl, f.category.c_str(), f.name.c_str(), f.lastDetail.c_str());
        ImGui::PopID();
    }
    ImGui::EndChild();

    SectionHeader("Console / Lua Runner & Live Log (fc3_mod_menu.log)");
    static char cmdBuf[256]{};
    ImGui::InputText("##console_cmd", cmdBuf, sizeof(cmdBuf));
    ImGui::SameLine();
    if (ImGui::Button("Run Console")) FC3Engine::ExecConsole(cmdBuf);
    ImGui::SameLine();
    if (ImGui::Button("Run Lua")) FC3Engine::ExecLua(cmdBuf);

    ImGui::BeginChild("LogScroll", ImVec2(0, 110), true);
    for (const auto& line : Logger::GetRecentLines()) {
        ImGui::TextUnformatted(line.c_str());
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
}

void DrawBloodDragonPlayerWeaponsTab(ModState& st) {
    SectionHeader(Loc::T("hdr_survival_money"));
    if (ImGui::Checkbox(Loc::T("god_mode"), &st.godMode)) {
        FC3Engine::ExecLua(st.godMode ? "if EnableGodMode then EnableGodMode(1) end" : "if EnableGodMode then EnableGodMode(0) end");
        FC3Engine::ExecConsole(st.godMode ? "cheat_GodMode 1" : "cheat_GodMode 0");
        FeatureTracker::Record("Player", "God Mode", st.godMode ? "ON" : "OFF");
    }
    bool hidden = st.hiddenFromEnemies;
    if (ImGui::Checkbox(Loc::T("hidden_zombie"), &hidden)) {
        FC3Engine::SetHiddenFromEnemies(hidden);
    }
    if (ImGui::Checkbox(Loc::T("freeze_money"), &st.infiniteMoneyFreeze)) {
        if (st.infiniteMoneyFreeze) FC3Engine::ExecLua("local p=GetPlayerId(0); if p and SetPlayerMoney then SetPlayerMoney(p, 999999) end");
        FeatureTracker::Record("Player", "Freeze Max Money", st.infiniteMoneyFreeze ? "ON" : "OFF");
    }
    if (ImGui::Button(Loc::T("add_money"))) FC3Engine::AddMoney(10000);
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("full_armor"))) FC3Engine::GiveArmor(100.0f);
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("medkit"))) FC3Engine::GiveMedkits(5);
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("add_xp"))) FC3Engine::AddXP(5000);
    ImGui::SameLine();
    if (ImGui::Button(Loc::T("add_xp"))) FC3Engine::AddXP(5000);

    SectionHeader(Loc::T("hdr_wep_ammo"));
    if (ImGui::Checkbox(Loc::T("inf_ammo"), &st.unlimitedAmmo)) {
        FC3Engine::ExecLua(st.unlimitedAmmo ? "if EnableUnlimitedAmmo then EnableUnlimitedAmmo(true) end" : "if EnableUnlimitedAmmo then EnableUnlimitedAmmo(false) end");
        FC3Engine::ExecConsole(st.unlimitedAmmo ? "cheat_UnlimitedAmmo 1" : "cheat_UnlimitedAmmo 0");
        if (st.unlimitedAmmo) FC3Engine::RefillAllAmmoAndGadgets();
        FeatureTracker::Record("Weapons", "Unlimited Ammo", st.unlimitedAmmo ? "ON" : "OFF");
    }
    if (ImGui::Button(Loc::T("refill_ammo"))) {
        FC3Engine::RefillAllAmmoAndGadgets();
        FeatureTracker::Record("Weapons", "Refill All Ammo", "Clicked");
    }

    SectionHeader(Loc::T("hdr_fp_offset"));
    ImGui::SliderFloat3("FP Camera Offset (X/Y/Z)", st.fpCamOffset, -0.5f, 0.5f, "%.2f");
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        FeatureTracker::Record("Weapons", "FP Camera Offset", "Adjusted");
    }
    if (ImGui::Button(Loc::T("reset_fp_off"))) {
        st.fpCamOffset[0] = st.fpCamOffset[1] = st.fpCamOffset[2] = 0.0f;
        FeatureTracker::Record("Weapons", "FP Camera Offset", "Reset 0.00");
    }
}

void DrawBloodDragonTabs(ModState& st, ModConfig& cfg) {
    if (ImGui::BeginTabBar("BDTopTabs")) {
        if (ImGui::BeginTabItem(Loc::T("bd_player_wep"))) {
            DrawBloodDragonPlayerWeaponsTab(st);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(Loc::T("bd_fov_photo"))) {
            if (ImGui::BeginTabBar("BDSubCam")) {
                if (ImGui::BeginTabItem("FOV")) { DrawCameraFOVSubTab(st, cfg); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(Loc::T("sub_photo"))) { DrawPhotoModeSubTab(st, cfg); ImGui::EndTabItem(); }
                ImGui::EndTabBar();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(Loc::T("sub_tp"))) {
            DrawTeleportMapSubTab(st, cfg);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(Loc::T("bd_sys"))) {
            if (ImGui::BeginTabBar("BDSubSys")) {
                if (ImGui::BeginTabItem(Loc::T("sub_hotkeys"))) { DrawHotkeysSubTab(cfg); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(Loc::T("sub_diag"))) { DrawDiagnosticsSubTab(); ImGui::EndTabItem(); }
                ImGui::EndTabBar();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(Loc::T("tab_update"))) {
            DrawUpdateTab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}
} // namespace

namespace MenuUI {
void LoadFonts() {
    ImGuiIO& io = ImGui::GetIO();
    static const ImWchar ranges[] = {
        0x0020, 0x00FF, // Basic Latin + Latin Supplement
        0x0400, 0x052F, // Cyrillic + Cyrillic Supplement (Russian)
        0x0600, 0x06FF, // Arabic
        0xFB50, 0xFDFF, // Arabic Presentation Forms-A
        0xFE70, 0xFEFF, // Arabic Presentation Forms-B
        0,
    };
    const char* fontPaths[] = {
        "C:\\Windows\\Fonts\\tahoma.ttf",
        "C:\\Windows\\Fonts\\arial.ttf",
    };
    for (const char* p : fontPaths) {
        if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) {
            if (io.Fonts->AddFontFromFileTTF(p, 16.0f, nullptr, ranges) != nullptr) {
                return;
            }
        }
    }
    io.Fonts->AddFontDefault();
}
void ApplyTheme() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 2.0f;
    s.ChildRounding = 2.0f;
    s.FrameRounding = 2.0f;
    s.GrabRounding = 2.0f;
    s.TabRounding = 2.0f;
    s.WindowBorderSize = 1.0f;
    s.FrameBorderSize = 1.0f;
    s.ChildBorderSize = 1.0f;
    s.WindowPadding = ImVec2(10.0f, 8.0f);
    s.FramePadding = ImVec2(7.0f, 4.0f);
    s.ItemSpacing = ImVec2(7.0f, 5.0f);

    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.035f, 0.035f, 0.043f, 0.96f);   // #09090B
    c[ImGuiCol_ChildBg] = ImVec4(0.067f, 0.071f, 0.078f, 1.00f);    // #111214
    c[ImGuiCol_PopupBg] = ImVec4(0.055f, 0.059f, 0.067f, 0.98f);
    c[ImGuiCol_Border] = ImVec4(0.153f, 0.153f, 0.165f, 1.00f);     // #27272A
    c[ImGuiCol_Text] = ImVec4(0.94f, 0.94f, 0.95f, 1.00f);
    c[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.55f, 1.00f);

    c[ImGuiCol_TitleBg] = ImVec4(0.055f, 0.059f, 0.067f, 1.00f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.075f, 0.080f, 0.090f, 1.00f);
    c[ImGuiCol_FrameBg] = ImVec4(0.090f, 0.094f, 0.106f, 1.00f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.140f, 0.145f, 0.160f, 1.00f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.180f, 0.185f, 0.205f, 1.00f);

    const bool isBD = FC3Engine::State().isBloodDragon;
    const ImVec4 accent = isBD ? ImVec4(0.024f, 0.714f, 0.831f, 1.00f) : ImVec4(0.851f, 0.467f, 0.024f, 1.00f);
    const ImVec4 accentBright = isBD ? ImVec4(0.133f, 0.827f, 0.933f, 1.00f) : ImVec4(0.961f, 0.620f, 0.043f, 1.00f);
    const ImVec4 accentDim = isBD ? ImVec4(0.055f, 0.455f, 0.565f, 1.00f) : ImVec4(0.706f, 0.325f, 0.035f, 1.00f);

    c[ImGuiCol_CheckMark] = accent;
    c[ImGuiCol_SliderGrab] = accent;
    c[ImGuiCol_SliderGrabActive] = accentBright;
    c[ImGuiCol_Button] = ImVec4(0.125f, 0.133f, 0.149f, 1.00f);
    c[ImGuiCol_ButtonHovered] = ImVec4(accent.x, accent.y, accent.z, 0.80f);
    c[ImGuiCol_ButtonActive] = accentDim;

    c[ImGuiCol_Tab] = ImVec4(0.075f, 0.078f, 0.090f, 1.00f);
    c[ImGuiCol_TabHovered] = ImVec4(accent.x, accent.y, accent.z, 0.65f);
    c[ImGuiCol_TabSelected] = ImVec4(accent.x, accent.y, accent.z, 0.90f);
    c[ImGuiCol_Header] = ImVec4(0.140f, 0.145f, 0.160f, 1.00f);
    c[ImGuiCol_HeaderHovered] = ImVec4(accent.x, accent.y, accent.z, 0.55f);
    c[ImGuiCol_HeaderActive] = ImVec4(accent.x, accent.y, accent.z, 0.85f);
}

void Draw(bool* pOpen) {
    auto& st = FC3Engine::State();
    auto& cfg = Config::Get();

    ImGui::SetNextWindowSize(ImVec2(680.0f, 520.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_FirstUseEver);
    const char* winTitle = st.isBloodDragon
                             ? "CryHook (Blood Dragon) | Made by sensin or akasensin on GitHub###MainModMenu"
                             : "CryHook | Made by sensin or akasensin on GitHub###MainModMenu";
    if (!ImGui::Begin(winTitle, pOpen, ImGuiWindowFlags_NoCollapse)) {
        ImGui::End();
        return;
    }

    // Ensure the window can never get stuck off-screen after resolution/map transitions
    {
        ImVec2 disp = ImGui::GetIO().DisplaySize;
        ImVec2 pos = ImGui::GetWindowPos();
        ImVec2 sz = ImGui::GetWindowSize();
        if (disp.x > 0.0f && disp.y > 0.0f) {
            bool outOfBounds = (pos.x + sz.x < 40.0f) || (pos.y + sz.y < 40.0f) || (pos.x > disp.x - 40.0f) || (pos.y > disp.y - 40.0f);
            if (outOfBounds) {
                ImGui::SetWindowPos(ImVec2(40.0f, 40.0f));
            }
        }
    }

    ImGui::Text("Engine: %s | CamHook: %s | Lua: %s",
                st.statusBanner.c_str(),
                st.cameraHookReady ? "OK" : "Off",
                st.luaReady ? "Ready" : "Wait");
    ImGui::SameLine();
    ImGui::TextDisabled(" (%s)", Config::GetKeyName(cfg.keyToggleMenu).c_str());
    ImGui::SameLine();
    ImGui::SetNextItemWidth(145.0f);
    Loc::Lang curLang = Loc::GetCurrentLang();
    if (ImGui::BeginCombo("##LangSel", Loc::GetLangDisplayName(curLang))) {
        for (int i = 0; i < static_cast<int>(Loc::Lang::COUNT); ++i) {
            Loc::Lang l = static_cast<Loc::Lang>(i);
            bool sel = (l == curLang);
            if (ImGui::Selectable(Loc::GetLangDisplayName(l), sel)) {
                Loc::SetCurrentLang(l);
            }
            if (sel) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::Separator();

    if (st.isBloodDragon) {
        DrawBloodDragonTabs(st, cfg);
    } else if (ImGui::BeginTabBar("TopTabs")) {
        if (ImGui::BeginTabItem(Loc::T("tab_player_combat"))) {
            if (ImGui::BeginTabBar("SubPlayerCombat")) {
                if (ImGui::BeginTabItem(Loc::T("sub_survival"))) { DrawPlayerSurvivalSubTab(st, cfg); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(Loc::T("sub_weapons"))) { DrawWeaponsSubTab(st); ImGui::EndTabItem(); }
                ImGui::EndTabBar();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(Loc::T("tab_camera_photo"))) {
            if (ImGui::BeginTabBar("SubVehCam")) {
                if (ImGui::BeginTabItem(Loc::T("sub_fov"))) { DrawCameraFOVSubTab(st, cfg); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(Loc::T("sub_photo"))) { DrawPhotoModeSubTab(st, cfg); ImGui::EndTabItem(); }
                ImGui::EndTabBar();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(Loc::T("tab_world_tp"))) {
            if (ImGui::BeginTabBar("SubWorldTp")) {
                if (ImGui::BeginTabItem(Loc::T("sub_tp"))) { DrawTeleportMapSubTab(st, cfg); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(Loc::T("sub_time_weather"))) { DrawTimeWeatherSubTab(st); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(Loc::T("sub_world_gfx"))) { DrawWorldGraphicsSubTab(st); ImGui::EndTabItem(); }
                ImGui::EndTabBar();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(Loc::T("tab_sys_diag"))) {
            if (ImGui::BeginTabBar("SubSysDiag")) {
                if (ImGui::BeginTabItem(Loc::T("sub_prog"))) { DrawProgressionSubTab(); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(Loc::T("sub_hotkeys"))) { DrawHotkeysSubTab(cfg); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(Loc::T("sub_diag"))) { DrawDiagnosticsSubTab(); ImGui::EndTabItem(); }
                ImGui::EndTabBar();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(Loc::T("tab_update"))) {
            DrawUpdateTab();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}
} // namespace MenuUI
