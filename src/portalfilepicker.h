#pragma once

#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include <QPointer>
#include <QString>

#include "filepicker.h"

// Native file picker backed by org.freedesktop.portal.FileChooser over D-Bus
// (pattern adapted from Omacut, MIT, David Heinemeier Hansson). Survives a
// portal that stops answering or restarts mid-dialog without stranding callers.
class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    void openImage(const QString &title, Callback callback) override;

private slots:
    void onPortalResponse(uint response, const QVariantMap &results);

private:
    void finish(const QString &path, const QString &error);
    void disconnectRequest();

    QDBusServiceWatcher m_serviceWatcher;
    QPointer<QDBusPendingCallWatcher> m_callWatcher;
    QString m_requestPath;
    Callback m_callback;
    bool m_active = false;
};
