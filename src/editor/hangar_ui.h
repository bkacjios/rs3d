// RE_EDITOR: the Hangar screen, beside the Editor and the Animator: the hangar with the ships of all mods at their spots, the ways of
// its camera and of the ships out of it, and the settings of a mod's ship; and the dialogs that make a ship of a model, pack a mod to
// be given away and unpack one (mod_package.h). Game thread, inside an ImGui frame.
#ifndef EDITOR_HANGAR_UI_H
#define EDITOR_HANGAR_UI_H

#include <string>

namespace hangar_ui {

bool Shown();
void Show(bool show);
void Window();                                  // the screen, in place of the level's windows
void Dialogs();                                 // on every screen, once a frame
bool Dirty();                                   // settings of a ship are not saved
bool SaveAll();

void OpenMod(const std::string& folder);        // the screen, with its ship chosen
bool HasShip(const std::string& folder);        // it has a ship.ini
void ExportMod(const std::string& folder);      // the dialog
// Of a model ("mods/mine/data/imp_stuff/ship" or a package of the game): its mod, or first a ship.ini for it.
void ExportModel(const std::string& package, const std::string& model);
void ImportPackage();                           // the dialog

// For the tests: what a click would do. "place <name>", "mod <folder>", "set <section.key> <value>", "save", "script", "fly", "play",
// "play left", "free", "game",
// "export", "export go", "import", "new <package> <model>". False: it cannot.
bool Test(const std::string& what);

} // namespace hangar_ui

#endif
