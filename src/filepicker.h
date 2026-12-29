#pragma once

#include <QObject>
#include <QString>
#include <functional>

// Abstract file picker so tests can inject a fake and production uses
// xdg-desktop-portal over D-Bus without falling back to Qt's non-native dialog.
class FilePicker : public QObject {
    Q_OBJECT

public:
    using Callback = std::function<void(const QString &path, const QString &error)>;

    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    ~FilePicker() override = default;

    virtual void openImage(const QString &title, Callback callback) = 0;
};
