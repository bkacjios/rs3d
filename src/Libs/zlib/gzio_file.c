// zlib 1.0.9 gzio.c, 005211d0: the one function of the game's zlib object that is not stock zlib.
// It sits (after 10 bytes of int3 padding) directly in front of gzopen (005211e4), so it is the first function
// of the gzio object. Nothing calls it. The rest of zlib is vendor code and stays in the EXE.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"

// @ 0x005211d0  Gz_GetStdioFile: the FILE* of a gzFile (gz_stream, offset 0x40: z_stream 0x38 bytes, z_err, z_eof, file).
void *__cdecl Gz_GetStdioFile(void *gz)
{
    return *(void **)((u8 *)gz + 0x40);
}
RE_HOOK(0x005211D0, Gz_GetStdioFile);
