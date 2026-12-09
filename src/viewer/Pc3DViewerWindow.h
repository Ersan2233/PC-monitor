#pragma once

// Vereiste 13: correct protections (for header files)
// Viewer-window declaration is separated from main.cpp for a small entry point.

#include <QMainWindow>

class QQuickView;
class QTimer;

namespace ct::viewer {

class PcStatsBridge;

class Pc3DViewerWindow final : public QMainWindow {
public:
    explicit Pc3DViewerWindow(QWidget* parent = nullptr);

private:
    PcStatsBridge* statsBridge_ = nullptr;
    QQuickView* quickView_ = nullptr;
    QTimer* pollTimer_ = nullptr;
};

} // namespace ct::viewer
