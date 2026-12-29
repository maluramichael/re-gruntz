#include "platform/gdi_blit_win32.h"

#include <cstdint>
#include <memory>
#include <type_traits>

#include <re/perf.h>

#include "gfx/surface.h"

namespace gruntz {
namespace {

struct DeleteGdi {
    void operator()(HBITMAP bitmap) const { DeleteObject(bitmap); }
    void operator()(HDC dc) const { DeleteDC(dc); }
};
using Bitmap = std::unique_ptr<std::remove_pointer_t<HBITMAP>, DeleteGdi>;
using MemoryDc = std::unique_ptr<std::remove_pointer_t<HDC>, DeleteGdi>;

BITMAPINFO top_down(int width, int height) {
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = width;
    bi.bmiHeader.biHeight = -height;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    return bi;
}

void stretch(HDC dc, const Surface& s, const RECT& to) {
    const BITMAPINFO bi = top_down(s.width(), s.height());
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, to.left, to.top, to.right - to.left, to.bottom - to.top, 0, 0, s.width(), s.height(), s.pixels(),
                  &bi, DIB_RGB_COLORS, SRCCOPY);
}

}  // namespace

void gdi_blit(HDC dc, const Surface& s, const RECT& dest, const re::perf::Image* overlay) {
    if (!overlay) {
        stretch(dc, s, dest);
        return;
    }
    // Drawing the display over the finished picture would flicker: the picture is put around its rectangle, and the
    // rectangle is composed off screen and copied in one piece.
    const int w = overlay->width * overlay->scale, h = overlay->height * overlay->scale;
    const BITMAPINFO bi = top_down(w, h);
    void* bits = nullptr;
    const MemoryDc memory(CreateCompatibleDC(dc));
    const Bitmap patch(CreateDIBSection(memory.get(), &bi, DIB_RGB_COLORS, &bits, nullptr, 0));
    if (!memory || !patch) {
        stretch(dc, s, dest);
        return;
    }
    const HGDIOBJ before = SelectObject(memory.get(), patch.get());
    RECT under = dest;  // what the window shows there: the same stretch, moved by the display's corner
    OffsetRect(&under, -overlay->x, -overlay->y);
    stretch(memory.get(), s, under);
    GdiFlush();
    re::perf::Image local = *overlay;
    local.x = local.y = 0;
    re::perf::blend(local, static_cast<std::uint32_t*>(bits), w, h, w);
    const int saved = SaveDC(dc);
    ExcludeClipRect(dc, overlay->x, overlay->y, overlay->x + w, overlay->y + h);
    stretch(dc, s, dest);
    RestoreDC(dc, saved);
    BitBlt(dc, overlay->x, overlay->y, w, h, memory.get(), 0, 0, SRCCOPY);
    SelectObject(memory.get(), before);
}

}  // namespace gruntz
