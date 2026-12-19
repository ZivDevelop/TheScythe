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

The project now has a C++ module (`Source/MyProject3`) that turns the prototype into a wave-survival arena, inspired by blood-fuelled devil-hybrid manga action. It runs on top of **any** map (it takes over the player at BeginPlay), so no Blueprint/level changes are required.

### Getting started
1. Right-click `MyProject3.uproject` -> **Generate Visual Studio project files**, open the solution and build the `MyProject3Editor` target (or just open the `.uproject` and accept "rebuild").
2. On first editor start, `Content/Python/init_unreal.py` generates `M_Blood` and `PP_InkOutline` in `/Game/Materials` (blood material + cel-shade/ink-outline post process). Needs the *Python Editor Script Plugin* (enabled in the `.uproject`).
3. Press Play on `Lvl_ThirdPerson` (or any map with a floor).

### Controls
| Input | Action |
|---|---|
| WASD + mouse | Move / camera |
| Shift / tap-then-hold Shift / Ctrl | Run / **fast run** / walk |
| LMB | 3-hit combo (3rd hit = finisher), buffered, with aim assist |
| Space | Dodge with i-frames (dodge right before a hit = **perfect dodge**: bullet time + blood) |
| Hold RMB 2s | **Abyssal Charge**: mark (skull / skull-with-X), blink behind the target, execute low-HP enemies. Costs 20 blood |
| E | **Hybrid Form** (50 blood): faster, harder-hitting, lifesteal, red aura |
| Q | Blood heal (40 blood, +25% HP) |
| 1 / 2 / 3 | Pick a blessing between waves |
| R | Restart after death |
Gamepad equivalents are mapped as well.

### Systems
*   **Blood as a resource:** hits, perfect dodges and kills fill it; spending it is the power curve. Low HP boosts blood gain.
*   **Style rank (D -> SSS)** and combo counter feed the score.
*   **Waves:** grunts, lungers (gap-closing), brutes (poise/armor) and a devil boss every 5th wave; enemies circle, telegraph (red eyes + "!") and limit simultaneous attackers.
*   **Look:** rain, lightning, red/black grading, vignette/grain, glowing devil eyes, physical blood droplets and floor splats, optional ink outline + posterize post-process.
