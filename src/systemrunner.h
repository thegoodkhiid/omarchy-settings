#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

// Asynchronous interface for invoking system tools (omarchy, nmcli, pactl,
// bluetoothctl, hyprctl, etc.). Swapping this in tests keeps unit and UI tests
// fast, deterministic, and isolated from the host machine's settings.
class SystemRunner : public QObject {
    Q_OBJECT

public:
    struct Result {
        int exitCode = -1;
        QString stdoutText;
        QString stderrText;
        bool started = false;
        bool timedOut = false;

        bool ok() const { return started && !timedOut && exitCode == 0; }
    };

    using Callback = std::function<void(const Result &)>;

    explicit SystemRunner(QObject *parent = nullptr) : QObject(parent) {}
    ~SystemRunner() override = default;

    // Runs `program` with `args` off the GUI thread and delivers the result on
    // the caller's thread. Set `keepAlive` for mutating actions that should
    // finish even if the user closes the window right after clicking.
    virtual void run(const QString &program, const QStringList &args, Callback callback,
                     int timeoutMs = 15000, bool keepAlive = false) = 0;

    // Runs `program` and writes `stdinData` to its standard input pipe before
    // closing stdin (used for sensitive inputs like chpasswd without argv exposure).
    virtual void runWithInput(const QString &program, const QStringList &args, const QByteArray &stdinData,
                              Callback callback, int timeoutMs = 30000, bool keepAlive = true) = 0;

    virtual bool hasExecutable(const QString &program) const = 0;
    virtual bool launchDetached(const QString &program, const QStringList &args) = 0;
};

// Production runner backed by asynchronous QProcess instances.
class ProcessSystemRunner : public SystemRunner {
    Q_OBJECT

public:
    explicit ProcessSystemRunner(QObject *parent = nullptr);
    ~ProcessSystemRunner() override;

    void run(const QString &program, const QStringList &args, Callback callback,
             int timeoutMs = 15000, bool keepAlive = false) override;
    void runWithInput(const QString &program, const QStringList &args, const QByteArray &stdinData,
                      Callback callback, int timeoutMs = 30000, bool keepAlive = true) override;
    bool hasExecutable(const QString &program) const override;
    bool launchDetached(const QString &program, const QStringList &args) override;
};
