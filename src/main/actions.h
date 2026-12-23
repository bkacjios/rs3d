// Control actions: the index in the button bindings (g_CtrlBindings), for Ctrl_IsActionDown and the like.
// 0x12..0x15 steer with the keyboard (Ctrl_Update). [I] marks names guessed from the use.
#pragma once

enum CraftAction {
    ACT_PAUSE          = 0,
    ACT_NEXT_VIEW      = 1,
    ACT_REAR_VIEW      = 2,       // while held
    ACT_LOOK           = 3,       // [I] while held the stick turns the camera
    ACT_VIEW_SLOT_5    = 4,       // 4..6: view of a camera slot (Camera_Control)
    ACT_VIEW_SLOT_1    = 5,
    ACT_VIEW_SLOT_2    = 6,
    ACT_MENU_UP        = 7,       // pause menu
    ACT_MENU_DOWN      = 8,
    ACT_BRAKE          = 9,
    ACT_AIRBRAKE_L     = 10,      // [I] snowspeeder: left air brake, hard turn
    ACT_AIRBRAKE_R     = 11,
    ACT_BOOST          = 0xc,
    ACT_FIRE           = 0xd,     // also selects in the pause menu
    ACT_SECONDARY      = 0xe,
    ACT_FIRE_MODE      = 0xf,
    ACT_VIEW           = 0x10,    // [I] also "roll"/hard-bank with CTRLF_ROLL_BUTTON
    ACT_SPECIAL        = 0x11,    // craft special: X-wing S-foils, Y-wing/Falcon/V-wing alternate modes
    ACT_LOOK_YAW_PLUS  = 0x16,    // turn the camera
    ACT_LOOK_YAW_MINUS = 0x17,
    ACT_LOOK_PITCH_MINUS = 0x18,
    ACT_LOOK_PITCH_PLUS  = 0x19,
    ACT_VIEW_LEFT      = 0x1a,    // cockpit: camera slot 14, else 6
    ACT_VIEW_RIGHT     = 0x1b,    // cockpit: slot 15, else 8
    ACT_VIEW_FRONT     = 0x1c,    // cockpit: slot 0, else 7
    ACT_VIEW_SLOT_9    = 0x1d,
    ACT_VIEW_SLOT_11   = 0x1e,
    ACT_VIEW_SLOT_10   = 0x1f,
    ACT_VIEW_SLOT_12   = 0x20,
    ACT_VIEW_TOGGLE    = 0x21     // cockpit: slot 2, else slot 0
};
typedef enum CraftAction CraftAction;
