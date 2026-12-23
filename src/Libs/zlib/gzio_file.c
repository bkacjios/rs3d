// zlib 1.0.9 gzio.c, 005211d0: the one function of the game's zlib object that is not stock zlib.
// It sits (after 10 bytes of int3 padding) directly in front of gzopen (005211e4), so it is the first function
// of the gzio object. Nothing calls it. The rest of zlib is vendor code and stays in the EXE.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"

// @ 0x005211d0  Gz_GetStdioFile: the FILE* of a gzFile (gz_stream, offset 0x40: z_stream 0x38 bytes, z_err, z_eof, file).
// With 8-byte pointers and a 32-bit long (Windows) z_stream has 0x58 bytes, with a 64-bit long (Linux) 0x70.
void *__cdecl Gz_GetStdioFile(void *gz)
{
    enum { kStream = sizeof(void *) == 4 ? 0x38 : sizeof(long) == 4 ? 0x58 : 0x70 };
    return *(void **)((u8 *)gz + kStream + 8);
}
RE_HOOK(0x005211D0, Gz_GetStdioFile);
