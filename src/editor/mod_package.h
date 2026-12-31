// RE_EDITOR: mods as packages to give away: a .zip whose one folder is the mod's, to be unpacked into "mods" (by hand, or by the
// editor's import). Also what the editor writes into a mod: settings of its ship.ini with everything else in it kept, and an icon.
// Plain C++ and stdio: Linux and Windows.
#ifndef EDITOR_MOD_PACKAGE_H
#define EDITOR_MOD_PACKAGE_H

#include <stdint.h>
#include <string>
#include <vector>

#include "editor/asset_db.h"

namespace modpack {

using Bytes = std::vector<uint8_t>;

// ---- zip ----
struct ZipFile {
    std::string name;           // '/' separated
    Bytes bytes;
};
Bytes ZipWrite(const std::vector<ZipFile>& files);                  // stored, not compressed; the same files give the same bytes
bool ZipRead(const Bytes& zip, std::vector<ZipFile>& out, std::string& wrong);      // stored and deflated

// ---- ship.ini ----
// The value of "section.key", "" when it does not say it (said: whether it does).
std::string IniGet(const std::string& text, const std::string& name, bool* said = nullptr);
void IniSet(std::string& text, const std::string& name, const std::string& value);
void IniRemove(std::string& text, const std::string& name);

// ---- the icon ----
constexpr int ICON_W = 64, ICON_H = 80;
// The model from above, its nose up, as white lines and greys on a clear ground: a .tga that a ship.ini can name.
Bytes IconFromModel(const assets::Package& pkg, const assets::Model& m);

// ---- packing ----
enum Origin { OWN, CHANGED, GAME, OTHER_MOD };      // of a file: the mod's, a changed one of the game's, the game's as it is, from another mod
struct Item {
    std::string path;           // on disk, "mods/mine/data/..."; "" bytes has it
    std::string name;           // in the mod's folder, "data/..."
    uint32_t size = 0;
    Origin origin = OWN;
    bool take = true;
    Bytes bytes;
};
struct Plan {
    std::string folder;
    std::vector<Item> items;
    std::vector<std::string> notes;     // what the person should know
    std::vector<std::string> wrong;     // what is in the way of a package that works
    std::string package;                // the ship's, "" the mod has none
};
// A mod folder's name can only have a-z, 0-9 and _ (as the Blender exporter's). "" fine, or what is wrong.
std::string CheckFolderName(const std::string& name);
// Everything that the mod needs: the files of its folder, and its ship's package from another mod if it is there. Files of the game are found by
// their contents, whatever their name is, and are never taken.
Plan MakePlan(const std::string& folder);
// The package, mods/_packages/<folder>.zip. "" fine, or what is wrong.
std::string WritePackage(const Plan& plan, std::string& path);
bool WriteFile(const std::string& path, const Bytes& bytes);        // a game path; makes its folders

// ---- unpacking ----
std::vector<std::string> FindPackages();                            // the .zip files in mods and mods/_packages
struct Import {
    std::string folder;
    std::vector<ZipFile> files;     // names in the folder
    std::string wrong;
    bool there = false;             // a mod of this name is there already
};
Import OpenPackage(const std::string& path);
std::string Install(const Import& in);                              // "" fine

} // namespace modpack

#endif
