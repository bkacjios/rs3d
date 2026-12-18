// RE_SDL on Windows: IFORCE2.dll, Immersion's force feedback library, is not needed: the import slots of the original's
// data (tools/make_image.py) get these, which load no effects. The force feedback is SDL's rumble (sdl/rumble.c).
// The native Linux build has the same in linux/crt.c.
#ifdef _WIN32
#include <windows.h>

void* WINAPI _IFLoadProjectFile(const char* path, void* device) { (void)path, (void)device; return NULL; }
BOOL WINAPI _IFReleaseProject(void* project) { (void)project; return TRUE; }
void* WINAPI _IFCreateEffects(void* project, const char* name, int* count) { (void)project, (void)name, (void)count; return NULL; }
BOOL WINAPI _IFReleaseEffects(void* project, void* effects) { (void)project, (void)effects; return TRUE; }
#endif
