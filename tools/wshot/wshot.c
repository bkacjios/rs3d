/* wshot.exe <out.bmp>: save the Windows screen (inside Wine: the virtual
 * desktop) as a 24-bit BMP. Used by tools/run_game.sh --shot, because host
 * screenshot tools cannot see into the Wine desktop on every setup. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char** argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: wshot out.bmp\n");
        return 2;
    }
    int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
    HDC screen = GetDC(NULL);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
    SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, w, h, screen, 0, 0, SRCCOPY);

    BITMAPINFOHEADER bi = {0};
    bi.biSize = sizeof bi;
    bi.biWidth = w;
    bi.biHeight = h; /* bottom-up */
    bi.biPlanes = 1;
    bi.biBitCount = 24;
    bi.biCompression = BI_RGB;
    DWORD stride = ((DWORD)w * 3 + 3) & ~3u;
    bi.biSizeImage = stride * h;
    BYTE* px = malloc(bi.biSizeImage);
    GetDIBits(mem, bmp, 0, h, px, (BITMAPINFO*)&bi, DIB_RGB_COLORS);

    BITMAPFILEHEADER bf = {0};
    bf.bfType = 0x4D42;
    bf.bfOffBits = sizeof bf + sizeof bi;
    bf.bfSize = bf.bfOffBits + bi.biSizeImage;
    FILE* f = fopen(argv[1], "wb");
    if (!f)
        return 1;
    fwrite(&bf, sizeof bf, 1, f);
    fwrite(&bi, sizeof bi, 1, f);
    fwrite(px, bi.biSizeImage, 1, f);
    fclose(f);
    printf("%dx%d\n", w, h);
    return 0;
}
