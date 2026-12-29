// RE_EDITOR: the Console: every line of rogue_re.log while the editor runs, with the warnings and errors marked, among them what the
// scripts of mods print and why one is switched off. A window beside Project on the level's screen, a panel at the bottom of the others.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif
// re/log.c, any thread. level: RE_LOG_INFO, RE_LOG_WARNING or RE_LOG_ERROR (re/hook.h).
void console_Add(int level, const char* text);
#ifdef __cplusplus
}

namespace console {

void Window();                  // the dockable "Console"
void DockBesideProject();       // while the layout is made: the first time
float PanelHeight();            // what the screens without docking leave free above the status bar, 0: it is closed
void Panel();                   // there
void Show(bool docked);         // to the front, or the panel opened
void Hide(bool docked);
bool Open(bool docked);
void Status(const char* status, bool docked);   // in the status bar: status or a newer warning or error, and how many there are; a click shows them

int Count(int level);           // for the tests
bool Has(int level, const char* part);
void Clear();

} // namespace console
#endif
