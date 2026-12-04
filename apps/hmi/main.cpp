#include "monitor_client.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char* argv[]) {
    QGuiApplication application(argc, argv);
    const QString host = argc > 1 ? argv[1] : QStringLiteral("127.0.0.1");
    const quint16 port = argc > 2 ? QString::fromLocal8Bit(argv[2]).toUShort() : 9000U;
    MonitorClient monitor(host, port);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("monitor"), &monitor);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/EdgeSentinelHmi/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    return application.exec();
}
