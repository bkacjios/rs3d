// RE_EDITOR: the Project window (the game's assets, as Unity's Project window shows a project's), the Inspector's view of
// an asset with its preview at the bottom, and the model field with its picker (asset_ui.cpp). Game thread, inside an
// ImGui frame.
#ifndef EDITOR_ASSET_UI_H
#define EDITOR_ASSET_UI_H

#include <string>

namespace asset_ui {

void Frame();                       // once a frame, before the windows: sound, thumbnails, the level's models
void ProjectWindow();               // the dockable "Project" window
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

// The Animation window (as Unity's): the clip being edited, its nodes, a dopesheet of their keys with a playhead, the
// selected key's values, a preview. Edits are kept until saved into the mod (mods/<mod>/data/<clip>).
void AnimationWindow();
bool AnimationShown();
void ShowAnimation(bool show);
bool AnimationFocused();             // it has the keyboard: the editor's own shortcuts stand aside

// For RE_EDITOR_SELFTEST=3: select the asset named name in the folder (or package) at path and show that folder;
// "picker" as path opens the model picker. False when there is no such asset.
bool TestShow(const char* path, const char* name);
// The Animation window, as clicked: "open" (atat_walk), "key", "edit", "add", "undo", "save", "clean".
bool TestAnim(const char* what);

} // namespace asset_ui

#endif
