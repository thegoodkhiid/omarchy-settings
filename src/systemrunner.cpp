#include "systemrunner.h"

#include <QEventLoopLocker>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <memory>

ProcessSystemRunner::ProcessSystemRunner(QObject *parent) : SystemRunner(parent) {}

ProcessSystemRunner::~ProcessSystemRunner() = default;

bool ProcessSystemRunner::hasExecutable(const QString &program) const {
    return !QStandardPaths::findExecutable(program).isEmpty();
}

bool ProcessSystemRunner::launchDetached(const QString &program, const QStringList &args) {
    return QProcess::startDetached(program, args);
}

void ProcessSystemRunner::run(const QString &program, const QStringList &args, Callback callback,
                              int timeoutMs, bool keepAlive) {
    runWithInput(program, args, {}, std::move(callback), timeoutMs, keepAlive);
}

void ProcessSystemRunner::runWithInput(const QString &program, const QStringList &args, const QByteArray &stdinData,
                                       Callback callback, int timeoutMs, bool keepAlive) {
    // Keep the process alive independently of the window when a write command
    // is in flight so closing the app mid-apply never leaves a half-applied state.
    auto *process = new QProcess(keepAlive ? nullptr : this);
    auto locker = keepAlive ? std::make_shared<QEventLoopLocker>() : std::shared_ptr<QEventLoopLocker>();
    auto finished = std::make_shared<bool>(false);
    auto timedOut = std::make_shared<bool>(false);
    auto *timer = new QTimer(process);
    timer->setSingleShot(true);
    timer->setInterval(timeoutMs);

    QPointer<QObject> guard(this);
    auto complete = [process, timer, locker, finished, timedOut, callback = std::move(callback), guard](
                        bool started, int exitCode, QProcess::ExitStatus status) mutable {
        if (*finished)
            return;
        *finished = true;
        timer->stop();
        Result result;
        result.started = started;
        result.timedOut = *timedOut;
        result.exitCode = (status == QProcess::NormalExit) ? exitCode : -1;
        result.stdoutText = QString::fromUtf8(process->readAllStandardOutput());
        result.stderrText = QString::fromUtf8(process->readAllStandardError());
        process->deleteLater();
        if (guard && callback)
            callback(result);
    };

    connect(timer, &QTimer::timeout, process, [process, timedOut]() {
        *timedOut = true;
        process->kill();
    });

    connect(process, &QProcess::errorOccurred, process,
            [complete](QProcess::ProcessError error) mutable {
                if (error == QProcess::FailedToStart)
                    complete(false, -1, QProcess::CrashExit);
            });

    connect(process, &QProcess::finished, process,
            [complete](int exitCode, QProcess::ExitStatus status) mutable {
                complete(true, exitCode, status);
            });

    if (!stdinData.isEmpty()) {
        connect(process, &QProcess::started, process, [process, stdinData]() {
            process->write(stdinData);
            process->closeWriteChannel();
        });
    }

    timer->start();
    process->start(program, args);
}
