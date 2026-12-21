#  TheScythe: Hybrid Combat System
### **Unreal Engine 5 | Advanced Character Mechanics & AI Prototype**

Welcome to the abyss. **TheScythe** is a high-octane action prototype developed in Unreal Engine 5, focusing on a complex "Scythe-Hybrid" character. This project showcases advanced blueprint logic, multi-layered movement systems, and intelligent NPC combat behaviors.

---

##  Core Mechanics: The Scythe-Hybrid
As a Hybrid entity, the player isn't just a tank with **10,000 HP**—they are a precision instrument of destruction.

*   **Adaptive Health System:** Custom Damage Logic and real-time HP bar synchronization.
*   **The Abyssal Charge (Right-Click):**
    *   **Phase 1:** Charging state with procedural Screen Shake.
    *   **Phase 2 (The Mark):** A dynamic UI system scans the target.
        *    **Skull with X:** Target exceeds execution threshold.
        *    **Pure Skull:** Target is ready for the end.
    *   **Phase 3 (Blink Execution):** After a 2-second charge, the player teleports behind the opponent, dealing massive, scaled damage.
*   ![skull Overview](media/gifskull.gif)

---

##  Kinetic Movement Gimmick
The movement isn't just "WASD". It’s a layered system designed for flow:
*   **State 1 (Walk):** Precision movement.
*   **State 2 (Run):** Standard traversal.
*   **State 3 (Fast Run):** Activated via a **"Tap then Hold"** Shift key mechanic. This requires specific input-buffer logic to differentiate between a tap and a sustained sprint.
*   ![Running Overview](media/gifunning.gif)

---

##  Enemy AI & Combat Logic
The enemies in this world are relentless. They hunt, they don't just follow.
*   **Seek & Destroy:** NPCs use constant pursuit logic to close the gap with the player.
*   **Proximity-Based Combat:** 
    *   Once the player is within a specific radius, the AI triggers an **Attack Animation**.
    *   **Hitbox Verification:** Frame-perfect collision system. If the weapon connects, damage logic is applied.
*   **Death States:** Transition logic where enemies become static corpses upon health depletion.
*   ![Combat Overview](media/gifbasicsfighting.gif)

---

##  Technical Highlights
*   **Engine:** Unreal Engine 5.7 (see `MyProject3.uproject`)
*   **Physics:** Custom Hitbox Collision & Trace-based damage.
*   **UI/UX:** Dynamic progress bars and conditional icon rendering based on health states.

---
> Developed by **ZivDevelop** - Focusing on combat systems and AI.


---

##  Blood Devil Arena (C++ gameplay layer)

The project has a C++ module (`Source/MyProject3`) that turns the prototype into a full action game: main menu, a 5-stage run, hard fights against devils, and Elden-Ring-style bosses. It runs on top of **any** map (a world subsystem takes over the player at BeginPlay), so no Blueprint/level changes are required. Stage arenas are built in code, far away from your own level.

> **Status: written without access to Unreal, never compiled or run.** Build it, and if the compiler complains, paste the errors back and they get fixed.

### Getting started
1. Right-click `MyProject3.uproject` -> **Generate Visual Studio project files**, open the solution and build the `MyProject3Editor` target (or just open the `.uproject` and accept "rebuild").
2. On first editor start, `Content/Python/init_unreal.py` generates `M_Blood` and `PP_InkOutline` in `/Game/Materials` (blood material + cel-shade/ink-outline post process). Needs the *Python Editor Script Plugin* (enabled in the `.uproject`). Without it the game falls back to plain tinted materials.
3. Press Play on `Lvl_ThirdPerson` (or any map with a floor). The title menu appears.

### The game
*   **Menu:** Start Run -> pick **Easy / Normal / Hard / Nightmare**; **Weekly Challenge** (fixed seed per ISO week: two random modifiers out of *No healing*, *Glass cannon*, *Blood decays*, *Frenzied devils*, always Hard, own leaderboard); **Leaderboard** (top 10 per difficulty and per week, saved locally); **Settings** (sensitivity, FOV, gore, volume). Keyboard, gamepad or mouse. `Esc` pauses.
*   **Run:** 5 stages. Each stage = 2-3 waves, then the **fog gate** opens; walk into it to face that stage's devil. Blessings (1/2/3) between waves and after every boss.
    1. **Rain Alley** - boss *Gorewarden*: hulking butcher, chainsaw-bar arms, a saw for a heart.
    2. **Blood Canal** - boss *Leech Queen*: lanky, mouths for hands, hair of tendrils, leech-mouth chest.
    3. **Ruined Cathedral** - boss *Hollow Bellringer*: the bell is his body, the rim is a ring of fangs, spiked bell on a chain.
    4. **Slaughterhouse** - boss *Rain Stalker*: fast digitigrade predator with serrated blade claws.
    5. **The Abyss** - boss *The Abyssal Scythe*: saw-blade halo, chainsaw wings, a giant chain-scythe, three phases.
    All devils are original designs, built from engine primitives and animated in code (spinning saw discs, scrolling chain teeth, writhing tendrils, procedural attack poses). Generated GLB models can replace them later.
*   **Boss fights:** long telegraphs (floor markers show the danger area, eyes burn brighter), recovery = punish window, **phases** (new moves, speed-up, minions spawn), **poise bar**: heavy hits, Abyssal Charge and **parries** fill it; when it breaks the boss kneels and takes x6 damage (**riposte**). Bosses cannot be executed.
*   **Score:** combat score x style rank, devil bonus, speed bonus, x difficulty multiplier (0.5 / 1 / 1.5 / 2.5).

### Controls
| Input | Action |
|---|---|
| WASD + mouse | Move / camera |
| Shift / tap-then-hold Shift / Ctrl | Run / **fast run** / walk |
| LMB | 3-hit combo (3rd hit = finisher), buffered, with aim assist |
| Space | Dodge with i-frames (dodge right before a hit = **perfect dodge**: bullet time + blood) |
| F | **Parry** (first ~0.25s): turns a hit back on the attacker's poise. Misses leave you open |
| Tab / MMB | **Lock-on** (toggle) |
| Hold RMB 2s | **Abyssal Charge**: mark, blink behind the target, execute low-HP minions; big poise damage on bosses. Costs 20 blood |
| E | **Hybrid Form** (50 blood): faster, harder-hitting, lifesteal, red aura |
| Q | Blood heal (40 blood, +25% HP) |
| 1 / 2 / 3 or click | Pick a blessing |
| Esc | Pause |
Gamepad equivalents are mapped as well (parry = right shoulder, lock-on = right stick click, pause = Start).

### Systems
*   **Blood as a resource:** hits, perfect dodges, parries and kills fill it; spending it is the power curve.
*   **Style rank (D -> SSS)** and combo counter feed the score.
*   **Minions:** grunts, lungers (gap-closing), brutes (poise/armor), mini-devils; they circle, telegraph (red eyes + "!") and limit simultaneous attackers.
*   **Look:** rain, lightning, red/black grading, vignette/grain, glowing devil eyes, physical blood droplets and floor splats, optional ink outline + posterize post-process.

### Audio
`SourceAssets/Audio/*.wav` (AI-generated SFX + 3 music tracks, plus a procedural rain loop) are imported to `/Game/Audio` automatically on editor start by `Content/Python/import_audio.py` (music + rain are set to loop). `ScytheAudio.h` loads them by name and silently skips anything missing: menu music in menus/results, combat music in waves, boss music in boss fights, rain bed everywhere, and SFX for boss roar / wind-up / slam / death, parry, flesh hits and menu ticks. Volume follows the Settings slider. The music tracks were generated with automatic lyrics, so a track may contain vocals; regenerate or swap the WAV (same filename) if that bothers you.

### Source map
`ScytheDirector` (flow: menus, run, stages, results) - `ScytheArena` + `ScytheStages.h` (stage arenas) - `ScytheBoss` + `ScytheBossVisuals.cpp` (boss AI and procedural models) - `ScytheEnemy` / `ScytheFoe` (minions / shared base) - `ScythePlayer` - `ScytheHUD` (menus + HUD) - `ScytheSave` (leaderboard + settings) - `ScytheAudio.h` (null-safe sound helpers) - `ScytheSession` (difficulty, weekly modifiers, settings that survive restarts).
