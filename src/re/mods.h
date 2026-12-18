// RE_ENHANCEMENTS (standalone): files of the game's data that a mod replaces, without touching DATA.HDR / DATA.DAT.
//
// A mod is a folder mods\<name> beside the game's DATA folder. Two forms, which can be combined:
//  - loose files: mods\<name>\<group>\<path>, e.g. mods\mine\data\level\lv_0\dat replaces "level/lv_0/dat" of the group
//    "data". They are found when the group is registered (gsys_RegisterResource) and only replace files that exist.
//  - a whole archive: mods\<name>\DATA.HDR and DATA.DAT are read in place of DATA\OUT\DATA.HDR / DATA.DAT.
// Up to MODS_MAX folders are searched in order; the first that has a file wins. The editor puts its play-test folder
// first while a level is tried out.
#ifndef RE_MODS_H
#define RE_MODS_H

#include "gsys/gsys.h"

enum { MODS_MAX = 4 };

void mods_SetRoots(const char* const* names, int count);   // folder names under mods\ (copied); 0 = none
int  mods_RootCount(void);
const char* mods_Root(int i);                               // "mods\\<name>"
void mods_FromCommandLine(const char* cmdLine);            // -mod <name>

// gsys_resource.c
void mods_GroupRegistered(s32 group, const char* name);    // patch the directory entries of the files a mod replaces
void mods_GroupUnregistered(s32 group);
int  mods_IsReplaced(const GsysResEntry* e);
int  mods_Read(const GsysResEntry* e, u32 offset, void* dst, u32 len);   // bytes read

// gsys_window.c: the archive of the first mod that has one, or the arguments as they are
void mods_ArchiveFiles(const char** header, const char** data);

#endif
