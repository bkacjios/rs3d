// DLightParams.flags and DLightVars.flags (world/tile_light.c; weapons/weapons.h has the parameters for the weapons).
#pragma once

enum {
    DLIGHT_POS      = 0x001,    // params: position and radius are set; vars: has moved
    DLIGHT_COLOR    = 0x002,    // params: the colour is set
    DLIGHT_PALETTE  = 0x100,    // the colour runs through a palette range
    DLIGHT_ONCE     = 0x200,    // ... and the light goes away at its end (else it loops)
    DLIGHT_NO_PARAMS = 0x10000  // vars: created without parameters
};
