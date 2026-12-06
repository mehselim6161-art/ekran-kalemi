#include "canvas.h"

#include <QEvent>
#include <QGuiApplication>
#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QWidget>
#include <QWindow>

#include <utility>

namespace {
void drawStroke(QPainter& painter, const Stroke& stroke, const QColor& background) {
    if (stroke.points.empty()) return;

    const bool erasing = stroke.tool == Tool::Eraser;
    const QColor ink = erasing ? background : stroke.color;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, !erasing);
    painter.setCompositionMode(erasing ? QPainter::CompositionMode_Source
                                       : QPainter::CompositionMode_SourceOver);
    if (stroke.points.size() == 1) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink);
        painter.drawEllipse(stroke.points.front(), stroke.width / 2, stroke.width / 2);
    } else {
        QPainterPath path(stroke.points.front());
        for (auto next = stroke.points.begin() + 1; next != stroke.points.end(); ++next) {
            path.lineTo(*next);
        }
        painter.setPen(QPen(ink, stroke.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(path);
    }
    painter.restore();
}
}

class CanvasWindow : public QWidget {
public:
    CanvasWindow(Canvas& canvas, QScreen* screen)
        : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint |
                               Qt::WindowDoesNotAcceptFocus),
          canvas_(canvas) {
        setWindowTitle(QStringLiteral("Ekran Kalemi — Çizim alanı"));
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setCursor(Qt::CrossCursor);
        winId();
        windowHandle()->setScreen(screen);
        setGeometry(screen->geometry());
        connect(screen, &QScreen::geometryChanged, this, [this](const QRect& geometry) {
            setGeometry(geometry);
            rebuild();
        });
    }

    void setDrawing(bool drawing) {
        windowHandle()->setFlag(Qt::WindowTransparentForInput, !drawing);
        update();
    }

    void append(const Stroke& stroke) {
        if (committed_.isNull()) {
            rebuild();
        } else {
            if (stroke.tool == Tool::Clear) {
                committed_.fill(canvas_.background());
            } else {
                QPainter painter(&committed_);
                painter.translate(-geometry().topLeft());
                drawStroke(painter, stroke, canvas_.background());
            }
            update();
        }
    }

    void rebuild() {
        if (size().isEmpty()) return;
        const qreal ratio = devicePixelRatioF();
        const QSize pixels = (QSizeF(size()) * ratio).toSize();
        if (committed_.size() != pixels || !qFuzzyCompare(committed_.devicePixelRatio(), ratio)) {
            committed_ = QImage(pixels, QImage::Format_ARGB32_Premultiplied);
            committed_.setDevicePixelRatio(ratio);
        }
        const QColor background = canvas_.background();
        committed_.fill(background);
        const auto& page = canvas_.history();
        auto start = page.cursor;
        while (start > 0 && page.strokes[start - 1].tool != Tool::Clear) --start;

        QPainter painter(&committed_);
        painter.translate(-geometry().topLeft());
        for (; start < page.cursor; ++start) {
            drawStroke(painter, page.strokes[start], background);
        }
        update();
    }

protected:
    bool event(QEvent* event) override {
        if (event->type() == QEvent::UngrabMouse) canvas_.finish();
        const bool handled = QWidget::event(event);
        if (event->type() == QEvent::DevicePixelRatioChange) rebuild();
        return handled;
    }

    void resizeEvent(QResizeEvent*) override {
        rebuild();
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.drawImage(QPoint(), committed_);
        painter.translate(-geometry().topLeft());
        drawStroke(painter, canvas_.active_, canvas_.background());
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) canvas_.begin(event->globalPosition());
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (event->buttons().testFlag(Qt::LeftButton)) {
            canvas_.extend(event->globalPosition());
        } else {
            canvas_.finish();
        }
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) {
            canvas_.extend(event->globalPosition());
            canvas_.finish();
        }
    }

private:
    Canvas& canvas_;
    QImage committed_;
};

Canvas::Canvas() {
    for (auto* screen : QGuiApplication::screens()) addDisplay(screen);
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &Canvas::addDisplay);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &Canvas::removeDisplay);
}

Canvas::~Canvas() {
    // Window destruction can release a mouse grab while the drawing state still exists.
    active_ = {};
    windows_.clear();
}

void Canvas::addDisplay(QScreen* screen) {
    auto window = std::make_unique<CanvasWindow>(*this, screen);
    auto* view = window.get();
    windows_.emplace(screen, std::move(window));
    view->rebuild();
    view->show();
    view->setDrawing(tool_ != Tool::Pointer);
    emit displaysChanged();
}

void Canvas::removeDisplay(QScreen* screen) {
    finish();
    windows_.erase(screen);
    emit displaysChanged();
}

QColor Canvas::background() const {
    switch (mode_) {
    case CanvasMode::Whiteboard: return Qt::white;
    case CanvasMode::Blackboard: return Qt::black;
    default: return QColor(0, 0, 0, 1); // Keeps blank pixels eligible for drawing input.
    }
}

void Canvas::setMode(CanvasMode mode) {
    if (mode == mode_) return;
    finish();
    mode_ = mode;
    rebuild();
    emit historyChanged();
}

void Canvas::setBrush(Tool tool, const QColor& color, qreal width) {
    finish();
    if (tool != tool_) {
        for (const auto& display : windows_) display.second->setDrawing(tool != Tool::Pointer);
    }
    tool_ = tool;
    color_ = color;
    width_ = width;
}

void Canvas::begin(const QPointF& position) {
    if (tool_ == Tool::Pointer || !active_.points.empty()) return;
    QColor ink = color_;
    if (tool_ == Tool::Marker) ink.setAlpha(92);
    active_ = {tool_, ink, width_, {position}};
    for (const auto& display : windows_) display.second->update();
}

void Canvas::extend(const QPointF& position) {
    if (active_.points.empty() || active_.points.back() == position) return;
    active_.points.push_back(position);
    for (const auto& display : windows_) display.second->update();
}

void Canvas::finish() {
    if (!active_.points.empty()) commit(std::exchange(active_, {}));
}

bool Canvas::canUndo() const {
    return history().cursor > 0;
}

bool Canvas::canRedo() const {
    return history().cursor < history().strokes.size();
}

bool Canvas::canClear() const {
    const auto& page = history();
    return page.cursor > 0 && page.strokes[page.cursor - 1].tool != Tool::Clear;
}

void Canvas::undo() {
    finish();
    if (!canUndo()) return;
    --history().cursor;
    rebuild();
    emit historyChanged();
}

void Canvas::redo() {
    finish();
    if (!canRedo()) return;
    auto& page = history();
    const auto& stroke = page.strokes[page.cursor++];
    for (const auto& display : windows_) display.second->append(stroke);
    emit historyChanged();
}

void Canvas::clear() {
    finish();
    if (canClear()) {
        Stroke clearStroke;
        clearStroke.tool = Tool::Clear;
        commit(std::move(clearStroke));
    }
}

void Canvas::commit(Stroke stroke) {
    auto& page = history();
    page.strokes.resize(page.cursor);
    page.strokes.push_back(std::move(stroke));
    ++page.cursor;
    for (const auto& display : windows_) display.second->append(page.strokes.back());
    emit historyChanged();
}

void Canvas::rebuild() {
    for (const auto& display : windows_) display.second->rebuild();
}
