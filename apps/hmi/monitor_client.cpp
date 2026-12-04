#include "monitor_client.hpp"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtEndian>

#include <algorithm>
#include <utility>

MonitorClient::MonitorClient(QString host, quint16 port, QObject* parent)
    : QObject(parent), host_(std::move(host)), port_(port) {
    poll_timer_.setInterval(200);
    stale_timer_.setInterval(200);
    reconnect_timer_.setSingleShot(true);
    connect(&socket_, &QTcpSocket::connected, this, [this] {
        reconnect_ms_ = 250;
        last_update_.restart();
        sendStatus();
        qInfo() << "HMI connected to" << host_ << port_;
        emit stateChanged();
    });
    connect(&socket_, &QTcpSocket::readyRead, this, &MonitorClient::consumeInput);
    connect(&socket_, &QTcpSocket::disconnected, this, &MonitorClient::markDisconnected);
    connect(&socket_, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (socket_.state() == QAbstractSocket::UnconnectedState && !reconnect_timer_.isActive()) {
            qInfo() << "HMI connection failed; reconnect in" << reconnect_ms_ << "ms";
            reconnect_timer_.start(reconnect_ms_);
            reconnect_ms_ = std::min(reconnect_ms_ * 2, 5000);
        }
    });
    connect(&poll_timer_, &QTimer::timeout, this, &MonitorClient::sendStatus);
    connect(&stale_timer_, &QTimer::timeout, this, [this] {
        if (connected() && last_update_.isValid() && last_update_.elapsed() >= 2000 && !stale_) {
            stale_ = true;
            equipment_ = "UNKNOWN";
            emit stateChanged();
        }
    });
    connect(&reconnect_timer_, &QTimer::timeout, this, &MonitorClient::connectSocket);
    poll_timer_.start();
    stale_timer_.start();
    connectSocket();
}

MonitorClient::~MonitorClient() {
    socket_.disconnect(this);
    socket_.abort();
}

bool MonitorClient::connected() const { return socket_.state() == QAbstractSocket::ConnectedState; }

void MonitorClient::connectSocket() {
    if (socket_.state() == QAbstractSocket::UnconnectedState) {
        socket_.connectToHost(host_, port_);
    }
}

void MonitorClient::sendStatus() {
    if (!connected()) {
        return;
    }
    const QJsonObject request{{"version", 1},
                              {"type", "status"},
                              {"request_id", QString("hmi-%1").arg(++request_sequence_)}};
    const QByteArray payload = QJsonDocument(request).toJson(QJsonDocument::Compact);
    const quint32 size = qToBigEndian(static_cast<quint32>(payload.size()));
    socket_.write(reinterpret_cast<const char*>(&size), sizeof(size));
    socket_.write(payload);
}

void MonitorClient::consumeInput() {
    input_.append(socket_.readAll());
    while (true) {
        if (expected_ == 0U) {
            if (input_.size() < 4) {
                return;
            }
            expected_ = qFromBigEndian<quint32>(input_.constData());
            input_.remove(0, 4);
            if (expected_ == 0U || expected_ > 65536U) {
                socket_.abort();
                return;
            }
        }
        if (input_.size() < static_cast<qsizetype>(expected_)) {
            return;
        }
        applyPayload(input_.left(static_cast<qsizetype>(expected_)));
        input_.remove(0, static_cast<qsizetype>(expected_));
        expected_ = 0U;
    }
}

void MonitorClient::applyPayload(const QByteArray& payload) {
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(payload, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return;
    }
    const QJsonObject object = document.object();
    stale_ = false;
    const QString equipment = object.value("equipment").toString("UNKNOWN");
    if (equipment != equipment_) {
        qInfo() << "HMI equipment state" << equipment;
    }
    equipment_ = equipment;
    rms_ = object.value("rms").toDouble();
    peak_ = object.value("peak").toDouble();
    queue_depth_ = object.value("queue_depth").toInt();
    queue_capacity_ = object.value("queue_capacity").toInt();
    latency_us_ = object.value("average_latency_us").toVariant().toULongLong();
    waveform_ = object.value("waveform").toArray().toVariantList();
    spectrum_ = object.value("spectrum").toArray().toVariantList();
    last_update_.restart();
    emit stateChanged();
}

void MonitorClient::markDisconnected() {
    input_.clear();
    expected_ = 0U;
    stale_ = true;
    equipment_ = "UNKNOWN";
    waveform_.clear();
    spectrum_.clear();
    qInfo() << "HMI disconnected; reconnect in" << reconnect_ms_ << "ms";
    emit stateChanged();
    reconnect_timer_.start(reconnect_ms_);
    reconnect_ms_ = std::min(reconnect_ms_ * 2, 5000);
}
