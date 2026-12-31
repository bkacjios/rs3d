// RE_EDITOR: the Project window (the game's assets, as Unity's Project window shows a project's), the Inspector's view of
// an asset with its preview at the bottom, and the model field with its picker (asset_ui.cpp). Game thread, inside an
// ImGui frame.
#ifndef EDITOR_ASSET_UI_H
#define EDITOR_ASSET_UI_H

#include <string>

namespace asset_ui {

void Frame();                       // once a frame, before the windows: sound, thumbnails, the level's models
void ProjectWindow();               // the dockable "Project" window
void ModsChanged();                 // files in the mods' folders came or went: the tree and the pictures are made again
void OpenPath(const std::string& path);         // shows the folder in the Project window ("mods/mine")
bool InspectorActive();             // an asset is selected: the Inspector shows it rather than a record
void Inspector();                   // the Inspector's contents for the selected asset
void ClearSelection();              // a record was selected

// A model reference as Unity shows one: its thumbnail, its name, a button that opens the picker, and a drop target for a
// model dragged from the Project window. True when another model was chosen (in chosen).
bool ModelField(const char* label, const char* current, std::string& chosen);
// The model's preview filling the rest of the window (the Inspector's bottom), turned with the mouse.
void ModelPreview(const char* model, float height);

// The Inspector's layout: the details scroll above, the preview sits below them, with a bar to drag between.
void BeginDetails(bool preview);
void EndDetails(bool preview, const char* title);    // then draw the preview into what is left

// The Animation editor: a screen of its own in place of the level's windows. The clip's model alone in a big preview
// on top (grids across X, Y, Z to switch on), the dopesheet of the nodes' keys with a playhead and the selected key's
// values below. Edits are kept until saved into the mod (mods/<mod>/data/<clip>).
void AnimationWindow();
bool AnimationShown();               // it is up: the level's windows and scene are not drawn
void ShowAnimation(bool show);
void OpenAnimation(const std::string& clip);    // up, editing the clip (unless another has unsaved edits)
bool AnimationFocused();             // it has the keyboard: the editor's own shortcuts stand aside

// For RE_EDITOR_SELFTEST=3: select the asset named name in the folder (or package) at path and show that folder;
// "picker" as path opens the model picker. False when there is no such asset.
bool TestShow(const char* path, const char* name);
// The Animation window, as clicked: "open" (atat_walk), "key", "edit", "add", "undo", "save", "clean".
bool TestAnim(const char* what);
// The right-click menu of the asset or folder at path ("" its name: the folder itself), as opened there.
bool TestMenu(const char* path, const char* name);
// The Project window's media: "jpeg" (every backdrop decodes), "speech" (every entry decodes), "song" (action01 plays
// through the game's sequencer), "songstop" (it still plays; stopped).
bool TestAudio(const char* what);

} // namespace asset_ui

#endif
