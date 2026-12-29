// RE_ENHANCEMENTS (standalone): files that a mod replaces in the game's data or adds to it, without touching DATA.HDR / DATA.DAT.
//
// A mod is a folder mods\<name> beside the game's DATA folder. Two forms, which can be combined:
//  - loose files: mods\<name>\<group>\<path>, e.g. mods\mine\data\level\lv_0\dat replaces "level/lv_0/dat" of the group
//    "data"; one that the game has not is added under that name. They are found when the group is registered
//    (gsys_RegisterResource). The case of the letters does not matter.
//  - a whole archive: mods\<name>\DATA.HDR and DATA.DAT are read in place of DATA\OUT\DATA.HDR / DATA.DAT, with -mod only.
// All folders in mods are used, in the order of their names, but those that begin with _ or a dot, and those switched off on the
// mods page of the options (pc/mods_page.c); the first that has a file wins.
// -mod <name>: only that one; -nomods: none. The editor chooses its own, its play-test folder first while a level is tried out.
#ifndef RE_MODS_H
#define RE_MODS_H

#include "gsys/gsys.h"

enum { MODS_MAX = 64 };

void mods_SetRoots(const char* const* names, int count);   // folder names under mods\ (copied); 0 = none
int  mods_RootCount(void);
const char* mods_Root(int i);                               // "mods\\<name>"
void mods_FromCommandLine(const char* cmdLine);            // the folders at the start of the game

// ---- for the mods page ----
// The folders there are now, on or off, but not those with _ or a dot; the names stay until the next mods_Scan.
int  mods_Scan(void);                                       // how many
const char* mods_Name(int i);
int  mods_IsOff(const char* name);                          // switched off, from the next start on
void mods_SetOff(const char* name, int off);
int  mods_IsLoaded(const char* name);                       // since the start
int  mods_ChosenAtStart(void);                              // -mod or -nomods
int  mods_FileCount(const char* name);                      // files that it replaces or adds
// Something is wrong in the folder (mods_Root, or a path below it): to rogue_re.log, and kept for the page, each text once.
void mods_Problem(const char* folder, const char* text);
const char* mods_ProblemOf(const char* name, int* count);   // the first one, or the last "left out: "; NULL none

// gsys_resource.c
// finds the mods' files of the group and patches its directory (count entries) where they replace one
void mods_GroupRegistered(s32 group, const char* name, GsysResEntry* dir, u32 count);
void mods_GroupUnregistered(s32 group);
GsysResEntry* mods_FindAdded(s32 group, const char* name); // a file that the game has not; NULL none
int  mods_NameFits(const char* name);                      // short enough for the look-up in the game's directory
int  mods_HasFile(const GsysResEntry* e);                  // it is a mod's file, read it with mods_Read
int  mods_Read(const GsysResEntry* e, u32 offset, void* dst, u32 len);   // bytes read

// gsys_window.c: the archive of the first mod that has one, or the arguments as they are
void mods_ArchiveFiles(const char** header, const char** data);

#endif
