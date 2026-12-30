# On the Other Side — Game Design & Implementation README

> **Theme:** `"On"`  
> **Genre:** 3D Dual-Phase Physics Puzzle-Platformer  
> **Aesthetic:** Minimalist, surrealist sci-fi · Brutalist geometric architecture · Stark warm/cool lighting  
> **Scope:** 1 handcrafted level (~5 minutes playtime) featuring every core mechanic at least once  
> **Engine:** Step Engine (C++17 / DirectX 11 / EnTT / Jolt Physics / Lua `sol2` / `miniaudio`)  
> **Status:** Design Locked — Ready for Vertical Slice *(sections marked `EDITABLE` can still be tweaked anytime)*

---

## Table of Contents

1. [Elevator Pitch & Feasibility Summary](#1-elevator-pitch--feasibility-summary)
2. [How It Fits the Theme "On"](#2-how-it-fits-the-theme-on)
3. [Controls & Camera](#3-controls--camera)
4. [Detailed Mechanics](#4-detailed-mechanics)
5. [Art, Lighting, Audio & UI Direction](#5-art-lighting-audio--ui-direction)
6. [Single-Level 5-Minute Beat Plan (Editable)](#6-single-level-5-minute-beat-plan-editable)
7. [Step Engine Implementation Guide](#7-step-engine-implementation-guide)
8. [Engine Constraints & Real Gotchas](#8-engine-constraints--real-gotchas)
9. [Optional Small C++ Upgrades](#9-optional-small-c-upgrades)
10. [Milestones & Checklist](#10-milestones--checklist)
11. [My Notes & Tweaks (Editable)](#11-my-notes--tweaks-editable)

---

## 1. Elevator Pitch & Feasibility Summary

**On the Other Side** is a minimalist 3D physics puzzle-platformer set inside a stark, brutalist geometric monument split across two overlapping states: **ON** and **OFF**.  
You roll and jump as a sphere across monolithic platforms. Pressing **`E`** flips the world—solid bridges and obstructing walls on *this* side vanish while the structures waiting **on the other side** snap into existence, signaled beforehand by dedicated marker lights. Flip inside a solid block and you are **crushed** and sent back to the last checkpoint.

### Engine Feasibility Check: **100% Achievable As-Is**
Every requested feature works within Step Engine's current C++ / Lua capabilities with **no required C++ edits**:

| Requested Feature | Status | Notes |
| :--- | :--- | :--- |
| Jump (`Space`) + Flip (`E`) | ✅ Supported | Both `Key.Space` and `Key.E` are bound in Lua. |
| Fixed top-down isometric diorama camera | ✅ Supported | Aim once in the Editor; optionally follow position-only via `SetPosition`. |
| Option 2 Crush Safety (checkpoint reset) | ✅ Supported | Deterministic Lua sphere-vs-AABB check right before flipping + 1-frame `SetActive` teleport respawn (see §4.4 & §8). |
| Dedicated marker lights (ghost signifiers) | ✅ Supported | Mind the `MAX_LIGHTS = 16` per-frame GPU limit (1 Directional + up to 15 Point/Spot lights in view; see §4.5). |
| Phase platforms & obstructing walls | ✅ Supported | `ON_` / `OFF_` static boxes toggled with `SetActive(bool)`. |
| Movable crate (persists, respawns if fallen) | ✅ Supported | `SHARED_` dynamic box; Lua checks `pos.y < crateKillY` and respawns via 1-frame `SetActive` cycle. |
| Hold switch + Permanent switch + Doors | ✅ Supported | Tiny `SwitchPlate.lua` tracks player/crate contacts; doors phase open/closed with `SetActive(bool)`. |
| Single 5-minute level with every mechanic | ✅ Supported | Fits cleanly inside one scene and exports directly to `data.pak`. |

---

## 2. How It Fits the Theme "On"

| Interpretation | In-Game Expression |
| :--- | :--- |
| **ON / OFF duality** | Platforms, obstructing walls, bounce pads, and marker lights alternate between **ON** and **OFF**. |
| **Stay ON the monument** | Falling off the brutalist structure—or getting crushed by turning the other side **ON**—resets you to your checkpoint. |
| **Keep a switch ON** | **Hold switches** stay active only while the player or a crate remains resting *on* them; **permanent switches** stay latched once triggered. |
| **Turn the lights ON** | Each side flips the stark directional light palette and lights up dedicated ghost-marker beacons for the inactive side. |

---

## 3. Controls & Camera

### Controls *(EDITABLE)*

| Action | Key | Notes |
| :--- | :--- | :--- |
| Roll Forward / Back | `W` / `S` (or `Up` / `Down`) | Screen/camera-aligned horizontal impulse |
| Roll Left / Right | `A` / `D` (or `Left` / `Right`) | Screen/camera-aligned horizontal impulse |
| Jump | `Space` | Grounded jump (+ short coyote time & jump buffer) |
| Phase Flip (`ON` ↔ `OFF`) | `E` | Swaps active phase; crushes player if overlapping solid target geometry |
| Manual Reset to Checkpoint | `R` | Resets player to active checkpoint *(and optionally resets nearby crate)* |
| Full Level Restart | `Enter` *(on win screen)* | Calls `Game.Restart()` |
| Quit | `Escape` | Handled globally in `src/main.cpp` |

### Camera
- **Style:** Top-down, fixed, **isometric diorama** angle.
- **Setup:** Rotate `MainCamera` in the Editor to a clean 3/4 isometric pitch/yaw (e.g., pitch `~38°–48°` down, yaw `45°` or `0°` to align with `WASD` movement—note that **`yaw = 0°` keeps `W/A/S/D` directly mapped to `+Z/-X/-Z/+X`** unless you add a 45° rotated input basis in Lua!).
- **Follow Behavior:** Keep rotation fixed; smooth-lerp `MainCamera` **position only** (`playerPos + isoOffset`) so the entire 5-minute brutalist level stays framed clearly and never hits perspective clutter.
  - *Tip:* If your level is compact enough to fit on one screen, you can leave `camFollow = false` for a completely stationary architectural diorama!

---

## 4. Detailed Mechanics

### 4.1 Player Sphere Movement
- **Behavior:** Dynamic Jolt `Sphere` rolled across the level using `WASD` impulses, capped at `maxSpeed` for tight control, with moderate damping so stopping on narrow monoliths feels fair.
- **Tuning Knobs *(EDITABLE)*:**
  - `moveForce`: `0.30`–`0.50`
  - `maxSpeed`: `10.0` units/sec
  - `airControlMultiplier`: `0.55`
  - `sphereRadius`: `0.5` | `mass`: `1.0` | `friction`: `0.65` | `restitution`: `0.10` | `linearDamping`: `0.25`

### 4.2 Jump (`Space`)
- **Behavior:** Crisp vertical leap via `SetLinearVelocity(vx, jumpSpeed, vz)` when grounded.
- **Ground Detection:** Track active ground entities in a Lua set (`groundSet[name] = true`) inside `OnCollisionEnter`/`OnCollisionExit` (checking that the hit surface is below the sphere center so touching a side wall doesn't count as ground).
- **Phase-Flip Cleanup:** When flipping phases, prune any inactive entity from `groundSet` (`if not ent:IsActive() then groundSet[name] = nil end`) so you can't "jump off air" after an `ON_` floor disappears.
- **Tuning Knobs *(EDITABLE)*:**
  - `jumpSpeed`: `7.5`–`9.0`
  - `coyoteTime`: `0.12` s *(grace window right after rolling off an edge)*
  - `jumpBuffer`: `0.10` s *(queues jump if pressed slightly before landing)*

### 4.3 Phase Flip (`E`)
1. Check `flipCooldown <= 0`.
2. **Crush Check (BEFORE flipping!):** Test the player sphere against every axis-aligned box belonging to the target phase (see §4.4).
3. **Always flip the phase naturally:**
   - Toggle `currentPhase` between `"ON"` and `"OFF"`.
   - Swap `ON` / `OFF` geometry & obstructing walls (`SetActive`).
   - Swap `ON` / `OFF` dedicated marker lights **and** their unlit sphere orbs (`SetActive` — see §4.5).
   - Mutate `SunLight` color & intensity (Warm Amber ↔ Cool Cyan).
   - Swap player core albedo (`assets/Textures/Player_ON.png` ↔ `Player_OFF.png`).
   - Trigger HUD badge update, brief tinted screen flash (skipped if crushed so the red flash takes priority), and flip SFX.
4. **If crushed:** immediately trigger the crush red flash, fail SFX, `"CRUSHED"` banner, and 1-frame `SetActive` checkpoint respawn so the wall visibly snaps shut where the player stood without Jolt violently ejecting them.
5. **If safe:** because `PlayerBall` itself is never deactivated during a safe flip, **its Jolt momentum carries across phases automatically!**

### 4.4 Overlap / "Crush" Safety — Option 2 (Checkpoint Reset)
- **Rule:** Flipping while inside a solid platform or obstructing wall on the other side **crushes** the player and resets them to the current checkpoint.
- **How to Implement Deterministically in Lua:**
  - Keep all `ON_`/`OFF_` phase platforms and obstructing walls **axis-aligned** (fits the brutalist geometric style cleanly!).
  - In `OnCreate`, read each phase box's `{ position, halfExtent }` (from `TransformComponent.position` + a matching table or `scale * 0.5`).
  - On pressing `E`, test the player's sphere (`center = playerPos`, `r = sphereRadius - crushSkin`, where `crushSkin ≈ 0.12` prevents unfair edge-grazing deaths when standing flush on a floor) against each target-phase box using closest-point sphere-vs-AABB distance:
    ```lua
    local function SphereIntersectsBox(p, r, bPos, bHalf)
        local cx = math.max(bPos.x - bHalf.x, math.min(p.x, bPos.x + bHalf.x))
        local cy = math.max(bPos.y - bHalf.y, math.min(p.y, bPos.y + bHalf.y))
        local cz = math.max(bPos.z - bHalf.z, math.min(p.z, bPos.z + bHalf.z))
        local dx, dy, dz = p.x - cx, p.y - cy, p.z - cz
        return (dx * dx + dy * dy + dz * dz) < (r * r)
    end
    ```
  - **Why this is great:** Checking *before* calling `SetActive(true)` avoids Jolt violently ejecting the player out of a wall for one frame—the crush feels instant, fair, and intentional.
- **Optional feedback:** Play `game_over.wav`, flash a dark-red `HUD_PhaseFlash` sprite (`rgba = 0.85, 0.12, 0.12, 0.45`), and show `"CRUSHED"` briefly before teleporting back to the checkpoint.
- **Optional crate safety:** Run the same check on `SHARED_Crate_*` entities if you want crates crushed by a wall to respawn cleanly at their crate spawn position rather than getting shoved sideways by Jolt.

### 4.5 Ghost Signifiers — Dedicated Marker Lights + Glowing Orbs
- **Goal:** Let players read where *inactive-side* platforms and walls will appear before pressing `E`—even when floating over open void with no nearby surface to catch a Point light.
- **How it works:**
  - Every `ON_Marker_*` / `OFF_Marker_*` Point light is paired with a small **`UnlitColor` sphere orb** (`ON_MarkerOrb_*` / `OFF_MarkerOrb_*`, scale `0.65`, no collider, no shadow casting) placed at the exact center of the light.
  - When **`ON`** side is active → **`ON_`** geometry is active + **`OFF_Marker_*`** Point lights & **`OFF_MarkerOrb_*`** cyan orbs are **ON**.
  - When **`OFF`** side is active → **`OFF_`** geometry is active + **`ON_Marker_*`** Point lights & **`ON_MarkerOrb_*`** amber orbs are **ON**.
- **Important Engine Lighting Notes:**
  1. **`MAX_LIGHTS = 16`:** Step Engine supports **16 active lights total** per frame (`include/Engine/Renderer.h:46`). With 1 `SunLight` (Directional), you have **15 Point/Spot lights** available on screen at once. Because `RenderSystem` frustum-culls by range sphere and sorts by camera distance, you can place *more* than 16 markers across the full 5-minute level—just keep **at most ~10–12 active marker lights simultaneously inside the camera view** (plus 1–2 for the Goal/active switches).
  2. **Orbs solve mid-air readability:** Point lights alone are invisible in open air, so the companion `UnlitColor` orb ensures every hidden platform and wall reads clearly even far from `SHARED_` geometry.

### 4.6 Cross-Phase Interactive Objects

| Object | Naming Prefix | Behavior | Engine Implementation |
| :--- | :--- | :--- | :--- |
| **Phase Platform / Wall** | `ON_Block_*` / `OFF_Block_*` | Solid monoliths that act as walkable bridges *or* obstructing walls on one side only. Can crush on flip. | Static `Box` collider + `MeshRendererComponent`, toggled via `SetActive(bool)` and registered in crush AABB list. |
| **Shared Platform / Wall** | `SHARED_Block_*` | Always solid on both sides (start/end islands, resting pads, brutalist pillars). | Always active; also serves as the surface for marker lights to shine onto! |
| **Bounce Pad** | `*_Bounce_*` | Launches the player upward (and plays SFX) when landed on. | Static `Box` collider; player's `OnCollisionEnter` checks `_Bounce_` and calls `self:SetLinearVelocity(vx, bounceSpeed, vz)`. |
| **Movable Crate** | `SHARED_Crate_*` | Dynamic cube that persists across flips (stays where pushed; falls under gravity if a phase floor beneath it vanishes). Respawns to its spawn point if `pos.y < crateKillY`. | Dynamic `Box` rigid body (`restitution = 0.0`, higher `friction` so it slides cleanly). Checked each frame in Lua for `pos.y < crateKillY` → 1-frame `SetActive` respawn. |
| **Phase-Locked Switch (Permanent)** | `*_Switch_*` | Rolling onto it (with player or crate) permanently activates a linked door or bridge. Turns light red → green. | Static flat `Box` + `SwitchPlate.lua` (mode = `"permanent"`) + indicator `Point` light. |
| **Phase-Locked Switch (Hold)** | `*_HoldSwitch_*` | Active **only** while the player **or** a crate sits on top of it. Deactivates as soon as nothing is on it. | Static flat `Box` + `SwitchPlate.lua` (mode = `"hold"`). Tracks an `occupants` set on `OnCollisionEnter`/`Exit`, and prunes inactive/fallen entities in `OnUpdate`. |
| **Switch-Activated Door** | `*_Door_*` | Heavy brutalist slab opened/closed by permanent or hold switches. Multiple switches can even be wired to one door if desired (`AND` logic). | Static `Box` + `MeshRendererComponent`. Closed = `SetActive(true)`, Open = `SetActive(false)` (instant phase-door — always 100% synced with Jolt!). |
| **Checkpoint Pad** | `SHARED_Checkpoint_*` | Saves respawn position & flips indicator light green. | Static flat `Box`; player's `OnCollisionEnter` updates `checkpointPos` (and optionally saves `checkpointPhase`). |
| **Goal Monolith** | `SHARED_Goal` | Completes the level, plays `game_clear.mp3`, shows clear time & total flips, and allows `Enter` to restart. | Static `Box` + bright white/gold `Point` light; player's `OnCollisionEnter` triggers win state. |

*(Speed strip removed per your updated design.)*

---

## 5. Art, Lighting, Audio & UI Direction

### Aesthetic: Minimalist Surrealist Brutalist Sci-Fi
- **Geometry:** Clean slabs, tall monolithic walls, recessed walkways, crisp 90° silhouettes, suspended concrete islands over a dark/stark void skybox. Because Step Engine has crisp **3-cascade 2048×2048 PCF shadows**, stark brutalist shapes look dramatic immediately—even with simple box primitives and clean normal/ORM maps!
- **Warm vs. Cool Contrast *(EDITABLE)*:**

| Element | **ON Side** (Warm Stark) | **OFF Side** (Cool Stark) | **Shared / Neutral** |
| :--- | :--- | :--- | :--- |
| Directional `SunLight` | `(1.0, 0.80, 0.55)` Stark Amber | `(0.38, 0.72, 1.0)` Cold Ice-Cyan | — |
| `SunLight` Intensity | `2.4` | `2.0` | — |
| Architecture Materials | Raw pale concrete / warm anodized brass | Dark slate / brushed cold steel | Deep matte charcoal / monolithic black |
| Ghost Marker Lights | Amber pools `(1.0, 0.62, 0.2)` *(shown during OFF)* | Cyan pools `(0.2, 0.85, 1.0)` *(shown during ON)* | White Goal / Red→Green Switch lights |
| Player Sphere | Glowing warm amber core texture | Glowing cool cyan core texture | High metallic (`0.85`), low roughness (`0.25`) |

### Audio Cue Sheet Checklist *(Wired into Scene & Lua!)*

All active cues below are registered in `enginefiles/AssetRegistry.json`, wired in `assets/Scenes/OnTheOtherSide.json`, and triggered in `OnTheOtherSide.lua` / `SwitchPlate.lua`.

#### Must-Have Core SFX *(2D, One-Shot)*
| Done | # | Moment / Trigger | Type | Ideal Length | Suggested Feel | Selected File |
| :---: | :---: | :--- | :--- | :--- | :--- | :--- |
| [x] | 1 | **Phase Flip → ON** (`E`) | One-shot | `0.15–0.35s` | Warm, crisp power-up / heavy relay clack with slightly higher tonal ping | `assets/Audio/phaseOn.mp3` |
| [x] | 2 | **Phase Flip → OFF** (`E`) | One-shot | `0.15–0.35s` | Deeper, colder magnetic shutoff / hollow glass-steel drop | `assets/Audio/phaseOff.mp3` |
| [x] | 3 | **Jump** (`Space`) | One-shot | `0.10–0.20s` | Subtle pneumatic push or soft muted metallic thump (not cartoony) | `assets/Audio/jump.mp3` |
| [ ] | 4 | **Landing Impact** *(skipped)* | One-shot | `0.08–0.18s` | Solid stone/concrete ball thud | *(skipped)* |
| [x] | 5 | **Bounce Pad Launch** (Beats 3 & 6) | One-shot | `0.25–0.50s` | Resonant low springy sci-fi pulse / upward bass whoosh | `assets/Audio/bouncePad.mp3` |
| [x] | 6 | **Crushed on Flip** | One-shot | `0.40–0.80s` | Heavy brutalist concrete slam + harsh sub-bass thud / static cut | `assets/Audio/death.mp3` |
| [x] | 7 | **Fell into Void / Manual Reset** | One-shot | `0.30–0.60s` | Short hollow descending sweep or stark power-down tone | `assets/Audio/death.mp3` |

#### Interactive Object & Progression SFX *(2D or 3D)*
| Done | # | Moment / Trigger | Type | Ideal Length | Suggested Feel | Selected File |
| :---: | :---: | :--- | :--- | :--- | :--- | :--- |
| [x] | 8 | **Permanent Switch Activated** | One-shot | `0.25–0.45s` | Heavy mechanical lock latch / decisive rising two-note chime | `assets/Audio/switchPressed.mp3` |
| [x] | 9 | **Hold Switch Pressed** | One-shot | `0.15–0.30s` | Weighted pressure-plate clunk / steady low hum click | `assets/Audio/switchPressed.mp3` |
| [x] | 10 | **Hold Switch Released** | One-shot | `0.15–0.30s` | Slightly softer downward release clunk | `assets/Audio/switchReleased.mp3` |
| [ ] | 11 | **Door Open / Close** *(skipped)* | One-shot | `0.30–0.60s` | Instant phase-door hum/snap | *(skipped)* |
| [x] | 12 | **Checkpoint Reached** | One-shot | `0.40–0.90s` | Minimalist surrealist bell / clean harmonic chime | `assets/Audio/checkpoint.mp3` |
| [ ] | 13 | **Crate Respawn** *(skipped)* | One-shot | `0.20–0.40s` | Short metallic materialize / warp-in ping | *(skipped)* |
| [x] | 14 | **Start Game** (Title → Play) | One-shot | `0.30–0.60s` | Deep subtle monolith wake-up tone | `assets/Audio/startGame.mp3` |
| [x] | 15 | **Goal Reached / Level Complete** | One-shot | `2.0–4.0s` | Surreal, warm-meets-cold ambient chord swell (stark & memorable) | `assets/Audio/clearGame.mp3` |

#### Atmosphere & Polish *(Looping)*
| Done | # | Moment / Layer | Type | Ideal Length | Suggested Feel | Selected File |
| :---: | :---: | :--- | :--- | :--- | :--- | :--- |
| [x] | 16 | **ON-Side Ambience** | 2D Loop | `20–60s` seamless | Low warm analog drone (crossfades on flip) | `assets/Audio/phaseOnLoop.mp3` |
| [x] | 17 | **OFF-Side Ambience** | 2D Loop | `20–60s` seamless | Cold icy wind / sparse eerie high harmonic drone (crossfades with #16) | `assets/Audio/PhaseOffLoop.mp3` |
| [x] | 18 | **Goal Monolith Beacon** | **3D Spatial Loop** | `5–15s` seamless | Subtle crystalline shimmer/hum — pulls you forward as you approach Beat 6 | `assets/Audio/GoalAmbience.mp3` |
| [x] | 19 | **Rolling Sound** *(player)* | 2D Loop | `3–6s` seamless | Subtle stone-on-concrete rumble, volume scaled dynamically by speed | `assets/Audio/rolling.mp3` |

### HUD (Minimal & Stark — `FiraCode-VariableFont_wght.ttf`)
| Element | Position *(1280×720 ref)* | Content |
| :--- | :--- | :--- |
| **Phase Indicator** | Top-Left `(28, 24)` | `"ON"` *(amber)* / `"OFF"` *(cyan)* |
| **Stats** | Top-Right `(1020, 24)` | `"01:24.8  |  FLIPS: 18"` |
| **Control Strip** | Bottom-Left `(28, 676)` | `"WASD: Move   SPACE: Jump   E: Flip   R: Reset"` |
| **Screen Flash** | Fullscreen `(0, 0, 1280, 720)` | Subtle amber/cyan alpha pulse on flip; dark red flash on crush |
| **Status Banner** | Center `(460, 320)` | `"CRUSHED"` (0.8s) / `"ON THE OTHER SIDE"` (win summary + `ENTER` to replay) |

---

## 6. Single-Level 5-Minute Beat Plan (Editable)

One cohesive, escalating brutalist monument with **checkpoints between beats** so players learn naturally with zero text tutorials. Target completion time: **3–5 minutes**.

| Beat | Zone Name *(EDITABLE)* | Mechanics Introduced / Used | Puzzle Idea | Est. Time |
| :--- | :--- | :--- | :--- | :--- |
| **1** | **Threshold** | `SHARED_` platform, `ON_` / `OFF_` phase platforms, marker lights, `E` Flip | Simple alternating slab bridge across the void. Cyan/amber light pools on the shared edge walls show where each slab appears. | ~25 s |
| **2** | **Division** | Jump (`Space`) + **Obstructing Walls** + **Crush Danger** | A hallway where an `ON_` wall blocks the left lane and an `OFF_` wall blocks the right. Jump a gap, time a flip around the wall without getting crushed. **Checkpoint 1** after. | ~45 s |
| **3** | **Ascent** | **Bounce Pads** + Mid-Air Flip | Land on an `ON_` bounce pad; flip mid-air to pass through an obstructing wall's absence and land on the upper `OFF_` terrace. **Checkpoint 2** at top. | ~45 s |
| **4** | **The Lock** | **Permanent Switch** + **Switch Door** | Side detour over alternating blocks to hit a permanent `ON_` switch (red→green light). Unlocks the monolithic door blocking the main path. **Checkpoint 3** beyond door. | ~55 s |
| **5** | **Counterweight** | **Movable Crate** + **Hold Switch** + **Switch Door** | Push `SHARED_Crate_01` across a phased bridge (don't drop it—it respawns!) onto a `HoldSwitch` to keep the exit door open while crossing. Use a flip *carefully* so the crate stays supported. **Checkpoint 4** after. | ~70 s |
| **6** | **The Other Side** | **Synthesis Finale** | Final brutalist tower run combining alternating jump/bounce gaps, obstructing crush walls, a quick hold/permanent switch relay, and the stark illuminated **Goal Monolith**. | ~60 s |

*Total estimated playtime: **~5 min** (first play).*

---

## 7. Step Engine Implementation Guide

### 7.1 Scene Hierarchy & Naming Convention

```text
Scene Root
├── PlayerBall                  (Sphere Mesh + Dynamic RigidBody + OnTheOtherSide.lua)
├── MainCamera                  (CameraComponent — fixed isometric rotation, position-followed)
├── SunLight                    (Single Directional Light — color/intensity mutated in Lua)
│
├── Audio_FlipSFX               (2D one-shot AudioComponent)
├── Audio_JumpSFX               (2D one-shot AudioComponent)
├── Audio_SwitchSFX             (2D one-shot AudioComponent)
├── Audio_FailSFX               (2D one-shot AudioComponent)
├── Audio_GoalSFX               (2D one-shot AudioComponent)
│
├── HUD_PhaseText               (TextRendererComponent)
├── HUD_StatsText               (TextRendererComponent)
├── HUD_HintText                (TextRendererComponent)
├── HUD_BannerText              (TextRendererComponent)
├── HUD_PhaseFlash              (SpriteRendererComponent — fullscreen tint pulse)
│
├── ON_Block_01 ...             (Static Box — phase platforms & obstructing walls)
├── ON_Bounce_01 ...            (Static Box — bounce pads active on ON)
├── ON_Marker_01 ...            (Point Lights — amber pools shown during OFF)
│
├── OFF_Block_01 ...            (Static Box — phase platforms & obstructing walls)
├── OFF_Bounce_01 ...           (Static Box — bounce pads active on OFF)
├── OFF_Marker_01 ...           (Point Lights — cyan pools shown during ON)
│
├── SHARED_Block_01 ...         (Static Box — permanent brutalist islands/walls)
├── SHARED_Crate_01 ...         (Dynamic Box — persistent pushable crates)
├── SHARED_Checkpoint_01 ...    (Static flat Box — checkpoint triggers)
├── SHARED_Switch_01 ...        (Static flat Box + SwitchPlate.lua [permanent])
├── SHARED_HoldSwitch_01 ...    (Static flat Box + SwitchPlate.lua [hold])
├── SHARED_Door_01 ...          (Static Box — toggled closed=true / open=false)
└── SHARED_Goal                 (Static Box + bright Point light)
```

> **Optional phase-specific switches:** If a switch exists only on one side (e.g., `ON_Switch_01`), include it in the `ON` entity list so it toggles with the phase; remember to make its `SwitchPlate.lua` clear `occupants` whenever `not self:IsActive()`!

### 7.2 Minimal Script Architecture (Just 2 Scripts!)

1. **`assets/Scripts/OnTheOtherSide.lua`** *(attached to `PlayerBall`)*
   - Holds an editable **config table** at the top of the file (movement/jump tuning, `killY`, `crateKillY`, checkpoint coordinates, crate spawn coordinates, and entity lists/box bounds for crush checks).
   - Manages:
     - `WASD` rolling & speed clamping (aligned with fixed isometric camera).
     - `Space` jump with `groundSet`, coyote time, and jump buffer.
     - `E` phase flip with **pre-flip AABB crush detection** (§4.4), lighting swap, player albedo swap, screen flash, HUD update, and SFX.
     - 1-frame `SetActive` **teleport/respawn helper** (for player checkpoint reset and crate void respawn — see §8!).
     - Smooth position-only isometric camera follow (or fixed if disabled).
     - Goal detection, timer, flip counter, and `Enter` → `Game.Restart()`.

2. **`assets/Scripts/SwitchPlate.lua`** *(reusable across all permanent & hold switches)*
   - Looks up its configuration by `self:GetName()` from a small mapping table inside the script:
     ```lua
     local SWITCH_MAP = {
         ["SHARED_Switch_01"]     = { mode = "permanent", door = "SHARED_Door_01", light = "SwitchLight_01" },
         ["SHARED_HoldSwitch_01"] = { mode = "hold",      door = "SHARED_Door_02", light = "SwitchLight_02" },
     }
     ```
   - On `OnCollisionEnter(other)`: if `other:GetName()` is `"PlayerBall"` or contains `"Crate"`, adds to `occupants`, switches light red→green, plays click SFX, and opens door (`door:SetActive(false)`).
   - On `OnCollisionExit(other)`: if `mode == "hold"`, removes from `occupants`; if empty, restores light to red and closes door (`door:SetActive(true)`).
   - On `OnUpdate(dt)`: if `mode == "hold"`, prunes any occupant whose `IsActive()` became `false` (e.g., if a crate respawned after falling into the void!) or if the plate itself is deactivated by a phase flip—ensuring doors **never** get stuck open!

---

## 8. Engine Constraints & Real Gotchas

Every item below was verified directly against Step Engine's source code:

1. **Teleporting a live Jolt body requires a 1-frame `SetActive` cycle (CRITICAL).**  
   In `src/Engine/Systems.cpp:904–970`, Play Mode only pulls **Jolt → ECS** (`bi.GetPosition` overwrites `tc.position`). Calling `SetPosition` alone on a live `PlayerBall` or `SHARED_Crate_01` will snap right back on the next frame!  
   **Built-in Lua pattern for respawning Player or Crate:**
   - **Frame N:** `entity:SetActive(false)` + `entity:GetTransform():SetPosition(x, y, z)` (set a `pendingRespawn = true` flag).
   - **Frame N+1:** `PhysicsSystem` sees `!isEntityActive` and destroys the old Jolt body. Then in `ScriptSystemUpdate`, call `entity:SetActive(true)` and clear `pendingRespawn`.
   - **Frame N+2:** `PhysicsSystem` creates a brand-new Jolt body at `(x, y, z)` with **zero velocity**!
2. **Switch-activated doors use `SetActive(false/true)` instead of sliding.**  
   Because static Jolt bodies aren't pushed from ECS → Jolt in Play Mode, opening a door with `SetActive(false)` and closing with `SetActive(true)` guarantees visual + collider stay perfectly in sync (and matches the stark phase aesthetic!).
3. **`NameComponent.isActive` is NOT recursive on children.**  
   Always toggle flat entity lists in Lua rather than toggling a parent folder entity.
4. **Directional light shadow pass checks `lt.isActive` (`Systems.cpp:297`).**  
   Keep **one** `SunLight` entity active and mutate `SetLightColor` / `SetLightIntensity` on flip instead of toggling two directional lights.
5. **`MAX_LIGHTS = 16` (`Renderer.h:46`, `BasicPS.hlsl:56`).**  
   Reserve 1 slot for `SunLight`, leaving 15 Point/Spot lights simultaneously in view (frustum-culled & distance-sorted). Keep active marker lights inside the camera frustum ≤ 12.
6. **Lua `TransformComponent.position` / `.scale` are value copies.**  
   Always use `tc:SetPosition(x, y, z)` or assign a full `Vector3.new(x, y, z)`.
7. **No `require` module loading in VFS (`data.pak`).**  
   Keep `OnTheOtherSide.lua` and `SwitchPlate.lua` self-contained so `Export Game` packs them cleanly.
8. **No Lua rotation setter yet.**  
   Aim `MainCamera` and `SunLight` in the Editor; move camera position only in Lua. Keep phase-crushable walls/platforms **axis-aligned** so the sphere-vs-AABB crush check matches their Jolt colliders exactly.
9. **`Escape` quits immediately** (`src/main.cpp`). Use `R` for checkpoint reset and `Enter` for replay.
10. **Verify every static collider with green wireframes** (`showWireframe = true` in the Editor) so `halfExtent` always matches visual scale × `0.5`.
11. **Do NOT store `other` from `OnCollisionEnter(other)` across frames.**  
    In `src/Engine/PhysicsManager.cpp:443–445`, `otherScriptEnt` is passed as a non-const lvalue, so `sol2` (`stack_core.hpp:928–936`) pushes a raw `ScriptEntity*` to the C++ stack frame instead of copying it. Store `other:GetName()` (or re-fetch via `Scene.FindEntityByName(name)`) instead. *(Fixed at the Lua level in `OnTheOtherSide.lua`; permanent C++ fix is passing `ScriptEntity(otherEntity, m_scene)` as an rvalue + `sol::protected_function`.)*

---

## 9. Optional Small C++ Upgrades

Not required—the entire game ships without touching C++—but these would be tiny quality-of-life wins if you ever want them:

- [ ] **`entity:Teleport(x, y, z)`** — calls `bi.SetPositionAndRotation` + resets velocity directly so checkpoint/crate respawns happen in **0 frames** instead of a 1-frame blink.
- [ ] **Check `NameComponent.isActive` in shadow pass (`Systems.cpp:297`)** — general engine fix.
- [ ] **`SetBaseColor(r, g, b, a)`** — lets Lua tint unlit/lit brutalist blocks directly without authoring separate texture PNGs.
- [ ] **`SetEulerRotation(x, y, z)`** — if you later want rotating monoliths or animated doors.

---

## 10. Milestones & Checklist

### Milestone 1 — Playable Core Slice (Beats 1–2) *(Built — ready to playtest!)*
- [x] Create `assets/Scenes/OnTheOtherSide.json` with fixed isometric `MainCamera`, `SunLight`, `PlayerBall`, and Beat 1–2 blocks
- [x] Add `Player_ON.png` / `Player_OFF.png` textures (plus brutalist block, wall, bounce, checkpoint, goal, and HUD flash textures)
- [x] Write `assets/Scripts/OnTheOtherSide.lua` (movement, `Space` jump, `E` flip, AABB crush check, 1-frame respawn, marker light swap, `SunLight` mood swap)
- [x] Register all assets in `enginefiles/AssetRegistry.json` and mirror into `out/build/x64-Release/bin/`
- [ ] Playtest jump feel, obstructing wall crush detection, and marker light readability — note any tweaks before Milestone 2

### Milestone 2 — Interactive Objects & Full 5-Minute Level (Beats 3–6) *(Built — ready to playtest!)*
- [x] Write `assets/Scripts/SwitchPlate.lua` (permanent + hold modes, safe name-based occupant pruning)
- [x] Add Crate, Permanent Switch, Hold Switch, and Door brutalist textures + register in `AssetRegistry.json`
- [x] Upgrade `OnTheOtherSide.lua` with bounce pads, dynamic crate void/crush respawn, per-checkpoint lights (`01`–`05`), and full Beat 1–6 wiring
- [x] Build out Beats 3–6 inside `assets/Scenes/OnTheOtherSide.json` with glowing marker orbs and verify `MAX_LIGHTS = 16` frustum budget
- [ ] Playtest full start-to-goal flow and tune difficulty/spacing to ~5 minutes before Milestone 3

### Milestone 3 — Brutalist Polish, Audio & HUD *(Audio Wired — Ready for Final Export Test!)*
- [x] Finalize brutalist concrete/slate PBR materials + stark amber/cyan lighting balance
- [x] Add Title state (`"ON THE OTHER SIDE -- PRESS SPACE OR ENTER"`), `HUD_ZoneText` (`01 // THRESHOLD` .. `06 // THE OTHER SIDE`), `RESETS` counter, crate reset banner, dimmed gameplay hint, and win summary screen
- [x] Verify `RuntimeTemplate/DX11Runtime.exe` and `AssetRegistry.json` export readiness
- [x] Wire all 16 selected audio cues (14 files, including crossfaded ON/OFF loops, 3D Goal Beacon, and speed-scaled rolling sound)
- [ ] Playtest full audio mix/volumes & export standalone build via **Export Game** (`data.pak`)

---

## 11. My Notes & Tweaks (Editable)

- **Title:** `On the Other Side`
- **Controls:** `WASD` Move · `Space` Jump · `E` Phase Flip · `R` Reset to Checkpoint
- **Camera:** Fixed top-down isometric diorama (`yaw = 0°` recommended for clean `WASD` alignment, or rotated input basis if `yaw = 45°`)
- **Crush Rule:** Option 2 — Flipping inside solid target geometry crushes the player & resets to checkpoint
- **Crate Respawn Height (`crateKillY`):** `[TBD — e.g., -8.0]`
- **Player Void Height (`killY`):** `[TBD — e.g., -10.0]`
- **Open Notes / Ideas:**
  - *[Write any level layout ideas, audio wishlists, or tuning tweaks here]*

---

### Changelog
- **Draft 1 (2026-12-28):** Initial design & Step Engine implementation blueprint created.
- **Draft 2 (2026-12-28):** Locked in Jump (`Space`) + Flip (`E`), fixed isometric diorama camera, Option 2 crush safety (sphere-vs-AABB), dedicated marker lights (`MAX_LIGHTS` budgeted), removed speed strip, added persistent respawning crate, hold & permanent switches, switch-activated doors, minimalist brutalist sci-fi aesthetic, single 5-minute level containing every mechanic, and verified 1-frame `SetActive` Jolt respawn pattern against `Systems.cpp`.
- **Draft 3 (2026-12-29):** Playtest adjustments—added `UnlitColor` marker orb spheres at every marker light for void readability, raised hallway/crush walls above max jump apex (`height = 6.0`, top `y = 5.4–6.0` vs. jump bottom `y ≈ 3.6`), and updated crush flow so the phase flip always completes visibly before respawning.
- **Draft 4 (2026-12-29):** Completed Milestone 2—added `SwitchPlate.lua`, Crate/Switch/Door textures, Beat 3 (`Ascent` bounce pads + mid-air flip), Beat 4 (`The Lock` permanent switch + Door 01), Beat 5 (`Counterweight` persistent respawning crate + hold switch + Door 02), Beat 6 (`The Other Side` finale with `ON_Switch_02` + Door 03 + Goal Monolith), and Checkpoints 01–05.
- **Draft 5 (2026-12-29):** Milestone 2 playtest adjustments—widened jump/bounce gaps across Beats 3–6 (`5.2–6.0` flat jumps, `9.0–11.5` bounce launches), added `ON_Marker_09` & `ON_MarkerOrb_09` for `ON_Switch_02`, lowered `SHARED_Crate_01` mass to `0.5`, set `SHARED_HoldSwitch_01` `position.y` to `7.5`, and raised all marker point light intensities to `15.0`.
- **Draft 6 (2026-12-29):** Milestone 3 (non-audio)—added `TITLE` / `PLAYING` / `WON` state machine, stacked top-left HUD with `HUD_ZoneText` (`01 // THRESHOLD`–`06 // THE OTHER SIDE`), `CRUSHES` / `FALLS` run summary, `"CRATE RESET"` banner, ASCII-safe banner strings for `stb_truetype`, and verified standalone export readiness. Audio hookups deferred pending final asset selection.
- **Draft 7 (2026-12-31):** Wired all selected audio cues (`14` audio files in `assets/Audio/`): separate ON/OFF flip SFX, jump, bounce pad, death/reset, switch press/release, checkpoint, start game, level clear, crossfaded ON/OFF ambient loops, 3D spatial `GoalAmbience` beacon, and speed-scaled `rolling` loop. Skipped cues #4, #11, and #13 as marked.
