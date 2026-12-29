#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QTimer>

class QNetworkReply;

// Lightweight native HTTP speed test (latency/jitter, multi-stream download,
// multi-stream upload) built directly on Qt6::Network with no external CLI
// dependencies. Defaults to Cloudflare's speed test endpoints and allows
// overriding the base URL and timing parameters for deterministic unit tests.
class SpeedTest : public QObject {
    Q_OBJECT

public:
    struct Config {
        QString baseUrl = QStringLiteral("https://speed.cloudflare.com");
        int pingSamples = 5;
        int phaseDurationMs = 4500;
        int warmupMs = 400;
        int downloadStreams = 4;
        int uploadStreams = 3;
        qint64 downloadChunkBytes = 25LL * 1000 * 1000;
        int uploadChunkBytes = 4 * 1024 * 1024;
        int requestTimeoutMs = 10000;
    };

    explicit SpeedTest(QObject *parent = nullptr);
    ~SpeedTest() override;

    void setConfig(const Config &config);
    Config config() const { return m_config; }

    QString state() const { return m_state; }
    bool running() const;
    double progress() const { return m_progress; }
    double pingMs() const { return m_pingMs; }
    double jitterMs() const { return m_jitterMs; }
    double downloadMbps() const { return m_downloadMbps; }
    double uploadMbps() const { return m_uploadMbps; }
    QString serverLocation() const { return m_serverLocation; }
    QString errorString() const { return m_errorString; }

    void start();
    void cancel();

    // Pure calculation helpers exposed for unit testing.
    static double computeMbps(qint64 bytes, qint64 elapsedMs);
    static double computeMedian(QList<double> samples);
    static double computeJitter(const QList<double> &samples);
    static QString formatServerLabel(const QString &city, const QString &colo);

signals:
    void changed();

private:
    void abortActiveReplies();
    void fail(const QString &message);
    void startPingPhase();
    void sendNextPing();
    void startDownloadPhase();
    void spawnDownloadStream();
    void finishDownloadPhase();
    void startUploadPhase();
    void spawnUploadStream();
    void finishUploadPhase();
    void onTick();
    double currentPhaseMbps() const;
    void recordTransferBytes(qint64 delta);
    void ensureUploadPayload();

    Config m_config;
    QNetworkAccessManager m_nam;
    QTimer m_phaseTimer;
    QTimer m_tickTimer;
    QElapsedTimer m_elapsed;
    QElapsedTimer m_pingTimer;

    int m_runId = 0;
    int m_requestSeq = 0;
    bool m_phaseEnding = false;

    QString m_state = QStringLiteral("idle");
    double m_progress = 0.0;
    double m_pingMs = -1.0;
    double m_jitterMs = -1.0;
    double m_downloadMbps = -1.0;
    double m_uploadMbps = -1.0;
    QString m_serverLocation;
    QString m_errorString;

    // Ping phase state
    int m_pingCompleted = 0; // 0 = warmup, 1..pingSamples = measured
    QList<double> m_pingValues;

    // Transfer phase state
    qint64 m_totalBytes = 0;
    bool m_steadyStarted = false;
    qint64 m_steadyStartBytes = 0;
    qint64 m_steadyStartMs = 0;
    QByteArray m_uploadPayload;
    QList<QNetworkReply *> m_activeReplies;
    QHash<QNetworkReply *, qint64> m_replyBytesSent;
};
