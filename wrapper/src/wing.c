/* WinG (WING32.DLL), the game's window mode: it draws its scrolling picture in an 8-bit WinG bitmap (608x496, the
   320x200 view in the middle) and copies the view into its window with WinGStretchBlt every frame. WinG on Windows
   NT was a DIB section in a memory DC: that is kept for everything GDI might do with them, and the copy to the
   window is ours, scaled with Direct3D 11 (present.c). */
#include "mmr.h"

static HBITMAP g_bmp;                   /* the game's WinG bitmap */
static BYTE *g_bits;
static int g_w, g_h, g_pitch;           /* top-down rows */
static RGBQUAD g_pal[256];

BOOL WINAPI WinGRecommendDIBFormat(BITMAPINFO *bi)
{
    if (!bi) return FALSE;
    ZeroMemory(&bi->bmiHeader, sizeof bi->bmiHeader);
    bi->bmiHeader.biSize = sizeof bi->bmiHeader;
    bi->bmiHeader.biWidth = 1;
    bi->bmiHeader.biHeight = -1;        /* top-down is the fast way */
    bi->bmiHeader.biPlanes = 1;
    bi->bmiHeader.biBitCount = 8;
    bi->bmiHeader.biCompression = BI_RGB;
    return TRUE;
}

HDC WINAPI WinGCreateDC(void)
{
    return CreateCompatibleDC(NULL);
}

HBITMAP WINAPI WinGCreateBitmap(HDC dc, const BITMAPINFO *bi, void **bits)
{
    void *p = NULL;
    HBITMAP bmp = CreateDIBSection(dc, bi, DIB_RGB_COLORS, &p, NULL, 0);
    if (bits) *bits = p;
    const BITMAPINFOHEADER *h = &bi->bmiHeader;
    log_line("WinGCreateBitmap %ldx%ld, %d bits: %p", h->biWidth, h->biHeight, h->biBitCount, (void *)bmp);
    if (bmp && h->biBitCount == 8) {
        g_bmp = bmp;
        g_bits = p;
        g_w = h->biWidth;
        g_h = h->biHeight < 0 ? -h->biHeight : h->biHeight;
        g_pitch = (g_w + 3) & ~3;
        if (h->biHeight > 0) {          /* bottom-up: rows run backwards from the last line in memory */
            g_bits += (g_h - 1) * g_pitch;
            g_pitch = -g_pitch;
        }
        memcpy(g_pal, bi->bmiColors, sizeof g_pal);
    }
    return bmp;
}

void *WINAPI WinGGetDIBPointer(HBITMAP bmp, BITMAPINFO *bi)
{
    DIBSECTION ds;
    if (GetObjectA(bmp, sizeof ds, &ds) != sizeof ds) return NULL;
    if (bi) bi->bmiHeader = ds.dsBmih;
    return ds.dsBm.bmBits;
}

UINT WINAPI WinGSetDIBColorTable(HDC dc, UINT start, UINT n, const RGBQUAD *colors)
{
    if (start < 256) {
        UINT k = min(n, 256 - start);
        if (GetCurrentObject(dc, OBJ_BITMAP) == g_bmp) memcpy(g_pal + start, colors, k * sizeof *colors);
    }
    return SetDIBColorTable(dc, start, n, colors);
}

UINT WINAPI WinGGetDIBColorTable(HDC dc, UINT start, UINT n, RGBQUAD *colors)
{
    return GetDIBColorTable(dc, start, n, colors);
}

HPALETTE WINAPI WinGCreateHalftonePalette(void)
{
    HDC dc = GetDC(NULL);
    HPALETTE p = CreateHalftonePalette(dc);
    ReleaseDC(NULL, dc);
    return p;
}

HBRUSH WINAPI WinGCreateHalftoneBrush(HDC dc, COLORREF color, int dither)
{
    return CreateSolidBrush(color);
}

/* our picture when the destination is a window and the source the game's bitmap; GDI otherwise */
static BOOL show(HDC dst, int dx, int dy, int dw, int dh, HDC src, int sx, int sy, int sw, int sh)
{
    HWND hwnd = WindowFromDC(dst);
    if (!hwnd || !g_bmp || GetCurrentObject(src, OBJ_BITMAP) != g_bmp) return FALSE;
    sx = max(0, sx);
    sy = max(0, sy);
    sw = min(sw, g_w - sx);
    sh = min(sh, g_h - sy);
    if (sw <= 0 || sh <= 0) return FALSE;
    GdiFlush();
    present_frame8(hwnd, g_bits + sy * g_pitch + sx, g_pitch, sw, sh, g_pal);
    return TRUE;
}

BOOL WINAPI WinGStretchBlt(HDC dst, int dx, int dy, int dw, int dh, HDC src, int sx, int sy, int sw, int sh)
{
    if (show(dst, dx, dy, dw, dh, src, sx, sy, sw, sh)) return TRUE;
    SetStretchBltMode(dst, COLORONCOLOR);
    return StretchBlt(dst, dx, dy, dw, dh, src, sx, sy, sw, sh, SRCCOPY);
}

BOOL WINAPI WinGBitBlt(HDC dst, int dx, int dy, int w, int h, HDC src, int sx, int sy)
{
    if (show(dst, dx, dy, w, h, src, sx, sy, w, h)) return TRUE;
    return BitBlt(dst, dx, dy, w, h, src, sx, sy, SRCCOPY);
}
