#pragma once

#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>

namespace backend_detail {

inline QString readTrimmedFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll()).trimmed();
}

inline QString firstNonEmptyLine(const QString &text) {
    for (const QString &line : text.split('\n')) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty())
            return trimmed;
    }
    return {};
}

inline QStringList nonEmptyLines(const QString &text) {
    QStringList out;
    for (const QString &line : text.split('\n')) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty())
            out << trimmed;
    }
    return out;
}

inline bool isVideoFile(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == "mp4" || ext == "m4v" || ext == "mov" || ext == "webm" || ext == "mkv" || ext == "avi";
}

inline bool isWallpaperFile(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "gif" || ext == "bmp" || ext == "webp"
           || isVideoFile(path);
}

} // namespace backend_detail
