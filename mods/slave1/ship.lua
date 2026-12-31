-- What Slave I does that a ship.ini cannot say: its wings turn, its engines burn, and it lies on its back while it is parked.
-- How scripts work: docs/mods.md, "Scripts".

local SLAVE1 = class.create("Slave1", "Ship")

local WING_PITCH = 28       -- degrees with the stick all the way
local WING_ROLL = 32
local WING_RATE = 160       -- degrees per second

local PARKED_TURN = -129    -- lying there, it shows the camera its cockpit and side, not its belly
local ENGINES_REACH = 5.55  -- from the middle of the model back to the engines, which it lies on

local min, max, sin, cos, rad = math.min, math.max, math.sin, math.cos, math.rad

function SLAVE1:Slave1()
	self:super()

	self.left = 0           -- the wings: 0 level in flight, more than 0 the back edge up
	self.right = 0
	self.drop = 0           -- in the hangar: from where the ship hangs to where it lies on the floor

	-- It is tall, not long: the cameras of the Naboo Starfighter would look into its back.
	self:SetCamera(1, {y = -4.6})                               -- just over the top of the ship
	self:SetCamera(2, {y = -5.1, z = -6.1, target_y = -1.6})    -- behind and above, the ship below the middle of the screen
	self:SetCamera(3, {y = -7.0, z = -8.6, target_y = -1.8})    -- the same from farther away
	self:SetCamera(4, {y = -5.1})
	self:SetCamera(5, {z = 13})                                 -- the looks back and to the sides, from outside the hull
	self:SetCamera(9, {z = 10})
	self:SetCamera(12, {y = -14})
end

function SLAVE1:SetWings(left, right)
	self:TurnPart("f_trns_l", -left)
	self:TurnPart("f_trns_r", -right)
end

local function approach(now, want, step)
	return max(now - step, min(now + step, want))
end

-- 0 .. 1, slow at both ends
local function smooth(t)
	t = max(0, min(1, t))
	return t > 0.5 and 1 - (1 - t) * (1 - t) * 2 or 2 * t * t
end

-- The wings follow the stick: both for up and down, against each other to roll.
function SLAVE1:OnFly(dt)
	local pitch, roll = self:GetPitch() * WING_PITCH, self:GetRoll() * WING_ROLL
	self.left = approach(self.left, pitch - roll, WING_RATE * dt)
	self.right = approach(self.right, pitch + roll, WING_RATE * dt)
	self:SetWings(self.left, self.right)
end

function SLAVE1:OnEngines(speed)
	local slowest, _, fastest = self:GetSpeedRange()
	local t = (speed + 0.5 - slowest) / (fastest + 0.5 - slowest)
	self:SetThrust(0.25 + 0.75 * max(0, min(1, t)))
end

-- It lies on its back with the engines to the floor, and turns upright as it lifts off; the wings stay level with the floor.
function SLAVE1:OnHangar(t)
	local rise = smooth((t - 0.25) / 0.75)                      -- the engines light up first
	local tilt = 90 * (1 - rise)

	self:SetThrust(t * 4)
	self:SetTilt(tilt)
	self:SetTurn(PARKED_TURN * (1 - smooth((t - 0.2) / 0.75)))  -- to its way out meanwhile
	self:SetWings(tilt, tilt)
	self:SetHover(rise)
	self:SetFloorShadow(1, 1 - 0.48 * rise)

	-- It neither floats nor sinks into the floor.
	local below = (self:GetBottom() * cos(rad(tilt)) + ENGINES_REACH * sin(rad(tilt))) * self:GetScale()
	local room = self:GetFloor() - (0.02 + 0.35 * rise) - below
	if t == 0 then
		self.drop = room
	end
	self:SetLift(min(room, self.drop * (1 - smooth(t))))
end

return SLAVE1
