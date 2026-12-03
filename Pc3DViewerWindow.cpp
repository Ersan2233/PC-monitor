#include "Pc3DViewerWindow.h"

#include <QMessageBox>
#include <QQmlError>
#include <QQmlContext>
#include <QQuickView>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>
#include <QStringList>
#include <QtQml/qqml.h>

#include "PcStatsBridge.h"
#include "ProceduralMeshes.h"

namespace ct::viewer {

Pc3DViewerWindow::Pc3DViewerWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("CoreTemp - 3D Gaming PC Viewer"));
    resize(1360, 860);

    qmlRegisterType<FanFrameGeometry>("PcHardware3D", 1, 0, "FanFrameGeometry");
    qmlRegisterType<FanBladeGeometry>("PcHardware3D", 1, 0, "FanBladeGeometry");
    qmlRegisterType<FanRingGeometry>("PcHardware3D", 1, 0, "FanRingGeometry");
    qmlRegisterType<FanRotorGeometry>("PcHardware3D", 1, 0, "FanRotorGeometry");
    qmlRegisterType<CurvedTubeGeometry>("PcHardware3D", 1, 0, "CurvedTubeGeometry");

    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);

    statsBridge_ = new PcStatsBridge(this);
    quickView_ = new QQuickView;
    quickView_->setResizeMode(QQuickView::SizeRootObjectToView);
    quickView_->rootContext()->setContextProperty(QStringLiteral("statsBridge"), statsBridge_);

    // QQuickView keeps the normal threaded Qt Quick render loop available.
    // The viewer is a separate window, so a native window container is suitable.
    connect(quickView_, &QQuickView::statusChanged, this,
            [this](QQuickView::Status status) {
        if (status != QQuickView::Error) return;
        QStringList errors;
        for (const QQmlError& error : quickView_->errors())
            errors << error.toString();
        QMessageBox::critical(this, QStringLiteral("3D viewer QML error"), errors.join('\n'));
    });
    quickView_->setSource(QUrl(QStringLiteral("qrc:/PcCase3D.qml")));

    QWidget* quickContainer = QWidget::createWindowContainer(quickView_, central);
    quickContainer->setFocusPolicy(Qt::StrongFocus);
    layout->addWidget(quickContainer);
    setCentralWidget(central);

    // Vereiste 52: useful usage of signals/slots
    // A timer calls the bridge slot; bridge signals notify the QML properties.
    pollTimer_ = new QTimer(this);
    pollTimer_->setInterval(250);
    connect(pollTimer_, &QTimer::timeout, statsBridge_, &PcStatsBridge::refresh);
    statsBridge_->refresh();
    pollTimer_->start();
}

} // namespace ct::viewer
