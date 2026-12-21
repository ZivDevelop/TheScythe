# The Scythe — Overhaul Plan (draft v1, nothing built yet)

Status: PLAN ONLY. No code or assets were changed to write this. Decisions below come from the owner's answers.

## 1. What the owner decided

| Topic | Decision |
|---|---|
| Look | A. Cel shading with thick ink outlines (Guilty Gear / FighterZ feel), plus flash frames from the manga look |
| Characters and devils | Built in Blender (free). All devils are NEW, original designs in the mood of the Chainsaw Man world (devils born from fear, hunters, contracts, blood power). No names, faces or designs copied. |
| Keep untouched | The hero model and ALL hero animations (scythehybrid: attack1, attack2, charge, damage, run, idle...) |
| Combat code | Not on the "keep" list, but treated as sacred: the owner made the swing / combo / dodge / parry / charge feel. Only ADD effects on top. Any change to how it plays needs the owner's OK first. |
| Game shape | Roguelite runs (rooms in a row, reward cards, boss, then permanent upgrades) |
| Camera | Behind the hero (current), plus short cinematic cuts on finishers and boss moments |
| Run length | About 15 minutes: 3 areas, 1 boss per area |
| Build order | One polished slice first, then copy the quality to the rest |
| Enemies | All devils. The suit guys are removed. 3 regular types in the first area. |
| First boss to polish | Leech Queen |
| Areas | Rainy night alley, abandoned school or hospital, rooftops and city skyline |
| Upgrades | Reward cards in a run, new moves and weapon forms, transformations (blood meter) |
| Difficulty | Tough and precise (see risk R3) |
| Controls | Keyboard + mouse AND gamepad |
| Credits | FREE ONLY. Any paid generation needs a quoted price and the owner's explicit yes, every time. |
| Worst-looking now | Bosses, rooms, blood / effects / menus (so those get the first attention) |

## 2. Honest starting point

- The hero and his animations are the quality bar. Everything built later by code (primitive bosses, crate rooms, flat blood) is below that bar.
- Free + Blender-by-script means: strong silhouettes and stylised shapes will work; realistic faces and hands will not. The cel + ink look hides low detail, which is why it was recommended.
- Hardware target: GTX 1650 4 GB, 60 fps. Already measured at about 83 to 93 fps in the menus and arena at 720p after the clean-look pass.

## 3. How we make this foolproof

1. **Gates.** Each phase ends with a picture or GIF and a pass/fail list. Nothing continues until the owner says yes. A "no" costs one phase, never the whole game.
2. **Proof before volume.** The risky thing (do my Blender devils look good?) is tested in Phase 1 with ONE model, before any boss or room is built.
3. **Never break what works.** Every phase is its own commit. The hero, the combat code and the animations are listed as protected. A smoke test (menu to boss to results) plus a frame-time check runs after each phase.
4. **Show, don't tell.** Pictures from Blender turntables and game screenshots, short frame-strips for effects. No technical words without a picture.
5. **No surprise spending.** Free tools only until the owner approves a quoted price.
6. **Be explicit about what is untested.** Real keyboard/pad feel, balance and sound can only be judged by the owner.

## 4. Phases

### Phase 0 — Style bible (no code, about half a day)
- One page: color palette per area, outline thickness, shape language for devils (what makes a devil read at a glance: silhouette, one glowing feature, one wrong body part), UI style.
- Reference sheet of the 3 regular devils + Leech Queen as text and rough shape sketches for approval BEFORE modelling.
- Gate: owner approves the shape sheet.

### Phase 1 — Proof gate: the look on the hero + one devil
- Cel-shading material (hard 2-tone shadow, rim light) and a clean ink outline applied to the hero without touching his animations.
- The Leech Queen is the proof model (highest risk, so it is judged first): body, rig and 3 test animations (idle, one big strike, burrow) shown as turntable pictures and as short frame strips, then in the game. If she passes, everything else is easier. A simple regular devil follows right after.
- Gate (hard): owner says "this looks like the same game as my hero". If not: stop, then choose between free asset packs restyled, owner-supplied models, or a priced AI-3D quote.

### Phase 2 — Combat feel pack (effects on top of the owner's combat)
- Crescent slash trails per attack, bigger on finishers and charge.
- Impact frames (1 to 2 frame white/black flash), speed lines, hit-stop on the victim, camera punch.
- Ink-style blood: ragged decals (done), spray as flat ink shapes, plus the dismemberment already built, restyled to the cel look.
- Cinematic camera cuts on finisher and parry-riposte (about 1 s).
- All effects have an on/off toggle in Settings (accessibility, photosensitivity).
- Gate: owner plays a fight and confirms it feels better and nothing about the swing changed.

### Phase 3 — Area 1 (rainy alley) redesigned as a real arena
- Modular kit built in Blender: walls, awnings, vents, signs, dumpsters, fences, a raised platform, neon signs (emissive), wet-floor look.
- Arena design rules: a central fight space, cover that breaks line of sight, 1 high ground, 3 enemy entrances, 1 hazard, an exit gate. No empty box.
- 3 regular devils placed with encounter scripts (waves with different mixes).
- Gate: owner walks the arena and approves the layout and look.

### Phase 4 — Leech Queen boss (first polished boss)
- Original design: tall, graceful, leech-like mouths and tendrils, readable telegraphs (the pre-attack pose must be obvious).
- Shape rule (owner): smooth, flowing, organic body. NOTHING built from cubes or cylinders. Built in Blender with subdivision and curve-based tendrils, so silhouettes are clean curves.
- Ground interaction (owner): she is huge, so EVERY big move touches the floor: ground cracks and tears open along the strike line, rubble and dust fly (physics chunks, same system as the severed limbs), small camera shake, dust decals left on the floor.
- Burrow attack (owner): she aims at you, dives underground (floor ripples and bulges as she travels, a clear tracking shadow), then erupts under you. A short telegraph lets you dodge. After a miss she is stuck above ground and vulnerable, so this is the main window to hit her.
- Animation bar (owner, high): every attack has anticipation (obvious wind-up), strike (fast, with smear/slash trail) and recovery (a readable opening). Idle and walk have a breathing, wavering motion, never stiff. Secondary motion (tendrils trail behind) on every move.
- Animation checks before sign-off: frame-strip of each attack at wind-up, contact and recovery; a side-by-side against the hero's attack pacing; the owner fights her and judges feel. The checks cannot be automated, so the owner's judgement is the final test.
- Modelled and rigged in Blender, 4 to 5 attacks and 2 phases, keyed animations that match the existing boss timing system.
- Boss intro (cinematic cut + title card), phase change, death with big finisher.
- Gate: owner fights her and signs off the model, animations and fairness.

### Phase 5 — Roguelite loop
- Run structure: rooms in a row with door choices, reward cards after each room, boss at area end, 3 areas.
- Reward cards (about 20 to start), new weapon forms / moves unlocked through play, blood-meter transformation tuned and shown clearly.
- Between runs: a hub screen to spend currency on permanent upgrades and unlock forms.
- Save system for permanent progress (with migration of old saves).
- Gate: a full run is playable start to finish, restartable, and a lost run still gives progress.

### Phase 6 — Manga UI and gamepad
- HUD and menus redrawn in the manga style (readable first, stylish second): torn-paper panels, ink brush titles, onomatopoeia on big hits (original lettering), boss title cards.
- Gamepad support for all menus and combat, with button prompts.
- Gate: owner approves screens and plays with a pad.

### Phase 7 — Areas 2 and 3 + remaining bosses
- School / hospital and rooftops built from the same kit approach and the same quality bar. Remaining bosses redone one by one after Leech Queen.
- Final-area devil dimension is OUT of scope for now (owner did not choose it).

### Phase 8 — Audio, balance, performance, release prep
- Free audio only (procedural / free licensed), layered music, hit sounds.
- Difficulty and balance pass, bot playtests for regressions, 60 fps check on the GTX 1650.

## 5. What the owner will see at each gate

Phase 0: shape sheet. Phase 1: turntable of hero + devil in the new look. Phase 2: frame strips of a slash with and without effects. Phase 3: top-down map + screenshots. Phase 4: boss turntable + animation strips. Phase 5: run flow diagram + screenshots of cards and hub. Phase 6: screen mockups. Phase 7 and 8: playable builds.

## 6. Risks and what we do about them

| # | Risk | Mitigation |
|---|---|---|
| R1 | Blender-by-script models look amateur ("AI-generated" again) | Phase 1 hard gate with ONE model; strong silhouettes; ink look hides detail; fallback options listed above |
| R2 | Boss and devil ANIMATION looks stiff | Keyed pose-to-pose animation designed around telegraphs; keep animations short and punchy; reuse the hero's pacing as reference; owner gate in Phase 4 |
| R3 | "Tough and precise" can clash with "fast, flashy, fun" | Tough comes from fewer hit points and strict telegraphs, not from clunky controls. Keep dodge/parry windows generous and consistent; tune with the owner in Phase 8; difficulty menu stays |
| R4 | Cel shading plus ink outlines is heavy on a GTX 1650 | Done in a cheap way (depth/normal edges already work); measure every phase; fall back to lower quality tier if needed |
| R5 | Changing combat code by accident | Combat files are protected; effects hook in from outside; smoke test and a before/after check after each phase |
| R6 | Scope creep | Slice first, then expand; Phase 7 and 8 only after the slice is approved |
| R7 | Original-IP rule | All devils, names and designs original; world mood only |

## 7. Still open (small things, can be decided later)

- Names and stories for the new devils (suggested: owner writes one line per devil, I design from it).
- Currency name and the first list of reward cards.
- Exact controller layout.

## 8. Model pipeline rule (owner, replaces "modelled by script")

Every devil and boss follows this order, and nothing is built before the previous step is approved:
1. **Concept sketch** with a strong, clear silhouette (front + side + 3/4). Owner approves.
2. **Base model** from a quality source, never from script-made cubes, cylinders or cones: hand-sculpted in Blender, a good free model (license checked: CC0 or similar), or a model the owner supplies or buys.
3. **Rig and animation** on that base.
4. **Style pass** (cel shading, ink outline, glow details).
- Blender scripts are only for the technical parts (rig, export, import to Unreal, materials), never for making the shape.
- Anything that costs money (a purchased model, a service) needs a quoted price and the owner's explicit yes first.
- The Leech Queen proof (Phase 1) now starts at step 1: a concept sketch for approval. No model until then.

## 9. Hero defensive moves: audit result (read from the code, nothing was played)

| Move | Code | What plays today | Verdict |
|---|---|---|---|
| Parry (F / right shoulder) | StartParry: 0.42 s, perfect window first 0.26 s, 0.7 s cooldown | AnimCharge = Male_Crouch_Pose at 2.2x speed | No parry animation. It reuses a crouch pose clip, likely a single still pose. Mechanic and sound work, the body does not read as a parry. |
| Block (hold to guard) | None. No block state exists in ScythePlayer | Nothing | Missing completely (mechanic and animation). |
| Dodge | StartDodge: i-frames 0.5 s | AnimAtk[2] = Sword_And_Shield_Slash at 1.8x | Reuses a slash clip. No roll or sidestep clip. |
| Hurt (taking damage) | HurtFlash only (screen flash) | Nothing on the body | No hit-reaction clip for the hero. Only mannequin HitReact clips exist and they belong to another rig. |
| Death | Dying state in the Director | Not checked in this audit | Unknown, to be checked. |
| Idle, walk, run, fast run, 3 attacks, charge, battlecry (hybrid) | Slots exist | Real Mixamo clips | These are the owner's good base. Keep. |

Needed for the new combat: a real parry (guard-raise, deflect, riposte-ready), a hold-to-block loop with block-hit reaction, a dodge roll or sidestep, hit-react (light and heavy) and death. All must be built or retargeted on the hero skeleton (Mixamo clips retarget onto it, as the current ones do). Mixamo terms must be checked; a clip pack that costs money needs a price and the owner's yes.
