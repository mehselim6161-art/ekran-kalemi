#include "canvas.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace {
using namespace Gdiplus;

// An alpha of one keeps the empty screen overlay eligible for pointer input.
constexpr std::array<std::uint32_t, static_cast<std::size_t>(CanvasMode::Count)> backgrounds{
    0x01000000, 0xFFFFFFFF, 0xFF000000
};

bool samePoint(POINT a, POINT b) {
    return a.x == b.x && a.y == b.y;
}
}

Canvas::Surface::~Surface() {
    release();
}

void Canvas::Surface::release() {
    if (original) SelectObject(dc, original);
    if (bitmap) DeleteObject(bitmap);
    if (dc) DeleteDC(dc);
    dc = nullptr;
    bitmap = nullptr;
    original = nullptr;
    pixels = nullptr;
}

bool Canvas::Surface::reset(int width, int height) {
    release();
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* memory = nullptr;
    dc = CreateCompatibleDC(nullptr);
    if (!dc) return false;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &memory, nullptr, 0);
    if (!bitmap) return false;
    original = SelectObject(dc, bitmap);
    pixels = static_cast<std::uint32_t*>(memory);
    return original != nullptr;
}

bool Canvas::reset(HWND window) {
    window_ = window;
    origin_ = {GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN)};
    size_ = {GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    if (size_.cx <= 0 || size_.cy <= 0 ||
        !committed_.reset(size_.cx, size_.cy) || !frame_.reset(size_.cx, size_.cy)) {
        return false;
    }
    rebuild();
    return present();
}

void Canvas::setInteractive(bool drawing) const {
    const LONG_PTR style = GetWindowLongPtrW(window_, GWL_EXSTYLE);
    SetWindowLongPtrW(window_, GWL_EXSTYLE,
                      drawing ? style & ~WS_EX_TRANSPARENT : style | WS_EX_TRANSPARENT);
}

void Canvas::setMode(CanvasMode mode) {
    if (mode == mode_) return;
    finish();
    mode_ = mode;
    rebuild();
    present();
}

std::uint32_t Canvas::background() const {
    return backgrounds[static_cast<std::size_t>(mode_)];
}

void Canvas::clearPixels(std::uint32_t* pixels) const {
    std::fill_n(pixels, static_cast<std::size_t>(size_.cx) * size_.cy, background());
}

bool Canvas::begin(Tool tool, COLORREF color, float width, POINT position) {
    if (tool == Tool::Pointer || !active_.points.empty()) return false;
    const BYTE alpha = tool == Tool::Marker ? 92 : 255;
    active_ = {tool, Color(alpha, GetRValue(color), GetGValue(color), GetBValue(color)),
               width, {position}};
    present();
    return true;
}

void Canvas::extend(POINT position) {
    if (active_.points.empty() || samePoint(active_.points.back(), position)) return;
    active_.points.push_back(position);
    present();
}

void Canvas::finish() {
    if (active_.points.empty()) return;
    Stroke stroke = std::exchange(active_, {});
    commit(std::move(stroke));
}

bool Canvas::canClear() const {
    const auto& page = history();
    return page.cursor > 0 && page.strokes[page.cursor - 1].tool != Tool::Clear;
}

void Canvas::clear() {
    if (!canClear()) return;
    Stroke clearStroke;
    clearStroke.tool = Tool::Clear;
    commit(std::move(clearStroke));
}

void Canvas::undo() {
    if (!canUndo()) return;
    --history().cursor;
    rebuild();
    present();
}

void Canvas::redo() {
    if (!canRedo()) return;
    auto& page = history();
    paint(committed_.pixels, page.strokes[page.cursor]);
    ++page.cursor;
    present();
}

void Canvas::commit(Stroke stroke) {
    auto& page = history();
    page.strokes.resize(page.cursor);
    page.strokes.push_back(std::move(stroke));
    paint(committed_.pixels, page.strokes.back());
    ++page.cursor;
    present();
}

void Canvas::rebuild() {
    clearPixels(committed_.pixels);
    const auto& page = history();
    // Earlier strokes are covered by the most recent clear operation.
    std::size_t start = page.cursor;
    while (start > 0 && page.strokes[start - 1].tool != Tool::Clear) --start;
    for (std::size_t index = start; index < page.cursor; ++index) {
        paint(committed_.pixels, page.strokes[index]);
    }
}

bool Canvas::present() {
    HDC sourceDc = committed_.dc;
    if (!active_.points.empty()) {
        const auto bytes = static_cast<std::size_t>(size_.cx) * size_.cy * sizeof(std::uint32_t);
        std::memcpy(frame_.pixels, committed_.pixels, bytes);
        paint(frame_.pixels, active_);
        sourceDc = frame_.dc;
    }
    POINT source{};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    return UpdateLayeredWindow(window_, nullptr, &origin_, &size_, sourceDc,
                               &source, 0, &blend, ULW_ALPHA) != FALSE;
}

void Canvas::paint(std::uint32_t* pixels, const Stroke& stroke) const {
    if (stroke.tool == Tool::Clear) {
        clearPixels(pixels);
        return;
    }

    Bitmap bitmap(size_.cx, size_.cy, size_.cx * sizeof(std::uint32_t), PixelFormat32bppPARGB,
                  reinterpret_cast<BYTE*>(pixels));
    Graphics graphics(&bitmap);
    const bool erase = stroke.tool == Tool::Eraser;
    graphics.SetSmoothingMode(erase ? SmoothingModeNone : SmoothingModeAntiAlias);
    graphics.SetCompositingMode(erase ? CompositingModeSourceCopy : CompositingModeSourceOver);
    const Color color = erase ? Color(background()) : stroke.color;
    std::vector<PointF> points;
    points.reserve(stroke.points.size());
    for (const POINT point : stroke.points) {
        points.emplace_back(static_cast<float>(point.x - origin_.x),
                            static_cast<float>(point.y - origin_.y));
    }
    if (points.size() == 1) {
        const float radius = stroke.width * 0.5f;
        SolidBrush brush(color);
        graphics.FillEllipse(&brush, points[0].X - radius, points[0].Y - radius,
                             stroke.width, stroke.width);
        return;
    }
    GraphicsPath path;
    path.AddLines(points.data(), static_cast<INT>(points.size()));
    Pen pen(color, stroke.width);
    pen.SetLineJoin(LineJoinRound);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    graphics.DrawPath(&pen, &path);
}
