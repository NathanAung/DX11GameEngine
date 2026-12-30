-- SwitchPlate.lua
-- Reusable script for BOTH permanent and hold phase-locked switches.
--
-- IMPORTANT (Step Engine sol2 rule):
-- Never store the raw 'other' userdata from OnCollisionEnter across frames;
-- PhysicsManager.cpp passes an lvalue ScriptEntity that sol2 pushes as a
-- stack pointer. Always store entity NAMES and re-resolve via Scene.FindEntityByName.

local SWITCH_MAP = {
    -- Beat 4: Permanent switch opens Door 01 permanently
    ["SHARED_Switch_01"] = {
        mode       = "permanent",
        door       = "SHARED_Door_01",
        light      = "SwitchLight_01",
        sfxPress   = "Audio_SwitchSFX",
        sfxRelease = nil,
    },
    -- Beat 5: Hold switch keeps Door 02 open ONLY while player or crate sits on it
    ["SHARED_HoldSwitch_01"] = {
        mode       = "hold",
        door       = "SHARED_Door_02",
        light      = "SwitchLight_02",
        sfxPress   = "Audio_SwitchSFX",
        sfxRelease = "Audio_SwitchReleaseSFX",
    },
    -- Beat 6: ON-phase permanent switch opens final sanctuary Door 03
    ["ON_Switch_02"] = {
        mode       = "permanent",
        door       = "SHARED_Door_03",
        light      = "SwitchLight_03",
        sfxPress   = "Audio_SwitchSFX",
        sfxRelease = nil,
    },
}

-- Color presets
local COLOR_OFF = { r = 1.00, g = 0.25, b = 0.20, intensity = 5.0 }
local COLOR_ON  = { r = 0.22, g = 1.00, b = 0.45, intensity = 6.0 }

-- Runtime state
local cfg           = nil
local doorEnt       = nil
local lightEnt      = nil
local sfxPressEnt   = nil
local sfxReleaseEnt = nil
local isActivated   = false
local occupants   = {}  -- entityName -> true (safe string keys only!)
local myPos       = { x = 0, y = 0, z = 0 }
local myHalf      = { x = 1.4, y = 0.2, z = 1.4 }

local function IsValidActivator(name)
    return name == "PlayerBall" or string.find(name, "_Crate_") ~= nil
end

local function ApplyVisualState(active, playSound)
    if doorEnt then
        -- Door open = SetActive(false), Door closed = SetActive(true)
        -- Instant brutalist phase-door, always 100% synced with Jolt.
        doorEnt:SetActive(not active)
    end
    if lightEnt then
        local c = active and COLOR_ON or COLOR_OFF
        lightEnt:SetLightColor(c.r, c.g, c.b)
        lightEnt:SetLightIntensity(c.intensity)
    end
    if playSound then
        if active and sfxPressEnt then
            sfxPressEnt:PlayAudio()
        elseif (not active) and sfxReleaseEnt then
            sfxReleaseEnt:PlayAudio()
        end
    end
end

local function CountValidOccupants()
    local count = 0
    for name, _ in pairs(occupants) do
        local ent = Scene.FindEntityByName(name)
        if ent and ent:IsActive() then
            -- Also verify the activator is still resting near/over the plate
            -- (guards against missed OnCollisionExit when bodies are removed on respawn/flip).
            local p = ent:GetTransform().position
            local dx = math.abs(p.x - myPos.x)
            local dz = math.abs(p.z - myPos.z)
            local dy = p.y - myPos.y
            local padMargin = 0.85
            if dx <= (myHalf.x + padMargin) and dz <= (myHalf.z + padMargin) and dy >= -0.35 and dy <= 2.2 then
                count = count + 1
            else
                occupants[name] = nil
            end
        else
            occupants[name] = nil
        end
    end
    return count
end

function OnCreate()
    local myName = self:GetName()
    cfg = SWITCH_MAP[myName]
    if not cfg then
        print("[SwitchPlate] Warning: no SWITCH_MAP entry for " .. myName)
        return
    end

    local tf = self:GetTransform()
    myPos = { x = tf.position.x, y = tf.position.y, z = tf.position.z }
    myHalf = { x = tf.scale.x * 0.5, y = tf.scale.y * 0.5, z = tf.scale.z * 0.5 }

    doorEnt       = Scene.FindEntityByName(cfg.door)
    lightEnt      = Scene.FindEntityByName(cfg.light)
    sfxPressEnt   = cfg.sfxPress and Scene.FindEntityByName(cfg.sfxPress) or nil
    sfxReleaseEnt = cfg.sfxRelease and Scene.FindEntityByName(cfg.sfxRelease) or nil

    isActivated = false
    occupants = {}
    ApplyVisualState(false, false)
end

function OnUpdate(dt)
    if not cfg then return end

    -- Permanent switches stay latched forever once triggered
    if cfg.mode == "permanent" then return end

    -- Hold switch: deactivate if plate itself is inactive (e.g., phased off)
    if not self:IsActive() then
        occupants = {}
        if isActivated then
            isActivated = false
            ApplyVisualState(false, false)
        end
        return
    end

    -- Check active occupants (handles crate falling/respawning cleanly)
    local count = CountValidOccupants()
    local shouldBeOn = (count > 0)
    if shouldBeOn ~= isActivated then
        isActivated = shouldBeOn
        ApplyVisualState(isActivated, true)
    end
end

function OnCollisionEnter(other)
    if not cfg or not other then return end
    local name = other:GetName()
    if not IsValidActivator(name) then return end

    if cfg.mode == "permanent" then
        if not isActivated then
            isActivated = true
            ApplyVisualState(true, true)
        end
    else
        occupants[name] = true
        if not isActivated then
            isActivated = true
            ApplyVisualState(true, true)
        end
    end
end

function OnCollisionExit(other)
    if not cfg or not other or cfg.mode ~= "hold" then return end
    local name = other:GetName()
    occupants[name] = nil
end

function OnDestroy()
end
