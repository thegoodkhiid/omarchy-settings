#include "backend.h"
#include "backend_internal.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStorageInfo>
#include <QThread>
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

using namespace backend_detail;

// --- Static parsers ---

QImage Backend::composeSquareAvatar(const QImage &src, int size) {
    if (src.isNull() || size <= 0)
        return {};
    const int side = std::min(src.width(), src.height());
    const QRect crop((src.width() - side) / 2, (src.height() - side) / 2, side, side);
    return src.copy(crop).scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

QVariantMap Backend::parseDesktopFile(const QString &filePath, const QString &source) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return {};

    bool inDesktopEntry = false;
    QString type;
    QString name;
    QString comment;
    QString exec;
    bool noDisplay = false;
    bool hidden = false;
    bool terminal = false;

    const QString content = QString::fromUtf8(file.readAll());
    for (const QString &rawLine : content.split('\n')) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        if (line.startsWith('[')) {
            inDesktopEntry = (line == "[Desktop Entry]");
            continue;
        }
        if (!inDesktopEntry)
            continue;
        const int eq = line.indexOf('=');
        if (eq <= 0)
            continue;
        const QString key = line.left(eq).trimmed();
        const QString val = line.mid(eq + 1).trimmed();
        if (key == "Type")
            type = val;
        else if (key == "Name")
            name = val;
        else if (key == "Comment")
            comment = val;
        else if (key == "Exec")
            exec = val;
        else if (key == "NoDisplay")
            noDisplay = (val.compare("true", Qt::CaseInsensitive) == 0);
        else if (key == "Hidden")
            hidden = (val.compare("true", Qt::CaseInsensitive) == 0);
        else if (key == "Terminal")
            terminal = (val.compare("true", Qt::CaseInsensitive) == 0);
    }

    if (type != "Application" || noDisplay || hidden || name.isEmpty())
        return {};

    QString kind = "app";
    if (exec.contains("omarchy-launch-webapp") || exec.contains("--app=http"))
        kind = "webapp";
    else if (exec.contains("omarchy-launch-tui") || terminal)
        kind = "tui";

    QVariantMap entry;
    entry["id"] = QFileInfo(filePath).completeBaseName();
    entry["name"] = name;
    entry["comment"] = comment;
    entry["exec"] = exec;
    entry["source"] = source;
    entry["kind"] = kind;
    entry["filePath"] = filePath;
    return entry;
}

QVariantList Backend::parsePluginsJson(const QString &jsonOutput) {
    QVariantList list;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonOutput.toUtf8());
    if (!doc.isArray())
        return list;

    for (const QJsonValue &val : doc.array()) {
        const QJsonObject obj = val.toObject();
        const QString id = obj.value("id").toString();
        if (id.isEmpty())
            continue;
        QStringList kinds;
        for (const QJsonValue &k : obj.value("kinds").toArray()) {
            const QString s = k.toString();
            if (!s.isEmpty())
                kinds << s;
        }
        QVariantMap item;
        item["id"] = id;
        item["name"] = obj.value("name").toString().isEmpty() ? id : obj.value("name").toString();
        item["kinds"] = kinds;
        item["kindsText"] = kinds.join(" • ");
        item["enabled"] = obj.value("enabled").toBool();
        item["active"] = obj.value("active").toBool();
        item["canDisable"] = obj.value("canDisable").toBool(true);
        item["firstParty"] = obj.value("firstParty").toBool(false);
        item["clonedFrom"] = obj.value("clonedFrom").toString();
        list << item;
    }

    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        if (ma["firstParty"].toBool() != mb["firstParty"].toBool())
            return !ma["firstParty"].toBool();
        return ma["name"].toString().compare(mb["name"].toString(), Qt::CaseInsensitive) < 0;
    });
    return list;
}

QVariantList Backend::parseUsersFromPasswd(const QString &passwdContent, const QString &groupContent,
                                           const QString &currentUser, int avatarRev) {
    QSet<QString> adminUsers;
    for (const QString &line : groupContent.split('\n')) {
        const QStringList cols = line.split(':');
        if (cols.size() >= 4 && (cols[0] == "wheel" || cols[0] == "sudo")) {
            for (const QString &member : cols[3].split(',', Qt::SkipEmptyParts))
                adminUsers.insert(member.trimmed());
        }
    }

    QVariantList users;
    for (const QString &raw : passwdContent.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        const QStringList cols = line.split(':');
        if (cols.size() < 7)
            continue;
        bool uidOk = false;
        const int uid = cols[2].toInt(&uidOk);
        if (!uidOk || uid < 1000 || uid >= 65534)
            continue;
        const QString username = cols[0];
        if (username == "nobody")
            continue;
        const QString fullName = cols[4].section(',', 0, 0).trimmed();
        const QString homeDir = cols[5];
        const QString shell = cols[6];
        const QString facePath = homeDir + "/.face";
        const bool hasFace = QFileInfo::exists(facePath) && QFileInfo(facePath).isReadable();

        QVariantMap u;
        u["username"] = username;
        u["fullName"] = fullName.isEmpty() ? username : fullName;
        u["uid"] = uid;
        u["homeDir"] = homeDir;
        u["shell"] = shell;
        u["isAdmin"] = adminUsers.contains(username);
        u["isCurrent"] = (username == currentUser);
        u["hasAvatar"] = hasFace;
        u["avatarPath"] = hasFace ? facePath : QString();
        u["avatarUrl"] = hasFace
                             ? QUrl(QStringLiteral("image://avatar/%1?v=%2").arg(username).arg(avatarRev))
                             : QUrl();
        users << u;
    }

    std::sort(users.begin(), users.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        if (ma["isCurrent"].toBool() != mb["isCurrent"].toBool())
            return ma["isCurrent"].toBool();
        return ma["username"].toString().compare(mb["username"].toString(), Qt::CaseInsensitive) < 0;
    });
    return users;
}

QVariantList Backend::parseBlockDevicesJson(const QString &jsonOutput) {
    QVariantList out;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonOutput.toUtf8());
    const QJsonArray devices = doc.object().value("blockdevices").toArray();

    constexpr double bytesPerGb = 1000.0 * 1000.0 * 1000.0;
    std::function<void(const QJsonObject &, const QString &, bool, const QString &)> walk;
    walk = [&](const QJsonObject &obj, const QString &parentModel, bool parentRm, const QString &parentTran) {
        const QString name = obj.value("name").toString();
        const QString type = obj.value("type").toString();
        const QString fstype = obj.value("fstype").toString();
        const QString mount = obj.value("mountpoint").toString();
        const QString model = obj.value("model").toString().trimmed().isEmpty()
                                  ? parentModel
                                  : obj.value("model").toString().trimmed();
        const bool rm = obj.value("rm").toBool(parentRm);
        const QString tran = obj.value("tran").toString().isEmpty() ? parentTran : obj.value("tran").toString();
        const double sizeGb = obj.value("size").toDouble() / bytesPerGb;

        const QJsonArray children = obj.value("children").toArray();
        if ((type == "part" || type == "crypt" || (type == "disk" && children.isEmpty()))
            && !fstype.isEmpty() && fstype != "swap" && !name.startsWith("zram") && !name.startsWith("loop")) {
            QVariantMap dev;
            dev["name"] = name;
            dev["model"] = model;
            dev["sizeGb"] = sizeGb;
            dev["fsType"] = fstype;
            dev["mountPoint"] = mount;
            dev["mounted"] = !mount.isEmpty();
            dev["removable"] = rm || tran == "usb";
            dev["transport"] = tran;
            out << dev;
        }
        for (const QJsonValue &child : children)
            walk(child.toObject(), model, rm, tran);
    };

    for (const QJsonValue &dev : devices)
        walk(dev.toObject(), {}, false, {});
    return out;
}

QVariantList Backend::parseProcessesOutput(const QString &output) {
    QVariantList list;
    for (const QString &raw : output.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        const QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() < 4)
            continue;
        bool pidOk = false;
        const int pid = parts[0].toInt(&pidOk);
        if (!pidOk || pid <= 0)
            continue;
        QVariantMap proc;
        proc["pid"] = pid;
        proc["cpu"] = parts[1].toDouble();
        proc["mem"] = parts[2].toDouble();
        proc["name"] = parts.mid(3).join(' ');
        list << proc;
        if (list.size() >= 60)
            break;
    }
    return list;
}

QString Backend::parseWindowsBootEntry(const QString &efibootmgrOutput) {
    static const QRegularExpression re("^Boot([0-9A-Fa-f]{4})\\*?\\s+.*Windows Boot Manager");
    for (const QString &raw : efibootmgrOutput.split('\n')) {
        const auto m = re.match(raw.trimmed());
        if (m.hasMatch())
            return m.captured(1).toUpper();
    }
    return {};
}

// --- Storage & Processes ---

void Backend::refreshStorage() {
    readProcStats();

    constexpr double bytesPerGb = 1000.0 * 1000.0 * 1000.0;
    QVariantList vols;
    QSet<QString> seenDevices;
    QList<QStorageInfo> mounted = QStorageInfo::mountedVolumes();
    std::sort(mounted.begin(), mounted.end(), [](const QStorageInfo &a, const QStorageInfo &b) {
        if (a.rootPath() == "/") return true;
        if (b.rootPath() == "/") return false;
        return a.rootPath().size() < b.rootPath().size();
    });
    for (const QStorageInfo &st : mounted) {
        if (!st.isValid() || !st.isReady() || st.bytesTotal() <= 0)
            continue;
        const QString fs = QString::fromUtf8(st.fileSystemType());
        if (fs == "tmpfs" || fs == "devtmpfs" || fs == "efivarfs" || fs == "overlay"
            || fs == "squashfs" || fs == "proc" || fs == "sysfs" || fs == "cgroup2"
            || fs == "fuse.portal" || fs == "ramfs")
            continue;
        const QString dev = QString::fromUtf8(st.device());
        if (!dev.isEmpty() && seenDevices.contains(dev))
            continue;
        seenDevices.insert(dev);

        const QString mp = st.rootPath();
        const double totalGb = st.bytesTotal() / bytesPerGb;
        const double freeGb = st.bytesAvailable() / bytesPerGb;
        const double usedGb = std::max(0.0, totalGb - freeGb);
        QVariantMap item;
        item["device"] = dev;
        item["mountPoint"] = mp;
        item["fsType"] = fs;
        item["totalGb"] = totalGb;
        item["usedGb"] = usedGb;
        item["freeGb"] = freeGb;
        item["usedPercent"] = totalGb > 0 ? static_cast<int>(std::lround((usedGb / totalGb) * 100.0)) : 0;
        item["readOnly"] = st.isReadOnly();
        vols << item;
    }
    m_storageVolumes = vols;
    emit storageChanged();

    runQuery("lsblk", {"-J", "-b", "-o", "NAME,SIZE,TYPE,FSTYPE,MOUNTPOINT,MODEL,RM,TRAN"},
             [this](const SystemRunner::Result &res) {
                 if (res.ok()) {
                     m_blockDevices = parseBlockDevicesJson(res.stdoutText);
                     emit storageChanged();
                 }
             });
}

void Backend::refreshProcesses() {
    readProcStats();
    if (!m_paths.procLoadavg.isEmpty()) {
        const QString raw = readTrimmedFile(m_paths.procLoadavg);
        const QStringList parts = raw.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() >= 3)
            m_loadAverage = QStringLiteral("%1 • %2 • %3").arg(parts[0], parts[1], parts[2]);
    }

    const QString sortArg = (m_processSortBy == "mem") ? QStringLiteral("--sort=-pmem") : QStringLiteral("--sort=-pcpu");
    runQuery("ps", {"-eo", "pid,pcpu,pmem,comm", "--no-headers", sortArg},
             [this](const SystemRunner::Result &res) {
                 if (res.ok()) {
                     m_runningProcesses = parseProcessesOutput(res.stdoutText);
                     emit processesChanged();
                 }
             });
}

void Backend::refreshProcessesOnly() {
    refreshProcesses();
}

void Backend::mountBlockDevice(const QString &device) {
    static const QRegularExpression validDev("^[A-Za-z0-9_-]+$");
    if (!validDev.match(device).hasMatch())
        return;
    runAction("udisksctl", {"mount", "-b", "/dev/" + device}, "deviceMounted", "storage");
}

void Backend::unmountBlockDevice(const QString &device) {
    static const QRegularExpression validDev("^[A-Za-z0-9_-]+$");
    if (!validDev.match(device).hasMatch())
        return;
    runAction("udisksctl", {"unmount", "-b", "/dev/" + device}, "deviceUnmounted", "storage");
}

void Backend::createSnapshot() {
    if (launchInTerminal(QStringLiteral("omarchy-snapshot create"), {"omarchy", "snapshot", "create"}))
        setStatus("snapshotLaunched", {}, false);
    else
        setStatus("missingTool", "omarchy-snapshot", true);
}

void Backend::setProcessSortBy(const QString &sortBy) {
    m_processSortBy = (sortBy == "mem") ? QStringLiteral("mem") : QStringLiteral("cpu");
    emit processesChanged();
    refreshProcesses();
}

void Backend::terminateProcess(int pid) {
    if (pid <= 1)
        return;
    runAction("kill", {"-TERM", QString::number(pid)}, "processEnded", "storage");
}

// --- Language & Region ---

void Backend::refreshLanguage() {
    readClockConfig();

    runQuery("omarchy", {"language"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_currentLanguage = val;
                emit languageChanged();
            }
        }
    });

    runQuery("omarchy", {"language", "list"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        QVariantList list;
        for (const QString &line : res.stdoutText.split('\n')) {
            const QStringList cols = line.split('\t');
            if (cols.size() >= 3) {
                QVariantMap entry;
                entry["nativeName"] = cols[0].trimmed();
                entry["code"] = cols[1].trimmed();
                entry["englishName"] = cols[2].trimmed();
                list << entry;
            }
        }
        if (!list.isEmpty()) {
            m_availableLanguages = list;
            emit languageChanged();
        }
    });

    runQuery("omarchy", {"region", "formats"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_regionFormat = val;
                emit languageChanged();
            }
        }
    });

    runQuery("omarchy", {"region", "formats", "list"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        QVariantList list;
        for (const QString &line : res.stdoutText.split('\n')) {
            const QStringList cols = line.split('\t');
            if (cols.size() >= 2 && !cols[0].trimmed().isEmpty()) {
                QVariantMap entry;
                entry["code"] = cols[0].trimmed();
                entry["name"] = cols[1].trimmed();
                entry["sample"] = cols.size() >= 3 ? cols[2].trimmed() : QString();
                list << entry;
            }
        }
        if (!list.isEmpty()) {
            m_availableRegionFormats = list;
            emit languageChanged();
        }
    });

    runQuery("timedatectl", {"show", "-p", "Timezone", "-p", "NTP"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        for (const QString &line : res.stdoutText.split('\n')) {
            if (line.startsWith("Timezone="))
                m_timezone = line.section('=', 1).trimmed();
            else if (line.startsWith("NTP="))
                m_ntpEnabled = line.section('=', 1).trimmed() == "yes";
        }
        emit languageChanged();
    });

    if (m_availableTimezones.isEmpty()) {
        runQuery("timedatectl", {"list-timezones"}, [this](const SystemRunner::Result &res) {
            if (res.ok()) {
                const QStringList zones = nonEmptyLines(res.stdoutText);
                if (!zones.isEmpty()) {
                    m_availableTimezones = zones;
                    emit languageChanged();
                }
            }
        });
    }
}

void Backend::setLanguage(const QString &code) {
    if (code.isEmpty())
        return;
    m_currentLanguage = code;
    emit languageChanged();
    runAction("omarchy", {"language", code}, "saved", "language");
}

void Backend::setRegionFormat(const QString &code) {
    if (code.isEmpty())
        return;
    m_regionFormat = code;
    emit languageChanged();
    runAction("omarchy", {"region", "formats", code}, "saved", "language");
}

void Backend::setTimezone(const QString &tz) {
    const QString clean = tz.trimmed();
    static const QRegularExpression validTz("^[A-Za-z0-9_+./-]+$");
    if (clean.isEmpty() || !validTz.match(clean).hasMatch())
        return;
    m_timezone = clean;
    emit languageChanged();
    runAction("timedatectl", {"set-timezone", clean}, "saved", "language", 30000);
}

void Backend::setNtpEnabled(bool enabled) {
    m_ntpEnabled = enabled;
    emit languageChanged();
    runAction("timedatectl", {"set-ntp", enabled ? "true" : "false"}, "saved", "language", 30000);
}

// --- Default Apps, Installed Apps & Plugins ---

void Backend::refreshDefaults() {
    runQuery("omarchy", {"default", "browser"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultBrowser = firstNonEmptyLine(res.stdoutText);
            emit defaultsChanged();
        }
    });
    runQuery("omarchy", {"default", "terminal"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultTerminal = firstNonEmptyLine(res.stdoutText);
            emit defaultsChanged();
        }
    });
    runQuery("omarchy", {"default", "editor"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultEditor = firstNonEmptyLine(res.stdoutText);
            emit defaultsChanged();
        }
    });
    runQuery("omarchy", {"default", "dictation"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultDictation = firstNonEmptyLine(res.stdoutText);
            emit defaultsChanged();
        }
    });
    runQuery("omarchy", {"default", "agent"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultAgent = firstNonEmptyLine(res.stdoutText);
            emit defaultsChanged();
        }
    });
}

void Backend::refreshApps() {
    QHash<QString, QVariantMap> byId;
    const QList<QPair<QString, QString>> dirs = {
        {m_paths.systemAppsDir, QStringLiteral("system")},
        {m_paths.userAppsDir, QStringLiteral("user")},
    };
    for (const auto &pair : dirs) {
        const QDir dir(pair.first);
        if (!dir.exists())
            continue;
        for (const QFileInfo &fi : dir.entryInfoList({"*.desktop"}, QDir::Files | QDir::Readable)) {
            const QVariantMap entry = parseDesktopFile(fi.absoluteFilePath(), pair.second);
            if (!entry.isEmpty())
                byId.insert(entry.value("id").toString(), entry);
        }
    }

    QVariantList list;
    list.reserve(byId.size());
    for (auto it = byId.constBegin(); it != byId.constEnd(); ++it)
        list << it.value();

    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("name").toString().compare(b.toMap().value("name").toString(), Qt::CaseInsensitive) < 0;
    });

    m_installedApps = list;
    emit appsChanged();
}

void Backend::refreshPlugins() {
    runQuery("omarchy", {"plugin", "list", "--json"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_shellPlugins = parsePluginsJson(res.stdoutText);
            emit pluginsChanged();
        }
    });
}

void Backend::setDefaultBrowser(const QString &browser) {
    m_defaultBrowser = browser;
    emit defaultsChanged();
    runAction("omarchy", {"default", "browser", browser}, "saved", "defaults", 30000);
}

void Backend::setDefaultTerminal(const QString &terminal) {
    m_defaultTerminal = terminal;
    emit defaultsChanged();
    runAction("omarchy", {"default", "terminal", terminal}, "saved", "defaults");
}

void Backend::setDefaultEditor(const QString &editor) {
    m_defaultEditor = editor;
    emit defaultsChanged();
    runAction("omarchy", {"default", "editor", editor}, "saved", "defaults");
}

void Backend::setDefaultDictation(const QString &dictation) {
    m_defaultDictation = dictation;
    emit defaultsChanged();
    runAction("omarchy", {"default", "dictation", dictation}, "saved", "defaults");
}

void Backend::setDefaultAgent(const QString &agent) {
    m_defaultAgent = agent;
    emit defaultsChanged();
    runAction("omarchy", {"default", "agent", agent}, "saved", "defaults");
}

void Backend::launchApp(const QString &desktopId) {
    if (!m_runner || desktopId.trimmed().isEmpty())
        return;
    bool launched = false;
    if (m_runner->hasExecutable("gtk-launch"))
        launched = m_runner->launchDetached("gtk-launch", {desktopId});
    else if (m_runner->hasExecutable("gio"))
        launched = m_runner->launchDetached("gio", {"launch", m_paths.systemAppsDir + "/" + desktopId + ".desktop"});

    if (launched)
        setStatus("appLaunched", {}, false);
    else
        setStatus("missingTool", "gtk-launch", true);
}

void Backend::removeUserApp(const QString &desktopId, const QString &kind, const QString &name) {
    if (kind == "webapp" && !name.isEmpty()) {
        runAction("omarchy", {"webapp", "remove", name}, "appRemoved", "apps");
        return;
    }
    if (kind == "tui" && !name.isEmpty()) {
        runAction("omarchy", {"tui", "remove", name}, "appRemoved", "apps");
        return;
    }
    if (desktopId.isEmpty() || desktopId.contains('/') || desktopId.contains(".."))
        return;
    const QString path = m_paths.userAppsDir + "/" + desktopId + ".desktop";
    if (QFile::remove(path)) {
        setStatus("appRemoved", {}, false);
        refreshApps();
    } else {
        setStatus("actionFailed", path, true);
    }
}

void Backend::setPluginEnabled(const QString &pluginId, bool enabled) {
    if (pluginId.isEmpty())
        return;
    for (int i = 0; i < m_shellPlugins.size(); ++i) {
        QVariantMap p = m_shellPlugins[i].toMap();
        if (p.value("id").toString() == pluginId) {
            p["enabled"] = enabled;
            m_shellPlugins[i] = p;
            emit pluginsChanged();
            break;
        }
    }
    runAction("omarchy", {"plugin", enabled ? "enable" : "disable", pluginId}, "saved", "apps");
}

void Backend::installPluginFromGit(const QString &gitUrl) {
    const QString url = gitUrl.trimmed();
    if (!url.startsWith("https://") && !url.startsWith("http://")
        && !url.startsWith("git@") && !url.startsWith("ssh://")) {
        setStatus("invalidPluginUrl", {}, true);
        return;
    }
    runAction("omarchy", {"plugin", "add", url, "--enable", "--yes"}, "pluginInstalled", "apps", 60000);
}

void Backend::updatePlugin(const QString &pluginId) {
    QStringList args{"plugin", "update"};
    if (!pluginId.trimmed().isEmpty())
        args << pluginId.trimmed();
    args << "--yes";
    runAction("omarchy", args, "pluginsUpdated", "apps", 60000);
}

void Backend::removePlugin(const QString &pluginId) {
    if (pluginId.trimmed().isEmpty())
        return;
    runAction("omarchy", {"plugin", "remove", pluginId.trimmed(), "--yes"}, "pluginRemoved", "apps", 30000);
}

void Backend::clonePlugin(const QString &pluginId) {
    if (pluginId.trimmed().isEmpty())
        return;
    runAction("omarchy", {"plugin", "clone", pluginId.trimmed()}, "pluginCloned", "apps", 30000);
}

void Backend::reloadPlugins() {
    runAction("omarchy-shell", {"shell", "reloadPlugins"}, "restarted", "apps");
}

// --- Users & Accounts ---

void Backend::refreshUsers() {
    QString passwdContent;
    if (QFile f(m_paths.etcPasswd); f.open(QIODevice::ReadOnly))
        passwdContent = QString::fromUtf8(f.readAll());
    QString groupContent;
    if (QFile f(m_paths.etcGroup); f.open(QIODevice::ReadOnly))
        groupContent = QString::fromUtf8(f.readAll());

    QVariantList users = parseUsersFromPasswd(passwdContent, groupContent, m_userName, m_avatarRevision);

    const bool faceExists = !m_paths.userFaceFile.isEmpty() && QFileInfo::exists(m_paths.userFaceFile);
    m_hasUserAvatar = faceExists;
    m_userAvatarUrl = faceExists
                          ? QUrl(QStringLiteral("image://avatar/%1?v=%2").arg(m_userName).arg(m_avatarRevision))
                          : QUrl();
    m_userFullName = m_userName;
    m_userHomeDir = QDir::homePath();
    m_userShell = QStringLiteral("/usr/bin/bash");
    m_userIsAdmin = false;

    for (int i = 0; i < users.size(); ++i) {
        QVariantMap u = users[i].toMap();
        const QString uname = u.value("username").toString();
        if (u.value("isCurrent").toBool()) {
            m_userFullName = u.value("fullName").toString();
            m_userHomeDir = u.value("homeDir").toString();
            m_userShell = u.value("shell").toString();
            m_userIsAdmin = u.value("isAdmin").toBool();
            u["hasAvatar"] = faceExists;
            u["avatarPath"] = faceExists ? m_paths.userFaceFile : QString();
            u["avatarUrl"] = m_userAvatarUrl;
            users[i] = u;
        }
        if (m_avatarProvider)
            m_avatarProvider->setAvatarPath(uname, u.value("avatarPath").toString());
    }
    if (m_avatarProvider && !m_userName.isEmpty())
        m_avatarProvider->setAvatarPath(m_userName, faceExists ? m_paths.userFaceFile : QString());

    m_userAccounts = users;
    emit usersChanged();
}

void Backend::runPrivilegedWithInput(const QString &polkitCmd, const QString &reason, const QStringList &pkexecArgs,
                                     const QByteArray &stdinData, const QString &successKey,
                                     const QString &refreshTarget) {
    if (!m_runner)
        return;

    const bool wasBusy = m_pendingOps > 0;
    ++m_pendingOps;
    if (!wasBusy)
        emit busyChanged();

    auto runPkexec = [this, pkexecArgs, stdinData, successKey, refreshTarget]() {
        m_runner->runWithInput(
            "pkexec", pkexecArgs, stdinData,
            [this, successKey, refreshTarget](const SystemRunner::Result &result) {
                m_pendingOps = std::max(0, m_pendingOps - 1);
                if (m_pendingOps == 0)
                    emit busyChanged();

                if (!result.started) {
                    setStatus("missingTool", "pkexec", true);
                } else if (result.timedOut) {
                    setStatus("commandTimedOut", "pkexec", true);
                } else if (result.exitCode == 126 || result.exitCode == 127) {
                    setStatus("authCancelled", {}, false);
                } else if (result.exitCode != 0) {
                    const QString detail = firstNonEmptyLine(
                        result.stderrText.isEmpty() ? result.stdoutText : result.stderrText);
                    setStatus("actionFailed", detail.isEmpty() ? QStringLiteral("pkexec") : detail, true);
                } else if (!successKey.isEmpty()) {
                    setStatus(successKey, {}, false);
                }

                if (!refreshTarget.isEmpty())
                    refreshSection(refreshTarget);
            },
            45000, true);
    };

    if (m_runner->hasExecutable("omarchy-shell") && !polkitCmd.isEmpty() && !reason.isEmpty()) {
        m_runner->run("omarchy-shell", {"-q", "omarchy.polkit", "expect", polkitCmd, reason},
                      [runPkexec](const SystemRunner::Result &) { runPkexec(); }, 3000, false);
    } else {
        runPkexec();
    }
}

void Backend::chooseUserAvatar(const QString &title) {
    if (!m_filePicker) {
        setStatus("missingTool", "xdg-desktop-portal", true);
        return;
    }
    m_filePicker->openImage(title, [this](const QString &path, const QString &error) {
        if (!error.isEmpty()) {
            setStatus("actionFailed", error, true);
            return;
        }
        if (!path.isEmpty())
            setUserAvatar(path);
    });
}

void Backend::setUserAvatar(const QString &imagePath) {
    if (imagePath.isEmpty() || m_paths.userFaceFile.isEmpty())
        return;

    const QString targetPath = m_paths.userFaceFile;
    const bool wasBusy = m_pendingOps > 0;
    ++m_pendingOps;
    if (!wasBusy)
        emit busyChanged();

    QPointer<Backend> guard(this);
    auto locker = std::make_shared<QEventLoopLocker>();
    QThread *worker = QThread::create([guard, locker, imagePath, targetPath]() {
        QString error;
        const QImage src(imagePath);
        if (src.isNull()) {
            error = QStringLiteral("Could not read image");
        } else {
            const QImage avatar = composeSquareAvatar(src, 512);
            QDir().mkpath(QFileInfo(targetPath).absolutePath());
            QSaveFile out(targetPath);
            out.setDirectWriteFallback(false);
            if (!out.open(QIODevice::WriteOnly) || !avatar.save(&out, "PNG") || !out.commit())
                error = out.errorString();
        }
        if (guard) {
            QMetaObject::invokeMethod(
                guard,
                [guard, error]() {
                    if (!guard)
                        return;
                    guard->m_pendingOps = std::max(0, guard->m_pendingOps - 1);
                    if (guard->m_pendingOps == 0)
                        emit guard->busyChanged();
                    if (!error.isEmpty()) {
                        guard->setStatus("actionFailed", error, true);
                        return;
                    }
                    ++guard->m_avatarRevision;
                    guard->refreshUsers();
                    guard->setStatus("avatarUpdated", {}, false);
                },
                Qt::QueuedConnection);
        }
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void Backend::removeUserAvatar() {
    if (m_paths.userFaceFile.isEmpty())
        return;
    if (QFileInfo::exists(m_paths.userFaceFile) && !QFile::remove(m_paths.userFaceFile)) {
        setStatus("actionFailed", m_paths.userFaceFile, true);
        return;
    }
    ++m_avatarRevision;
    refreshUsers();
    setStatus("avatarRemoved", {}, false);
}

void Backend::updateUserFullName(const QString &username, const QString &fullName) {
    static const QRegularExpression validUser("^[a-z_][a-z0-9_-]*$");
    if (!validUser.match(username).hasMatch())
        return;
    QString clean = fullName.trimmed();
    clean.remove(':').remove('\n').remove('\r');
    const QStringList args{"usermod", "-c", clean, username};
    runPrivilegedWithInput(args.join(' '),
                           QStringLiteral("Settings needs permission to update the display name for %1").arg(username),
                           args, {}, "saved", "users");
}

void Backend::changeUserPassword(const QString &username, const QString &newPassword) {
    static const QRegularExpression validUser("^[a-z_][a-z0-9_-]*$");
    if (!validUser.match(username).hasMatch() || newPassword.isEmpty()
        || newPassword.contains('\n') || newPassword.contains('\r')) {
        setStatus("invalidPassword", {}, true);
        return;
    }
    const QByteArray payload = (username + ":" + newPassword + "\n").toUtf8();
    runPrivilegedWithInput("chpasswd",
                           QStringLiteral("Settings needs permission to change the password for %1").arg(username),
                           {"chpasswd"}, payload, "passwordChanged", "");
}

void Backend::createUserAccount(const QString &username, const QString &fullName, bool isAdmin,
                                const QString &password) {
    static const QRegularExpression validUser("^[a-z_][a-z0-9_-]*$");
    const QString user = username.trimmed();
    if (!validUser.match(user).hasMatch()) {
        setStatus("invalidUsername", {}, true);
        return;
    }
    QString cleanName = fullName.trimmed();
    cleanName.remove(':').remove('\n').remove('\r');

    QStringList useraddArgs{"-m"};
    if (!cleanName.isEmpty())
        useraddArgs << "-c" << cleanName;
    if (isAdmin)
        useraddArgs << "-G" << "wheel";
    useraddArgs << user;

    if (!password.isEmpty() && !password.contains('\n') && !password.contains('\r')) {
        // Run useradd + chpasswd under a single pkexec elevation so the user only
        // authenticates once, keeping the password strictly on stdin (never argv).
        QStringList pkexecArgs{"sh", "-c", "useradd \"$@\" && chpasswd", "_"};
        pkexecArgs.append(useraddArgs);
        const QByteArray payload = (user + ":" + password + "\n").toUtf8();
        runPrivilegedWithInput(QStringLiteral("useradd ") + user,
                               QStringLiteral("Settings needs permission to create user account %1").arg(user),
                               pkexecArgs, payload, "userCreated", "users");
        return;
    }

    QStringList args{"useradd"};
    args.append(useraddArgs);
    runPrivilegedWithInput(args.join(' '),
                           QStringLiteral("Settings needs permission to create user account %1").arg(user),
                           args, {}, "userCreated", "users");
}

void Backend::setUserAdmin(const QString &username, bool isAdmin) {
    static const QRegularExpression validUser("^[a-z_][a-z0-9_-]*$");
    if (!validUser.match(username).hasMatch())
        return;
    if (!isAdmin) {
        int adminCount = 0;
        for (const QVariant &v : m_userAccounts)
            if (v.toMap().value("isAdmin").toBool())
                ++adminCount;
        if (adminCount <= 1 && username == m_userName) {
            setStatus("lastAdminGuard", {}, true);
            return;
        }
    }
    const QStringList args = isAdmin ? QStringList{"usermod", "-aG", "wheel", username}
                                     : QStringList{"gpasswd", "-d", username, "wheel"};
    runPrivilegedWithInput(args.join(' '),
                           QStringLiteral("Settings needs permission to change administrator role for %1").arg(username),
                           args, {}, "saved", "users");
}

void Backend::deleteUserAccount(const QString &username, bool deleteHome) {
    static const QRegularExpression validUser("^[a-z_][a-z0-9_-]*$");
    if (!validUser.match(username).hasMatch() || username == m_userName) {
        setStatus("cannotDeleteCurrentUser", {}, true);
        return;
    }
    QStringList args{"userdel"};
    if (deleteHome)
        args << "-r";
    args << username;
    runPrivilegedWithInput(args.join(' '),
                           QStringLiteral("Settings needs permission to remove user account %1").arg(username),
                           args, {}, "userRemoved", "users");
}

void Backend::launchSecuritySetup(const QString &kind) {
    QString cmd;
    if (kind == "fingerprint")
        cmd = "omarchy-setup-security-fingerprint";
    else if (kind == "fido2")
        cmd = "omarchy-setup-security-fido2";
    else if (kind == "drive")
        cmd = "omarchy-drive-password";
    else if (kind == "passwd")
        cmd = "passwd";
    else
        return;

    if (launchInTerminal(cmd, {cmd}))
        setStatus("securityLaunched", {}, false);
    else
        setStatus("missingTool", cmd, true);
}

// --- About & System Updates ---

void Backend::refreshAbout() {
    readProcStats();

    runQuery("omarchy", {"version"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_omarchyVersion = firstNonEmptyLine(res.stdoutText);
            emit aboutChanged();
        }
    });

    runQuery("omarchy", {"channel", "current"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_updateChannel = firstNonEmptyLine(res.stdoutText);
            emit aboutChanged();
        }
    });

    runQuery("efibootmgr", {}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString num = parseWindowsBootEntry(res.stdoutText);
            if (num != m_windowsBootNum) {
                m_windowsBootNum = num;
                emit aboutChanged();
            }
        }
    });

    runQuery("hostnamectl", {"--json=short"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        const QJsonObject obj = QJsonDocument::fromJson(res.stdoutText.toUtf8()).object();
        if (!obj.value("Hostname").toString().isEmpty())
            m_hostName = obj.value("Hostname").toString();
        if (!obj.value("OperatingSystemPrettyName").toString().isEmpty())
            m_osName = obj.value("OperatingSystemPrettyName").toString();
        if (!obj.value("KernelRelease").toString().isEmpty())
            m_kernelVersion = obj.value("KernelRelease").toString();
        m_hardwareVendor = obj.value("HardwareVendor").toString();
        m_hardwareModel = obj.value("HardwareModel").toString();
        emit aboutChanged();
    });

    runQuery("lspci", {}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        QStringList gpus;
        for (const QString &line : res.stdoutText.split('\n')) {
            if (line.contains("VGA compatible controller:") || line.contains("3D controller:")) {
                const int idx = line.indexOf("controller:");
                QString desc = idx >= 0 ? line.mid(idx + 11).trimmed() : line.trimmed();
                desc.remove(QRegularExpression("\\s*\\(rev [^)]+\\)$"));
                if (!desc.isEmpty())
                    gpus << desc;
            }
        }
        if (!gpus.isEmpty()) {
            m_gpuModel = gpus.join(" + ");
            emit aboutChanged();
        }
    });
}

void Backend::systemAction(const QString &action) {
    if (action != "lock" && action != "logout" && action != "reboot" && action != "shutdown" && action != "firmware")
        return;
    runAction("omarchy", {"system", action}, "", "");
}

void Backend::rebootToWindows() {
    if (!m_runner || m_windowsBootNum.isEmpty()) {
        setStatus("windowsNotFound", {}, true);
        return;
    }

    const QStringList args{"efibootmgr", "--bootnext", m_windowsBootNum};
    const QString reason = QStringLiteral("Settings needs permission to set Windows Boot Manager for the next boot");

    const bool wasBusy = m_pendingOps > 0;
    ++m_pendingOps;
    if (!wasBusy)
        emit busyChanged();

    auto runBootNext = [this, args]() {
        m_runner->run(
            "pkexec", args,
            [this](const SystemRunner::Result &res) {
                m_pendingOps = std::max(0, m_pendingOps - 1);
                if (m_pendingOps == 0)
                    emit busyChanged();
                if (!res.started) {
                    setStatus("missingTool", "pkexec", true);
                    return;
                }
                if (res.exitCode == 126 || res.exitCode == 127) {
                    setStatus("authCancelled", {}, false);
                    return;
                }
                if (res.exitCode != 0) {
                    const QString detail = firstNonEmptyLine(res.stderrText.isEmpty() ? res.stdoutText : res.stderrText);
                    setStatus("actionFailed", detail.isEmpty() ? QStringLiteral("efibootmgr") : detail, true);
                    return;
                }
                runAction("omarchy", {"system", "reboot"}, "", "");
            },
            30000, true);
    };

    if (m_runner->hasExecutable("omarchy-shell")) {
        m_runner->run("omarchy-shell", {"-q", "omarchy.polkit", "expect", args.join(' '), reason},
                      [runBootNext](const SystemRunner::Result &) { runBootNext(); }, 3000, false);
    } else {
        runBootNext();
    }
}

void Backend::setUpdateChannel(const QString &channel) {
    if (channel != "stable" && channel != "rc" && channel != "edge")
        return;
    if (launchInTerminal(QStringLiteral("omarchy-channel-set ") + channel,
                         {"omarchy", "channel", "set", channel})) {
        setStatus("channelSwitchLaunched", channel, false);
    } else {
        setStatus("missingTool", "omarchy-channel-set", true);
    }
}

void Backend::updateFirmware() {
    if (launchInTerminal(QStringLiteral("omarchy-update-firmware"), {"omarchy", "update", "firmware"}))
        setStatus("firmwareLaunched", {}, false);
    else
        setStatus("missingTool", "omarchy-update-firmware", true);
}

void Backend::copySystemInfo() {
    const QString info = QStringLiteral(
                             "OS: %1 %2 (channel: %3)\n"
                             "Host: %4 (%5 %6)\n"
                             "Kernel: %7\n"
                             "CPU: %8 (%9 threads)\n"
                             "GPU: %10\n"
                             "Memory: %11 GB / %12 GB\n"
                             "Storage (/): %13 GB / %14 GB\n")
                             .arg(m_osName, m_omarchyVersion, m_updateChannel.isEmpty() ? QStringLiteral("stable") : m_updateChannel,
                                  m_hostName, m_hardwareVendor, m_hardwareModel, m_kernelVersion, m_cpuModel,
                                  QString::number(m_cpuCores), m_gpuModel, QString::number(m_memoryUsedGb, 'f', 1),
                                  QString::number(m_memoryTotalGb, 'f', 1), QString::number(m_diskUsedGb, 'f', 1),
                                  QString::number(m_diskTotalGb, 'f', 1));
    copyText(info, QStringLiteral("systemInfoCopied"));
}

void Backend::checkForUpdates() {
    if (!m_runner || m_updateState == "checking")
        return;

    m_updateState = "checking";
    m_updateError.clear();
    emit aboutChanged();

    struct CheckState {
        bool omarchyDone = false;
        bool pkgsDone = false;
        bool omarchyFailed = false;
        bool pkgsFailed = false;
        QString omarchyLine;
        QString errorDetail;
        QStringList packages;
    };
    auto state = std::make_shared<CheckState>();

    auto finalize = [this, state]() {
        if (!state->omarchyDone || !state->pkgsDone)
            return;

        QStringList combined = state->packages;
        if (!state->omarchyLine.isEmpty() && !combined.contains(state->omarchyLine))
            combined.prepend(state->omarchyLine);

        m_omarchyUpdateInfo = state->omarchyLine;
        m_availableUpdates = combined;
        m_pendingPackageUpdates = combined.size();
        m_lastUpdateCheckMs = QDateTime::currentMSecsSinceEpoch();

        if (!combined.isEmpty()) {
            m_updateState = "available";
            m_updateError.clear();
        } else if (state->omarchyFailed && state->pkgsFailed) {
            m_updateState = "error";
            m_updateError = state->errorDetail.isEmpty() ? QStringLiteral("checkupdates") : state->errorDetail;
        } else {
            m_updateState = "upToDate";
            m_updateError.clear();
        }
        emit aboutChanged();
    };

    runQuery(
        "omarchy", {"update", "available"},
        [state, finalize](const SystemRunner::Result &res) {
            state->omarchyDone = true;
            if (!res.started || res.timedOut) {
                state->omarchyFailed = true;
                state->errorDetail = QStringLiteral("omarchy");
            } else if (res.exitCode == 0) {
                state->omarchyLine = firstNonEmptyLine(res.stdoutText);
            } else if (res.exitCode == 2) {
                state->omarchyFailed = true;
                state->errorDetail = firstNonEmptyLine(res.stderrText.isEmpty() ? res.stdoutText : res.stderrText);
            }
            finalize();
        },
        30000);

    if (m_runner->hasExecutable("checkupdates")) {
        runQuery(
            "checkupdates", {"--nocolor"},
            [state, finalize](const SystemRunner::Result &res) {
                state->pkgsDone = true;
                if (!res.started || res.timedOut) {
                    state->pkgsFailed = true;
                    if (state->errorDetail.isEmpty())
                        state->errorDetail = QStringLiteral("checkupdates");
                } else if (res.exitCode == 0) {
                    state->packages = nonEmptyLines(res.stdoutText);
                } else if (res.exitCode != 2) {
                    state->pkgsFailed = true;
                    if (state->errorDetail.isEmpty())
                        state->errorDetail = firstNonEmptyLine(res.stderrText);
                }
                finalize();
            },
            30000);
    } else {
        state->pkgsDone = true;
        state->pkgsFailed = true;
        finalize();
    }
}

void Backend::runSystemUpdate() {
    if (launchInTerminal(QStringLiteral("omarchy-update"), {"omarchy", "update"}))
        setStatus("updateLaunched", {}, false);
    else
        setStatus("missingTool", "omarchy-update", true);
}
