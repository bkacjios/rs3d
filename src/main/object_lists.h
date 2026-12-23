// The 32 object lists of a mission (indexes of g_ObjListIds, 0x7071a0) and the sides that choose between them.
// An object can be in several lists. A list is walked with List_First / List_Next (collision, aim, radar, AI) or gets a
// message with msg_SendToList: the game loop sends MSG_UPDATE and MSG_DRAW to the lists of kUpdateLists and kDrawLists
// (GameLoop.c).
#pragma once

/* What side an object is on: `side` of the level actors, AiRec.mode, and 3 minus OBJF_MODE_MASK for objects without an
 * AiRec (3 when nothing set it). The lists only tell SIDE_ENEMY from the rest; the radar also tells SIDE_FRIEND from the
 * other values, which are drawn as neutral. */
enum {
    SIDE_FRIEND  = 0,   /* the player's side (the player's own objects have it) */
    SIDE_ENEMY   = 1
};

typedef enum ObjListId {
    /* By kind and side: updated and drawn; the AI picks its targets here (Ai_SelectTarget), and so do the player's
     * aim, lock-on and homing missiles (the three enemy lists). FRIEND is every side but SIDE_ENEMY. */
    OBJLIST_FRIEND_AIR      = 0x00, /* fighters, shuttles, probe droids, wingmen, yachts */
    OBJLIST_ENEMY_AIR       = 0x05, /* also the World Devastators */
    OBJLIST_ENEMY_BUILDING  = 0x06, /* destroyable buildings, gun turrets, parts of a World Devastator, energy shields */
    OBJLIST_ENEMY_GROUND    = 0x07, /* walkers, vehicles, trains, troopers, radar dishes; anything whose side was changed */
    OBJLIST_FRIEND_BUILDING = 0x08,
    OBJLIST_FRIEND_GROUND   = 0x09,

    OBJLIST_PLAYER          = 0x01, /* the player's craft or walker */
    /* 0x02: not used */
    OBJLIST_SHOTS_A         = 0x03, /* shots: SHOT_LASER, SHOT_ION, missiles, torpedoes, cluster missiles */
    OBJLIST_SHOTS_B         = 0x04, /* the other lasers, the bombs, SHOT_AI_MISSILE */
    OBJLIST_MISC            = 0x0a, /* takes no part in the fight: wrecks, explosions, smoke, particles, decals,
                                       plain scenery, tech items, generators */
    OBJLIST_HUD             = 0x0b, /* the HUD: updated while the game is paused too */

    /* Targets that the level marks for the AI (`inRadarList` of the actors): Ai_SelectTarget class 5 takes only these,
     * class 4 these and the lists by kind. Not updated or drawn from here, and not read by the radar. */
    OBJLIST_FRIEND_MARKED   = 0x0c,
    OBJLIST_ENEMY_MARKED    = 0x0d,

    OBJLIST_SOLID           = 0x0e, /* what shots, the craft, the camera and the AI's gun rays can hit */
    OBJLIST_WINGMEN         = 0x0f, /* flying wingmen: told when the player is hit (Craft_OnHit) */
    OBJLIST_TOWABLE         = 0x10, /* walking AT-ATs: the tow cable looks for their legs */
    OBJLIST_TROOPERS        = 0x11, /* what an AT-AT's feet can crush */

    /* Radar blips (g_RadarLists: each of the eight has a colour there); only the radar reads them. A changed side puts
     * the object in RADAR_ENEMY or RADAR_FRIEND, whatever it is. */
    OBJLIST_RADAR_WINGMEN         = 0x12, /* colour 0xd */
    OBJLIST_RADAR_ENEMY_BUILDING  = 0x13, /* colour 0xc: also radar dishes, power generators */
    OBJLIST_RADAR_FRIEND_BUILDING = 0x14, /* colour 0xd */
    OBJLIST_RADAR_NEUTRAL         = 0x15, /* colour 0xe, small blips: buildings, vehicles and yachts on neither side,
                                             obstacles */
    OBJLIST_RADAR_FRIEND          = 0x16, /* colour 0xd */
    OBJLIST_RADAR_ENEMY           = 0x17, /* colour 0xc: fighters, walkers, vehicles, trains, troopers, turrets */
    OBJLIST_RADAR_FRIEND_SHUTTLE  = 0x18, /* colour 0xd */
    OBJLIST_RADAR_ENEMY_SHUTTLE   = 0x19, /* colour 0xc: shuttles, probe droids, World Devastators */

    OBJLIST_DRAW_ONLY       = 0x1a, /* gets no MSG_UPDATE: engine glows, the shadows that belong to an object */
    OBJLIST_LIGHTS          = 0x1b, /* dynamic lights; update only */
    OBJLIST_ENGINE_SOUNDS   = 0x1c, /* update only */
    /* 0x1d: not used */
    OBJLIST_SOUND_BOXES     = 0x1e, /* update only */
    OBJLIST_ATTACHED        = 0x1f, /* points fixed to an object (Attach_Create): the player's aim, lock-on and
                                       missiles take them as targets; update only */
    OBJLIST_COUNT           = 32
} ObjListId;

/* The list of a kind for a side; the first of the two is SIDE_ENEMY's, the other every other side's. */
#define OBJLIST_BUILDING(side) (OBJLIST_ENEMY_BUILDING + (OBJLIST_FRIEND_BUILDING - OBJLIST_ENEMY_BUILDING) * ((side) != SIDE_ENEMY))
#define OBJLIST_GROUND(side)   (OBJLIST_ENEMY_GROUND + (OBJLIST_FRIEND_GROUND - OBJLIST_ENEMY_GROUND) * ((side) != SIDE_ENEMY))
#define OBJLIST_MARKED(side)   (OBJLIST_ENEMY_MARKED - ((side) != SIDE_ENEMY))
#define OBJLIST_RADAR(side)    (OBJLIST_RADAR_ENEMY - ((side) != SIDE_ENEMY))
#define OBJLIST_RADAR_SHUTTLE(side) (OBJLIST_RADAR_ENEMY_SHUTTLE - ((side) != SIDE_ENEMY))
/* These two know the neutral side: SIDE_ENEMY, SIDE_FRIEND, any other. */
#define OBJLIST_RADAR3(side) \
    ((side) == SIDE_ENEMY ? OBJLIST_RADAR_ENEMY : OBJLIST_RADAR_FRIEND - ((side) != SIDE_FRIEND))
#define OBJLIST_RADAR_BUILDING3(side) \
    ((side) == SIDE_ENEMY ? OBJLIST_RADAR_ENEMY_BUILDING : OBJLIST_RADAR_FRIEND_BUILDING + ((side) != SIDE_FRIEND))
