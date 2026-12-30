-- OnTheOtherSide.lua
-- Milestone 3: Full 6-Beat Level + Title State, Zone HUD & Full Audio Wiring
-- Attached to: PlayerBall
--
-- Controls:
--   Space / Enter : Start (on Title screen)
--   WASD / Arrows : Roll
--   Space         : Jump
--   E             : Phase Flip (ON <-> OFF)
--   R             : Reset to Checkpoint
--   Enter         : Replay (after reaching Goal)

-- ============================================================
-- EDITABLE CONFIG & TUNING
-- ============================================================
local CFG = {
    -- Movement
    moveAccel         = 26.0,   -- horizontal acceleration (units/s^2)
    airControlMult    = 0.55,   -- air acceleration multiplier
    maxSpeed          = 10.5,   -- horizontal speed cap
    extraBrake        = 2.2,    -- subtle deceleration when no key is held on ground

    -- Jump & Bounce
    jumpSpeed         = 8.4,    -- upward velocity on Space jump
    bounceSpeed       = 13.8,   -- upward velocity on bounce pads (Beats 3 & 6)
    coyoteTime        = 0.14,   -- grace window after leaving a ledge
    jumpBufferTime    = 0.12,   -- grace window if Space pressed right before landing

    -- Phase Flip & Crush Safety (Option 2)
    flipCooldown      = 0.14,   -- prevents accidental double-flip
    playerRadius      = 0.50,
    crushSkin         = 0.13,   -- forgiveness margin so grazing a floor/edge won't crush you
    flashDuration     = 0.18,
    crushRespawnWait  = 0.45,   -- brief pause showing red flash & "CRUSHED" banner

    -- Respawn / Void
    startPos          = { x = 0.0, y = 1.2, z = -25.0 },
    killY             = -8.0,
    crateKillY        = 0.0,    -- Beat 5 crate floor is y=7.5; drop past 0.0 -> respawn

    -- Camera (Fixed Isometric Diorama Angle - position follow only)
    camFollow         = true,
    camOffset         = { x = 0.0, y = 14.5, z = -13.5 },
    camSmooth         = 6.5,

    -- Lighting Moods (SunLight slightly lowered so Spot lights pop starkly)
    onLightColor           = { r = 1.00, g = 0.80, b = 0.55 },
    onLightIntensity       = 1.35,
    offLightColor          = { r = 0.38, g = 0.72, b = 1.00 },
    offLightIntensity      = 1.10,

    -- Player & Crate tracking downward Spot lights
    playerSpotHeight       = 8.0,
    crateSpotHeight        = 7.5,
    onPlayerSpotColor      = { r = 1.00, g = 0.80, b = 0.48 },
    onPlayerSpotIntensity  = 52.0,
    offPlayerSpotColor     = { r = 0.35, g = 0.84, b = 1.00 },
    offPlayerSpotIntensity = 48.0,

    -- Textures swapped on flip
    playerTexON       = "assets/Textures/OnTheOtherSide/Player_ON.png",
    playerTexOFF      = "assets/Textures/OnTheOtherSide/Player_OFF.png",

    -- Audio mixing
    ambienceOnVol     = 0.38,   -- target volume for ON side loop
    ambienceOffVol    = 0.6,  -- target volume for OFF side loop
    ambienceFadeSpeed = 3.5,    -- crossfade speed (units/s)
    rollingMaxVol     = 0.45,   -- volume at full horizontal speed while grounded
    rollingFadeSpeed  = 10.0,
}

local ZONE_NAMES = {
    [1] = "01 // THRESHOLD",
    [2] = "02 // DIVISION",
    [3] = "03 // ASCENT",
    [4] = "04 // THE LOCK",
    [5] = "05 // COUNTERWEIGHT",
    [6] = "06 // THE OTHER SIDE",
}

-- Solid phase blocks & obstructing walls (toggled AND crush-checked)
local ON_BLOCK_NAMES = {
    "ON_Block_01",
    "ON_Block_02",
    "ON_Block_03",
    "ON_Block_04",
    "ON_Block_05",
    "ON_Wall_01",
    "ON_Wall_02",
    "ON_Wall_03",
}

local OFF_BLOCK_NAMES = {
    "OFF_Block_01",
    "OFF_Block_02",
    "OFF_Block_03",
    "OFF_Block_04",
    "OFF_Wall_01",
    "OFF_Wall_02",
    "OFF_Wall_03",
}

-- Thin phase-only interactive pads (toggled with phase, excluded from crush checks)
local ON_EXTRA_NAMES = {
    "ON_Bounce_01",
    "ON_Switch_02",
}

local OFF_EXTRA_NAMES = {
    "OFF_Bounce_01",
    "OFF_Bounce_02",
}

-- Marker lights + glowing UnlitColor orbs (reveal the *inactive* opposite side)
local ON_MARKER_NAMES = {
    "ON_Marker_01", "ON_MarkerOrb_01",
    "ON_Marker_02", "ON_MarkerOrb_02",
    "ON_Marker_03", "ON_MarkerOrb_03",
    "ON_Marker_04", "ON_MarkerOrb_04",
    "ON_Marker_05", "ON_MarkerOrb_05",
    "ON_Marker_06", "ON_MarkerOrb_06",
    "ON_Marker_07", "ON_MarkerOrb_07",
    "ON_Marker_08", "ON_MarkerOrb_08",
    "ON_Marker_09", "ON_MarkerOrb_09",
}

local OFF_MARKER_NAMES = {
    "OFF_Marker_01", "OFF_MarkerOrb_01",
    "OFF_Marker_02", "OFF_MarkerOrb_02",
    "OFF_Marker_03", "OFF_MarkerOrb_03",
    "OFF_Marker_04", "OFF_MarkerOrb_04",
    "OFF_Marker_05", "OFF_MarkerOrb_05",
    "OFF_Marker_06", "OFF_MarkerOrb_06",
    "OFF_Marker_07", "OFF_MarkerOrb_07",
}

-- Persistent movable crates (stay where pushed, respawn if fallen past crateKillY or crushed)
local CRATE_NAMES = {
    "SHARED_Crate_01",
}

-- ============================================================
-- RUNTIME STATE
-- ============================================================
local gameState         = "TITLE" -- "TITLE", "PLAYING", "WON"
local currentPhase      = "ON"    -- "ON" or "OFF"
local currentZone       = 1
local flipCount         = 0
local crushCount        = 0
local fallCount         = 0
local elapsedTime       = 0.0

local flipTimer         = 0.0
local flashTimer        = 0.0
local flashColor        = { r = 1.0, g = 0.8, b = 0.4, a = 0.0 }
local bannerTimer       = 0.0

-- Ground tracking: store entity names ONLY (never raw 'other' userdata from OnCollisionEnter)
local groundEntities    = {}     -- name -> true
local coyoteTimer       = 0.0
local jumpBufferTimer   = 0.0

-- Player respawn state (1-frame SetActive cycle to teleport live Jolt body)
local checkpointPos     = { x = CFG.startPos.x, y = CFG.startPos.y, z = CFG.startPos.z }
local checkpointHit     = {}
local respawnTimer      = 0.0
local awaitingRespawn   = false

-- Crate state: { name, entity, spawn, half, awaitingRespawn, respawnTimer }
local crates            = {}

-- Cached references
local onBlocks          = {}
local offBlocks         = {}
local onExtras          = {}
local offExtras         = {}
local onMarkers         = {}
local offMarkers        = {}
local sunLight          = nil
local playerSpotLight   = nil
local crateSpotLight    = nil
local mainCam           = nil
local sfxFlipON         = nil
local sfxFlipOFF        = nil
local sfxJump           = nil
local sfxBounce         = nil
local sfxFail           = nil
local sfxCheckpoint     = nil
local sfxStart          = nil
local sfxGoal           = nil
local ambOn             = nil
local ambOff            = nil
local ambGoalBeacon     = nil
local sfxRolling        = nil
local curAmbOnVol       = 0.38
local curAmbOffVol      = 0.0
local curRollingVol     = 0.0
local hudPhaseText      = nil
local hudStatsText      = nil
local hudHintText       = nil
local hudZoneText       = nil
local hudBannerText     = nil
local hudFlash          = nil

-- ============================================================
-- HELPERS
-- ============================================================
local function CacheBlockList(names)
    local list = {}
    for i = 1, #names do
        local ent = Scene.FindEntityByName(names[i])
        if ent then
            local tf = ent:GetTransform()
            local p = tf.position
            local s = tf.scale
            list[#list + 1] = {
                name = names[i],
                entity = ent,
                pos = { x = p.x, y = p.y, z = p.z },
                half = { x = s.x * 0.5, y = s.y * 0.5, z = s.z * 0.5 },
            }
        else
            print("[OnTheOtherSide] Warning: missing block " .. names[i])
        end
    end
    return list
end

local function CacheEntityList(names)
    local list = {}
    for i = 1, #names do
        local ent = Scene.FindEntityByName(names[i])
        if ent then
            list[#list + 1] = ent
        else
            print("[OnTheOtherSide] Warning: missing entity " .. names[i])
        end
    end
    return list
end

local function CacheCrates(names)
    local list = {}
    for i = 1, #names do
        local ent = Scene.FindEntityByName(names[i])
        if ent then
            local tf = ent:GetTransform()
            local p = tf.position
            local s = tf.scale
            list[#list + 1] = {
                name = names[i],
                entity = ent,
                spawn = { x = p.x, y = p.y, z = p.z },
                half = { x = s.x * 0.5, y = s.y * 0.5, z = s.z * 0.5 },
                awaitingRespawn = false,
                respawnTimer = 0.0,
            }
        else
            print("[OnTheOtherSide] Warning: missing crate " .. names[i])
        end
    end
    return list
end

local function SphereIntersectsAABB(p, r, bPos, bHalf)
    local cx = math.max(bPos.x - bHalf.x, math.min(p.x, bPos.x + bHalf.x))
    local cy = math.max(bPos.y - bHalf.y, math.min(p.y, bPos.y + bHalf.y))
    local cz = math.max(bPos.z - bHalf.z, math.min(p.z, bPos.z + bHalf.z))
    local dx = p.x - cx
    local dy = p.y - cy
    local dz = p.z - cz
    return (dx * dx + dy * dy + dz * dz) < (r * r)
end

local function AABBIntersectsAABB(aPos, aHalf, bPos, bHalf, shrink)
    local s = shrink or 0.0
    return math.abs(aPos.x - bPos.x) < (aHalf.x + bHalf.x - s)
       and math.abs(aPos.y - bPos.y) < (aHalf.y + bHalf.y - s)
       and math.abs(aPos.z - bPos.z) < (aHalf.z + bHalf.z - s)
end

local function CheckCrush(targetList)
    local p = self:GetTransform().position
    local r = math.max(0.05, CFG.playerRadius - CFG.crushSkin)
    for i = 1, #targetList do
        local b = targetList[i]
        if SphereIntersectsAABB(p, r, b.pos, b.half) then
            return true, b.name
        end
    end
    return false, nil
end

local function TriggerFlash(r, g, b, a, duration)
    flashColor.r = r
    flashColor.g = g
    flashColor.b = b
    flashColor.a = a
    flashTimer = duration or CFG.flashDuration
end

local function ShowBanner(text, r, g, b, duration)
    if not hudBannerText then return end
    hudBannerText:SetText(text)
    hudBannerText:SetTextColor(r, g, b, 1.0)
    bannerTimer = duration or 0.0
end

local function SetZone(zoneIndex)
    if zoneIndex <= currentZone then return end
    currentZone = zoneIndex
    if hudZoneText then
        hudZoneText:SetText(ZONE_NAMES[currentZone] or "")
    end
end

local function BeginCrateRespawn(crate, delaySec, reason)
    if crate.awaitingRespawn then return end
    crate.awaitingRespawn = true
    crate.respawnTimer = delaySec or 0.05
    crate.entity:SetActive(false)
    crate.entity:GetTransform():SetPosition(crate.spawn.x, crate.spawn.y, crate.spawn.z)
    if crateSpotLight then crateSpotLight:SetActive(false) end
    if gameState == "PLAYING" and reason then
        ShowBanner(reason, 1.0, 0.80, 0.35, 1.0)
    end
end

local function CheckCratesCrushed(targetList)
    for i = 1, #crates do
        local c = crates[i]
        if not c.awaitingRespawn and c.entity:IsActive() then
            local cp = c.entity:GetTransform().position
            for j = 1, #targetList do
                local b = targetList[j]
                if AABBIntersectsAABB(cp, c.half, b.pos, b.half, 0.18) then
                    print("[OnTheOtherSide] Crate " .. c.name .. " crushed by " .. b.name .. " -> respawning")
                    BeginCrateRespawn(c, 0.15, "CRATE RESET")
                    break
                end
            end
        end
    end
end

local function UpdateCrates(dt)
    for i = 1, #crates do
        local c = crates[i]
        if c.awaitingRespawn then
            c.respawnTimer = c.respawnTimer - dt
            if c.respawnTimer <= 0.0 then
                c.entity:SetActive(true)
                c.awaitingRespawn = false
                if crateSpotLight then
                    crateSpotLight:GetTransform():SetPosition(
                        c.spawn.x,
                        c.spawn.y + CFG.crateSpotHeight,
                        c.spawn.z
                    )
                    crateSpotLight:SetActive(true)
                end
            end
        else
            local cp = c.entity:GetTransform().position
            if crateSpotLight then
                crateSpotLight:GetTransform():SetPosition(cp.x, cp.y + CFG.crateSpotHeight, cp.z)
            end
            if cp.y < CFG.crateKillY then
                print("[OnTheOtherSide] Crate " .. c.name .. " fell below crateKillY -> respawning")
                BeginCrateRespawn(c, 0.2, "CRATE RESET")
            end
        end
    end
end

local function PruneGroundContacts()
    local count = 0
    for name, _ in pairs(groundEntities) do
        local ent = Scene.FindEntityByName(name)
        if ent and ent:IsActive() then
            count = count + 1
        else
            groundEntities[name] = nil
        end
    end
    return count > 0
end

local function FormatTime(t)
    local mins = math.floor(t / 60)
    local secs = t - mins * 60
    return string.format("%02d:%04.1f", mins, secs)
end

local function UpdateStatsHUD()
    if not hudStatsText then return end
    hudStatsText:SetText(
        FormatTime(elapsedTime) ..
        "  |  FLIPS: " .. tostring(flipCount) ..
        "  |  RESETS: " .. tostring(crushCount + fallCount)
    )
end

local function ApplyPhaseState(silent)
    local isOn = (currentPhase == "ON")

    -- Toggle solid phase blocks & obstructing walls
    for i = 1, #onBlocks do
        onBlocks[i].entity:SetActive(isOn)
    end
    for i = 1, #offBlocks do
        offBlocks[i].entity:SetActive(not isOn)
    end

    -- Toggle thin phase-only bounce pads & switches
    for i = 1, #onExtras do
        onExtras[i]:SetActive(isOn)
    end
    for i = 1, #offExtras do
        offExtras[i]:SetActive(not isOn)
    end

    -- Toggle ghost marker lights & glowing orbs (reveal the *opposite* inactive side)
    for i = 1, #onMarkers do
        onMarkers[i]:SetActive(not isOn)
    end
    for i = 1, #offMarkers do
        offMarkers[i]:SetActive(isOn)
    end

    -- Keep one directional SunLight active; mutate mood color & intensity
    if sunLight then
        if isOn then
            sunLight:SetLightColor(CFG.onLightColor.r, CFG.onLightColor.g, CFG.onLightColor.b)
            sunLight:SetLightIntensity(CFG.onLightIntensity)
        else
            sunLight:SetLightColor(CFG.offLightColor.r, CFG.offLightColor.g, CFG.offLightColor.b)
            sunLight:SetLightIntensity(CFG.offLightIntensity)
        end
    end

    -- Tint player-tracking overhead Spot light to match active phase
    if playerSpotLight then
        if isOn then
            playerSpotLight:SetLightColor(CFG.onPlayerSpotColor.r, CFG.onPlayerSpotColor.g, CFG.onPlayerSpotColor.b)
            playerSpotLight:SetLightIntensity(CFG.onPlayerSpotIntensity)
        else
            playerSpotLight:SetLightColor(CFG.offPlayerSpotColor.r, CFG.offPlayerSpotColor.g, CFG.offPlayerSpotColor.b)
            playerSpotLight:SetLightIntensity(CFG.offPlayerSpotIntensity)
        end
    end

    -- Swap player core albedo texture
    if isOn then
        self:SetAlbedo(CFG.playerTexON)
    else
        self:SetAlbedo(CFG.playerTexOFF)
    end

    -- HUD phase label
    if hudPhaseText then
        hudPhaseText:SetText(isOn and "SIDE: ON" or "SIDE: OFF")
        if isOn then
            hudPhaseText:SetTextColor(1.00, 0.78, 0.36, 1.0)
        else
            hudPhaseText:SetTextColor(0.36, 0.85, 1.00, 1.0)
        end
    end

    -- Prune disappeared floor contacts so player cannot jump off vanished slabs
    PruneGroundContacts()

    if not silent then
        if isOn then
            TriggerFlash(1.0, 0.78, 0.40, 0.24, CFG.flashDuration)
            if sfxFlipON then sfxFlipON:PlayAudio() end
        else
            TriggerFlash(0.30, 0.82, 1.0, 0.24, CFG.flashDuration)
            if sfxFlipOFF then sfxFlipOFF:PlayAudio() end
        end
    end
end

local function UpdateAmbienceAndRolling(dt, isGrounded, hSpeed)
    local isOn = (currentPhase == "ON")
    local targetOn  = isOn and CFG.ambienceOnVol or 0.0
    local targetOff = isOn and 0.0 or CFG.ambienceOffVol
    if gameState == "WON" then
        targetOn  = targetOn * 0.25
        targetOff = targetOff * 0.25
    end

    local ak = math.min(1.0, CFG.ambienceFadeSpeed * dt)
    curAmbOnVol  = curAmbOnVol  + (targetOn  - curAmbOnVol)  * ak
    curAmbOffVol = curAmbOffVol + (targetOff - curAmbOffVol) * ak
    if ambOn  then ambOn:SetAudioVolume(curAmbOnVol) end
    if ambOff then ambOff:SetAudioVolume(curAmbOffVol) end

    local targetRoll = 0.0
    if gameState == "PLAYING" and not awaitingRespawn and isGrounded and hSpeed > 0.35 then
        local norm = math.min(1.0, (hSpeed - 0.35) / math.max(0.1, CFG.maxSpeed - 0.35))
        targetRoll = norm * CFG.rollingMaxVol
    end
    local rk = math.min(1.0, CFG.rollingFadeSpeed * dt)
    curRollingVol = curRollingVol + (targetRoll - curRollingVol) * rk
    if sfxRolling then sfxRolling:SetAudioVolume(curRollingVol) end
end

local function BeginRespawn(bannerMsg, delaySec, r, g, b)
    if awaitingRespawn then return end
    awaitingRespawn = true
    respawnTimer = delaySec or 0.05
    groundEntities = {}
    coyoteTimer = 0.0
    jumpBufferTimer = 0.0

    -- Disable entity so PhysicsSystem destroys old Jolt body on next frame,
    -- and move TransformComponent to checkpoint so new body spawns cleanly there.
    self:SetActive(false)
    self:GetTransform():SetPosition(checkpointPos.x, checkpointPos.y, checkpointPos.z)
    if playerSpotLight then playerSpotLight:SetActive(false) end

    if bannerMsg then
        ShowBanner(bannerMsg, r or 1.0, g or 0.32, b or 0.28, 0.85)
    end
    TriggerFlash(r or 0.90, g or 0.14, b or 0.14, 0.40, 0.32)
    if sfxFail then sfxFail:PlayAudio() end
end

local function TryFlipPhase()
    if flipTimer > 0.0 or awaitingRespawn or gameState ~= "PLAYING" then return end
    flipTimer = CFG.flipCooldown

    local targetPhase = (currentPhase == "ON") and "OFF" or "ON"
    local targetBlocks = (targetPhase == "ON") and onBlocks or offBlocks

    -- Option 2 Crush Safety: test overlap BEFORE enabling target phase geometry
    -- so the player vanishes cleanly instead of being ejected by Jolt,
    -- while STILL completing the phase flip naturally!
    local crushed, hitName = CheckCrush(targetBlocks)
    CheckCratesCrushed(targetBlocks)

    currentPhase = targetPhase
    flipCount = flipCount + 1
    ApplyPhaseState(crushed)

    if crushed then
        crushCount = crushCount + 1
        print("[OnTheOtherSide] CRUSHED by " .. tostring(hitName) .. " on flip to " .. targetPhase)
        if targetPhase == "ON" then
            if sfxFlipON then sfxFlipON:PlayAudio() end
        else
            if sfxFlipOFF then sfxFlipOFF:PlayAudio() end
        end
        BeginRespawn("CRUSHED", CFG.crushRespawnWait, 1.0, 0.28, 0.24)
        return
    end
end

-- ============================================================
-- LIFECYCLE CALLBACKS
-- ============================================================
function OnCreate()
    onBlocks      = CacheBlockList(ON_BLOCK_NAMES)
    offBlocks     = CacheBlockList(OFF_BLOCK_NAMES)
    onExtras      = CacheEntityList(ON_EXTRA_NAMES)
    offExtras     = CacheEntityList(OFF_EXTRA_NAMES)
    onMarkers     = CacheEntityList(ON_MARKER_NAMES)
    offMarkers    = CacheEntityList(OFF_MARKER_NAMES)
    crates        = CacheCrates(CRATE_NAMES)

    sunLight        = Scene.FindEntityByName("SunLight")
    playerSpotLight = Scene.FindEntityByName("PlayerSpotLight")
    crateSpotLight  = Scene.FindEntityByName("CrateSpotLight")
    mainCam         = Scene.FindEntityByName("MainCamera")

    sfxFlipON     = Scene.FindEntityByName("Audio_FlipON")
    sfxFlipOFF    = Scene.FindEntityByName("Audio_FlipOFF")
    sfxJump       = Scene.FindEntityByName("Audio_JumpSFX")
    sfxBounce     = Scene.FindEntityByName("Audio_BounceSFX")
    sfxFail       = Scene.FindEntityByName("Audio_FailSFX")
    sfxCheckpoint = Scene.FindEntityByName("Audio_CheckpointSFX")
    sfxStart      = Scene.FindEntityByName("Audio_StartSFX")
    sfxGoal       = Scene.FindEntityByName("Audio_GoalSFX")
    ambOn         = Scene.FindEntityByName("Audio_AmbienceON")
    ambOff        = Scene.FindEntityByName("Audio_AmbienceOFF")
    ambGoalBeacon = Scene.FindEntityByName("Audio_GoalBeacon")
    sfxRolling    = Scene.FindEntityByName("Audio_Rolling")

    curAmbOnVol   = CFG.ambienceOnVol
    curAmbOffVol  = 0.0
    curRollingVol = 0.0
    if ambOn      then ambOn:SetAudioVolume(curAmbOnVol) end
    if ambOff     then ambOff:SetAudioVolume(curAmbOffVol) end
    if sfxRolling then sfxRolling:SetAudioVolume(0.0) end

    hudPhaseText  = Scene.FindEntityByName("HUD_PhaseText")
    hudStatsText  = Scene.FindEntityByName("HUD_StatsText")
    hudHintText   = Scene.FindEntityByName("HUD_HintText")
    hudZoneText   = Scene.FindEntityByName("HUD_ZoneText")
    hudBannerText = Scene.FindEntityByName("HUD_BannerText")
    hudFlash      = Scene.FindEntityByName("HUD_PhaseFlash")

    -- Initialize HUD & Title state
    if hudFlash then hudFlash:SetSpriteTint(1.0, 1.0, 1.0, 0.0) end
    if hudZoneText then hudZoneText:SetText(ZONE_NAMES[1]) end
    if hudHintText then hudHintText:SetTextColor(0.82, 0.85, 0.88, 0.95) end
    UpdateStatsHUD()

    currentPhase = "ON"
    currentZone  = 1
    gameState    = "TITLE"
    ApplyPhaseState(true)
    ShowBanner("ON THE OTHER SIDE  --  PRESS SPACE OR ENTER", 1.0, 0.96, 0.88, 0.0)

    -- Snap camera & player Spot light to initial diorama position
    local startP = self:GetTransform().position
    if mainCam and CFG.camFollow then
        mainCam:GetTransform():SetPosition(
            startP.x + CFG.camOffset.x,
            startP.y + CFG.camOffset.y,
            startP.z + CFG.camOffset.z
        )
    end
    if playerSpotLight then
        playerSpotLight:SetActive(true)
        playerSpotLight:GetTransform():SetPosition(startP.x, startP.y + CFG.playerSpotHeight, startP.z)
    end

    print("[OnTheOtherSide] Milestone 3 initialized (TITLE state).")
end

function OnUpdate(dt)
    -- Clamp huge dt spikes
    if dt > 0.05 then dt = 0.05 end

    -- Always update crate void-respawn timers even while player is respawning
    UpdateCrates(dt)

    -- Update screen flash fade across all states
    if flashTimer > 0.0 then
        flashTimer = math.max(0.0, flashTimer - dt)
        local t = flashTimer / math.max(0.001, CFG.flashDuration)
        local alpha = math.min(flashColor.a, flashColor.a * t)
        if hudFlash then
            hudFlash:SetSpriteTint(flashColor.r, flashColor.g, flashColor.b, alpha)
        end
    elseif hudFlash then
        hudFlash:SetSpriteTint(1.0, 1.0, 1.0, 0.0)
    end

    -- TITLE state: freeze horizontal motion until Space or Enter is pressed
    if gameState == "TITLE" then
        local v = self:GetLinearVelocity()
        self:SetLinearVelocity(0.0, v.y, 0.0)
        UpdateAmbienceAndRolling(dt, true, 0.0)

        if Input:IsKeyPressed(Key.Space) or Input:IsKeyPressed(Key.Enter) then
            gameState = "PLAYING"
            bannerTimer = 0.0
            if hudBannerText then hudBannerText:SetText("") end
            if hudHintText then hudHintText:SetTextColor(0.75, 0.78, 0.82, 0.55) end
            TriggerFlash(1.0, 0.90, 0.72, 0.14, 0.22)
            if sfxStart then sfxStart:PlayAudio() end
        end
        return
    end

    -- Auto-clear temporary banners during active play
    if bannerTimer > 0.0 and gameState == "PLAYING" then
        bannerTimer = bannerTimer - dt
        if bannerTimer <= 0.0 and hudBannerText then
            hudBannerText:SetText("")
        end
    end

    -- Handle pending 1-frame SetActive teleport respawn
    if awaitingRespawn then
        UpdateAmbienceAndRolling(dt, false, 0.0)
        respawnTimer = respawnTimer - dt
        if respawnTimer <= 0.0 then
            self:SetActive(true)
            awaitingRespawn = false
            if playerSpotLight then
                playerSpotLight:GetTransform():SetPosition(
                    checkpointPos.x,
                    checkpointPos.y + CFG.playerSpotHeight,
                    checkpointPos.z
                )
                playerSpotLight:SetActive(true)
            end
        end
        return
    end

    -- WON state: wait for Enter to restart cleanly
    if gameState == "WON" then
        UpdateAmbienceAndRolling(dt, false, 0.0)
        if Input:IsKeyPressed(Key.Enter) then
            Game.Restart()
        end
        return
    end

    -- Timers & HUD
    elapsedTime = elapsedTime + dt
    if flipTimer > 0.0 then flipTimer = math.max(0.0, flipTimer - dt) end
    UpdateStatsHUD()

    -- Manual reset
    if Input:IsKeyPressed(Key.R) then
        BeginRespawn("RESET", 0.12, 0.90, 0.90, 0.95)
        return
    end

    -- Phase flip (E)
    if Input:IsKeyPressed(Key.E) then
        TryFlipPhase()
        if awaitingRespawn then return end
    end

    -- Ground / coyote / jump buffer
    local grounded = PruneGroundContacts()
    if grounded then
        coyoteTimer = CFG.coyoteTime
    else
        coyoteTimer = math.max(0.0, coyoteTimer - dt)
    end

    if Input:IsKeyPressed(Key.Space) then
        jumpBufferTimer = CFG.jumpBufferTime
    else
        jumpBufferTimer = math.max(0.0, jumpBufferTimer - dt)
    end

    -- Movement input (aligned with yaw = 0 fixed isometric camera)
    local ix, iz = 0.0, 0.0
    if Input:IsKeyDown(Key.W) or Input:IsKeyDown(Key.Up)    then iz = iz + 1.0 end
    if Input:IsKeyDown(Key.S) or Input:IsKeyDown(Key.Down)  then iz = iz - 1.0 end
    if Input:IsKeyDown(Key.A) or Input:IsKeyDown(Key.Left)  then ix = ix - 1.0 end
    if Input:IsKeyDown(Key.D) or Input:IsKeyDown(Key.Right) then ix = ix + 1.0 end

    if ix ~= 0.0 or iz ~= 0.0 then
        local len = math.sqrt(ix * ix + iz * iz)
        ix = ix / len
        iz = iz / len
    end

    local vel = self:GetLinearVelocity()
    local vx, vy, vz = vel.x, vel.y, vel.z
    local accel = grounded and CFG.moveAccel or (CFG.moveAccel * CFG.airControlMult)

    if ix ~= 0.0 or iz ~= 0.0 then
        vx = vx + ix * accel * dt
        vz = vz + iz * accel * dt
    elseif grounded then
        -- Crisp damping when releasing keys on a slab
        local damp = math.max(0.0, 1.0 - CFG.extraBrake * dt)
        vx = vx * damp
        vz = vz * damp
    end

    -- Clamp horizontal speed
    local hSpeed = math.sqrt(vx * vx + vz * vz)
    if hSpeed > CFG.maxSpeed then
        local s = CFG.maxSpeed / hSpeed
        vx = vx * s
        vz = vz * s
    end

    -- Execute jump when buffered & grounded (or inside coyote window)
    if jumpBufferTimer > 0.0 and coyoteTimer > 0.0 then
        vy = CFG.jumpSpeed
        jumpBufferTimer = 0.0
        coyoteTimer = 0.0
        groundEntities = {}
        if sfxJump then sfxJump:PlayAudio() end
    end

    self:SetLinearVelocity(vx, vy, vz)
    UpdateAmbienceAndRolling(dt, grounded, hSpeed)

    -- Zone progression cue for entering Beat 2 hallway
    local pos = self:GetTransform().position
    if currentZone == 1 and pos.z >= 32.0 then
        SetZone(2)
    end

    -- Void fall check
    if pos.y < CFG.killY then
        fallCount = fallCount + 1
        BeginRespawn("FALLEN", 0.25, 0.85, 0.25, 0.25)
        return
    end

    -- Smooth position-only fixed isometric diorama camera follow
    if mainCam and CFG.camFollow then
        local cPos = mainCam:GetTransform().position
        local tx = pos.x + CFG.camOffset.x
        local ty = pos.y + CFG.camOffset.y
        local tz = pos.z + CFG.camOffset.z
        local k = math.min(1.0, CFG.camSmooth * dt)
        mainCam:GetTransform():SetPosition(
            cPos.x + (tx - cPos.x) * k,
            cPos.y + (ty - cPos.y) * k,
            cPos.z + (tz - cPos.z) * k
        )
    end

    -- Keep overhead player Spot light locked directly above the ball
    if playerSpotLight then
        playerSpotLight:GetTransform():SetPosition(pos.x, pos.y + CFG.playerSpotHeight, pos.z)
    end
end

function OnCollisionEnter(other)
    if awaitingRespawn or gameState ~= "PLAYING" or not other then return end
    local name = other:GetName()
    local myPos = self:GetTransform().position
    local oPos = other:GetTransform().position
    local oScale = other:GetTransform().scale

    -- Track ground contacts when touching the top surface of an entity
    local topY = oPos.y + (oScale.y * 0.5)
    if myPos.y >= topY - 0.15 then
        groundEntities[name] = true
    end

    -- Bounce pads (active phase only)
    if string.find(name, "_Bounce_") then
        local v = self:GetLinearVelocity()
        self:SetLinearVelocity(v.x, CFG.bounceSpeed, v.z)
        groundEntities[name] = nil
        coyoteTimer = 0.0
        if sfxBounce then sfxBounce:PlayAudio() end
        return
    end

    -- Checkpoint pads (automatically lights CheckpointLight_XX green & advances zone HUD!)
    if string.find(name, "_Checkpoint_") and not checkpointHit[name] then
        checkpointHit[name] = true
        checkpointPos = { x = oPos.x, y = topY + 1.2, z = oPos.z }
        local idx = string.match(name, "_(%d+)$")
        if idx then
            local cpLight = Scene.FindEntityByName("CheckpointLight_" .. idx)
            if cpLight then
                cpLight:SetLightColor(0.25, 1.0, 0.45)
                cpLight:SetLightIntensity(38.0)
            end
            local n = tonumber(idx)
            if n and n >= 1 and n <= 5 then
                SetZone(n + 1)
            end
        end
        ShowBanner("CHECKPOINT  //  " .. (ZONE_NAMES[currentZone] or ""), 0.35, 1.0, 0.55, 1.4)
        if sfxCheckpoint then sfxCheckpoint:PlayAudio() end
        return
    end

    -- Goal monolith
    if name == "SHARED_Goal" then
        gameState = "WON"
        self:SetLinearVelocity(0.0, 0.0, 0.0)
        UpdateStatsHUD()
        ShowBanner(
            "ON THE OTHER SIDE  |  TIME " .. FormatTime(elapsedTime) ..
            "  |  FLIPS " .. tostring(flipCount) ..
            "  |  CRUSHES " .. tostring(crushCount) ..
            "  |  FALLS " .. tostring(fallCount) ..
            "  (ENTER: REPLAY)",
            1.0, 0.96, 0.86, 0.0
        )
        TriggerFlash(1.0, 1.0, 1.0, 0.40, 0.40)
        if ambGoalBeacon then ambGoalBeacon:SetActive(false) end
        if sfxRolling    then sfxRolling:SetAudioVolume(0.0) end
        if sfxGoal       then sfxGoal:PlayAudio() end
    end
end

function OnCollisionExit(other)
    if not other then return end
    groundEntities[other:GetName()] = nil
end

function OnDestroy()
    print("[OnTheOtherSide] Script stopped.")
end
