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

- **Control**: reads the throttle. Action 9 is brake and action 0xc is boost.
  The A-wing default speed range is 2.25..5.625. Control then calls `Craft_Fly` and `Camera_UpdateCraft`.
- **Update**: calls `Craft_UpdateEngine` (engine sound pitch, secondary targeting), `Secondary_Fire`
  and `Craft_UpdateTrails`.

### Flight model (`Craft_Fly` 0040ecce, `Craft_Move` 004113b5)

The constants are in a table at 0x5bf458:

| addr | value | use |
|----|----|----|
| 5bf458 | 0.0 | zero |
| 5bf45c | 2.0 | |
| 5bf460 | 10.0 | |
| 5bf464 | 15.0 | |
| 5bf468 | 180.0 | radians to degrees: rate = -x * 180 / pi |
| 5bf46c | 1.0 | pitch/turn factors clamp to [0, 1] |
| 5bf470 | 0.85 | stick input damping |
| 5bf474 | 1.2 | |
| 5bf478 | pi | |
| 5bf47c | 0.5 | |
| 5bf484 (double) | 2.5 | |
| 5bf488 | 1.5 | |
| 5bf48c | 57.29578 | pitch = 90 - acos(m[5]) * 57.29578 |
| 5bf490 | 90.0 | |
| 5bf49c (double) | 60.0 | steep-pitch limit, degrees |
| 5bf4a4 (double) | 0.5 | |
| 5bf4ac (double) | 75.0 | |

The flow, with details still [I]:

1. Stick axes `g_CtrlAxes[player][0/1]` pass through the dead zones (cv+0x128/0x12c) and are scaled by 0.85.
2. The scaled axes give pitch, yaw and roll rates (cv+0xd8..0xe0). The turn factors are at cv+0xf8..0x118.
3. Bank follows the yaw input, up to `bankLimit` (cv+0x120). When there is no input,
   `Craft_AutoLevel` returns the roll to zero.
4. A roll impulse (cv+0x13c/0x140) decays at the rate in cv+0x14c.
5. Speed moves toward `targetSpeed` by `accelStep` or `decelStep` per second.
6. `Craft_Move` moves the position along the forward vector. It then tests terrain
   (`World_GetHeight`), water and objects, bounces off, and scrapes (sound and rumble).
7. When the craft dies, `Craft_Die` calls `Craft_UpdateDying` (spiral down), then `Craft_Explode`,
   then `Craft_UpdateCrashed`. Respawn goes through `Craft_PlaceAtStart`.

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
