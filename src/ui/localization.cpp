#include "localization.h"
#include "../core/config.h"
#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace {
struct ArabicForms {
    uint16_t isolated;
    uint16_t finalForm;
    uint16_t initialForm;
    uint16_t medialForm;
    bool connectsAfter;
};

const std::unordered_map<uint16_t, ArabicForms>& GetArabicTable() {
    static const std::unordered_map<uint16_t, ArabicForms> tbl = {
        {0x0621, {0xFE80, 0xFE80, 0xFE80, 0xFE80, false}}, // Hamza
        {0x0622, {0xFE81, 0xFE82, 0xFE81, 0xFE82, false}}, // Alef Madda
        {0x0623, {0xFE83, 0xFE84, 0xFE83, 0xFE84, false}}, // Alef Hamza Above
        {0x0624, {0xFE85, 0xFE86, 0xFE85, 0xFE86, false}}, // Waw Hamza
        {0x0625, {0xFE87, 0xFE88, 0xFE87, 0xFE88, false}}, // Alef Hamza Below
        {0x0626, {0xFE89, 0xFE8A, 0xFE8B, 0xFE8C, true}},  // Yeh Hamza
        {0x0627, {0xFE8D, 0xFE8E, 0xFE8D, 0xFE8E, false}}, // Alef
        {0x0628, {0xFE8F, 0xFE90, 0xFE91, 0xFE92, true}},  // Beh
        {0x0629, {0xFE93, 0xFE94, 0xFE93, 0xFE94, false}}, // Teh Marbuta
        {0x062A, {0xFE95, 0xFE96, 0xFE97, 0xFE98, true}},  // Teh
        {0x062B, {0xFE99, 0xFE9A, 0xFE9B, 0xFE9C, true}},  // Theh
        {0x062C, {0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0, true}},  // Jeem
        {0x062D, {0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4, true}},  // Hah
        {0x062E, {0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8, true}},  // Khah
        {0x062F, {0xFEA9, 0xFEAA, 0xFEA9, 0xFEAA, false}}, // Dal
        {0x0630, {0xFEAB, 0xFEAC, 0xFEAB, 0xFEAC, false}}, // Thal
        {0x0631, {0xFEAD, 0xFEAE, 0xFEAD, 0xFEAE, false}}, // Reh
        {0x0632, {0xFEAF, 0xFEB0, 0xFEAF, 0xFEB0, false}}, // Zain
        {0x0633, {0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4, true}},  // Seen
        {0x0634, {0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8, true}},  // Sheen
        {0x0635, {0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC, true}},  // Sad
        {0x0636, {0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0, true}},  // Dad
        {0x0637, {0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4, true}},  // Tah
        {0x0638, {0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8, true}},  // Zah
        {0x0639, {0xFEC9, 0xFECA, 0xFECB, 0xFECC, true}},  // Ain
        {0x063A, {0xFECD, 0xFECE, 0xFECF, 0xFED0, true}},  // Ghain
        {0x0641, {0xFED1, 0xFED2, 0xFED3, 0xFED4, true}},  // Feh
        {0x0642, {0xFED5, 0xFED6, 0xFED7, 0xFED8, true}},  // Qaf
        {0x0643, {0xFED9, 0xFEDA, 0xFEDB, 0xFEDC, true}},  // Kaf
        {0x0644, {0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0, true}},  // Lam
        {0x0645, {0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4, true}},  // Meem
        {0x0646, {0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8, true}},  // Noon
        {0x0647, {0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC, true}},  // Heh
        {0x0648, {0xFEED, 0xFEEE, 0xFEED, 0xFEEE, false}}, // Waw
        {0x0649, {0xFEEF, 0xFEF0, 0xFEEF, 0xFEF0, false}}, // Alef Maksura
        {0x064A, {0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4, true}},  // Yeh
    };
    return tbl;
}

std::vector<uint32_t> DecodeUtf8(const char* s) {
    std::vector<uint32_t> out;
    const auto* p = reinterpret_cast<const uint8_t*>(s);
    while (*p) {
        uint32_t cp = 0;
        if (*p < 0x80) {
            cp = *p++;
        } else if ((*p & 0xE0) == 0xC0 && p[1]) {
            cp = ((*p & 0x1F) << 6) | (p[1] & 0x3F);
            p += 2;
        } else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) {
            cp = ((*p & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
            p += 3;
        } else if ((*p & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
            cp = ((*p & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
            p += 4;
        } else {
            ++p;
            continue;
        }
        out.push_back(cp);
    }
    return out;
}

std::string EncodeUtf8(const std::vector<uint32_t>& cps) {
    std::string out;
    for (uint32_t cp : cps) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

bool IsArabicCodepoint(uint32_t cp) {
    return (cp >= 0x0600 && cp <= 0x06FF) || (cp >= 0xFE70 && cp <= 0xFEFF);
}

std::string ShapeArabicRTL(const char* utf8) {
    auto cps = DecodeUtf8(utf8);
    const auto& tbl = GetArabicTable();
    std::vector<uint32_t> shaped;
    shaped.reserve(cps.size());

    for (size_t i = 0; i < cps.size(); ++i) {
        uint32_t cur = cps[i];
        auto it = tbl.find(static_cast<uint16_t>(cur));
        if (it == tbl.end()) {
            shaped.push_back(cur);
            continue;
        }

        bool prevConnects = false;
        if (i > 0) {
            auto pit = tbl.find(static_cast<uint16_t>(cps[i - 1]));
            if (pit != tbl.end() && pit->second.connectsAfter) prevConnects = true;
        }

        // Lam-Alef ligature
        if (cur == 0x0644 && i + 1 < cps.size()) {
            uint32_t nxt = cps[i + 1];
            uint16_t lig = 0;
            if (nxt == 0x0622) lig = prevConnects ? 0xFEF6 : 0xFEF5;
            else if (nxt == 0x0623) lig = prevConnects ? 0xFEF8 : 0xFEF7;
            else if (nxt == 0x0625) lig = prevConnects ? 0xFEFA : 0xFEF9;
            else if (nxt == 0x0627) lig = prevConnects ? 0xFEFC : 0xFEFB;
            if (lig != 0) {
                shaped.push_back(lig);
                ++i;
                continue;
            }
        }

        bool nextIsArabic = (i + 1 < cps.size() && tbl.find(static_cast<uint16_t>(cps[i + 1])) != tbl.end());
        bool connPrev = prevConnects;
        bool connNext = it->second.connectsAfter && nextIsArabic;

        uint16_t form = it->second.isolated;
        if (connPrev && connNext) form = it->second.medialForm;
        else if (connPrev) form = it->second.finalForm;
        else if (connNext) form = it->second.initialForm;
        shaped.push_back(form);
    }

    // Reverse contiguous Arabic runs (including spaces between Arabic words) for LTR ImGui rendering
    size_t n = shaped.size();
    size_t idx = 0;
    while (idx < n) {
        if (IsArabicCodepoint(shaped[idx])) {
            size_t end = idx;
            while (end < n) {
                if (IsArabicCodepoint(shaped[end])) {
                    ++end;
                } else if ((shaped[end] == ' ' || shaped[end] == '-' || shaped[end] == '/') &&
                           end + 1 < n && IsArabicCodepoint(shaped[end + 1])) {
                    ++end;
                } else {
                    break;
                }
            }
            std::reverse(shaped.begin() + idx, shaped.begin() + end);
            idx = end;
        } else {
            ++idx;
        }
    }

    return EncodeUtf8(shaped);
}

struct TranslationEntry {
    const char* en;
    const char* ar;
    const char* es;
    const char* ru;
    const char* pt;
    const char* nl;
    const char* de;
};

const std::unordered_map<std::string, TranslationEntry>& GetDict() {
    static const std::unordered_map<std::string, TranslationEntry> d = {
        {"tab_player_combat", {"Player & Combat", "اللاعب والقتال", "Jugador y Combate", "Игрок и Бой", "Jogador e Combate", "Speler & Gevecht", "Spieler & Kampf"}},
        {"tab_camera_photo", {"Camera & Photo", "الكاميرا والتصوير", "Cámara y Foto", "Камера и Фото", "Câmera e Foto", "Camera & Foto", "Kamera & Foto"}},
        {"tab_world_tp", {"World & Teleport", "العالم والانتقال", "Mundo y Teletransporte", "Мир и Телепорт", "Mundo e Teleporte", "Wereld & Teleport", "Welt & Teleport"}},
        {"tab_sys_diag", {"System & Diagnostics", "النظام والسجل", "Sistema y Diagnóstico", "Система и Диагностика", "Sistema e Diagnóstico", "Systeem & Diagnose", "System & Diagnose"}},
        {"tab_update", {"Update", "التحديثات", "Actualizar", "Обновления", "Atualizar", "Update", "Updates"}},
        {"sub_survival", {"Survival & Movement", "البقاء والحركة", "Supervivencia y Movimiento", "Выживание и Движение", "Sobrevivência e Movimento", "Overleven & Beweging", "Überleben & Bewegung"}},
        {"sub_weapons", {"Weapons & Mods", "الأسلحة والتعديلات", "Armas y Modificaciones", "Оружие и Моды", "Armas e Mods", "Wapens & Mods", "Waffen & Mods"}},
        {"sub_fov", {"Camera & FOV", "الكاميرا والـ FOV", "Cámara y FOV", "Камера и FOV", "Câmera e FOV", "Camera & FOV", "Kamera & FOV"}},
        {"sub_photo", {"Photo Mode", "وضع التصوير", "Modo Foto", "Фоторежим", "Modo Foto", "Fotomodus", "Fotomodus"}},
        {"sub_tp", {"Teleport", "الانتقال السريع", "Teletransporte", "Телепорт", "Teleporte", "Teleport", "Teleport"}},
        {"sub_time_weather", {"Time & Weather", "الوقت والطقس", "Hora y Clima", "Время и Погода", "Hora e Clima", "Tijd & Weer", "Zeit & Wetter"}},
        {"sub_world_gfx", {"World & Graphics", "العالم والجرافيك", "Mundo y Gráficos", "Мир и Графика", "Mundo e Gráficos", "Wereld & Grafisch", "Welt & Grafik"}},
        {"sub_prog", {"Progression", "التقدم والمهارات", "Progreso", "Прогресс", "Progressão", "Voortgang", "Fortschritt"}},
        {"sub_hotkeys", {"Hotkeys", "الاختصارات", "Atajos", "Клавиши", "Atalhos", "Sneltoetsen", "Tastenkürzel"}},
        {"sub_diag", {"Feature Tracker & Log", "تتبع المميزات والسجل", "Registro y Diagnóstico", "Трекер и Лог", "Rastreador e Log", "Logboek & Diagnose", "Feature-Tracker & Log"}},

        {"bd_player_wep", {"Player & Weapons", "اللاعب والأسلحة", "Jugador y Armas", "Игрок и Оружие", "Jogador e Armas", "Speler & Wapens", "Spieler & Waffen"}},
        {"bd_fov_photo", {"FOV & Photo Mode", "الـ FOV والتصوير", "FOV y Modo Foto", "FOV и Фоторежим", "FOV e Modo Foto", "FOV & Fotomodus", "FOV & Fotomodus"}},
        {"bd_sys", {"System", "النظام", "Sistema", "Система", "Sistema", "Systeem", "System"}},

        {"hdr_survival_stealth", {"Survival & Stealth", "البقاء والتخفي", "Supervivencia y Sigilo", "Выживание и Стелс", "Sobrevivência e Furtividade", "Overleven & Stealth", "Überleben & Tarnung"}},
        {"hdr_survival_money", {"Survival & Money", "البقاء والفلوس", "Supervivencia y Dinero", "Выживание и Деньги", "Sobrevivência e Dinheiro", "Overleven & Geld", "Überleben & Geld"}},
        {"hdr_movement", {"Movement", "الحركة", "Movimiento", "Движение", "Movimento", "Beweging", "Bewegung"}},
        {"hdr_ammo", {"Ammo & Ballistics", "الذخيرة والأسلحة", "Munición y Balística", "Патроны и Баллистика", "Munição e Balística", "Munitie & Ballistiek", "Munition & Ballistik"}},
        {"hdr_wep_ammo", {"Weapons & Ammo", "الأسلحة والذخيرة", "Armas y Munición", "Оружие и Патроны", "Armas e Munição", "Wapens & Munitie", "Waffen & Munition"}},
        {"hdr_wep_custom", {"Weapon & Mod Customizer", "تخصيص السلاح", "Personalizar Arma", "Выбор Оружия", "Personalizar Arma", "Wapen Aanpassen", "Waffen-Anpassung"}},
        {"hdr_fp_offset", {"First-Person View / Camera Offsets", "تعديل مكان الكاميرا", "Desplazamiento Cámara 1P", "Смещение Камеры 1-го лица", "Deslocamento Câmera 1P", "1e Persoon Camera-offset", "1.-Person-Kamera-Offset"}},
        {"hdr_fov", {"First-Person FOV (Native Hook)", "منظور الرؤية (FOV)", "FOV Primera Persona", "Угол обзора (FOV)", "FOV Primeira Pessoa", "1e Persoon FOV", "1.-Person-FOV"}},
        {"hdr_photo_controls", {"Free-Cam Controls (Active when Menu is Closed)", "التحكم في الكاميرا (لما تقفل القائمة)", "Controles Cámara Libre (Menú cerrado)", "Управление камерой (меню закрыто)", "Controles Câmera Livre (Menu fechado)", "Vrije Camera (Menu gesloten)", "Freie Kamera (Menü geschlossen)"}},
        {"hdr_pos_marker", {"Current Position & Map Marker", "المكان الحالي وعلامة الخريطة", "Posición Actual y Marcador", "Текущая позиция и метка", "Posição Atual e Marcador", "Huidige Positie & Kaartmarkering", "Aktuelle Position & Kartenmarkierung"}},
        {"hdr_custom_xyz", {"Custom XYZ Teleport", "انتقال لإحداثيات XYZ", "Teletransporte XYZ", "Телепорт по XYZ", "Teleporte XYZ", "Aangepaste XYZ Teleport", "Benutzerdefinierter XYZ-Teleport"}},
        {"hdr_tod", {"Time of Day", "وقت اليوم", "Hora del Día", "Время суток", "Hora do Dia", "Tijd van de Dag", "Tageszeit"}},
        {"hdr_weather", {"Weather & Atmosphere", "الطقس والجو", "Clima y Atmósfera", "Погода и Атмосфера", "Clima e Atmosfera", "Weer & Atmosfeer", "Wetter & Atmosphäre"}},
        {"hdr_render_hud", {"Rendering & HUD", "العرض والواجهة", "Gráficos y HUD", "Графика и HUD", "Gráficos e HUD", "Rendering & HUD", "Rendering & HUD"}},
        {"hdr_prog", {"Progression & Unlocks", "التقدم والفتح", "Progreso y Desbloqueos", "Прогресс и Разблокировка", "Progressão e Desbloqueios", "Voortgang & Ontgrendelen", "Fortschritt & Freischaltungen"}},
        {"hdr_updates", {"Updates & Links", "التحديثات والروابط", "Actualizaciones y Enlaces", "Обновления и Ссылки", "Atualizações e Links", "Updates & Links", "Updates & Links"}},

        {"god_mode", {"God Mode (Invincible)", "قوة خارقة (ما بتموتش)", "Modo Dios (Invencible)", "Режим Бога (Бессмертие)", "Modo Deus (Invencível)", "God Mode (Onsterfelijk)", "Unverwundbarkeit (God Mode)"}},
        {"hidden_zombie", {"Hidden from Enemies & Animals (-zombieai)", "مخفي عن الأعداء والحيوانات", "Oculto de Enemigos y Animales", "Невидимость для врагов и животных", "Oculto de Inimigos e Animais", "Verborgen voor Vijanden & Dieren", "Vor Feinden & Tieren versteckt"}},
        {"freeze_money", {"Freeze Max Money ($999,999)", "تثبيت الفلوس على الماكس", "Congelar Dinero Máximo", "Заморозить макс. деньги", "Congelar Dinheiro Máximo", "Max Geld Bevriezen", "Max. Geld einfrieren"}},
        {"add_money", {"Add Money", "أضف فلوس", "Añadir Dinero", "Добавить деньги", "Adicionar Dinheiro", "Geld Toevoegen", "Geld hinzufügen"}},
        {"full_armor", {"Full Armor", "درع كامل", "Armadura Completa", "Полная броня", "Armadura Completa", "Volledig Pantser", "Volle Rüstung"}},
        {"medkit", {"Medkit", "علاج", "Botiquín", "Аптечка", "Kit Médico", "Medkit", "Medikit"}},
        {"wallet_note", {"Note: Money is capped by your crafted Wallet capacity in Far Cry 3.", "ملحوظة: الفلوس آخرها سعة المحفظة بتاعتك في اللعبة.", "Nota: El dinero está limitado por la capacidad de tu cartera.", "Примечание: Деньги ограничены вместимостью вашего кошелька.", "Nota: O dinheiro é limitado pela capacidade da sua carteira.", "Opmerking: Geld is beperkt tot de capaciteit van je portemonnee.", "Hinweis: Geld ist durch die Kapazität deiner Geldbörse begrenzt."}},
        {"inf_oxygen", {"Infinite Oxygen (Underwater)", "أكسجين لا نهائي تحت المية", "Oxígeno Infinito", "Бесконечный кислород", "Oxigênio Infinito", "Oneindige Zuurstof", "Unendlich Sauerstoff"}},
        {"fire_immunity", {"Fire Immunity", "مناعة ضد النار", "Inmunidad al Fuego", "Иммунитет к огню", "Imunidade ao Fogo", "Vuurimmuniteit", "Feuerimmunität"}},
        {"always_slide", {"Always Slide Mode", "وضع التزحلق دايما", "Modo Deslizar Siempre", "Всегда скользить", "Sempre Deslizar", "Altijd Glijden", "Immer Rutschen"}},

        {"inf_ammo", {"Unlimited Ammo (Guns, Grenades, Molotovs, C4, Arrows)", "ذخيرة لا نهائية (كل الأسلحة والقنابل)", "Munición Infinita", "Бесконечные патроны и гранаты", "Munição Infinita", "Oneindige Munitie", "Unendlich Munition"}},
        {"inf_rel", {"Unlimited Weapon Reliability (No Jamming / Degradation)", "الأسلحة ما تبوظش ولا تعلق", "Fiabilidad Infinita (Sin atascos)", "Оружие не ломается и не клинит", "Confiabilidade Infinita (Sem travar)", "Onbeperkte Betrouwbaarheid", "Keine Ladehemmung / Abnutzung"}},
        {"ohk_arrows", {"One-Hit Kill Arrows", "الأسهم تقتل من ضربة واحدة", "Flechas Letales (1 golpe)", "Смертельные стрелы (1 выстрел)", "Flechas Letais (1 acerto)", "Dodelijk Pijl-en-Boog (1 hit)", "Tödliche Pfeile (1 Treffer)"}},
        {"refill_ammo", {"Refill Ammo & Gadgets", "املأ الذخيرة والأدوات", "Rellenar Munición", "Пополнить патроны", "Recarregar Munição", "Munitie Bijvullen", "Munition auffüllen"}},
        {"unlock_shop", {"Unlock Shop Weapons & 4 Slots", "افتح أسلحة المحل والـ 4 خانات", "Desbloquear Tienda y 4 Ranuras", "Открыть магазин и 4 слота", "Desbloquear Loja e 4 Slots", "Ontgrendel Winkel & 4 Slots", "Shop-Waffen & 4 Slots freischalten"}},
        {"best_loadout", {"Equip Best Loadout", "جهز أفضل أسلحة", "Equipar Mejor Equipo", "Лучшее снаряжение", "Equipar Melhor Loadout", "Beste Uitrusting", "Beste Ausrüstung"}},
        {"replace_wep", {"Replace Currently Held Weapon", "بدل السلاح اللي في إيدي", "Reemplazar Arma Actual", "Заменить текущее оружие", "Substituir Arma Atual", "Huidig Wapen Vervangen", "Aktuelle Waffe ersetzen"}},
        {"give_wep", {"Give Selected Weapon", "هات السلاح المختار", "Dar Arma Seleccionada", "Выдать выбранное оружие", "Dar Arma Selecionada", "Geef Geselecteerd Wapen", "Ausgewählte Waffe geben"}},
        {"reset_fp_off", {"Reset FP Camera Offset", "رجع الكاميرا للأصل", "Restablecer Desplazamiento", "Сбросить смещение", "Resetar Deslocamento", "Reset Camera-offset", "Kamera-Offset zurücksetzen"}},

        {"enable_fov", {"Enable Custom FOV Override", "تفعيل تعديل الـ FOV", "Activar FOV Personalizado", "Включить свой FOV", "Ativar FOV Personalizado", "Aangepaste FOV Inschakelen", "Eigenes FOV aktivieren"}},
        {"fov_slider", {"On-Foot + Vehicles FOV", "الـ FOV (على رجلك + العربيات)", "FOV A Pie y Vehículos", "FOV (Пешком + Транспорт)", "FOV A Pé e Veículos", "FOV (Te Voet + Voertuigen)", "FOV (Zu Fuß + Fahrzeuge)"}},
        {"reset", {"Reset", "إعادة ضبط", "Reiniciar", "Сброс", "Resetar", "Reset", "Zurücksetzen"}},

        {"enable_photo", {"Enable Photo Mode", "تفعيل وضع التصوير", "Activar Modo Foto", "Включить Фоторежим", "Ativar Modo Foto", "Fotomodus Inschakelen", "Fotomodus aktivieren"}},
        {"photo_speed", {"Photo Camera Speed", "سرعة كاميرا التصوير", "Velocidad Cámara Foto", "Скорость камеры", "Velocidade da Câmera", "Fotomodus Snelheid", "Fotokamera-Geschwindigkeit"}},
        {"photo_fov", {"Photo Camera FOV", "زاوية التصوير (FOV)", "FOV Cámara Foto", "FOV Фотокамеры", "FOV da Câmera Foto", "Fotomodus FOV", "Fotokamera-FOV"}},
        {"capture_png", {"Capture HUD-less PNG Now", "صور صورة PNG بدون واجهة", "Capturar PNG sin HUD", "Снять PNG без HUD", "Capturar PNG sem HUD", "Maak PNG zonder HUD", "PNG ohne HUD aufnehmen"}},

        {"tp_marker", {"Teleport to Map Marker", "انتقل لعلامة الخريطة", "Teletransportar al Marcador", "Телепорт к метке", "Teleportar ao Marcador", "Teleport naar Markering", "Zur Kartenmarkierung teleportieren"}},
        {"tp_back", {"Teleport: Back", "رجوع للمكان السابق", "Teletransporte: Atrás", "Телепорт: Назад", "Teleporte: Voltar", "Teleport: Terug", "Teleport: Zurück"}},
        {"tp_xyz", {"Teleport to Custom XYZ", "انتقل لإحداثيات XYZ", "Teletransportar a XYZ", "Телепорт по XYZ", "Teleportar para XYZ", "Teleport naar XYZ", "Zu XYZ teleportieren"}},
        {"add_xp", {"+5,000 XP", "+5,000 خبرة", "+5,000 XP", "+5,000 Опыта", "+5,000 XP", "+5,000 XP", "+5.000 EP"}},
        {"copy_pos", {"Copy Live Pos to XYZ", "انسخ مكاني الحالي", "Copiar Posición Actual", "Копировать позицию", "Copiar Posição Atual", "Kopieer Huidige Positie", "Aktuelle Position kopieren"}},

        {"lock_time", {"Lock Time", "تثبيت الوقت", "Bloquear Hora", "Заморозить время", "Travar Hora", "Tijd Vergrendelen", "Zeit sperren"}},
        {"storm_active", {"Storm Active", "تشغيل العاصفة", "Tormenta Activa", "Шторм", "Tempestade Ativa", "Storm Actief", "Sturm aktiv"}},
        {"reset_weather", {"Reset Weather to Natural", "رجع الطقس طبيعي", "Restablecer Clima", "Сбросить погоду", "Resetar Clima", "Reset Weer", "Wetter zurücksetzen"}},

        {"hide_hud", {"Hide Game HUD", "إخفاء واجهة اللعبة", "Ocultar HUD", "Скрыть HUD", "Ocultar HUD", "HUD Verbergen", "HUD ausblenden"}},
        {"hide_tags", {"Hide Tag Icons", "إخفاء علامات الأعداء", "Ocultar Iconos", "Скрыть иконки меток", "Ocultar Ícones", "Markeringen Verbergen", "Markierungen ausblenden"}},
        {"dis_dof", {"Disable Depth of Field", "إلغاء عزل الخلفية (DOF)", "Desactivar Profundidad de Campo", "Отключить глубину резкости", "Desativar Profundidade de Campo", "Scherptediepte Uitschakelen", "Tiefenschärfe deaktivieren"}},
        {"dis_mblur", {"Disable Motion Blur", "إلغاء تشويش الحركة", "Desactivar Desenfoque", "Отключить размытие", "Desativar Motion Blur", "Bewegingsonscherpte Uitschakelen", "Bewegungsunschärfe deaktivieren"}},
        {"dis_ssao", {"Disable SSAO", "إلغاء الـ SSAO", "Desactivar SSAO", "Отключить SSAO", "Desativar SSAO", "SSAO Uitschakelen", "SSAO deaktivieren"}},
        {"show_fps", {"Show FPS Counter (Overlay)", "عرض عداد الـ FPS", "Mostrar FPS", "Показать счётчик FPS", "Mostrar FPS", "Toon FPS Teller", "FPS-Zähler anzeigen"}},

        {"unlock_all_skills", {"Unlock All Skills, Crafting & Menus", "افتح كل المهارات والصناعة", "Desbloquear Habilidades y Crafteo", "Открыть все навыки и крафт", "Desbloquear Habilidades e Craft", "Ontgrendel Alle Vaardigheden", "Alle Fähigkeiten & Crafting freischalten"}},
        {"unlock_tattoo", {"Unlock Whole Tattoo", "افتح الوشم بالكامل", "Desbloquear Tatuaje Completo", "Открыть всю татуировку", "Desbloquear Tatuagem Completa", "Ontgrendel Volledige Tattoo", "Gesamtes Tatau freischalten"}},
        {"quick_save", {"Quick Save Open World", "حفظ سريع للعالم", "Guardado Rápido", "Быстрое сохранение", "Salvamento Rápido", "Snel Opslaan", "Schnellspeichern"}},

        {"language_lbl", {"Language", "اللغة", "Idioma", "Язык", "Idioma", "Taal", "Sprache"}},

        {"pm_fwd_back", {"Move Forward / Backward", "الحركة للأمام / للخلف", "Mover Adelante / Atrás", "Движение Вперёд / Назад", "Mover Frente / Trás", "Vooruit / Achteruit", "Vorwärts / Rückwärts"}},
        {"pm_strafe", {"Strafe Left / Right", "الحركة لليسار / لليمين", "Mover Izquierda / Derecha", "Движение Влево / Вправо", "Mover Esquerda / Direita", "Links / Rechts", "Links / Rechts"}},
        {"pm_angle", {"Camera Angle (Up / Down / Left / Right): Arrow Keys", "زاوية الكاميرا (فوق / تحت / يمين / شمال): الأسهم", "Ángulo de Cámara: Flechas", "Угол камеры: Стрелки", "Ângulo da Câmera: Setas", "Camerahoek: Pijltjestoetsen", "Kamerawinkel: Pfeiltasten"}},
        {"pm_alt", {"Move Altitude Up / Down", "الارتفاع لأعلى / لأسفل", "Subir / Bajar Altitud", "Высота Вверх / Вниз", "Subir / Descer Altitude", "Hoogte Omhoog / Omlaag", "Höhe Hoch / Runter"}},
        {"pm_mouse", {"Mouse Look (Optional): Hold Right Mouse Button", "التحكم بالماوس: اضغط كليك يمين", "Mirar con Ratón: Mantener Clic Derecho", "Обзор мышью: Удерживать ПКМ", "Olhar com Mouse: Segurar Botão Direito", "Muis Kijken: Rechtermuisknop inhouden", "Maus-Umsicht: Rechte Maustaste halten"}},
        {"pm_speed", {"Fast / Slow Speed: Shift / Ctrl", "سرعة عالية / بطيئة: Shift / Ctrl", "Velocidad Rápida / Lenta: Shift / Ctrl", "Быстро / Медленно: Shift / Ctrl", "Velocidade Rápida / Lenta: Shift / Ctrl", "Snel / Langzaam: Shift / Ctrl", "Schnell / Langsam: Shift / Strg"}},

        {"hdr_hotkeys", {"Hotkeys (Type key name like F7, Insert, Space + Enter)", "الاختصارات (اكتب اسم الزر واضغط Enter)", "Atajos (Escribe tecla y pulsa Enter)", "Клавиши (Введите клавишу и Enter)", "Atalhos (Digite a tecla e Enter)", "Sneltoetsen (Typ toets en druk Enter)", "Tastenkürzel (Taste eingeben + Enter)"}},
        {"hk_toggle_menu", {"Toggle Menu", "فتح/قفل القائمة", "Alternar Menú", "Открыть/закрыть меню", "Alternar Menu", "Menu Schakelen", "Menü umschalten"}},
        {"hk_toggle_photo", {"Toggle Photo Mode", "تفعيل وضع التصوير", "Alternar Modo Foto", "Фоторежим", "Alternar Modo Foto", "Fotomodus Schakelen", "Fotomodus umschalten"}},
        {"hk_capture", {"Capture Photo PNG", "تصوير PNG", "Capturar PNG", "Снять PNG", "Capturar PNG", "PNG Opslaan", "PNG aufnehmen"}},
        {"hk_tp_marker", {"Teleport to Marker", "انتقال للعلامة", "Teletransporte al Marcador", "Телепорт к метке", "Teleportar ao Marcador", "Teleport naar Markering", "Zur Markierung teleportieren"}},
        {"hdr_photo_keys", {"Photo Mode Movement Keys", "أزرار حركة وضع التصوير", "Teclas de Modo Foto", "Клавиши фоторежима", "Teclas do Modo Foto", "Fotomodus Toetsen", "Fotomodus-Tasten"}},
        {"hk_p_fwd", {"Photo Forward", "تصوير للأمام", "Foto Adelante", "Фото Вперёд", "Foto Frente", "Foto Vooruit", "Foto Vorwärts"}},
        {"hk_p_back", {"Photo Backward", "تصوير للخلف", "Foto Atrás", "Фото Назад", "Foto Trás", "Foto Achteruit", "Foto Rückwärts"}},
        {"hk_p_left", {"Photo Left", "تصوير لليسار", "Foto Izquierda", "Фото Влево", "Foto Esquerda", "Foto Links", "Foto Links"}},
        {"hk_p_right", {"Photo Right", "تصوير لليمين", "Foto Derecha", "Фото Вправо", "Foto Direita", "Foto Rechts", "Foto Rechts"}},
        {"hk_p_up", {"Photo Up", "تصوير لأعلى", "Foto Arriba", "Фото Вверх", "Foto Cima", "Foto Omhoog", "Foto Hoch"}},
        {"hk_p_down", {"Photo Down", "تصوير لأسفل", "Foto Abajo", "Фото Вниз", "Foto Baixo", "Foto Omlaag", "Foto Runter"}},

        {"upd_nexus", {"Update Mod via Nexus mods", "تحديث المود من Nexus Mods", "Actualizar vía Nexus Mods", "Обновить через Nexus Mods", "Atualizar via Nexus Mods", "Update via Nexus Mods", "Mod über Nexus Mods aktualisieren"}},
        {"upd_github", {"GitHub Page", "صفحة GitHub", "Página de GitHub", "Страница GitHub", "Página do GitHub", "GitHub Pagina", "GitHub-Seite"}},
        {"upd_links", {"Sensin Links", "روابط Sensin", "Enlaces de Sensin", "Ссылки Sensin", "Links do Sensin", "Sensin Links", "Sensin-Links"}},
    };
    return d;
}

std::unordered_map<std::string, std::string> g_arCache;
} // namespace

namespace Loc {
Lang ParseLangCode(const std::string& code) {
    if (code == "ar") return Lang::AR;
    if (code == "es") return Lang::ES;
    if (code == "ru") return Lang::RU;
    if (code == "pt") return Lang::PT;
    if (code == "nl") return Lang::NL;
    if (code == "de") return Lang::DE;
    return Lang::EN;
}

const char* GetLangCode(Lang lang) {
    switch (lang) {
        case Lang::AR: return "ar";
        case Lang::ES: return "es";
        case Lang::RU: return "ru";
        case Lang::PT: return "pt";
        case Lang::NL: return "nl";
        case Lang::DE: return "de";
        default: return "en";
    }
}

const char* GetLangDisplayName(Lang lang) {
    switch (lang) {
        case Lang::AR: return "Arabic (Egyptian)";
        case Lang::ES: return "Espanol";
        case Lang::RU: return "Russian";
        case Lang::PT: return "Portugues";
        case Lang::NL: return "Nederlands";
        case Lang::DE: return "Deutsch";
        default: return "English";
    }
}

Lang GetCurrentLang() {
    return ParseLangCode(Config::Get().language);
}

void SetCurrentLang(Lang lang) {
    Config::Get().language = GetLangCode(lang);
    Config::Save();
}

const char* T(const char* key) {
    const auto& dict = GetDict();
    auto it = dict.find(key);
    if (it == dict.end()) return key;

    Lang l = GetCurrentLang();
    switch (l) {
        case Lang::AR: {
            auto cit = g_arCache.find(key);
            if (cit != g_arCache.end()) return cit->second.c_str();
            auto res = g_arCache.emplace(key, ShapeArabicRTL(it->second.ar));
            return res.first->second.c_str();
        }
        case Lang::ES: return it->second.es;
        case Lang::RU: return it->second.ru;
        case Lang::PT: return it->second.pt;
        case Lang::NL: return it->second.nl;
        case Lang::DE: return it->second.de;
        default: return it->second.en;
    }
}
} // namespace Loc
