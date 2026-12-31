-- The class that a mod's ship.lua extends (docs/mods.md, "Scripts"). Part of the program: src/craft/ship_script.c runs it once in the
-- Lua of every mod, after class.lua and object.lua. The module "game" has the functions that a script may use of the game, and
-- game.state, which is filled in before every call.
local class = require("class")
local game = require("game")
local state = game.state

local SHIP = class.create("Ship")

function SHIP:Ship() end

-- ---- what the game calls; a ship has those that it needs ----

function SHIP:OnFly(dt) end             -- in a mission, every frame
function SHIP:OnHangar(t) end           -- in the hangar, every frame; t: 0 it is parked, up to 1 while it takes off, then 1

-- Wherever its engines are drawn but in the hangar: missions and cutscenes. speed: the ship's.
function SHIP:OnEngines(speed) end

-- ---- what a ship can ask ----

function SHIP:GetSpeed() return state.speed end
function SHIP:GetSpeedRange() return state.speed_min, state.speed_cruise, state.speed_max end   -- of its ship.ini
function SHIP:GetPitch() return state.pitch end         -- the stick, -1 .. 1: more than 0 lifts the nose
function SHIP:GetRoll() return state.roll end           -- the stick, -1 .. 1: more than 0 is right
function SHIP:GetShields() return state.shields end     -- 0 .. 1
function SHIP:GetScale() return state.scale end         -- in the hangar: its size there, times the model's
function SHIP:GetFloor() return state.floor end         -- in the hangar: from the ship's middle, where it hangs, down to the floor
function SHIP:GetBottom() return state.bottom end       -- from the middle to the lowest point of its model

-- ---- what it can do ----

-- Degrees, from where the part is in the model. A part keeps its turn until the next one.
function SHIP:TurnPart(name, pitch, yaw, roll) game.part(name, pitch, yaw or 0, roll or 0) end
function SHIP:SetThrust(thrust) game.set("thrust", thrust) end          -- how far its engines burn, 0 .. 1

-- Only in OnHangar
function SHIP:SetTilt(degrees) game.set("tilt", degrees) end            -- 90: it lies on its back
function SHIP:SetTurn(degrees) game.set("turn", degrees) end            -- from the way that it flies out
function SHIP:SetLift(distance) game.set("lift", distance) end          -- more is lower
function SHIP:SetHover(amount) game.set("hover", amount) end            -- 0 it stands still, 1 it sways as the others do
function SHIP:SetFloorShadow(width, length) game.set("shadow_width", width) game.set("shadow_length", length) end  -- times its size

-- Only in the constructor. camera: 0 .. 15, spot: a table with any of x, y, z, target_x, target_y and target_z.
function SHIP:SetCamera(camera, spot)
	for name, value in pairs(spot) do
		game.camera(camera, name, value)
	end
end
