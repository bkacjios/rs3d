# Simulation core (simulation)

Covers src/main/{message,object,camera,rsmath,radar,score,GameEvents}, src/craft, src/ai,
src/world and src/weapons. Types: `types/30_simulation_object.h`, `types/31_simulation_craft.h`
(DLL mirrors in `include/simulation/`). Names: `annotations/simulation/functions.tsv` (all 601 functions).
`[I]` means inferred and not yet checked against the code in detail.

## Object system (message.c)

- `GameObj` is 0x3c bytes. The pool holds 192 objects (`g_objPool` 0x64b238), with a free stack at
  `g_objFreeStack` / `g_objFreeTop`.
- Object memory comes from pages (`ObjMemPage`, 0x204c bytes). Flag 1 means a small 0x80-byte block.
  Flag 4 means no memory. Flag 8 means delete pending.
- List nodes are 8 bytes `{obj, next, prev}`. The pool holds 2048 nodes (`g_nodesPool`).
  Node 0 is the head of the all-objects list and node 1 is its tail sentinel. The free list starts at 2.
  `g_ObjLists` (0x7071a0) holds the list ids for each object class.
- Handler signature: `s32 handler(GameObj *obj, s16 msg, void *data)`.

| msg | meaning | data |
|----|----|----|
| 1 | CREATE | creation params |
| 2 | DESTROY | - |
| 3 | UPDATE | `f32 *dt` |
| 4 | DRAW | `DrawMsgArgs*` |
| 5 | HIT | `ObjHitMsg {s16 src, u16, u16 type, u16 damage, f32 *pos}`; type 7 = scripted damage |
| 8 | CREATE_ALT | |
| 9 | set mode | `s32 mode` 0..2 |
| 0xb | query health | `{u16, s16 found, s32 value}` |
| 0xc | RESET / respawn | |
| 0xe | DRAW_CHILD | |

- Attached objects (`Attach_*`) are created with `OBJF_SMALL_MEM` and priority parent+1.
  They get one update with dt = 1/30 when created.
- `GameObj.unk_10` points to the `AiRec` of AI-driven objects. `GameObj.flags` bits 6-7 hold `3 - mode`.

## Frames and math (object.c, rsmath.c)

- `ObjFrame {pos, fwd, up}`. A matrix built from a frame has the columns (up x fwd, up, fwd):
  `Frame_ToMatrix`. `ObjBody` is a frame followed by a velocity.
- Euler angles are degrees in the order pitch, yaw, roll. `Mtx_SetEulerRot` uses `Math_SinCosDeg`.
  `Mtx_ToEuler` uses the asin at 0x568020. `Frame_GetEuler` uses the atan2 at 0x568130 (__stdcall, y, x).
- The constant at 0x5c03a0 (and at 0x5bf48c in craft code) is 57.29578 (radians to degrees).

## Models (object.c)

- opkg packages (.HMT/.HOB). `ModelDef` is 0x74 bytes: name, root node, skeleton, 4 LODs,
  node names, locators, radius, flags and reference count. The directory hash has 25 buckets.
- `ModelInst {def, lodDist, flags, lod, sphereSlot, drawNext, drawPrev}`.
- Locators are named points such as `player_StartPosition` and `trail_tn`.
  `Model_GetLocator*` returns their world matrix.

## Player craft (src/craft)

The player record `g_Players` is at 0x704d40, stride 0x2a0. `CraftVars` is at
`PlayerState+4`; see `types/31_simulation_craft.h`. Each craft file has the same structure:

| craft | Init | Control | Update | FireLasers | Handler |
|----|----|----|----|----|----|
| A-wing | 0040bbc0 | 0040bfd1 | 0040caf1 | 0040c924 | 0040d1a7 |
| Falcon | 00416690 | 0041692f | 004176c6 | 00416d5e | 0041787f |
| Interceptor | 00417d30 | 00417fc2 | 0041853c | 00418361 | 0041884f |
| Naboo | 00418d00 | 00419012 | 00419755 | 0041957f | 00419a46 |
| Speeder | 0041a4b0 | 0041a9c4 | 0041ba07 | 0041b6cf | 0041c0b8 |
| T-16 | 0041c780 | 0041ca09 | 0041cf00 | 0041ce38 | 0041d0a8 |
| V-wing | 0041f990 | 0041fcae | 0042085b | 004205d3 | 00420d83 |
| X-wing | 0042445a | 004247e1 | 00425170 | 00424f84 | 004255c7 |
| Y-wing | 00425a80 | 00425d50 | 0042650d | 00426055 | 0042685f |

Init, Control, FireLasers and Handler are decompiled for all 9 craft, and Update for all of them except the
speeder. The animation helpers still run in the original.

- **Handler** (`include/simulation/craft_obj.h`, `Craft_HandleMsg`): the 9 copies differ only in vars
  size, model name, shadow size/type, trail table and the order of the frees. Messages: 1 create
  (params[0] = player as float; < 0 = not a player craft), 2 destroy, 3 update (Control then
  Update), 4 draw (model not in cockpit view 3, shadow, HUD), 5 hit (Craft_OnHit, then delete the
  projectile), 0xc reset (respawn, INVULN for 2 s). Paused (`g_LoopFlags & 4`): only destroy.
  Extras: Y-wing gets the ion cannon (`Secondary_Setup(1, 1, 255, 0)`); V-wing with
  `g_GameInfoFlags3 & 2` is drawn 1.4x with a bigger shadow; the speeder owns the tow cable
  and, while `g_CameraTracking` (0x64aea8) is set, only runs the cable.
- **Init**: `Craft_InitBegin` (status, craft type, `Craft_Reset`, shields), the tuning table
  (`Craft_ApplyTuning`, `include/simulation/craft_tuning.h`), model nodes, then `Craft_InitSpeed`
  (stick throttle range). With `g_GameInfoFlags3 & 0x40` every craft has 40 shields.
- **Control**: throttle (action 9 brake, 0xc boost, 0x10 hard bank, 0x11 craft special), then
  `Craft_Fly` and `Camera_UpdateCraft`. Speed follows the target by accelStep/decelStep per frame.
- **Update**: lasers on action 0xd when refireTimer <= 0 (then += refireDelay, or unk_168 for
  multi-gun modes), secondary on 0xe (`Craft_UpdateEngine` then `Secondary_Fire`, FF effect 9),
  laser mode on 0xf (X-wing/Interceptor 3 modes; A/Y/Naboo/V toggle 2), auto-aim target, trails.
  X-wing cannot fire with S-foils closed. V-wing mode 1 is a gatling: heat +100/s, overheat at
  100 locks fire until heat < 30 and the trigger is released (cools 20/s).
- **FireLasers**: gun locator, cockpit gun offset (`Craft_LocalToWorld`) in view 3, auto-aim
  toward the vars' aim target (turn by 0.8 of the angle in the cockpit, 0.4 outside), then
  `Weapon_Fire(type 0 or 2, ..., speed 12.5 or 15)` and force feedback effect 8.

| craft | type | shields | min | cruise | max | brake/boost step | special |
|----|----|----|----|----|----|----|----|
| X-wing | 0 | 150 | 2.25 | 2.625 | 3.75 (x1.5 S-foils closed) | 0.1875 | S-foils (0x11), hard bank |
| Y-wing | 1 | 350 | 1.6875 | 2.25 | 3.375 | 0.1125 / 0.075 | ion cannon slot 1 |
| A-wing | 2 | 75 | 2.25 | 3.0 | 5.625 | 0.09375 | |
| V-wing | 3 | 150 | 2.25 | 3.0 | 4.5 (6.0 afterburner) | 1.0 / 0.45 | afterburner 12 s (0x11) |
| Speeder | 4 | | 1.875 | 2.625 | 3.5625 (halved in slow mode) | | air brakes (10/11), tow cable |
| Falcon | 5 | 400 | 2.25 | 3.0 | 5.625 | 0.09375 / 0.1875 | |
| Interceptor | 6 | 50 | 2.25 | 3.375 | 4.5 | 0.225 / 0.45 | |
| T-16 | 7 | 80 | 1.875 | 3.0 | 6.0 | 0.3 / 0.6 | |
| Naboo | 8 | 150 | 1.6875 | 3.0 | 6.0 | 0.3 | hard bank |

Flight tuning (CraftVars fields set by Init; X Y A V S F I T N = craft types 0..8):

| field | X | Y | A | V | S | F | I | T | N |
|----|----|----|----|----|----|----|----|----|----|
| speed | 2.625 | 2.25 | 3.0 | 3.0 | - | 3.0 | 3.375 | 3.0 | 3.0 |
| accelStep | 0.0625 | 0.025 | 0.046875 | 0.15 | - | 0.0625 | 0.15 | 0.2 | 0.1 |
| decelStep | 0.0625 | 0.1125 | 0.03125 | 0.33333334 | - | 0.03125 | 0.075 | 0.1 | 0.1 |
| turnScale | 1.6 | 1.3 | 1.6 | 1.6 | 1.4 | 1.3 | 1.6 | 1.8 | 1.6 |
| bankTurnGain | 1.75 | 2.0 | 1.8 | 1.5 | 1.8 | 2.0 | 2.0 | 2.0 | 3.0 |
| hoverHeight | 10.0 | 10.0 | 10.0 | 20.0 | 10.0 | 10.0 | 10.0 | 10.0 | 10.0 |
| rollGain | -30.0 | -40.0 | -40.0 | -40.0 | -40.0 | -30.0 | -35.0 | -30.0 | -40.0 |
| pitchGain | -30.0 | -35.0 | -38.23 | -45.0 | -40.0 | -45.0 | -45.0 | -35.0 | -45.0 |
| yawGain | 40.0 | 60.0 | 40.0 | 50.0 | 35.0 | 40.0 | 40.0 | 30.0 | 40.0 |
| bankLimit | 60.0 | 60.0 | 65.0 | 45.0 | 35.0 | 60.0 | 60.0 | 60.0 | 60.0 |
| pitchLimit | 180.0 | 180.0 | 180.0 | 75.0 | 35.0 | 180.0 | 180.0 | 180.0 | 180.0 |
| pitchRecoverRate | 0.75 | 0.75 | 0.75 | 0.75 | 0.75 | 0.75 | 0.75 | 0.75 | 0.75 |
| levelRate | 2.0 | 2.0 | 2.0 | 1.75 | 3.0 | 2.0 | 2.0 | 2.0 | 2.0 |
| rollImpulseDecay | 10.0 | 5.0 | 10.0 | 10.0 | 10.0 | 10.0 | 10.0 | 10.0 | 10.0 |
| pitchImpulseDecay | 5.0 | 5.0 | 5.0 | 5.0 | 5.0 | 5.0 | 5.0 | 5.0 | 5.0 |
| deadzoneX | 0.1 | 0.1 | 0.1 | 0.25 | 0.2 | 0.1 | 0.1 | 0.1 | 0.1 |
| deadzoneY | 0.1 | 0.15 | 0.1 | 0.25 | 0.15 | 0.1 | 0.1 | 0.1 | 0.1 |

Death path (decompiled, cockpit.cpp): `Craft_Die` (shields gone in the air: DYING, spin +-60
deg/s growing to 180, smoke, death camera, explodes after 6 s) -> `Craft_UpdateDying` (nose drops,
speed x1.01 per frame, any contact explodes) -> `Craft_Explode` (CRASHED|HIDDEN, explosion
camera, splash on water or fire + 2..4 explosions, 10..14 debris) -> `Craft_UpdateCrashed`
(slides 0.5 s) -> `Craft_SettleOnGround` (EXPLODED for 20 s, loop event 2 = life lost).
- **Update**: calls `Craft_UpdateEngine` (engine sound pitch, secondary targeting), `Secondary_Fire`
  and `Craft_UpdateTrails`.

### Flight model (src/craft/cockpit.cpp, decompiled)

Conventions: the world y axis points down (altitude = -pos.y). Angles are degrees in the order
(yaw, pitch, roll), the order of `Mtx_FromEuler` (its first angle is the heading). The player
matrix `g_Players[p].craft.orient` has the columns right (m0,m3,m6), up (m1,m4,m7), fwd (m2,m5,m8).
`CraftVars.body` is pos/fwd/up/vel at +4..+0x34; +0x34 is the trigger-zone id list
(`Player_GetZoneList`, `L3d_CheckZone`), not a velocity.

`Craft_Fly` (0040ecce), per frame:

1. Stick: `g_CtrlAxes[p][1]` (turn) minus dead zone `deadzoneX`, `[0]` (pitch) minus `deadzoneY`
   (quirk: its positive side subtracts `deadzoneX`). x0.85 in the cockpit views (camera mode 2/3).
   Squared response (`|x|*x`) unless ctrl flag 0x80, and not for craft types 3/4.
2. State: status 8 -> `Craft_UpdateDying`, 0x10 -> `Craft_UpdateCrashed`, 0x20 -> nothing,
   0x40 -> `Craft_UpdateInvulnerable` then fly. `Craft_RegenShields`: health += maxHealth/180 per s
   (types 0,1,5,8, not on difficulty 3).
3. Rates (deg/s): roll = turn*turnScale*rollGain*bankTurnGain; yaw = -turn*turnScale^2*yawGain;
   pitch = -pitch*turnScale^2*pitchGain (negated with ctrl flag 8). Turning toward the low wing
   halves yaw and multiplies roll by 1.5. In third-person views a "bank pull"
   |bank|/bankLimit * |turn|*2.5 * |yaw|*dt is taken off the pitch rate (scaled down above 45 deg).
   Impulses `rollImpulse`/`pitchImpulse` are added to the angles and decay linearly.
   Rates are then multiplied by dt. Out of bounds (status 2) keeps the rates set by
   `Craft_SteerInBounds`.
4. Assists: |pitch| >= 60 zeroes yaw. Auto pitch (ctrl flag 2): stick centred and |pitch| > 60
   (nose down, or level 10) -> pitchRate = pitchDeg*pitchRecoverRate*dt until |pitch| < 0.5.
   Auto level (ctrl flag 4, or always without flag 0x2000000, stick centred, |pitch| < 75):
   rollRate = -bank*levelRate*dt. Bank limit `bankLimit`, pitch limit `pitchLimit`. Rates below
   0.1 deg are zeroed. The angles are summed; fmod(angle, 180) is called and its result dropped.
5. `Craft_SteerInBounds` (level box g_LevelMin/MaxX/Z, steer toward g_LevelCentre),
   `Craft_LimitAltitude`, `Craft_ApplyKnockback` (pos += knockback*dt, rumble),
   `Craft_Collide` (below). A hit costs 20 shields unless `crashGrace` > 0 or ctrl flag 0x1000000;
   at 0 the craft explodes or dies.
6. Orientation: types 3/4 use `Mtx_FromEuler(yaw, pitch, 0)` then roll; other types in a
   cockpit view (or ctrl flag 1) multiply by the Euler rate matrix; otherwise roll about z,
   pitch about a horizontal axis (blending into the right axis when the nose is within ~23 deg
   of vertical), yaw about local y. Flying upside down starts CRAFTST_FLIPPING (0x200): pitch at
   +-6 deg/frame and roll upright at <= 180 deg/s until up.y > 0.
7. vel = speed * fwd; pos += vel*dt; `Craft_UpdateMatrix` (scale 0.0125, Falcon 0.021875).

`Craft_LimitAltitude` (004113b5): scrape sound/effect when ground clearance < 0.2..0.4 by type.
Flying craft: soft ceiling at -g_CraftMinY and floor at -g_CraftMaxY, each 2.5 deep: t = 0..1
scales fwd.y (re-normalised, up rotated with it) and the pitch; at t = 0 half the overshoot is
pushed back. Ground craft (types 3, 4): ceiling = hoverHeight above the ground one frame ahead;
within 0.5/0.25 (type 4) or 0.7/0.35 of the ground the smoothed normals (under the craft, 10
frames ahead, 60/40) set target pitch and roll, blended in at 1.25/s and 1/s unless the stick
is used.

`Craft_Collide` (00415750): probes = craft position + locators zt, zb, zl, zr, zf (table at
0x5e970c). Each is swept along vel*dt against object class 0xe and the ground; the nearest hit
wins, up to 5 rounds: zl/zr yaw away at 120 deg/s, zt/zb pitch away at 180 deg/s; centre/zf
head-on (|asin(up.n)| < 15 deg, fwd into the surface) on ground, or on an object with impact
>= 0.7, is fatal (returns 2, speed 0). Then a push out of the ground under the end point.
Hit objects get message 6 and, unless handled, MSG_HIT for clamp((5-impact)*8, 6, 40) damage
(500 when fatal). Returns 0/1/2.

Constant table at 0x5bf458 (f = float, d = double):

| addr | value | use |
|----|----|----|
| 5bf468 f | 180 | bank = -asin(...)*180/pi; flip roll speed |
| 5bf46c f | 1 | |
| 5bf470 f | 0.85 | cockpit stick scale |
| 5bf474 f | 1.2 | roll-button roll for types 0, 5 |
| 5bf47c f | 0.5 | |
| 5bf480 d | 2.5 | bank pull |
| 5bf488 f | 1.5 | roll toward the low wing |
| 5bf48c f | 57.29578 | rad to deg |
| 5bf490 f | 90 | |
| 5bf498 d | 60 | steep pitch: no yaw, auto pitch |
| 5bf4a0 d | 0.5 | auto pitch done |
| 5bf4a8 d | 75 | no auto level above |
| 5bf4b0 d | 45 | bank pull fade start |
| 5bf4c8 d | 0.1 | rate dead band |
| 5bf4d0 d | 0.4 / 5bf4e0 d 0.3 | |fwd.y| limits in roll-button mode |
| 5bf4e8 f | 0.25 / 5bf4ec 0.15 / 5bf4f0 0.1 | bank-axis blend near vertical |
| 5bf4f4 f | 57.295776 | rad to deg (second literal) |
| 5bf510 f | 2.5 | altitude limit depth |
| 5bf5c4 f | 120 | collide yaw speed |

### Secondary weapons

There are 2 slots of 0x278 bytes at 0x707ae0 (`SecondarySlot`). The type and ammo come from
`g_Lives[2]` / `g_Lives[3]` (`Secondary_SetupFromProfile`).

## AI (src/ai)

- `AiRec` (`types/31_simulation_craft.h`):
  - health at +0x190: either a per-difficulty table indexed by `g_Unk705508`, or a plain value when +0x1a7 is set
  - object id at +0x198
  - mode at +0x19a (0..3)
  - target link at +0x114
  - guns at +0x138 and +0x164
- Movement mode (+0x112):

  | mode | behaviour | update function |
  |----|----|----|
  | 0 | none | - |
  | 1 | spline path with branch choices (`choice->opt1/opt2`) and game-flag tests | `AiMove_UpdatePath` |
  | 2 | hold heading | `AiMove_UpdateHeading` |
  | 3 | orbit | `AiMove_UpdateOrbit` |
  | 4 | follow / attack actor | `AiMove_UpdateFollow` |

  `AiMove_Update` dispatches on the mode.
- The script API (0040b280..0040bbaa) is used by per-level scripts. The function tables are at
  0x5e8738, 16 bytes per level (init, start, end, update). Game flags are at 0x70547f[n],
  counters at 0x70525c[n], and timers are in `g_LevelTimers`.

## World (src/world)

- `World_GetHeight(x, z, _, outPlane)` returns the ground height. The heightmap is at 0x703fa0
  with a 0x1e-byte tile record. Tile flag 8 or 0x10 marks water (`World_GetSurfaceType`).
- `Actor_Find(name)` finds a level actor. The hash is `h = h*33 + c`, starting at 0xffff,
  with 256 buckets.
- The sky, the tile cache, tile lighting and water are named but not decompiled.

## Weapons (src/weapons)

- `Weapon_Fire(type, owner, frame, vel, target, arg)` creates a projectile. Its damage comes from a
  table indexed by difficulty, with +0x38 added for the player's shots.
- Projectile handlers: `Laser_Handler`, `Bomb_Handler`, `Missile_Handler`. Effects:
  `Explosion_*`, `Fireball_*`, `Flash_*`, `Shockwave_*`.
