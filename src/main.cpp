#include "canvas.h"

#include <windowsx.h>

#include <array>
#include <iterator>

namespace {
constexpr wchar_t panelClass[] = L"EkranKalemi.Panel";
constexpr wchar_t canvasClass[] = L"EkranKalemi.Canvas";
constexpr wchar_t appName[] = L"Ekran Kalemi";

constexpr int panelWidth = 412;
constexpr int panelHeight = 195;
constexpr int hotkeyId = 1;

constexpr COLORREF background = RGB(249, 249, 252);
constexpr COLORREF surface = RGB(255, 255, 255);
constexpr COLORREF border = RGB(221, 223, 233);
constexpr COLORREF ink = RGB(29, 32, 47);
constexpr COLORREF muted = RGB(96, 99, 121);
constexpr COLORREF accent = RGB(77, 56, 167);
constexpr COLORREF selectedSurface = RGB(237, 232, 255);
constexpr COLORREF selectedBorder = RGB(208, 197, 247);
constexpr COLORREF disabledInk = RGB(145, 148, 164);

enum Control {
    pointerButton = 100, penButton, markerButton, eraserButton,
    coralButton, yellowButton, mintButton, skyButton, whiteButton, blackButton,
    thinButton, mediumButton, thickButton, undoButton, redoButton, clearButton, closeButton,
    screenButton, whiteboardButton, blackboardButton
};

struct ButtonLayout {
    int id;
    const wchar_t* label;
    int x, y, width, height;
};

constexpr ButtonLayout buttons[] = {
    {screenButton, L"Ekran", 12, 41, 126, 32},
    {whiteboardButton, L"Beyaz tahta", 143, 41, 126, 32},
    {blackboardButton, L"Siyah tahta", 274, 41, 126, 32},
    {pointerButton, L"Fare", 12, 81, 93, 31},
    {penButton, L"Kalem", 110, 81, 93, 31},
    {markerButton, L"Fosforlu", 209, 81, 93, 31},
    {eraserButton, L"Silgi", 308, 81, 92, 31},
    {coralButton, L"Mercan", 12, 119, 29, 28},
    {yellowButton, L"Sarı", 46, 119, 29, 28},
    {mintButton, L"Nane", 80, 119, 29, 28},
    {skyButton, L"Mavi", 114, 119, 29, 28},
    {whiteButton, L"Beyaz", 148, 119, 29, 28},
    {blackButton, L"Siyah", 182, 119, 29, 28},
    {thinButton, L"İnce", 280, 119, 36, 28},
    {mediumButton, L"Orta", 322, 119, 36, 28},
    {thickButton, L"Kalın", 364, 119, 36, 28},
    {undoButton, L"Geri al", 12, 158, 68, 27},
    {redoButton, L"Yinele", 85, 158, 68, 27},
    {clearButton, L"Temizle", 158, 158, 73, 27},
    {closeButton, L"Kapat", 372, 5, 28, 26}
};

constexpr std::array modes{CanvasMode::Screen, CanvasMode::Whiteboard, CanvasMode::Blackboard};
constexpr std::array tools{Tool::Pointer, Tool::Pen, Tool::Marker, Tool::Eraser};
constexpr std::array palette{
    RGB(255, 103, 105), RGB(255, 217, 88), RGB(86, 230, 182),
    RGB(105, 172, 255), RGB(255, 255, 255), RGB(21, 26, 36)
};
constexpr std::array lineWidths{3, 6, 11};

struct ModeSettings {
    Tool tool;
    int color;
};

int scale(int value, UINT dpi) {
    return MulDiv(value, static_cast<int>(dpi), 96);
}

void fill(HDC dc, const RECT& rectangle, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &rectangle, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void roundedBox(HDC dc, const RECT& rectangle, int radius, COLORREF face, COLORREF outline) {
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(DC_BRUSH));
    HGDIOBJ oldPen = SelectObject(dc, GetStockObject(DC_PEN));
    SetDCBrushColor(dc, face);
    SetDCPenColor(dc, outline);
    RoundRect(dc, rectangle.left, rectangle.top, rectangle.right, rectangle.bottom, radius, radius);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
}

void label(HDC dc, RECT rectangle, const wchar_t* value, HFONT font, COLORREF color, UINT align) {
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, value, -1, &rectangle, align | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(dc, oldFont);
}

class App {
public:
    explicit App(HINSTANCE instance) : instance_(instance) {}
    ~App() {
        if (regularFont_) DeleteObject(regularFont_);
        if (titleFont_) DeleteObject(titleFont_);
    }

    bool open() {
        WNDCLASSW layer{};
        layer.hInstance = instance_;
        layer.lpszClassName = canvasClass;
        layer.lpfnWndProc = canvasProc;
        layer.hCursor = LoadCursorW(nullptr, IDC_CROSS);
        WNDCLASSW panel = layer;
        panel.lpszClassName = panelClass;
        panel.lpfnWndProc = panelProc;
        panel.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        if (!RegisterClassW(&layer) || !RegisterClassW(&panel)) return false;

        overlay_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW |
                                       WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                   canvasClass, appName, WS_POPUP,
                                   0, 0, 0, 0, nullptr, nullptr, instance_, this);
        if (!overlay_ || !canvas_.reset(overlay_)) return false;

        panel_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, panelClass, appName,
                                 WS_POPUP | WS_CLIPCHILDREN,
                                 0, 0, panelWidth, panelHeight,
                                 nullptr, nullptr, instance_, this);
        if (!panel_) return false;

        RECT desktop{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &desktop, 0);
        const int width = scale(panelWidth, dpi_);
        SetWindowPos(panel_, HWND_TOPMOST, desktop.right - width - scale(20, dpi_),
                     desktop.top + scale(20, dpi_), width, scale(panelHeight, dpi_), SWP_NOACTIVATE);
        shapePanel();
        hotkeyAvailable_ = RegisterHotKey(panel_, hotkeyId, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'K') != FALSE;
        refreshPanel();
        ShowWindow(overlay_, SW_SHOWNOACTIVATE);
        ShowWindow(panel_, SW_SHOWNOACTIVATE);
        return true;
    }

    int run() {
        MSG message{};
        BOOL result = 0;
        while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
            if (message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE &&
                canvas_.mode() != CanvasMode::Screen &&
                (message.hwnd == panel_ || IsChild(panel_, message.hwnd))) {
                selectMode(CanvasMode::Screen);
                continue;
            }
            if (!IsDialogMessageW(panel_, &message)) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }
        if (overlay_) DestroyWindow(overlay_);
        return result < 0 ? 1 : static_cast<int>(message.wParam);
    }

private:
    static App* windowApp(HWND window, UINT message, LPARAM value) {
        if (message == WM_NCCREATE) {
            auto* creation = reinterpret_cast<CREATESTRUCTW*>(value);
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
        }
        return reinterpret_cast<App*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    }

    static LRESULT CALLBACK panelProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        auto* app = windowApp(window, message, lParam);
        return app ? app->handlePanel(window, message, wParam, lParam)
                   : DefWindowProcW(window, message, wParam, lParam);
    }

    static LRESULT CALLBACK canvasProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        auto* app = windowApp(window, message, lParam);
        return app ? app->handleCanvas(window, message, wParam, lParam)
                   : DefWindowProcW(window, message, wParam, lParam);
    }

    LRESULT handleCanvas(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        switch (message) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_LBUTTONDOWN:
            if (canvas_.begin(settings().tool, palette[settings().color], brushWidth(),
                              screenPoint(window, lParam))) {
                SetCapture(window);
            }
            return 0;
        case WM_MOUSEMOVE:
            if (wParam & MK_LBUTTON) {
                canvas_.extend(screenPoint(window, lParam));
            } else if (canvas_.isDrawing()) {
                finishStroke();
            }
            return 0;
        case WM_LBUTTONUP:
            if (canvas_.isDrawing()) {
                canvas_.extend(screenPoint(window, lParam));
                finishStroke();
            }
            return 0;
        case WM_CANCELMODE:
            finishStroke();
            return 0;
        case WM_CAPTURECHANGED:
            canvas_.finish();
            refreshPanel();
            return 0;
        case WM_DISPLAYCHANGE:
            finishStroke();
            if (!canvas_.reset(window)) {
                ShowWindow(window, SW_HIDE);
                MessageBoxW(panel_, L"Çizim katmanı yeniden oluşturulamadı.", appName, MB_ICONERROR);
                if (panel_) DestroyWindow(panel_);
            }
            return 0;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }

    LRESULT handlePanel(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        switch (message) {
        case WM_CREATE:
            panel_ = window;
            dpi_ = GetDpiForWindow(window);
            createFonts();
            return createButtons() ? 0 : -1;
        case WM_NCHITTEST: {
            POINT point = screenPoint(nullptr, lParam);
            ScreenToClient(window, &point);
            if (point.y >= 0 && point.y < scale(35, dpi_) &&
                point.x >= 0 && point.x < scale(370, dpi_)) {
                return HTCAPTION;
            }
            break;
        }
        case WM_DPICHANGED: {
            dpi_ = HIWORD(wParam);
            createFonts();
            const auto& rect = *reinterpret_cast<RECT*>(lParam);
            SetWindowPos(window, nullptr, rect.left, rect.top, scale(panelWidth, dpi_),
                         scale(panelHeight, dpi_), SWP_NOZORDER | SWP_NOACTIVATE);
            shapePanel();
            for (const auto& button : buttons) {
                MoveWindow(GetDlgItem(window, button.id), scale(button.x, dpi_), scale(button.y, dpi_),
                           scale(button.width, dpi_), scale(button.height, dpi_), TRUE);
            }
            refreshPanel();
            return 0;
        }
        case WM_HOTKEY:
            if (wParam == hotkeyId) {
                if (canvas_.mode() == CanvasMode::Screen) {
                    selectTool(settings().tool == Tool::Pointer ? lastScreenDrawingTool_ : Tool::Pointer);
                } else {
                    selectMode(CanvasMode::Screen);
                }
            }
            return 0;
        case WM_COMMAND:
            if (HIWORD(wParam) == BN_CLICKED) command(LOWORD(wParam));
            return 0;
        case WM_DRAWITEM:
            drawButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lParam));
            return TRUE;
        case WM_PAINT:
            paintPanel();
            return 0;
        case WM_DESTROY:
            if (hotkeyAvailable_) UnregisterHotKey(window, hotkeyId);
            panel_ = nullptr;
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }

    static POINT screenPoint(HWND window, LPARAM value) {
        POINT point{GET_X_LPARAM(value), GET_Y_LPARAM(value)};
        if (window) ClientToScreen(window, &point);
        return point;
    }

    float brushWidth() const {
        int width = lineWidths[weight_];
        if (settings().tool == Tool::Marker) width *= 4;
        if (settings().tool == Tool::Eraser) width = 12 + width * 2;
        return static_cast<float>(scale(width, dpi_));
    }

    void finishStroke() {
        canvas_.finish();
        if (GetCapture() == overlay_) ReleaseCapture();
        refreshPanel();
    }

    void selectTool(Tool choice) {
        if (choice == Tool::Pointer && canvas_.mode() != CanvasMode::Screen) return;
        finishStroke();
        settings().tool = choice;
        if (canvas_.mode() == CanvasMode::Screen && choice != Tool::Pointer) {
            lastScreenDrawingTool_ = choice;
        }
        canvas_.setInteractive(choice != Tool::Pointer);
        refreshPanel();
    }

    void selectMode(CanvasMode mode) {
        if (canvas_.mode() == mode) return;
        finishStroke();
        canvas_.setMode(mode);
        canvas_.setInteractive(settings().tool != Tool::Pointer);
        SetWindowPos(panel_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        refreshPanel();
    }

    ModeSettings& settings() { return modeSettings_[static_cast<std::size_t>(canvas_.mode())]; }
    const ModeSettings& settings() const { return modeSettings_[static_cast<std::size_t>(canvas_.mode())]; }

    void command(int id) {
        if (id >= screenButton && id <= blackboardButton) {
            selectMode(modes[id - screenButton]);
            return;
        }
        if (id >= pointerButton && id <= eraserButton) {
            selectTool(tools[id - pointerButton]);
            return;
        }

        finishStroke();
        if (id >= coralButton && id <= blackButton) {
            settings().color = id - coralButton;
        } else if (id >= thinButton && id <= thickButton) {
            weight_ = id - thinButton;
        } else {
            switch (id) {
            case undoButton: canvas_.undo(); break;
            case redoButton: canvas_.redo(); break;
            case clearButton: canvas_.clear(); break;
            case closeButton: DestroyWindow(panel_); return;
            }
        }
        refreshPanel();
    }

    bool createButtons() {
        for (const auto& button : buttons) {
            if (!CreateWindowExW(0, L"BUTTON", button.label, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                 scale(button.x, dpi_), scale(button.y, dpi_),
                                 scale(button.width, dpi_), scale(button.height, dpi_), panel_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(button.id)), instance_, nullptr)) {
                return false;
            }
        }
        return true;
    }

    void shapePanel() const {
        RECT rect{};
        GetClientRect(panel_, &rect);
        const int diameter = scale(20, dpi_);
        if (HRGN region = CreateRoundRectRgn(0, 0, rect.right + 1, rect.bottom + 1, diameter, diameter)) {
            if (!SetWindowRgn(panel_, region, TRUE)) DeleteObject(region);
        }
    }

    void createFonts() {
        if (regularFont_) DeleteObject(regularFont_);
        if (titleFont_) DeleteObject(titleFont_);
        regularFont_ = CreateFontW(-scale(14, dpi_), 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        titleFont_ = CreateFontW(-scale(16, dpi_), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    }

    void refreshPanel() const {
        if (!panel_) return;
        EnableWindow(GetDlgItem(panel_, undoButton), canvas_.canUndo());
        EnableWindow(GetDlgItem(panel_, redoButton), canvas_.canRedo());
        EnableWindow(GetDlgItem(panel_, clearButton), canvas_.canClear());
        EnableWindow(GetDlgItem(panel_, pointerButton), canvas_.mode() == CanvasMode::Screen);
        InvalidateRect(panel_, nullptr, FALSE);
        for (const auto& button : buttons) InvalidateRect(GetDlgItem(panel_, button.id), nullptr, FALSE);
    }

    RECT area(int left, int top, int right, int bottom) const {
        return {scale(left, dpi_), scale(top, dpi_), scale(right, dpi_), scale(bottom, dpi_)};
    }

    void paintPanel() const {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(panel_, &paint);
        RECT rect{};
        GetClientRect(panel_, &rect);
        fill(dc, rect, background);
        roundedBox(dc, rect, scale(20, dpi_), background, border);
        label(dc, area(14, 4, 365, 34), appName, titleFont_, ink, DT_LEFT);
        fill(dc, area(12, 35, 400, 36), border);
        label(dc, area(216, 119, 274, 147), L"Kalınlık", regularFont_, muted, DT_RIGHT);
        fill(dc, area(12, 152, 400, 153), border);
        const bool onScreen = canvas_.mode() == CanvasMode::Screen;
        if (hotkeyAvailable_ || !onScreen) {
            const wchar_t* shortcut = onScreen ? L"Ctrl+Alt+K · Fare"
                                               : hotkeyAvailable_ ? L"Ctrl+Alt+K · Ekran" : L"Esc · Ekran";
            label(dc, area(236, 158, 399, 185), shortcut, regularFont_, muted, DT_RIGHT);
        }
        EndPaint(panel_, &paint);
    }

    void drawButton(const DRAWITEMSTRUCT& item) const {
        const int id = static_cast<int>(item.CtlID);
        const bool isTool = id >= pointerButton && id <= eraserButton;
        const bool isMode = id >= screenButton && id <= blackboardButton;
        const bool isColor = id >= coralButton && id <= blackButton;
        const bool isWeight = id >= thinButton && id <= thickButton;
        const bool active = (isMode && canvas_.mode() == modes[id - screenButton]) ||
                            (isTool && settings().tool == tools[id - pointerButton]) ||
                            (isColor && id - coralButton == settings().color) ||
                            (isWeight && id - thinButton == weight_);
        const bool disabled = (item.itemState & ODS_DISABLED) != 0;
        const bool pressed = (item.itemState & ODS_SELECTED) != 0;
        const COLORREF face = active || pressed ? selectedSurface : surface;
        const COLORREF edge = active || pressed ? selectedBorder : border;
        const COLORREF foreground = disabled ? disabledInk : active ? accent : ink;
        fill(item.hDC, item.rcItem, background);
        if (id != closeButton || pressed) {
            roundedBox(item.hDC, item.rcItem, scale(10, dpi_), disabled ? background : face,
                       disabled ? background : edge);
        }
        if (isColor) {
            RECT swatch = item.rcItem;
            InflateRect(&swatch, -scale(6, dpi_), -scale(5, dpi_));
            roundedBox(item.hDC, swatch, scale(15, dpi_), palette[id - coralButton], muted);
        } else if (isWeight) {
            const LONG middle = (item.rcItem.top + item.rcItem.bottom) / 2;
            const LONG height = scale(2 + 2 * (id - thinButton), dpi_);
            const RECT sample{item.rcItem.left + scale(9, dpi_), middle - height / 2,
                              item.rcItem.right - scale(9, dpi_), middle - height / 2 + height};
            roundedBox(item.hDC, sample, height, foreground, foreground);
        } else {
            wchar_t title[40]{};
            GetWindowTextW(item.hwndItem, title, static_cast<int>(std::size(title)));
            label(item.hDC, item.rcItem, id == closeButton ? L"×" : title,
                  id == closeButton ? titleFont_ : regularFont_, foreground, DT_CENTER);
        }
        if (item.itemState & ODS_FOCUS) {
            RECT focus = item.rcItem;
            InflateRect(&focus, -scale(3, dpi_), -scale(3, dpi_));
            DrawFocusRect(item.hDC, &focus);
        }
    }

    HINSTANCE instance_;
    HWND panel_ = nullptr;
    HWND overlay_ = nullptr;
    HFONT regularFont_ = nullptr;
    HFONT titleFont_ = nullptr;
    UINT dpi_ = 96;
    bool hotkeyAvailable_ = false;
    Canvas canvas_;
    std::array<ModeSettings, modes.size()> modeSettings_{{
        {Tool::Pointer, 0},
        {Tool::Pen, blackButton - coralButton},
        {Tool::Pen, whiteButton - coralButton}
    }};
    Tool lastScreenDrawingTool_ = Tool::Pen;
    int weight_ = 1;
};
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    Gdiplus::GdiplusStartupInput graphicsInput;
    ULONG_PTR graphicsToken = 0;
    if (Gdiplus::GdiplusStartup(&graphicsToken, &graphicsInput, nullptr) != Gdiplus::Ok) {
        MessageBoxW(nullptr, L"Çizim motoru başlatılamadı.", appName, MB_ICONERROR);
        return 1;
    }
    int exitCode = 1;
    {
        App app(instance);
        if (app.open()) {
            exitCode = app.run();
        } else {
            MessageBoxW(nullptr, L"Ekran Kalemi başlatılamadı.", appName, MB_ICONERROR);
        }
    }
    Gdiplus::GdiplusShutdown(graphicsToken);
    return exitCode;
}
