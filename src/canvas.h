#pragma once

#include <QColor>
#include <QObject>
#include <QPointF>

#include <array>
#include <map>
#include <memory>
#include <vector>

class CanvasWindow;
class QScreen;

enum class Tool { Pointer, Pen, Marker, Eraser, Clear };
enum class CanvasMode { Screen, Whiteboard, Blackboard, Count };

struct Stroke {
    Tool tool = Tool::Pen;
    QColor color;
    qreal width = 0;
    std::vector<QPointF> points;
};

class Canvas : public QObject {
    Q_OBJECT

public:
    Canvas();
    ~Canvas() override;

    void setMode(CanvasMode mode);
    void setBrush(Tool tool, const QColor& color, qreal width);
    void undo();
    void redo();
    void clear();

    bool canUndo() const;
    bool canRedo() const;
    bool canClear() const;

signals:
    void historyChanged();
    void displaysChanged();

private:
    friend class CanvasWindow;

    struct History {
        std::vector<Stroke> strokes;
        std::size_t cursor = 0;
    };

    History& history() { return histories_[static_cast<std::size_t>(mode_)]; }
    const History& history() const { return histories_[static_cast<std::size_t>(mode_)]; }
    QColor background() const;
    void addDisplay(QScreen* screen);
    void removeDisplay(QScreen* screen);
    void begin(const QPointF& position);
    void extend(const QPointF& position);
    void finish();
    void commit(Stroke stroke);
    void rebuild();

    CanvasMode mode_ = CanvasMode::Screen;
    Tool tool_ = Tool::Pointer;
    QColor color_;
    qreal width_ = 6;
    Stroke active_;
    std::array<History, static_cast<std::size_t>(CanvasMode::Count)> histories_;
    std::map<QScreen*, std::unique_ptr<CanvasWindow>> windows_;
};
