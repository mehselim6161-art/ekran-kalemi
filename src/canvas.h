#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <array>
#include <cstdint>
#include <vector>

enum class Tool { Pointer, Pen, Marker, Eraser, Clear };
enum class CanvasMode { Screen, Whiteboard, Blackboard, Count };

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
    void setMode(CanvasMode mode);
    CanvasMode mode() const { return mode_; }
    bool begin(Tool tool, COLORREF color, float width, POINT position);
    void extend(POINT position);
    void finish();
    void clear();
    void undo();
    void redo();
    bool isDrawing() const { return !active_.points.empty(); }
    bool canUndo() const { return history().cursor > 0; }
    bool canRedo() const { return history().cursor < history().strokes.size(); }
    bool canClear() const;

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

    struct History {
        std::vector<Stroke> strokes;
        std::size_t cursor = 0;
    };

    History& history() { return histories_[static_cast<std::size_t>(mode_)]; }
    const History& history() const { return histories_[static_cast<std::size_t>(mode_)]; }
    std::uint32_t background() const;
    void clearPixels(std::uint32_t* pixels) const;
    void commit(Stroke stroke);
    void rebuild();
    bool present();
    void paint(std::uint32_t* pixels, const Stroke& stroke) const;

    HWND window_ = nullptr;
    POINT origin_{};
    SIZE size_{};
    Surface committed_;
    Surface frame_;
    CanvasMode mode_ = CanvasMode::Screen;
    std::array<History, static_cast<std::size_t>(CanvasMode::Count)> histories_;
    Stroke active_;
};
