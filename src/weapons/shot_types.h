// Numbers of the shots: Weapon_Fire and Ai_FireWeapon types, ObjHitMsg.type, and the messages about them.
#pragma once

// The type of a shot. An object that is hit gets it in ObjHitMsg.type. 1, 4 and 5 can home on a target (LASER_VARS).
enum ShotType {
    SHOT_LASER          = 0,    // red: most player craft, wingmen, laser turrets; also the damage of a collision
    SHOT_LASER_HOMING   = 1,    // red; nothing fires it
    SHOT_LASER_GREEN    = 2,    // most guns of the enemy; the player's TIE Interceptor and Naboo starfighter
    SHOT_LASER_ATST     = 3,    // red: AT-ST (also the player's), probe droid
    SHOT_LASER_TIE      = 4,    // green: TIE fighters, AT-PT
    SHOT_LASER_ATAT     = 5,    // red
    SHOT_LASER_TROOPER  = 6,    // red, small damage
    SHOT_NONE           = 7,    // only in ObjHitMsg: damage without a shot, by a script or by another object
    SHOT_BOMB           = 8,
    SHOT_AI_BOMB        = 9,    // of the TIE bomber; also in ObjHitMsg for the blast around any bomb
    SHOT_MISSILE        = 10,   // also the parts of a cluster missile
    SHOT_AI_MISSILE     = 11,   // can be shot down
    SHOT_ION            = 12,   // the charged blast
    SHOT_TORPEDO        = 13,
    SHOT_CLUSTER        = 14    // splits into seven SHOT_MISSILE
};

// LaserModifyMsg.kind, MissileModifyMsg.kind and ShellInit.type (MSG_MODIFY_SHOT)
enum ShotModify {
    SHOTMOD_TARGET      = 0,    // home on an object
    SHOTMOD_DAMAGE      = 1,    // scale the damage
    SHOTMOD_RANGE       = 2,    // lasers: range and what happens at its end
    SHOTMOD_MAX_SPEED   = 3,    // missiles: also scales the damage
    SHOTMOD_HOME_DELAY  = 4,    // missiles: seconds until they home
    SHOTMOD_CLUSTER_PART = 5,   // missiles: sets a byte that nothing reads
    SHOTMOD_RADIUS      = 6     // bombs: blast radius
};

// What a shot answers to MSG_QUERY; other objects answer their actor type, which is smaller.
enum ShotClass {
    SHOTCLASS_LASER     = 0x1000,
    SHOTCLASS_ION       = 0x1001,
    SHOTCLASS_MISSILE   = 0x1002,
    SHOTCLASS_TORPEDO   = 0x1003,
    SHOTCLASS_CLUSTER   = 0x1004,
    SHOTCLASS_BOMB      = 0x1005
};
