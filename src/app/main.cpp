// Keymist application entry point.
//
// This placeholder window exists only to verify that the repository builds and
// links against Qt 6 Widgets. The actual editor interface is implemented in a
// later development phase.

#include <QApplication>
#include <QLabel>
#include <QMainWindow>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Keymist"));
    QApplication::setApplicationVersion(QStringLiteral(KEYMIST_VERSION));

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Keymist ") + QStringLiteral(KEYMIST_VERSION));
    window.setCentralWidget(new QLabel(
        QStringLiteral("Keymist %1\nBuild foundation verified.").arg(QStringLiteral(KEYMIST_VERSION)),
        &window));
    window.resize(640, 360);
    window.show();

    return app.exec();
}
