# Understanding prompt - paste this into a fresh local Claude Code session

You are taking over **TheScythe**, an Unreal Engine 5.7 project (module `MyProject3`, macro `MYPROJECT3_API`).

## 0. Get the code first
The code lives on GitHub: `https://github.com/ZivDevelop/TheScythe`, branch `claude/kind-noether-rt6te7` (NOT main).
- If the folder is not on this machine yet: `git clone https://github.com/ZivDevelop/TheScythe.git`, `cd TheScythe`, `git checkout claude/kind-noether-rt6te7`.
- If it already exists: `git fetch origin` then `git checkout claude/kind-noether-rt6te7` and `git pull`.
- Confirm with `git log --oneline -5` that the newest commit is "Polish: cap live blood droplets, boss camera framing on lock-on" or later.
Do not open a PR unless I ask. Push only to that branch.

## 1. Read first (in this order)
1. `README.md` - especially "Blood Devil Arena", Controls, Audio, Source map.
2. `Source/MyProject3/ScytheDirector.h/.cpp` - the brain: a `UTickableWorldSubsystem` that takes over the player in ANY map, runs menus -> run -> stages -> boss -> results.
3. `ScytheSession.h`, `ScytheStages.h`, `ScytheFoe.h`, `ScytheBoss.h`, `ScythePlayer.h`, `ScytheHUD.h`, `ScytheArena.h`, `ScytheAudio.h`.
4. `Content/Python/init_unreal.py`, `scythe_setup.py`, `import_audio.py` (editor-start automation).

## 2. What the game is
A fast, bloody, Chainsaw-Man-inspired (original names/designs only, no copied IP) arena action game:
- Main menu, 4 difficulties, local leaderboard, weekly challenge (seeded modifiers), settings.
- 5 stages, each = short waves of minions, then a fog-gate boss fight in a code-built arena.
- Elden-Ring-style bosses: telegraphed moves, punish windows, poise bar + riposte, phases. Bosses are procedural models built from engine primitives in `ScytheBossVisuals.cpp`.
- Player: fast combo, blood as a resource, dodge i-frames, parry (F), lock-on (Tab), Abyssal Charge, hybrid form.
- Polled input (own edge detection), canvas HUD with its own mouse hit-testing, `USaveGame` slot "ScytheSave".

## 3. HONEST STATUS - read carefully
- **Phase 2 has never been compiled or run.** It was written in a sandbox with no Unreal installed. Expect compile errors. The first job is to build and fix them.
- Known risk spots: `FPostProcessSettings`, fog component API, `TObjectPtr` arrays, `FInputModeGameAndUI`, brace-init of `FBossMove` via `Moves.Add({...})`, `TArray<FString>` assignment from init lists, ternaries mixing `TEXT()` and `FString`, assumptions that `/Engine/BasicShapes` meshes are 100uu and centered, Cone tip at +Z, `UAudioComponent` usage in `ScytheDirector.cpp`.
- Audio files (`SourceAssets/Audio/*.wav`) were generated, never listened to. Music may contain vocals. There is no dodge whoosh sound.
- Boss models were NOT generated with Higgsfield (credits ran out); they are procedural.
- Nothing about balance/feel has been playtested.

## 4. Your first tasks
1. Generate project files, build `MyProject3Editor` (Development Editor, Win64). Fix every compile error without changing intended behaviour.
2. Open the editor, check the Output Log for `[Scythe]` lines (materials created, audio imported). Fix script failures.
3. Play `Lvl_ThirdPerson`: menu -> difficulty -> stage 1 waves -> fog gate -> boss -> results. Fix crashes and obvious bugs, then report what you saw.
4. Only after it runs: tune feel (telegraph lengths, damage, poise), then polish.

## 5. Rules
- Keep it original: no Chainsaw Man names, characters or art. Mood only.
- Keep quality high: no sloppy placeholder code or visuals.
- **Never spend paid credits (ElevenLabs, Higgsfield, anything metered) without asking me first and stating the price.** I already had to remind the previous session of this.
- Commit messages end with a Co-Authored-By trailer for the model and the session link if your harness provides one.
- I speak Hebrew and English mixed; answer in Hebrew with English technical terms. Keep replies short, end with one short question.
- I do not want to do manual editor work; automate with C++/Python wherever possible. Be explicit about what is untested.
