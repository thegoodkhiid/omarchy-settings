#include "speedtest.h"

#include <QBuffer>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <algorithm>
#include <cmath>

SpeedTest::SpeedTest(QObject *parent) : QObject(parent) {
    m_phaseTimer.setSingleShot(true);
    connect(&m_phaseTimer, &QTimer::timeout, this, [this]() {
        if (m_state == "download")
            finishDownloadPhase();
        else if (m_state == "upload")
            finishUploadPhase();
    });

    m_tickTimer.setInterval(120);
    connect(&m_tickTimer, &QTimer::timeout, this, &SpeedTest::onTick);
}

SpeedTest::~SpeedTest() {
    m_phaseEnding = true;
    m_phaseTimer.stop();
    m_tickTimer.stop();
    abortActiveReplies();
}

void SpeedTest::setConfig(const Config &config) {
    m_config = config;
    while (m_config.baseUrl.endsWith('/'))
        m_config.baseUrl.chop(1);
    if (m_uploadPayload.size() != m_config.uploadChunkBytes)
        m_uploadPayload.clear();
}

bool SpeedTest::running() const {
    return m_state == "ping" || m_state == "download" || m_state == "upload";
}

double SpeedTest::computeMbps(qint64 bytes, qint64 elapsedMs) {
    if (bytes <= 0 || elapsedMs <= 0)
        return 0.0;
    return (static_cast<double>(bytes) * 8.0) / (static_cast<double>(elapsedMs) * 1000.0);
}

double SpeedTest::computeMedian(QList<double> samples) {
    if (samples.isEmpty())
        return -1.0;
    std::sort(samples.begin(), samples.end());
    const int n = samples.size();
    if (n % 2 == 1)
        return samples[n / 2];
    return (samples[n / 2 - 1] + samples[n / 2]) / 2.0;
}

double SpeedTest::computeJitter(const QList<double> &samples) {
    if (samples.size() < 2)
        return 0.0;
    double sum = 0.0;
    for (int i = 1; i < samples.size(); ++i)
        sum += std::abs(samples[i] - samples[i - 1]);
    return sum / static_cast<double>(samples.size() - 1);
}

QString SpeedTest::formatServerLabel(const QString &city, const QString &colo) {
    const QString c = city.trimmed();
    const QString co = colo.trimmed();
    if (!c.isEmpty() && !co.isEmpty())
        return QStringLiteral("%1 (%2)").arg(c, co);
    if (!c.isEmpty())
        return c;
    return co;
}

void SpeedTest::start() {
    m_phaseEnding = true;
    m_phaseTimer.stop();
    m_tickTimer.stop();
    abortActiveReplies();
    m_phaseEnding = false;

    ++m_runId;
    m_state = QStringLiteral("ping");
    m_progress = 0.02;
    m_pingMs = -1.0;
    m_jitterMs = -1.0;
    m_downloadMbps = -1.0;
    m_uploadMbps = -1.0;
    m_serverLocation.clear();
    m_errorString.clear();
    m_pingCompleted = 0;
    m_pingValues.clear();
    emit changed();

    startPingPhase();
}

void SpeedTest::cancel() {
    if (!running())
        return;
    m_phaseEnding = true;
    m_phaseTimer.stop();
    m_tickTimer.stop();
    ++m_runId;
    abortActiveReplies();
    m_phaseEnding = false;

    m_state = QStringLiteral("idle");
    m_progress = 0.0;
    m_errorString.clear();
    emit changed();
}

void SpeedTest::abortActiveReplies() {
    const QList<QNetworkReply *> replies = m_activeReplies;
    m_activeReplies.clear();
    m_replyBytesSent.clear();
    for (QNetworkReply *reply : replies) {
        if (!reply)
            continue;
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
}

void SpeedTest::fail(const QString &message) {
    m_phaseEnding = true;
    m_phaseTimer.stop();
    m_tickTimer.stop();
    ++m_runId;
    abortActiveReplies();
    m_phaseEnding = false;

    m_state = QStringLiteral("error");
    m_progress = 0.0;
    m_errorString = message.trimmed().isEmpty() ? QStringLiteral("Network error") : message.trimmed();
    emit changed();
}

void SpeedTest::startPingPhase() {
    m_pingCompleted = 0;
    m_pingValues.clear();
    sendNextPing();
}

void SpeedTest::sendNextPing() {
    const int runId = m_runId;
    const QString urlStr = QStringLiteral("%1/__down?bytes=0&r=%2").arg(m_config.baseUrl).arg(++m_requestSeq);
    QNetworkRequest req{QUrl(urlStr)};
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setRawHeader("Cache-Control", "no-cache");
    req.setTransferTimeout(m_config.requestTimeoutMs);

    m_pingTimer.restart();
    QNetworkReply *reply = m_nam.get(req);
    m_activeReplies.append(reply);

    connect(reply, &QNetworkReply::finished, this, [this, reply, runId]() {
        m_activeReplies.removeOne(reply);
        const auto err = reply->error();
        const QString errStr = reply->errorString();
        const double elapsedMs = static_cast<double>(m_pingTimer.nsecsElapsed()) / 1e6;

        if (m_serverLocation.isEmpty()) {
            QString city = QString::fromUtf8(reply->rawHeader("city"));
            if (city.isEmpty())
                city = QString::fromUtf8(reply->rawHeader("cf-meta-city"));
            QString colo = QString::fromUtf8(reply->rawHeader("colo"));
            if (colo.isEmpty())
                colo = QString::fromUtf8(reply->rawHeader("cf-meta-colo"));
            const QString label = formatServerLabel(city, colo);
            if (!label.isEmpty())
                m_serverLocation = label;
        }

        reply->readAll();
        reply->deleteLater();

        if (runId != m_runId || m_phaseEnding)
            return;

        if (err != QNetworkReply::NoError) {
            fail(errStr);
            return;
        }

        if (m_pingCompleted > 0) {
            m_pingValues.append(elapsedMs);
            m_pingMs = computeMedian(m_pingValues);
            m_jitterMs = computeJitter(m_pingValues);
        }
        ++m_pingCompleted;

        const int totalRequests = std::max(1, m_config.pingSamples) + 1;
        m_progress = 0.02 + 0.13 * (static_cast<double>(m_pingCompleted) / static_cast<double>(totalRequests));
        emit changed();

        if (m_pingCompleted < totalRequests)
            sendNextPing();
        else
            startDownloadPhase();
    });
}

void SpeedTest::startDownloadPhase() {
    m_state = QStringLiteral("download");
    m_progress = 0.15;
    m_downloadMbps = 0.0;
    m_totalBytes = 0;
    m_steadyStarted = false;
    m_steadyStartBytes = 0;
    m_steadyStartMs = 0;
    emit changed();

    m_elapsed.restart();
    m_phaseTimer.start(m_config.phaseDurationMs);
    m_tickTimer.start();

    const int streams = std::max(1, m_config.downloadStreams);
    for (int i = 0; i < streams; ++i)
        spawnDownloadStream();
}

void SpeedTest::spawnDownloadStream() {
    const int runId = m_runId;
    const QString urlStr = QStringLiteral("%1/__down?bytes=%2&r=%3")
                               .arg(m_config.baseUrl)
                               .arg(m_config.downloadChunkBytes)
                               .arg(++m_requestSeq);
    QNetworkRequest req{QUrl(urlStr)};
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setRawHeader("Cache-Control", "no-cache");
    req.setTransferTimeout(m_config.requestTimeoutMs);

    QNetworkReply *reply = m_nam.get(req);
    m_activeReplies.append(reply);

    connect(reply, &QNetworkReply::readyRead, this, [this, reply, runId]() {
        if (runId != m_runId || m_phaseEnding || m_state != "download")
            return;
        const qint64 n = reply->readAll().size();
        recordTransferBytes(n);
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, runId]() {
        m_activeReplies.removeOne(reply);
        const auto err = reply->error();
        const QString errStr = reply->errorString();
        if (runId == m_runId && !m_phaseEnding && m_state == "download") {
            const qint64 rem = reply->readAll().size();
            recordTransferBytes(rem);
        }
        reply->deleteLater();

        if (runId != m_runId || m_phaseEnding || m_state != "download")
            return;

        if (err == QNetworkReply::NoError) {
            spawnDownloadStream();
        } else if (err != QNetworkReply::OperationCanceledError && m_activeReplies.isEmpty()) {
            fail(errStr);
        }
    });
}

void SpeedTest::finishDownloadPhase() {
    m_phaseEnding = true;
    m_tickTimer.stop();
    const double finalMbps = currentPhaseMbps();
    const qint64 bytes = m_totalBytes;
    abortActiveReplies();
    m_phaseEnding = false;

    if (bytes <= 0) {
        fail(QStringLiteral("No download data received"));
        return;
    }

    m_downloadMbps = finalMbps;
    m_progress = 0.60;
    emit changed();
    startUploadPhase();
}

void SpeedTest::ensureUploadPayload() {
    if (m_uploadPayload.size() == m_config.uploadChunkBytes)
        return;
    m_uploadPayload.resize(m_config.uploadChunkBytes);
    // Deterministic incompressible pattern so proxies/links cannot skew upload speed.
    quint32 state = 0x12345678U;
    char *data = m_uploadPayload.data();
    for (int i = 0; i < m_uploadPayload.size(); ++i) {
        state = state * 1664525U + 1013904223U;
        data[i] = static_cast<char>((state >> 24) & 0xFF);
    }
}

void SpeedTest::startUploadPhase() {
    ensureUploadPayload();
    m_state = QStringLiteral("upload");
    m_progress = 0.60;
    m_uploadMbps = 0.0;
    m_totalBytes = 0;
    m_steadyStarted = false;
    m_steadyStartBytes = 0;
    m_steadyStartMs = 0;
    emit changed();

    m_elapsed.restart();
    m_phaseTimer.start(m_config.phaseDurationMs);
    m_tickTimer.start();

    const int streams = std::max(1, m_config.uploadStreams);
    for (int i = 0; i < streams; ++i)
        spawnUploadStream();
}

void SpeedTest::spawnUploadStream() {
    const int runId = m_runId;
    const QString urlStr = QStringLiteral("%1/__up?r=%2").arg(m_config.baseUrl).arg(++m_requestSeq);
    QNetworkRequest req{QUrl(urlStr)};
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    req.setHeader(QNetworkRequest::ContentLengthHeader, m_uploadPayload.size());
    req.setRawHeader("Cache-Control", "no-cache");
    req.setTransferTimeout(m_config.requestTimeoutMs);

    auto *buffer = new QBuffer();
    buffer->setData(m_uploadPayload);
    buffer->open(QIODevice::ReadOnly);

    QNetworkReply *reply = m_nam.post(req, buffer);
    buffer->setParent(reply);
    m_activeReplies.append(reply);
    m_replyBytesSent.insert(reply, 0);

    connect(reply, &QNetworkReply::uploadProgress, this, [this, reply, runId](qint64 bytesSent, qint64) {
        if (runId != m_runId || m_phaseEnding || m_state != "upload")
            return;
        const qint64 prev = m_replyBytesSent.value(reply, 0);
        if (bytesSent > prev) {
            m_replyBytesSent.insert(reply, bytesSent);
            recordTransferBytes(bytesSent - prev);
        }
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, runId]() {
        m_activeReplies.removeOne(reply);
        m_replyBytesSent.remove(reply);
        const auto err = reply->error();
        const QString errStr = reply->errorString();
        reply->readAll();
        reply->deleteLater();

        if (runId != m_runId || m_phaseEnding || m_state != "upload")
            return;

        if (err == QNetworkReply::NoError) {
            spawnUploadStream();
        } else if (err != QNetworkReply::OperationCanceledError && m_activeReplies.isEmpty()) {
            fail(errStr);
        }
    });
}

void SpeedTest::finishUploadPhase() {
    m_phaseEnding = true;
    m_tickTimer.stop();
    const double finalMbps = currentPhaseMbps();
    const qint64 bytes = m_totalBytes;
    abortActiveReplies();
    m_phaseEnding = false;

    if (bytes <= 0) {
        fail(QStringLiteral("No upload data sent"));
        return;
    }

    m_uploadMbps = finalMbps;
    m_progress = 1.0;
    m_state = QStringLiteral("done");
    emit changed();
}

void SpeedTest::recordTransferBytes(qint64 delta) {
    if (delta <= 0)
        return;
    const qint64 elapsedMs = m_elapsed.elapsed();
    if (!m_steadyStarted && elapsedMs >= m_config.warmupMs) {
        m_steadyStarted = true;
        m_steadyStartBytes = m_totalBytes;
        m_steadyStartMs = elapsedMs;
    }
    m_totalBytes += delta;
}

double SpeedTest::currentPhaseMbps() const {
    const qint64 elapsedMs = m_elapsed.elapsed();
    if (m_steadyStarted) {
        const qint64 steadyElapsed = elapsedMs - m_steadyStartMs;
        const qint64 steadyBytes = m_totalBytes - m_steadyStartBytes;
        if (steadyElapsed >= 250 && steadyBytes > 0)
            return computeMbps(steadyBytes, steadyElapsed);
    }
    return computeMbps(m_totalBytes, elapsedMs);
}

void SpeedTest::onTick() {
    const qint64 elapsedMs = m_elapsed.elapsed();
    const double frac = std::clamp(static_cast<double>(elapsedMs) / static_cast<double>(std::max(1, m_config.phaseDurationMs)),
                                   0.0, 1.0);
    if (m_state == "download") {
        m_downloadMbps = currentPhaseMbps();
        m_progress = 0.15 + 0.45 * frac;
        emit changed();
    } else if (m_state == "upload") {
        m_uploadMbps = currentPhaseMbps();
        m_progress = 0.60 + 0.40 * frac;
        emit changed();
    }
}
