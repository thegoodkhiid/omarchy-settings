#include "backend.h"
#include "backend_internal.h"

#include <QClipboard>
#include <QGuiApplication>
#include <algorithm>

using namespace backend_detail;

// --- Static parsers ---

QStringList Backend::splitNmcliLine(const QString &line) {
    QStringList fields;
    QString current;
    bool escaped = false;
    for (const QChar c : line) {
        if (escaped) {
            current += c;
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == ':') {
            fields << current;
            current.clear();
        } else {
            current += c;
        }
    }
    fields << current;
    return fields;
}

QVariantList Backend::parseNetworkDevices(const QString &output) {
    QVariantList list;
    for (const QString &raw : output.split('\n')) {
        if (raw.trimmed().isEmpty())
            continue;
        const QStringList parts = splitNmcliLine(raw);
        if (parts.size() < 4)
            continue;
        const QString type = parts[1];
        if (type == "loopback" || type == "wifi-p2p")
            continue;
        QVariantMap item;
        item["device"] = parts[0];
        item["type"] = type;
        item["state"] = parts[2];
        item["connection"] = parts[3];
        item["ip4"] = QString();
        item["mac"] = QString();
        list << item;
    }
    return list;
}

QHash<QString, QVariantMap> Backend::parseDeviceDetails(const QString &output) {
    QHash<QString, QVariantMap> details;
    QString currentDev;
    QVariantMap current;
    auto flush = [&]() {
        if (!currentDev.isEmpty())
            details.insert(currentDev, current);
        currentDev.clear();
        current.clear();
    };
    for (const QString &raw : output.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) {
            flush();
            continue;
        }
        const int colon = line.indexOf(':');
        if (colon <= 0)
            continue;
        const QString key = line.left(colon);
        QString val = line.mid(colon + 1).trimmed();
        val.replace("\\:", ":");
        if (key == "GENERAL.DEVICE") {
            if (!currentDev.isEmpty())
                flush();
            currentDev = val;
        } else if (key == "GENERAL.HWADDR" && !val.isEmpty() && val != "00:00:00:00:00:00") {
            current["mac"] = val;
        } else if (key.startsWith("IP4.ADDRESS") && !current.contains("ip4") && !val.isEmpty()) {
            current["ip4"] = val.section('/', 0, 0);
        }
    }
    flush();
    return details;
}

QString Backend::parseWifiBandStatus(const QString &output) {
    auto normalize = [](const QString &raw) -> QString {
        const QString v = raw.trimmed().toLower();
        if (v == "auto" || v == "2.4" || v == "5" || v == "6")
            return v;
        return {};
    };
    for (const QString &line : output.split('\n')) {
        if (line.startsWith("selected\t")) {
            const QString parsed = normalize(line.section('\t', 1, 1));
            if (!parsed.isEmpty())
                return parsed;
        }
    }
    const QString single = normalize(firstNonEmptyLine(output));
    return single.isEmpty() ? QStringLiteral("auto") : single;
}

QVariantMap Backend::parseWifiShowPassword(const QString &output) {
    QVariantMap result;
    for (QString line : output.split('\n')) {
        if (line.endsWith('\r'))
            line.chop(1);
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty())
            break;
        if (!result.contains("ssid") && line.startsWith("SSID:")) {
            result["ssid"] = line.startsWith("SSID: ") ? line.mid(6) : line.mid(5).trimmed();
        } else if (!result.contains("security") && line.startsWith("Security:")) {
            result["security"] = line.mid(9).trimmed();
        } else if (!result.contains("password") && line.startsWith("Password:")) {
            result["password"] = line.startsWith("Password: ") ? line.mid(10) : line.mid(9).trimmed();
        }
    }
    return result;
}

QString Backend::escapeWifiQrField(const QString &value) {
    QString out;
    out.reserve(value.size() + 8);
    for (const QChar c : value) {
        if (c == '\\' || c == ';' || c == ',' || c == '"' || c == ':')
            out.append('\\');
        out.append(c);
    }
    return out;
}

QString Backend::buildWifiQrPayload(const QString &ssid, const QString &security, const QString &password, bool hidden) {
    if (ssid.isEmpty())
        return {};
    const QString secLower = security.trimmed().toLower();
    QString qrType;
    if (password.isEmpty() || secLower.isEmpty() || secLower == "none" || secLower == "open" || secLower == "nopass") {
        qrType = QStringLiteral("nopass");
    } else if (secLower.contains("wep")) {
        qrType = QStringLiteral("WEP");
    } else {
        qrType = QStringLiteral("WPA");
    }

    QString payload = QStringLiteral("WIFI:T:%1;S:%2;").arg(qrType, escapeWifiQrField(ssid));
    if (qrType != "nopass")
        payload += QStringLiteral("P:%1;").arg(escapeWifiQrField(password));
    if (hidden)
        payload += QStringLiteral("H:true;");
    payload += QLatin1Char(';');
    return payload;
}

QVariantList Backend::parseWifiList(const QString &output, const QSet<QString> &savedProfiles) {
    QHash<QString, QVariantMap> bySsid;
    for (const QString &raw : output.split('\n')) {
        if (raw.trimmed().isEmpty())
            continue;
        const QStringList parts = splitNmcliLine(raw);
        if (parts.size() < 4)
            continue;
        const QString ssid = parts[1].trimmed();
        if (ssid.isEmpty())
            continue;
        const bool inUse = parts[0].trimmed() == "*";
        const int signal = parts[2].toInt();
        const QString security = parts[3].trimmed();

        const auto existing = bySsid.find(ssid);
        if (existing != bySsid.end()) {
            const bool prevInUse = existing->value("inUse").toBool();
            const int prevSignal = existing->value("signal").toInt();
            if (inUse || (!prevInUse && signal > prevSignal)) {
                (*existing)["inUse"] = prevInUse || inUse;
                (*existing)["signal"] = std::max(prevSignal, signal);
                if (!security.isEmpty())
                    (*existing)["security"] = security;
            }
        } else {
            QVariantMap entry;
            entry["ssid"] = ssid;
            entry["signal"] = signal;
            entry["security"] = security.isEmpty() ? QStringLiteral("Open") : security;
            entry["secured"] = !security.isEmpty() && security != "--";
            entry["inUse"] = inUse;
            entry["saved"] = savedProfiles.contains(ssid);
            bySsid.insert(ssid, entry);
        }
    }

    QVariantList list;
    for (auto it = bySsid.constBegin(); it != bySsid.constEnd(); ++it)
        list << it.value();
    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        if (ma["inUse"].toBool() != mb["inUse"].toBool())
            return ma["inUse"].toBool();
        return ma["signal"].toInt() > mb["signal"].toInt();
    });
    return list;
}

// --- Network Refresh & Actions ---

void Backend::mergeNetworkDeviceDetails() {
    for (int i = 0; i < m_networkDevices.size(); ++i) {
        QVariantMap dev = m_networkDevices[i].toMap();
        const QString name = dev.value("device").toString();
        if (const auto it = m_deviceDetails.constFind(name); it != m_deviceDetails.constEnd()) {
            dev["ip4"] = it->value("ip4").toString();
            dev["mac"] = it->value("mac").toString();
        }
        m_networkDevices[i] = dev;
    }
}

void Backend::refreshNetwork(bool rescanWifi) {
    m_wifiAvailable = m_runner && m_runner->hasExecutable("nmcli");
    if (!m_wifiAvailable) {
        emit networkChanged();
        return;
    }

    runQuery("nmcli", {"radio", "wifi"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_wifiEnabled = res.stdoutText.trimmed() == "enabled";
            emit networkChanged();
        }
    });

    runQuery("nmcli", {"-t", "-f", "DEVICE,TYPE,STATE,CONNECTION", "dev", "status"},
             [this](const SystemRunner::Result &res) {
                 if (res.ok()) {
                     m_networkDevices = parseNetworkDevices(res.stdoutText);
                     mergeNetworkDeviceDetails();
                     QStringList active;
                     for (const QVariant &v : m_networkDevices) {
                         const QVariantMap m = v.toMap();
                         if (m["state"].toString() == "connected" && !m["connection"].toString().isEmpty())
                             active << m["connection"].toString();
                     }
                     m_activeNetworkSummary = active.join(" • ");
                     emit networkChanged();
                 }
             });

    runQuery("nmcli", {"-t", "-f", "GENERAL.DEVICE,GENERAL.HWADDR,IP4.ADDRESS", "dev", "show"},
             [this](const SystemRunner::Result &res) {
                 if (res.ok()) {
                     m_deviceDetails = parseDeviceDetails(res.stdoutText);
                     mergeNetworkDeviceDetails();
                     emit networkChanged();
                 }
             });

    runQuery("nmcli", {"-t", "-f", "NAME,TYPE", "con", "show"},
             [this](const SystemRunner::Result &res) {
                 if (!res.ok())
                     return;
                 QStringList saved;
                 QSet<QString> savedSet;
                 for (const QString &raw : res.stdoutText.split('\n')) {
                     if (raw.trimmed().isEmpty())
                         continue;
                     const QStringList parts = splitNmcliLine(raw);
                     if (parts.size() >= 2 && parts[1] == "802-11-wireless" && !parts[0].isEmpty()) {
                         saved << parts[0];
                         savedSet.insert(parts[0]);
                     }
                 }
                 m_savedWifiProfiles = saved;
                 if (!m_rawWifiListOutput.isEmpty())
                     m_wifiNetworks = parseWifiList(m_rawWifiListOutput, savedSet);
                 emit networkChanged();
             });

    if (rescanWifi) {
        m_scanningWifi = true;
        emit networkChanged();
    }
    runQuery("nmcli",
             {"-t", "-f", "IN-USE,SSID,SIGNAL,SECURITY", "dev", "wifi", "list", "--rescan",
              rescanWifi ? "yes" : "no"},
             [this](const SystemRunner::Result &res) {
                 m_scanningWifi = false;
                 if (res.ok()) {
                     m_rawWifiListOutput = res.stdoutText;
                     const QSet<QString> savedSet(m_savedWifiProfiles.begin(), m_savedWifiProfiles.end());
                     m_wifiNetworks = parseWifiList(res.stdoutText, savedSet);
                 }
                 emit networkChanged();
             },
             rescanWifi ? 25000 : 10000);

    runQuery("omarchy", {"dns"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        const QString val = firstNonEmptyLine(res.stdoutText);
        if (val == "DHCP" || val == "Cloudflare" || val == "Google" || val == "AliDNS" || val == "Custom") {
            if (m_dnsMode != val) {
                m_dnsMode = val;
                emit networkChanged();
            }
        }
    });

    runQuery("omarchy", {"network", "band"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        const QString band = parseWifiBandStatus(res.stdoutText);
        if (m_wifiBand != band) {
            m_wifiBand = band;
            emit networkChanged();
        }
    });
}

void Backend::setWifiEnabled(bool enabled) {
    m_wifiEnabled = enabled;
    emit networkChanged();
    runAction("nmcli", {"radio", "wifi", enabled ? "on" : "off"},
              enabled ? "wifiOn" : "wifiOff", "network");
}

void Backend::scanWifi() {
    refreshNetwork(true);
}

void Backend::connectWifi(const QString &ssid, const QString &password) {
    if (ssid.trimmed().isEmpty())
        return;
    if (password.isEmpty() && m_savedWifiProfiles.contains(ssid)) {
        runAction("nmcli", {"con", "up", ssid}, "wifiConnected", "network", 25000);
        return;
    }
    QStringList args{"dev", "wifi", "connect", ssid};
    if (!password.isEmpty())
        args << "password" << password;
    runAction("nmcli", args, "wifiConnected", "network", 25000);
}

void Backend::forgetWifiNetwork(const QString &ssid) {
    if (ssid.trimmed().isEmpty())
        return;
    runAction("nmcli", {"con", "delete", ssid}, "wifiForgotten", "network");
}

void Backend::disconnectDevice(const QString &device) {
    if (device.trimmed().isEmpty())
        return;
    runAction("nmcli", {"dev", "disconnect", device}, "networkDisconnected", "network");
}

void Backend::setDnsMode(const QString &mode) {
    m_dnsMode = mode;
    emit networkChanged();
    runAction("omarchy", {"dns", mode}, "saved", "network");
}

void Backend::setWifiBand(const QString &band) {
    m_wifiBand = band;
    emit networkChanged();
    runAction("omarchy", {"network", "band", band}, "saved", "network");
}

void Backend::startSpeedTest() {
    m_speedTest.start();
}

void Backend::cancelSpeedTest() {
    m_speedTest.cancel();
}

void Backend::loadWifiShare(const QString &device, const QString &ssid) {
    m_wifiShareLoading = true;
    m_wifiShareSsid = ssid;
    m_wifiShareSecurity.clear();
    m_wifiSharePassword.clear();
    m_wifiShareQrUrl = QUrl();
    m_wifiShareError.clear();
    if (m_qrProvider)
        m_qrProvider->clear();
    emit wifiShareChanged();

    QString targetDev = device.trimmed();
    QString targetConn = ssid.trimmed();
    if (targetDev.isEmpty()) {
        for (const QVariant &v : m_networkDevices) {
            const QVariantMap m = v.toMap();
            if (m["type"].toString() == "wifi" && m["state"].toString() == "connected") {
                targetDev = m["device"].toString();
                if (targetConn.isEmpty())
                    targetConn = m["connection"].toString();
                break;
            }
        }
    }

    auto applyShare = [this](const QString &resolvedSsid, const QString &sec, const QString &pass, bool hidden) {
        m_wifiShareLoading = false;
        if (resolvedSsid.isEmpty()) {
            m_wifiShareError = QStringLiteral("No active Wi-Fi connection found");
            emit wifiShareChanged();
            return;
        }
        m_wifiShareSsid = resolvedSsid;
        m_wifiSharePassword = pass;
        const QString secLower = sec.trimmed().toLower();
        if (pass.isEmpty() || secLower.isEmpty() || secLower == "none" || secLower == "open" || secLower == "nopass")
            m_wifiShareSecurity = QStringLiteral("Open");
        else if (secLower.contains("wep"))
            m_wifiShareSecurity = QStringLiteral("WEP");
        else
            m_wifiShareSecurity = QStringLiteral("WPA");

        const QString payload = buildWifiQrPayload(m_wifiShareSsid, sec, m_wifiSharePassword, hidden);
        if (m_qrProvider)
            m_qrProvider->setPayload(payload);
        ++m_wifiShareRevision;
        m_wifiShareQrUrl = QUrl(QStringLiteral("image://qr/wifi?v=%1").arg(m_wifiShareRevision));
        m_wifiShareError.clear();
        emit wifiShareChanged();
    };

    QStringList args{"dev", "wifi", "show-password"};
    if (!targetDev.isEmpty())
        args << "ifname" << targetDev;

    runQuery("nmcli", args, [this, targetConn, applyShare](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QVariantMap parsed = parseWifiShowPassword(res.stdoutText);
            const QString parsedSsid = parsed.value("ssid").toString();
            if (!parsedSsid.isEmpty()) {
                applyShare(parsedSsid, parsed.value("security").toString(), parsed.value("password").toString(), false);
                return;
            }
        }

        if (!targetConn.isEmpty()) {
            runQuery("nmcli",
                     {"-s", "-g",
                      "802-11-wireless.ssid,802-11-wireless-security.key-mgmt,802-11-wireless-security.psk,802-11-wireless.hidden",
                      "connection", "show", targetConn},
                     [this, applyShare](const SystemRunner::Result &fallbackRes) {
                         if (!fallbackRes.ok()) {
                             m_wifiShareLoading = false;
                             const QString detail = firstNonEmptyLine(fallbackRes.stderrText);
                             m_wifiShareError = detail.isEmpty() ? QStringLiteral("Unable to read Wi-Fi credentials") : detail;
                             emit wifiShareChanged();
                             return;
                         }
                         const QStringList lines = fallbackRes.stdoutText.split('\n');
                         const QString s = lines.value(0).trimmed();
                         const QString km = lines.value(1).trimmed();
                         const QString psk = lines.value(2).trimmed();
                         const bool hidden = lines.value(3).trimmed().compare("yes", Qt::CaseInsensitive) == 0;
                         applyShare(s, km, psk, hidden);
                     });
            return;
        }

        m_wifiShareLoading = false;
        const QString detail = firstNonEmptyLine(res.stderrText);
        m_wifiShareError = detail.isEmpty() ? QStringLiteral("Unable to read Wi-Fi credentials") : detail;
        emit wifiShareChanged();
    });
}

void Backend::copyWifiPassword() {
    if (m_wifiSharePassword.isEmpty())
        return;
    copyText(m_wifiSharePassword, QStringLiteral("wifiPasswordCopied"));
}

void Backend::clearWifiShare() {
    m_wifiShareLoading = false;
    m_wifiShareSsid.clear();
    m_wifiShareSecurity.clear();
    m_wifiSharePassword.clear();
    m_wifiShareQrUrl = QUrl();
    m_wifiShareError.clear();
    if (m_qrProvider)
        m_qrProvider->clear();
    emit wifiShareChanged();
}

// --- Bluetooth ---

void Backend::refreshBluetooth() {
    m_bluetoothAvailable = m_runner && m_runner->hasExecutable("bluetoothctl");
    if (!m_bluetoothAvailable) {
        emit bluetoothChanged();
        return;
    }

    runQuery("bluetoothctl", {"show"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        for (const QString &line : res.stdoutText.split('\n')) {
            const QString trimmed = line.trimmed();
            if (trimmed.startsWith("Name:"))
                m_bluetoothControllerName = trimmed.section(':', 1).trimmed();
            else if (trimmed.startsWith("Powered:"))
                m_bluetoothPowered = trimmed.section(':', 1).trimmed() == "yes";
            else if (trimmed.startsWith("Discoverable:"))
                m_bluetoothDiscoverable = trimmed.section(':', 1).trimmed() == "yes";
        }
        emit bluetoothChanged();
    });

    runQuery("bluetoothctl", {"devices", "Paired"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        m_pairedBt.clear();
        for (const QString &line : res.stdoutText.split('\n')) {
            if (!line.startsWith("Device "))
                continue;
            const QString rest = line.mid(7).trimmed();
            const QString addr = rest.section(' ', 0, 0);
            const QString name = rest.section(' ', 1).trimmed();
            if (!addr.isEmpty())
                m_pairedBt.insert(addr, name.isEmpty() ? addr : name);
        }
        rebuildBluetoothDevices();
    });

    runQuery("bluetoothctl", {"devices", "Connected"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        m_connectedBt.clear();
        for (const QString &line : res.stdoutText.split('\n')) {
            if (!line.startsWith("Device "))
                continue;
            const QString addr = line.mid(7).trimmed().section(' ', 0, 0);
            if (!addr.isEmpty())
                m_connectedBt.insert(addr);
        }
        rebuildBluetoothDevices();
    });

    runQuery("bluetoothctl", {"devices"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        m_allBt.clear();
        for (const QString &line : res.stdoutText.split('\n')) {
            if (!line.startsWith("Device "))
                continue;
            const QString rest = line.mid(7).trimmed();
            const QString addr = rest.section(' ', 0, 0);
            const QString name = rest.section(' ', 1).trimmed();
            if (!addr.isEmpty() && !name.isEmpty())
                m_allBt.insert(addr, name);
        }
        rebuildBluetoothDevices();
    });
}

void Backend::rebuildBluetoothDevices() {
    QVariantList pairedList;
    for (auto it = m_pairedBt.constBegin(); it != m_pairedBt.constEnd(); ++it) {
        QVariantMap dev;
        dev["address"] = it.key();
        dev["name"] = it.value().toString();
        dev["connected"] = m_connectedBt.contains(it.key());
        dev["paired"] = true;
        pairedList << dev;
    }
    std::sort(pairedList.begin(), pairedList.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        if (ma["connected"].toBool() != mb["connected"].toBool())
            return ma["connected"].toBool();
        return ma["name"].toString().compare(mb["name"].toString(), Qt::CaseInsensitive) < 0;
    });
    m_bluetoothDevices = pairedList;

    QVariantList discovered;
    for (auto it = m_allBt.constBegin(); it != m_allBt.constEnd(); ++it) {
        if (m_pairedBt.contains(it.key()))
            continue;
        const QString name = it.value().toString();
        // Skip unnamed BLE beacons whose name is just their dashed MAC address.
        QString dashedAddr = it.key();
        dashedAddr.replace(':', '-');
        if (name.compare(dashedAddr, Qt::CaseInsensitive) == 0)
            continue;
        QVariantMap dev;
        dev["address"] = it.key();
        dev["name"] = name;
        dev["connected"] = false;
        dev["paired"] = false;
        discovered << dev;
    }
    std::sort(discovered.begin(), discovered.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("name").toString().compare(b.toMap().value("name").toString(), Qt::CaseInsensitive) < 0;
    });
    m_discoveredBluetoothDevices = discovered;
    emit bluetoothChanged();
}

void Backend::setBluetoothPowered(bool enabled) {
    m_bluetoothPowered = enabled;
    emit bluetoothChanged();
    runAction("omarchy", {"bluetooth", "power", enabled ? "on" : "off"},
              enabled ? "bluetoothOn" : "bluetoothOff", "bluetooth");
}

void Backend::setBluetoothDiscoverable(bool enabled) {
    m_bluetoothDiscoverable = enabled;
    emit bluetoothChanged();
    runAction("bluetoothctl", {"discoverable", enabled ? "on" : "off"}, "saved", "bluetooth");
}

void Backend::scanBluetooth() {
    if (!m_runner || m_scanningBluetooth)
        return;
    m_scanningBluetooth = true;
    emit bluetoothChanged();
    runQuery("bluetoothctl", {"--timeout", "8", "scan", "on"},
             [this](const SystemRunner::Result &) {
                 m_scanningBluetooth = false;
                 emit bluetoothChanged();
                 refreshBluetooth();
             },
             12000);
}

void Backend::connectBluetoothDevice(const QString &address) {
    runAction("bluetoothctl", {"connect", address}, "bluetoothConnected", "bluetooth", 20000);
}

void Backend::disconnectBluetoothDevice(const QString &address) {
    runAction("bluetoothctl", {"disconnect", address}, "bluetoothDisconnected", "bluetooth");
}

void Backend::pairBluetoothDevice(const QString &address) {
    if (address.trimmed().isEmpty())
        return;
    QList<CommandStep> steps = {
        {"bluetoothctl", {"pair", address}, false},
        {"bluetoothctl", {"trust", address}, true},
        {"bluetoothctl", {"connect", address}, true},
    };
    runSequence(steps, "bluetoothPaired", "bluetooth", 25000);
}

void Backend::removeBluetoothDevice(const QString &address) {
    if (address.trimmed().isEmpty())
        return;
    runAction("bluetoothctl", {"remove", address}, "bluetoothRemoved", "bluetooth");
}
