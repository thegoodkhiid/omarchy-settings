// Portal FileChooser pattern adapted from Omacut (MIT, David Heinemeier Hansson).
#include "portalfilepicker.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingReply>
#include <QUrl>
#include <QUuid>

namespace {

struct PortalFilterPattern {
    uint type = 0; // 0 = glob pattern
    QString pattern;
};

struct PortalFilter {
    QString label;
    QList<PortalFilterPattern> patterns;
};

QDBusArgument &operator<<(QDBusArgument &arg, const PortalFilterPattern &p) {
    arg.beginStructure();
    arg << p.type << p.pattern;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, PortalFilterPattern &p) {
    arg.beginStructure();
    arg >> p.type >> p.pattern;
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const PortalFilter &f) {
    arg.beginStructure();
    arg << f.label << f.patterns;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, PortalFilter &f) {
    arg.beginStructure();
    arg >> f.label >> f.patterns;
    arg.endStructure();
    return arg;
}

void registerPortalTypes() {
    static const bool done = [] {
        qDBusRegisterMetaType<PortalFilterPattern>();
        qDBusRegisterMetaType<QList<PortalFilterPattern>>();
        qDBusRegisterMetaType<PortalFilter>();
        qDBusRegisterMetaType<QList<PortalFilter>>();
        return true;
    }();
    Q_UNUSED(done);
}

constexpr auto kPortalService = "org.freedesktop.portal.Desktop";
constexpr auto kPortalPath = "/org/freedesktop/portal/desktop";
constexpr auto kFileChooserIface = "org.freedesktop.portal.FileChooser";
constexpr auto kRequestIface = "org.freedesktop.portal.Request";

} // namespace

Q_DECLARE_METATYPE(PortalFilterPattern)
Q_DECLARE_METATYPE(QList<PortalFilterPattern>)
Q_DECLARE_METATYPE(PortalFilter)
Q_DECLARE_METATYPE(QList<PortalFilter>)

PortalFilePicker::PortalFilePicker(QObject *parent)
    : FilePicker(parent),
      m_serviceWatcher(kPortalService, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange, this) {
    registerPortalTypes();
    // If the portal restarts or disappears mid-dialog, unblock the caller cleanly.
    connect(&m_serviceWatcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this] {
        if (m_active)
            finish({}, QStringLiteral("xdg-desktop-portal"));
    });
}

PortalFilePicker::~PortalFilePicker() {
    disconnectRequest();
}

void PortalFilePicker::openImage(const QString &title, Callback callback) {
    if (m_active)
        return;

    m_callback = std::move(callback);
    m_active = true;

    const QString token = QStringLiteral("settings_") + QUuid::createUuid().toString(QUuid::Id128);
    QString sender = QDBusConnection::sessionBus().baseService();
    sender.remove(0, 1);
    sender.replace('.', '_');
    m_requestPath = QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);

    QDBusConnection::sessionBus().connect(kPortalService, m_requestPath, kRequestIface, QStringLiteral("Response"),
                                          this, SLOT(onPortalResponse(uint, QVariantMap)));

    PortalFilter images;
    images.label = QStringLiteral("Images");
    for (const char *glob : {"*.png", "*.jpg", "*.jpeg", "*.webp", "*.bmp", "*.gif"})
        images.patterns << PortalFilterPattern{0, QString::fromLatin1(glob)};
    QList<PortalFilter> filters{images};

    QVariantMap options;
    options.insert(QStringLiteral("handle_token"), token);
    options.insert(QStringLiteral("modal"), true);
    options.insert(QStringLiteral("filters"), QVariant::fromValue(filters));

    QDBusInterface iface(kPortalService, kPortalPath, kFileChooserIface, QDBusConnection::sessionBus());
    QDBusPendingCall call = iface.asyncCall(QStringLiteral("OpenFile"), QString(), title, options);
    m_callWatcher = new QDBusPendingCallWatcher(call, this);
    connect(m_callWatcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *watcher) {
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (!m_active)
            return;
        if (reply.isError()) {
            finish({}, reply.error().message());
            return;
        }
        const QString returnedPath = reply.value().path();
        if (!returnedPath.isEmpty() && returnedPath != m_requestPath) {
            disconnectRequest();
            m_requestPath = returnedPath;
            QDBusConnection::sessionBus().connect(kPortalService, m_requestPath, kRequestIface,
                                                  QStringLiteral("Response"), this,
                                                  SLOT(onPortalResponse(uint, QVariantMap)));
        }
    });
}

void PortalFilePicker::onPortalResponse(uint response, const QVariantMap &results) {
    if (!m_active)
        return;
    if (response != 0) {
        // 1 = cancelled by user; treat as clean no-op.
        finish({}, {});
        return;
    }
    const QStringList uris = results.value(QStringLiteral("uris")).toStringList();
    if (uris.isEmpty()) {
        finish({}, {});
        return;
    }
    const QUrl url(uris.first());
    finish(url.isLocalFile() ? url.toLocalFile() : uris.first(), {});
}

void PortalFilePicker::disconnectRequest() {
    if (!m_requestPath.isEmpty()) {
        QDBusConnection::sessionBus().disconnect(kPortalService, m_requestPath, kRequestIface,
                                                 QStringLiteral("Response"), this,
                                                 SLOT(onPortalResponse(uint, QVariantMap)));
        m_requestPath.clear();
    }
    if (m_callWatcher) {
        m_callWatcher->deleteLater();
        m_callWatcher = nullptr;
    }
}

void PortalFilePicker::finish(const QString &path, const QString &error) {
    disconnectRequest();
    m_active = false;
    Callback cb = std::move(m_callback);
    m_callback = nullptr;
    if (cb)
        cb(path, error);
}
