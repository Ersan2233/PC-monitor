#include <QApplication>

#include "Pc3DViewerWindow.h"

// Vereiste 51: useful Qt class (self made)
// UI construction and data binding live in Pc3DViewerWindow/PcStatsBridge,
// keeping the application entry point limited to program start-up.
int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("CoreTemp 3D PC Viewer"));

    ct::viewer::Pc3DViewerWindow window;
    window.show();
    return app.exec();
}
