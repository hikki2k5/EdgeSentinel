#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>
#include <QTcpSocket>
#include <QTimer>
#include <QVariantList>

class MonitorClient final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY stateChanged)
    Q_PROPERTY(bool stale READ stale NOTIFY stateChanged)
    Q_PROPERTY(QString equipment READ equipment NOTIFY stateChanged)
    Q_PROPERTY(double rms READ rms NOTIFY stateChanged)
    Q_PROPERTY(double peak READ peak NOTIFY stateChanged)
    Q_PROPERTY(int queueDepth READ queueDepth NOTIFY stateChanged)
    Q_PROPERTY(int queueCapacity READ queueCapacity NOTIFY stateChanged)
    Q_PROPERTY(qulonglong latencyUs READ latencyUs NOTIFY stateChanged)
    Q_PROPERTY(QVariantList waveform READ waveform NOTIFY stateChanged)
    Q_PROPERTY(QVariantList spectrum READ spectrum NOTIFY stateChanged)

  public:
    MonitorClient(QString host, quint16 port, QObject* parent = nullptr);
    ~MonitorClient() override;

    [[nodiscard]] bool connected() const;
    [[nodiscard]] bool stale() const { return stale_; }
    [[nodiscard]] QString equipment() const { return equipment_; }
    [[nodiscard]] double rms() const { return rms_; }
    [[nodiscard]] double peak() const { return peak_; }
    [[nodiscard]] int queueDepth() const { return queue_depth_; }
    [[nodiscard]] int queueCapacity() const { return queue_capacity_; }
    [[nodiscard]] qulonglong latencyUs() const { return latency_us_; }
    [[nodiscard]] QVariantList waveform() const { return waveform_; }
    [[nodiscard]] QVariantList spectrum() const { return spectrum_; }

  signals:
    void stateChanged();

  private:
    void connectSocket();
    void sendStatus();
    void consumeInput();
    void applyPayload(const QByteArray& payload);
    void markDisconnected();

    QString host_;
    quint16 port_{};
    QTcpSocket socket_;
    QTimer poll_timer_;
    QTimer reconnect_timer_;
    QTimer stale_timer_;
    QElapsedTimer last_update_;
    QByteArray input_;
    quint32 expected_{};
    quint64 request_sequence_{};
    int reconnect_ms_{250};
    bool stale_{true};
    QString equipment_{"UNKNOWN"};
    double rms_{};
    double peak_{};
    int queue_depth_{};
    int queue_capacity_{};
    qulonglong latency_us_{};
    QVariantList waveform_;
    QVariantList spectrum_;
};
