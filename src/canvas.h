#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <cstdint>
#include <vector>

enum class Tool { Pointer, Pen, Marker, Eraser, Clear };

struct Stroke {
    Tool tool = Tool::Pen;
    Gdiplus::Color color;
    float width = 0;
    std::vector<POINT> points;
};

class Canvas {
public:
    Canvas() = default;
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    bool reset(HWND window);
    void setInteractive(bool drawing) const;
    bool begin(Tool tool, COLORREF color, float width, POINT position);
    void extend(POINT position);
    void finish();
    void clear();
    void undo();
    void redo();
    bool isDrawing() const { return !active_.points.empty(); }
    bool canUndo() const { return cursor_ > 0; }
    bool canRedo() const { return cursor_ < history_.size(); }

private:
    struct Surface {
        HDC dc = nullptr;
        HBITMAP bitmap = nullptr;
        HGDIOBJ original = nullptr;
        std::uint32_t* pixels = nullptr;

        ~Surface();
        bool reset(int width, int height);
        void release();
    };

    void commit(Stroke stroke);
    void rebuild();
    void present();
    void paint(std::uint32_t* pixels, const Stroke& stroke) const;

    HWND window_ = nullptr;
    POINT origin_{};
    SIZE size_{};
    Surface committed_;
    Surface frame_;
    std::vector<Stroke> history_;
    std::size_t cursor_ = 0;
    Stroke active_;
};
