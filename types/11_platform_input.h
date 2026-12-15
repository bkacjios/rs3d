/* platform: input (gsys_input.c: DirectInput keyboard/mouse/joystick + force feedback;
 * src/main/controller.c: virtual controller). Owner: platform. */

/* Input buffer kinds for gsys_SetInputBuffer (005860f0). The caller owns the buffer; gsys_PollInput
 * (00586180) fills it every frame. */
typedef enum GsysInputKind {
    GSYS_INPUT_PADS              = 1, /* only cleared (24 bytes) */
    GSYS_INPUT_JOYSTICK          = 2, /* GsysJoystickState[4] */
    GSYS_INPUT_KEYBOARD          = 3, /* GsysKeyboardState */
    GSYS_INPUT_MOUSE             = 4 /* GsysMouseState */
} GsysInputKind;

typedef enum GsysLimits {
    GSYS_MAX_JOYSTICKS           = 4
} GsysLimits;

typedef struct GsysJoystickState {
    u32 buttons;        /* +0x00 bit n = DIJOYSTATE.rgbButtons[n] & 0x80 (32 buttons) */
    s16 x;              /* +0x04 */
    s16 y;              /* +0x06 */
    s16 z;              /* +0x08 0 if the axis is absent */
    s16 rx;             /* +0x0a */
    s16 ry;             /* +0x0c */
    s16 rz;             /* +0x0e */
    u16 axisMask;       /* +0x10 GsysJoystick.axisMask */
    s16 pov[4];         /* +0x12 degrees (DI hundredths / 10), -1 = centred */
    u8  valid;          /* +0x1a */
    u8  unk_1b;
} GsysJoystickState;    /* 0x1c */

typedef struct GsysKeyChar {
    u32 ch;             /* +0x00 character (ToAscii result) */
    u16 scan;           /* +0x04 DirectInput scan code; 0x200 set = key released [I] */
    u8  unk_06[2];
} GsysKeyChar;

typedef struct GsysKeyboardState {
    u8          valid;          /* +0x000 */
    u8          keys[256];      /* +0x001 1 = down, indexed by DIK_ scan code */
    u8          charCount;      /* +0x101 typed characters since last poll */
    u8          unk_102[2];
    GsysKeyChar chars[64];      /* +0x104 queued by gsys_QueueKeyChar (00585f10) */
} GsysKeyboardState;            /* 0x304 */

typedef struct GsysMouseState {
    s32 dx;             /* +0x00 DIMOUSESTATE.lX */
    s32 dy;             /* +0x04 */
    s32 dz;             /* +0x08 wheel */
    u8  buttons;        /* +0x0c bit n = button n down */
    u8  valid;          /* +0x0d */
    u8  unk_0e[2];
} GsysMouseState;

/* Device descriptions for the options screens (gsys_GetInputDeviceInfo 005861b0). */
typedef struct GsysJoystickInfo {
    u8   present;       /* +0x000 */
    u8   subType;       /* +0x001 DIDEVTYPEJOYSTICK_* mapped: 0xff unknown, 0 traditional, 1 flight stick, ... */
    u16  axisMask;      /* +0x002 */
    u8   buttons;       /* +0x004 */
    u8   povs;          /* +0x005 clamped to 4 */
    u8   forceFeedback; /* +0x006 DIDC_FORCEFEEDBACK */
    char name[0xff];    /* +0x007 product name */
    u8   nul;           /* +0x106 */
    u8   unk_107;
} GsysJoystickInfo;     /* 0x108 */

typedef struct GsysKeyboardInfo {
    u8   present;
    u8   subType;
    char name[0xff];
    u8   nul;
} GsysKeyboardInfo;     /* 0x102 */

typedef struct GsysMouseInfo {
    u8   present;
    u8   subType;
    u8   buttons;
    char name[0xff];
    u8   nul;
} GsysMouseInfo;        /* 0x103 */

/* Per-joystick DirectInput record, 4 at 007acfac (count g_JoystickCount 007acfa9). */
typedef struct GsysJoystick {
    void *device;       /* +0x0000 IDirectInputDevice* */
    void *device2;      /* +0x0004 IDirectInputDevice2* (Poll, CreateEffect) */
    u8   instance[0x230]; /* +0x0008 DIDEVICEINSTANCEA (DX3 size): dwDevType at +0x24, product name at +0x12c */
    u8   caps[0x2c];    /* +0x0238 DIDEVCAPS: dwFlags +4, dwButtons +0x10, dwPOVs +0x14 */
    u32  objectCount;   /* +0x0264 filled by the EnumObjects callback (00584f30) */
    u8   objects[0x4500]; /* +0x0268 */
    u8   ffAvailable;   /* +0x4768 */
    u8   unk_4769[3];
    void *ffEffect;     /* +0x476c IDirectInputEffect* (default effect) */
    u16  axisMask;      /* +0x4770 bit2 z, bit3 rx, bit4 ry, bit5 rz present */
    u8   lost;          /* +0x4772 1 = needs Acquire */
    u8   unk_4773;
} GsysJoystick;         /* 0x4774 */

/* Force-feedback effect handle table, 16 at 007acee0 (ids are increasing serials). */
typedef struct GsysFFEffectData {
    u16  *params;       /* +0x00 params[0] = duration in ms */
    void *device2;      /* +0x04 */
    u8    joystick;     /* +0x08 */
    u8    unk_09[3];
} GsysFFEffectData;

typedef struct GsysFFEffectSlot {
    u8                persistent; /* +0x00 nonzero: not stopped by gsys_FFStopAll */
    u8                unk_01[3];
    s32               id;         /* +0x04 -1 = free */
    GsysFFEffectData *data;       /* +0x08 */
} GsysFFEffectSlot;

/* Filled by gsys_GetInputDeviceInfo (005861b0); the game keeps one at 0x704280 (g_InputDevices). */
typedef struct GsysInputDevices {
    GsysMouseInfo    mouse;          /* +0x000 */
    u8               unk_103;
    GsysJoystickInfo joysticks[4];   /* +0x104 */
    GsysKeyboardInfo keyboard;       /* +0x524 */
} GsysInputDevices;                  /* 0x626 */

/* ------------------------------------------------------------------ */
/* Force feedback effect library (src/PC_force/PC_cifr.c). Wraps the Immersion "IFC" project API
 * (IFLoadProjectFile / IFCreateEffects / IFReleaseEffects) on top of DirectInput 5 effects. */
typedef struct CifrEffect {
    s32   count;                /* +0x000 number of DirectInput effects created for this name */
    void **effects;             /* +0x004 IDirectInputEffect*[count] from IFCreateEffects */
    /* +0x008 DIEFFECT, dwSize = 0x34 */
    u32   diSize;               /* +0x008 */
    u32   diFlags;              /* +0x00c 0x21 */
    u32   duration;             /* +0x010 microseconds (Cifr_SetDuration takes ms) */
    u32   samplePeriod;         /* +0x014 */
    u32   gain;                 /* +0x018 0..10000 */
    u32   triggerButton;        /* +0x01c */
    u32   triggerRepeat;        /* +0x020 */
    u32   axisCount;            /* +0x024 32 */
    u32  *axesPtr;              /* +0x028 -> axes */
    s32  *directionPtr;         /* +0x02c -> direction; direction[0] is degrees * 100 */
    void *envelopePtr;          /* +0x030 -> envelope */
    u32   typeParamsSize;       /* +0x034 */
    void *typeParamsPtr;        /* +0x038 */
    s32   direction[32];        /* +0x03c */
    u32   axes[32];             /* +0x0bc */
    u32   envelope[5];          /* +0x13c DIENVELOPE, dwSize = 0x14 */
    void *typeParams;           /* +0x150 gsys_malloc'd buffer behind typeParamsPtr */
    s32   effectId;             /* +0x154 FF effect id loaded in this slot, -1 none */
    char  name[24];             /* +0x158 effect name in the IFR project */
    u32   lastId;               /* +0x170 highest effect id served by this slot */
} CifrEffect;                   /* 0x174 */

typedef struct CifrProject {
    u8          unk_00[0x40];
    void       *project;        /* +0x40 IFLoadProjectFile handle */
    void       *device;         /* +0x44 */
    CifrEffect  slots[6];       /* +0x48 */
} CifrProject;                  /* 0x900, instance at 0x653158 */
