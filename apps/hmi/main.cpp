#include "monitor_client.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>
#include <QVariant>

int main(int argc, char* argv[]) {
    QGuiApplication application(argc, argv);
    const QString host = argc > 1 ? argv[1] : QStringLiteral("127.0.0.1");
    const quint16 port = argc > 2 ? QString::fromLocal8Bit(argv[2]).toUShort() : 9000U;
    MonitorClient monitor(host, port);
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("monitor"), QVariant::fromValue(&monitor)}});
    engine.load(QUrl(QStringLiteral("qrc:/EdgeSentinelHmi/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    const QString screenshot = QString::fromLocal8Bit(qgetenv("EDGESENTINEL_HMI_SCREENSHOT"));
    if (!screenshot.isEmpty()) {
        QTimer::singleShot(1500, &application, [&application, &engine, screenshot] {
            auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().front());
            if (window == nullptr || !window->grabWindow().save(screenshot)) {
                application.exit(2);
                return;
            }
            qInfo() << "saved HMI screenshot" << screenshot;
            application.quit();
        });
    }
    return application.exec();
}
