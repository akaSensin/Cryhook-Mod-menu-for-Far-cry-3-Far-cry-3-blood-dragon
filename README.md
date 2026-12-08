> [!CAUTION]
> **WARNING: THIS MOD IS FAN-MADE AND UNOFFICIAL. IT CONTAINS NO REVERSE ENGINEERING AND DOES NOT ENABLE ANY ONLINE FUNCTIONS.**

# CryHook — Far Cry 3 & Blood Dragon (DX11 + DX9)

![CryHook Far Cry 3 In-Game](Docs/Screenshots/Far%20cry%20In%20game%20test.png)
![CryHook Blood Dragon In-Game](Docs/Screenshots/Far%20cry%203%20blood%20dragon%20In%20game%20test.png)

Made by sensin or akasensin on GitHub
Website: https://bio.site/Sensin.mod
GitHub: https://github.com/akaSensin
Nexus Mods: https://www.nexusmods.com/profile/Itssensin/mods

---

## Supported UI Languages

- **English**: This mod supports **English**.
- **العامية المصرية (Egyptian Arabic)**: المود ده بيدعم **العامية المصرية**.
- **Español (Spanish)**: Este mod es compatible con **Español**.
- **Русский (Russian)**: Этот мод поддерживает **Русский** язык.
- **Português (Portuguese)**: Este mod oferece suporte para **Português**.
- **Nederlands (Dutch)**: Deze mod ondersteunt **Nederlands**.
- **Deutsch (German)**: Diese Mod unterstützt **Deutsch**.

*(Switch languages anytime from the dropdown at the top of the in-game menu.)*

---

## Overview

A native in-game C++ ImGui Mod Menu (`dinput8.dll` proxy) for **Far Cry 3 (PC)** and **Far Cry 3: Blood Dragon (PC)**.
It automatically detects whether you launch **`farcry3_d3d11.exe` / `fc3_blooddragon_d3d11.exe` (DirectX 11)** or **`farcry3.exe` / `fc3_blooddragon.exe` (DirectX 9)** and hooks the active renderer and engine systems without replacing any game files. When placed in **Far Cry 3: Blood Dragon**, it automatically switches to a dedicated cyber-cyan Blood Dragon UI with streamlined options.

### Which Executable Should You Use (`farcry3.exe` vs `farcry3_d3d11.exe`)?
- **`farcry3_d3d11.exe` (Recommended)**: Uses DirectX 11 (`FC3_d3d11.dll`) with superior visuals and multithreaded rendering.
- **`farcry3.exe` (Normal / DX9)**: Uses DirectX 9 (`FC3.dll`) for older GPUs or legacy compatibility.
- **No Conflict**: This mod works on **both** executables automatically.

---

## Compatibility

- Designed to work on **any PC version of Far Cry 3**, and **tested with the "Far Cry 3 - Duology" version**.
- Works with Steam, Ubisoft Connect, or PC CD copies:
  - Buy on Steam: https://store.steampowered.com/app/220240/Far_Cry_3/
  - Buy / Info on Ubisoft: https://www.ubisoft.com/en-us/game/far-cry/far-cry-3
  - Standard PC retail CD copies may also work.

---

## Installation

1. Copy `dinput8.dll` into your `Far Cry 3\bin\` (or `Far Cry 3 - Blood Dragon\bin\`) folder.
2. Launch the game normally (`farcry3_d3d11.exe` recommended).
3. Press **`Insert`** in-game to open/close the Mod Menu.
4. **Blood Dragon Black Screen Tip**: If you run `fc3_blooddragon.exe` or `fc3_blooddragon_d3d11.exe` and get a black screen, press **`Alt + Enter`** so the black screen goes away.
5. **Blood Dragon Launch Error Tip**: If you get an error opening `fc3_blooddragon.exe`, try `fc3_blooddragon_d3d11.exe` (or vice versa) — especially on cracked, non-Steam/non-Ubisoft, or DRM-free versions.

---

## Default Hotkeys (`fc3_mod_menu.ini`)

- **`Insert`** — Toggle Mod Menu
- **`F8`** — Enable / Disable Photo Mode (Free-Cam)
- **`F9`** — Capture HUD-less PNG Screenshot (saved to `Far Cry 3\Screenshots\`)
- **`F10`** — Teleport to Map Marker

---

## Features

- **Player**: God Mode, Hidden from Enemies & Animals (`-zombieai`) *(works to hide you from enemies and animals, but killing them while it is enabled won't show them drop dead until you disable the option after shooting them)*, Freeze Max Money (`$999,999`) & `Add Money` *(capped by your crafted Wallet capacity)*, Full Armor, `Medkit`, `+5,000 XP`, Infinite Oxygen, Fire Immunity, Always Slide. *(Note: High/Super Jump was removed because upward position boosting triggers loading screens and feels awkward in gameplay.)*
- **Weapons & Mods**: Unlimited Ammo (guns, grenades, molotovs, C4, mines, arrows), **Unlimited Weapon Reliability** *(prevents weapons such as rusty enemy pickups from jamming or degrading)*, One-Hit Kill Arrows, Unlock All Shop Weapons & 4 Slots, Weapon & Mod Customizer, Best 4-Slot Loadout preset, FP Camera Offsets.
  - *Important Weapon Note*: **Give Selected Weapon** might not work with every weapon, and if you already have 4 weapons equipped it may not replace them — in that case, visit a store on the map to swap/replace the weapons you want.
- **Camera & FOV**: **On-Foot + Vehicles FOV** slider with Reset button. *(Note: Far Cry 3 uses a single global FOV override for both on-foot and vehicles, so one shared slider controls both. 3rd-person camera was also intentionally removed because Far Cry 3 is not designed for 3rd-person — player animations, viewmodels, and camera clipping look awful in 3rd-person.)*
- **Photo Mode**: Free-Cam + `F9` HUD-less PNG capture. *(Honest Note: Photo Mode is not perfect by any means. We tried 4–5+ times to improve world freeze and controls and it is still rough, so it may be useful in some situations and is included if you want it.)*
- **Teleport**: Teleport to Custom Map Marker (`F10`), `Teleport: Back` (return to previous position), Custom XYZ Teleport.
- **Time & Weather**: Time of Day (0-24h) + Lock Time, Storm Toggle & Intensity, Sun Yaw, Reset Weather to Natural.
- **World & Graphics**: Hide HUD, Hide Tag Icons, Disable DOF/Motion Blur/SSAO, Native FPS Counter Overlay.
- **Progression, Tools & Update Tab**: Add XP, Add Skill Points, Unlock All Skills/Crafting/Menus/Tattoo, Console & Lua Command Runner, Live Log Viewer, and a dedicated **Update** tab (Nexus Mods, GitHub Page, Sensin Links).
- **Far Cry 3: Blood Dragon Profile (Automatic)**: Using the exact same `dinput8.dll` in `Far Cry 3 - Blood Dragon\bin\` displays a cyber-cyan Blood Dragon menu with God Mode, Hidden from Enemies & Animals (`-zombieai`), Full Armor, Medkit, Add XP, Unlimited Ammo, Money, FP Weapon Camera Offsets, FOV, Photo Mode, and Teleport (including `Teleport: Back`). *(Note: Time of Day options are intentionally omitted in Blood Dragon because the entire game is set in one fixed time/aesthetic.)*

---

## Crashes, Bug Reports & Support

**Please note:** This mod hooks deep native engine internals, so **the mod might crash** in some setups or versions.
If it crashes or you hit a bug, report it on **GitHub** (https://github.com/akaSensin) or **Nexus Mods** (https://www.nexusmods.com/profile/Itssensin/mods) and please include:
1. Your **`fc3_mod_menu.log`** file (generated in `bin\`).
2. **What version of the game** you have.
3. **Where you got it** (Steam, Ubisoft, CD, etc.), **whether it is DRM-free or not**, and **where exactly** you got it from.

---

# النسخة المصرية (Egyptian Arabic)

**صُنع بواسطة sensin أو akasensin على GitHub**
الموقع: https://bio.site/Sensin.mod
GitHub: https://github.com/akaSensin
Nexus Mods: https://www.nexusmods.com/profile/Itssensin/mods

## اللغات المدعومة في واجهة المود
- المود ده بيدعم: **العامية المصرية**، **English**، **Español**، **Русский**، **Português**، **Nederlands**، **Deutsch** (تقدر تغير اللغة من القائمة اللي فوق في واجهة المود في أي وقت).

## نظرة عامة والتثبيت
ده مود مدمج جوا اللعبة (`dinput8.dll`) لـ **Far Cry 3** و **Far Cry 3: Blood Dragon** (بيدعم DirectX 11 و DirectX 9 تلقائي من غير ما تبدل أي ملفات أصلية).
1. انسخ ملف `dinput8.dll` وحطه جوا فولدر `bin\` (جنب ملف تشغيل اللعبة).
2. شغل اللعبة عادي (يفضل `farcry3_d3d11.exe`).
3. دوس **`Insert`** جوا اللعبة عشان تفتح وتقفل قائمة المود.

## ملاحظات مهمة عن المميزات
- **مخفي عن الأعداء والحيوانات (`-zombieai`)**: الخيار ده شغال وبيخفيك عن الأعداء والحيوانات، لكن لو قتلتهم وهو شغال مش هيبان إنهم ماتوا وهيقفوا مكانهم لحد ما تقفل الخيار بعد ما تضربهم، ساعتها هتلاقيهم وقعوا وماتوا.
- **الفلوس (`Add Money`)**: الفلوس في Far Cry 3 محكومة بسعة المحفظة بتاعتك في اللعبة، فلو المحفظة عندك مليانة على الآخر مش هتزيد عن الحد بتاعها.
- **إضافة الأسلحة (`Give Selected Weapon`)**: ممكن ما تشتغلش مع كل الأسلحة، ولو معاك 4 أسلحة بالفعل ممكن ما تبدلهمش — في الحالة دي هتحتاج تروح لأي محل أسلحة على الخريطة عشان تبدل السلاح اللي عايزه.
- **وضع التصوير (`Photo Mode`)**: وضع التصوير مش مثالي خالص؛ حاولنا أكتر من 4 أو 5 مرات نحسن تجميد اللعبة والتحكم ولسه فيه مشاكل ومش أحسن حاجة، بس موجود لو حابب تجربه في بعض اللقطات.
- **منظور الرؤية (`On-Foot + Vehicles FOV`)**: اللعبة بتستخدم قيمة واحدة للـ FOV على رجلك وجوا العربيات، وكاميرا الشخص الثالث اتشالت لأن اللعبة مش مصممة ليها وبتطلع وحشة جداً.
- **القفز العالي (`High Jump`)**: اتشال لأنه كان بيعمل شاشة تحميل فجأة وشكلها مش حلو في اللعب.
- **Far Cry 3: Blood Dragon**: لو حطيت نفس ملف `dinput8.dll` في فولدر `bin\` بتاع Blood Dragon هيظهرلك قايمة بلون مختلف وإعدادات أبسط (ومن غير تغيير الوقت لأن اللعبة كلها في وقت واحد ثابت). ولو طلعلك خطأ عند فتح `fc3_blooddragon.exe` جرب `fc3_blooddragon_d3d11.exe` أو العكس (خصوصاً لو النسخة مكركة أو مش من Steam / Ubisoft أو بدون DRM).

## الأعطال والتبليغ عن المشاكل (Crashes)
المود بيتعامل مع ملفات اللعبة الداخلية، فـ **ممكن المود يسبب كراش (Crash)** في بعض النسخ أو الأجهزة.
لو حصل كراش، ابعتلنا على **GitHub** أو **Nexus Mods** وحط مع البلاغ:
1. ملف **`fc3_mod_menu.log`** (هتلاقيه في فولدر `bin\`).
2. **إصدار اللعبة** اللي عندك إيه.
3. **جبت اللعبة منين بالظبط** (Steam، Ubisoft، أسطوانة، إلخ)، وهل هي **DRM-Free ولا لأ** ومنين تحديداً.
