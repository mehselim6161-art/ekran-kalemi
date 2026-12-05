#include "canvas.h"

#include <windowsx.h>

#include <array>
#include <iterator>

namespace {
constexpr wchar_t panelClass[] = L"EkranKalemi.Panel";
constexpr wchar_t canvasClass[] = L"EkranKalemi.Canvas";
constexpr wchar_t appName[] = L"Ekran Kalemi";

constexpr int panelWidth = 440;
constexpr int panelHeight = 219;
constexpr int hotkeyId = 1;

constexpr COLORREF background = RGB(22, 29, 43);
constexpr COLORREF surface = RGB(37, 48, 67);
constexpr COLORREF border = RGB(66, 82, 103);
constexpr COLORREF textColor = RGB(244, 247, 251);
constexpr COLORREF muted = RGB(180, 195, 213);
constexpr COLORREF accent = RGB(101, 230, 202);

enum Control {
    pointerButton = 100, penButton, markerButton, eraserButton,
    coralButton, yellowButton, mintButton, skyButton, whiteButton, blackButton,
    thinButton, mediumButton, thickButton, undoButton, redoButton, clearButton, closeButton
};

struct ButtonLayout {
    int id;
    const wchar_t* label;
    int x, y, width, height;
};

constexpr ButtonLayout buttons[] = {
    {pointerButton, L"Fare", 16, 52, 97, 32},
    {penButton, L"Kalem", 120, 52, 97, 32},
    {markerButton, L"Fosforlu", 224, 52, 97, 32},
    {eraserButton, L"Silgi", 328, 52, 96, 32},
    {coralButton, L"Mercan", 16, 111, 29, 28},
    {yellowButton, L"Sarı", 49, 111, 29, 28},
    {mintButton, L"Nane", 82, 111, 29, 28},
    {skyButton, L"Mavi", 115, 111, 29, 28},
    {whiteButton, L"Beyaz", 148, 111, 29, 28},
    {blackButton, L"Siyah", 181, 111, 29, 28},
    {thinButton, L"İnce", 232, 111, 58, 28},
    {mediumButton, L"Orta", 296, 111, 58, 28},
    {thickButton, L"Kalın", 360, 111, 64, 28},
    {undoButton, L"Geri al", 16, 154, 90, 31},
    {redoButton, L"Yinele", 113, 154, 86, 31},
    {clearButton, L"Temizle", 206, 154, 92, 31},
    {closeButton, L"Kapat", 390, 9, 34, 29}
};

constexpr std::array tools{Tool::Pointer, Tool::Pen, Tool::Marker, Tool::Eraser};
constexpr std::array palette{
    RGB(255, 103, 105), RGB(255, 217, 88), RGB(86, 230, 182),
    RGB(105, 172, 255), RGB(255, 255, 255), RGB(21, 26, 36)
};
constexpr std::array lineWidths{3, 6, 11};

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
            if (canvas_.begin(tool_, palette[color_], brushWidth(),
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
            if (point.y >= 0 && point.y < scale(44, dpi_) &&
                point.x >= 0 && point.x < scale(385, dpi_)) {
                return HTCAPTION;
            }
            break;
        }
        case WM_DPICHANGED: {
            dpi_ = HIWORD(wParam);
            createFonts();
            const auto& rect = *reinterpret_cast<RECT*>(lParam);
            SetWindowPos(window, nullptr, rect.left, rect.top, rect.right - rect.left,
                         rect.bottom - rect.top, SWP_NOZORDER | SWP_NOACTIVATE);
            for (const auto& button : buttons) {
                MoveWindow(GetDlgItem(window, button.id), scale(button.x, dpi_), scale(button.y, dpi_),
                           scale(button.width, dpi_), scale(button.height, dpi_), TRUE);
            }
            refreshPanel();
            return 0;
        }
        case WM_HOTKEY:
            if (wParam == hotkeyId) selectTool(tool_ == Tool::Pointer ? lastDrawingTool_ : Tool::Pointer);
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
        if (tool_ == Tool::Marker) width *= 4;
        if (tool_ == Tool::Eraser) width = 12 + width * 2;
        return static_cast<float>(scale(width, dpi_));
    }

    void finishStroke() {
        canvas_.finish();
        if (GetCapture() == overlay_) ReleaseCapture();
        refreshPanel();
    }

    void selectTool(Tool choice) {
        finishStroke();
        tool_ = choice;
        if (choice != Tool::Pointer) lastDrawingTool_ = choice;
        canvas_.setInteractive(choice != Tool::Pointer);
        refreshPanel();
    }

    void command(int id) {
        if (id >= pointerButton && id <= eraserButton) {
            selectTool(tools[id - pointerButton]);
            return;
        }

        finishStroke();
        if (id >= coralButton && id <= blackButton) {
            color_ = id - coralButton;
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

    void createFonts() {
        if (regularFont_) DeleteObject(regularFont_);
        if (titleFont_) DeleteObject(titleFont_);
        regularFont_ = CreateFontW(-scale(14, dpi_), 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        titleFont_ = CreateFontW(-scale(19, dpi_), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    }

    void refreshPanel() const {
        if (!panel_) return;
        EnableWindow(GetDlgItem(panel_, undoButton), canvas_.canUndo());
        EnableWindow(GetDlgItem(panel_, redoButton), canvas_.canRedo());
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
        SetDCBrushColor(dc, border);
        FrameRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        fill(dc, area(16, 16, 20, 34), accent);
        label(dc, area(29, 10, 380, 41), appName, titleFont_, textColor, DT_LEFT);
        label(dc, area(16, 90, 217, 108), L"Renk", regularFont_, muted, DT_LEFT);
        label(dc, area(232, 90, 425, 108), L"Kalınlık", regularFont_, muted, DT_LEFT);
        fill(dc, area(16, 145, 424, 146), border);
        const wchar_t* status = tool_ == Tool::Pointer ? L"Fare modu" : L"Çizim modu";
        label(dc, area(16, 193, 199, 212), status, regularFont_, accent, DT_LEFT);
        if (hotkeyAvailable_) {
            label(dc, area(199, 193, 424, 212), L"Modu değiştir · Ctrl+Alt+K", regularFont_, muted, DT_RIGHT);
        }
        EndPaint(panel_, &paint);
    }

    void drawButton(const DRAWITEMSTRUCT& item) const {
        const int id = static_cast<int>(item.CtlID);
        const bool isTool = id >= pointerButton && id <= eraserButton;
        const bool isColor = id >= coralButton && id <= blackButton;
        const bool isWeight = id >= thinButton && id <= thickButton;
        const bool active = (isTool && tool_ == tools[id - pointerButton]) ||
                            (isColor && id - coralButton == color_) ||
                            (isWeight && id - thinButton == weight_);
        const bool disabled = (item.itemState & ODS_DISABLED) != 0;
        const bool pressed = (item.itemState & ODS_SELECTED) != 0;
        const COLORREF face = active ? RGB(36, 83, 78) : pressed ? border : surface;
        fill(item.hDC, item.rcItem, background);
        roundedBox(item.hDC, item.rcItem, scale(9, dpi_), face, active ? accent : border);
        if (isColor) {
            RECT swatch = item.rcItem;
            InflateRect(&swatch, -scale(6, dpi_), -scale(6, dpi_));
            roundedBox(item.hDC, swatch, scale(18, dpi_), palette[id - coralButton], muted);
        } else {
            wchar_t title[40]{};
            GetWindowTextW(item.hwndItem, title, static_cast<int>(std::size(title)));
            label(item.hDC, item.rcItem, id == closeButton ? L"×" : title,
                  id == closeButton ? titleFont_ : regularFont_,
                  disabled ? RGB(121, 137, 155) : active ? accent : textColor, DT_CENTER);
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
    Tool tool_ = Tool::Pointer;
    Tool lastDrawingTool_ = Tool::Pen;
    int color_ = 0;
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
