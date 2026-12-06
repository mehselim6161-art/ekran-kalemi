#include "canvas.h"

#include <QAbstractNativeEventFilter>
#include <QApplication>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QVBoxLayout>
#include <QWindow>

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstddef>

namespace {
constexpr int hotkeyId = 1;

const std::array<QColor, 6> brushColors{
    QColor("#ff6769"), QColor("#ffd958"), QColor("#56e6b6"),
    QColor("#69acff"), Qt::white, QColor("#151a24")
};
constexpr std::array<qreal, 3> lineWidths{3, 6, 11};

const auto panelStyle = QStringLiteral(R"(
    QFrame#panel {
        background: #f9f9fc;
        border: 1px solid #dddfe9;
        border-radius: 10px;
    }
    QLabel { color: #606379; }
    QLabel#title { color: #1d202f; font-size: 15px; font-weight: 600; }
    QPushButton {
        background: white;
        border: 1px solid #dddfe9;
        border-radius: 5px;
        color: #1d202f;
        padding: 4px 8px;
    }
    QPushButton:hover { border-color: #a89ad9; background: #f8f5ff; }
    QPushButton:focus { border-color: #7864bf; }
    QPushButton:checked, QPushButton:pressed {
        background: #ede8ff;
        border-color: #a89ad9;
        color: #4d38a7;
    }
    QPushButton:disabled { background: transparent; border-color: transparent; color: #75788d; }
    QPushButton[swatch="true"] { padding: 2px; }
    QPushButton#close { border: none; background: transparent; font-size: 17px; }
    QPushButton#close:hover, QPushButton#close:focus { background: #ede8ff; }
    QFrame#divider { background: #dddfe9; border: none; }
)");

class DragTitle : public QLabel {
public:
    using QLabel::QLabel;

protected:
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && window()->windowHandle()->startSystemMove()) {
            event->accept();
        } else {
            QLabel::mousePressEvent(event);
        }
    }
};

QIcon colorIcon(const QColor& color, qreal ratio) {
    QPixmap icon((QSizeF(17, 17) * ratio).toSize());
    icon.setDevicePixelRatio(ratio);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QColor("#606379"));
    painter.setBrush(color);
    painter.drawEllipse(QRectF(1, 1, 15, 15));
    painter.end();
    return QIcon(icon);
}

QIcon widthIcon(int weight, qreal ratio) {
    QPixmap icon((QSizeF(20, 18) * ratio).toSize());
    icon.setDevicePixelRatio(ratio);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor("#4d38a7"), 1.5 + weight * 1.5,
                        Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(QPointF(3, 9), QPointF(17, 9));
    painter.end();
    return QIcon(icon);
}

struct ModeSettings {
    Tool tool;
    int color;
};

class Panel : public QWidget, public QAbstractNativeEventFilter {
public:
    explicit Panel(Canvas& canvas)
        : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint),
          canvas_(canvas) {
        setWindowTitle(tr("Ekran Kalemi"));
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setStyleSheet(panelStyle);
        hotkeyAvailable_ = RegisterHotKey(nullptr, hotkeyId, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'K');
        if (hotkeyAvailable_) qApp->installNativeEventFilter(this);

        makePanel();
        connect(&canvas_, &Canvas::historyChanged, this, &Panel::refreshHistory);
        connect(&canvas_, &Canvas::displaysChanged, this, &Panel::keepOnScreen);
        auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
        connect(escape, &QShortcut::activated, this, [this] {
            if (mode_ == CanvasMode::Screen) {
                selectTool(Tool::Pointer);
            } else {
                selectMode(CanvasMode::Screen);
            }
        });

        adjustSize();
        moveToPrimaryScreen();
        refresh();
    }

    ~Panel() override {
        if (hotkeyAvailable_) {
            qApp->removeNativeEventFilter(this);
            UnregisterHotKey(nullptr, hotkeyId);
        }
    }

protected:
    bool nativeEventFilter(const QByteArray& type, void* data, qintptr*) override {
        if (type != "windows_dispatcher_MSG") return false;
        const auto& message = *static_cast<MSG*>(data);
        if (message.message != WM_HOTKEY || message.wParam != hotkeyId) return false;
        if (mode_ == CanvasMode::Screen) {
            selectTool(settings().tool == Tool::Pointer ? lastScreenDrawingTool_ : Tool::Pointer);
        } else {
            selectMode(CanvasMode::Screen);
        }
        return true;
    }

    void closeEvent(QCloseEvent* event) override {
        event->accept();
        qApp->quit();
    }

    bool event(QEvent* event) override {
        const bool handled = QWidget::event(event);
        if (event->type() == QEvent::DevicePixelRatioChange && weightButtons_) updateIcons();
        return handled;
    }

private:
    ModeSettings& settings() { return modeSettings_[static_cast<std::size_t>(mode_)]; }

    QPushButton* addButton(QHBoxLayout* row, const QString& title, int width = 0) {
        auto* button = new QPushButton(title);
        button->setMinimumHeight(29);
        if (width > 0) button->setFixedWidth(width);
        row->addWidget(button, width == 0 ? 1 : 0);
        return button;
    }

    QPushButton* iconButton(QHBoxLayout* row, const QString& name, int width) {
        auto* button = addButton(row, {}, width);
        button->setMinimumHeight(27);
        button->setProperty("swatch", true);
        button->setAccessibleName(name);
        button->setToolTip(name);
        button->setCheckable(true);
        button->setIconSize(QSize(20, 18));
        return button;
    }

    void addDivider(QVBoxLayout* layout) {
        auto* divider = new QFrame;
        divider->setObjectName(QStringLiteral("divider"));
        divider->setFixedHeight(1);
        layout->addWidget(divider);
    }

    void makePanel() {
        auto* shell = new QVBoxLayout(this);
        shell->setContentsMargins(0, 0, 0, 0);
        auto* frame = new QFrame;
        frame->setObjectName(QStringLiteral("panel"));
        shell->addWidget(frame);
        auto* body = new QVBoxLayout(frame);
        body->setContentsMargins(12, 6, 12, 9);
        body->setSpacing(6);

        auto* header = new QHBoxLayout;
        auto* title = new DragTitle(tr("Ekran Kalemi"));
        title->setObjectName(QStringLiteral("title"));
        header->addWidget(title, 1);
        auto* close = addButton(header, QStringLiteral("×"), 28);
        close->setObjectName(QStringLiteral("close"));
        close->setAccessibleName(tr("Kapat"));
        close->setFixedHeight(25);
        connect(close, &QPushButton::clicked, this, &QWidget::close);
        body->addLayout(header);
        addDivider(body);

        auto* modes = new QHBoxLayout;
        modeButtons_ = new QButtonGroup(this);
        const std::array modeLabels{tr("Ekran"), tr("Beyaz tahta"), tr("Siyah tahta")};
        for (int index = 0; index < static_cast<int>(modeLabels.size()); ++index) {
            auto* button = addButton(modes, modeLabels[index]);
            button->setCheckable(true);
            modeButtons_->addButton(button, index);
        }
        connect(modeButtons_, &QButtonGroup::idClicked, this, [this](int id) {
            selectMode(static_cast<CanvasMode>(id));
        });
        body->addLayout(modes);

        auto* tools = new QHBoxLayout;
        toolButtons_ = new QButtonGroup(this);
        const std::array toolLabels{tr("Fare"), tr("Kalem"), tr("Fosforlu"), tr("Silgi")};
        for (int index = 0; index < static_cast<int>(toolLabels.size()); ++index) {
            auto* button = addButton(tools, toolLabels[index]);
            button->setCheckable(true);
            toolButtons_->addButton(button, index);
        }
        connect(toolButtons_, &QButtonGroup::idClicked, this, [this](int id) {
            selectTool(static_cast<Tool>(id));
        });
        body->addLayout(tools);

        auto* brush = new QHBoxLayout;
        brush->setSpacing(4);
        colorButtons_ = new QButtonGroup(this);
        const std::array colorLabels{tr("Mercan"), tr("Sarı"), tr("Nane"), tr("Mavi"),
                                     tr("Beyaz"), tr("Siyah")};
        for (int index = 0; index < static_cast<int>(colorLabels.size()); ++index) {
            colorButtons_->addButton(iconButton(brush, colorLabels[index], 29), index);
        }
        connect(colorButtons_, &QButtonGroup::idClicked, this, [this](int id) {
            settings().color = id;
            updateBrush();
        });

        brush->addStretch();
        brush->addWidget(new QLabel(tr("Kalınlık")));
        weightButtons_ = new QButtonGroup(this);
        const std::array weightLabels{tr("İnce"), tr("Orta"), tr("Kalın")};
        for (int index = 0; index < static_cast<int>(weightLabels.size()); ++index) {
            weightButtons_->addButton(iconButton(brush, weightLabels[index], 33), index);
        }
        connect(weightButtons_, &QButtonGroup::idClicked, this, [this](int id) {
            weight_ = id;
            updateBrush();
        });
        weightButtons_->button(weight_)->setChecked(true);
        updateIcons();
        body->addLayout(brush);
        addDivider(body);

        auto* history = new QHBoxLayout;
        undo_ = addButton(history, tr("Geri al"), 65);
        redo_ = addButton(history, tr("Yinele"), 65);
        clear_ = addButton(history, tr("Temizle"), 70);
        connect(undo_, &QPushButton::clicked, &canvas_, &Canvas::undo);
        connect(redo_, &QPushButton::clicked, &canvas_, &Canvas::redo);
        connect(clear_, &QPushButton::clicked, &canvas_, &Canvas::clear);
        history->addStretch();
        shortcut_ = new QLabel;
        history->addWidget(shortcut_);
        body->addLayout(history);
        setFixedWidth(412);
    }

    void updateIcons() {
        const qreal ratio = devicePixelRatioF();
        for (int index = 0; index < static_cast<int>(brushColors.size()); ++index) {
            colorButtons_->button(index)->setIcon(colorIcon(brushColors[index], ratio));
        }
        for (int index = 0; index < static_cast<int>(lineWidths.size()); ++index) {
            weightButtons_->button(index)->setIcon(widthIcon(index, ratio));
        }
    }

    void moveToPrimaryScreen() {
        if (const auto* screen = QGuiApplication::primaryScreen()) {
            const QRect area = screen->availableGeometry();
            move(area.right() - width() - 19, area.top() + 20);
        }
    }

    void keepOnScreen() {
        const auto screens = QGuiApplication::screens();
        if (std::none_of(screens.begin(), screens.end(), [this](QScreen* screen) {
                return screen->availableGeometry().intersects(frameGeometry());
            })) {
            moveToPrimaryScreen();
        }
        if (isVisible()) raise();
    }

    void selectMode(CanvasMode mode) {
        if (mode_ == mode) return;
        canvas_.setMode(mode);
        mode_ = mode;
        refresh();
    }

    void selectTool(Tool tool) {
        settings().tool = tool;
        if (mode_ == CanvasMode::Screen && tool != Tool::Pointer) lastScreenDrawingTool_ = tool;
        refresh();
    }

    void updateBrush() {
        qreal width = lineWidths[weight_];
        const auto [tool, color] = settings();
        if (tool == Tool::Marker) width *= 4;
        if (tool == Tool::Eraser) width = 12 + width * 2;
        canvas_.setBrush(tool, brushColors[color], width);
    }

    void refreshHistory() const {
        undo_->setEnabled(canvas_.canUndo());
        redo_->setEnabled(canvas_.canRedo());
        clear_->setEnabled(canvas_.canClear());
    }

    void refresh() {
        const bool screen = mode_ == CanvasMode::Screen;
        modeButtons_->button(static_cast<int>(mode_))->setChecked(true);
        toolButtons_->button(static_cast<int>(Tool::Pointer))->setEnabled(screen);
        toolButtons_->button(static_cast<int>(settings().tool))->setChecked(true);
        colorButtons_->button(settings().color)->setChecked(true);
        if (screen) {
            shortcut_->setText(hotkeyAvailable_ ? tr("Ctrl+Alt+K · Fare") : QString());
        } else {
            shortcut_->setText(hotkeyAvailable_ ? tr("Ctrl+Alt+K · Ekran") : tr("Esc · Ekran"));
        }
        updateBrush();
        // Changing the overlay's input flag can raise it above the toolbar on Windows.
        if (isVisible()) raise();
        refreshHistory();
    }

    Canvas& canvas_;
    CanvasMode mode_ = CanvasMode::Screen;
    std::array<ModeSettings, static_cast<std::size_t>(CanvasMode::Count)> modeSettings_{{
        {Tool::Pointer, 0}, {Tool::Pen, 5}, {Tool::Pen, 4}
    }};
    Tool lastScreenDrawingTool_ = Tool::Pen;
    int weight_ = 1;
    bool hotkeyAvailable_ = false;
    QButtonGroup* modeButtons_ = nullptr;
    QButtonGroup* toolButtons_ = nullptr;
    QButtonGroup* colorButtons_ = nullptr;
    QButtonGroup* weightButtons_ = nullptr;
    QPushButton* undo_ = nullptr;
    QPushButton* redo_ = nullptr;
    QPushButton* clear_ = nullptr;
    QLabel* shortcut_ = nullptr;
};
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Ekran Kalemi"));
    app.setApplicationVersion(QStringLiteral("0.2.0"));
    app.setStyle(QStringLiteral("Fusion"));
    app.setQuitOnLastWindowClosed(false);

    Canvas canvas;
    Panel panel(canvas);
    panel.show();
    panel.raise();
    return app.exec();
}
