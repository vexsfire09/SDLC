#include "platform/ShellAdapter.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QUrl>

bool ShellAdapter::openWithDefaultApp(const QString &filePath) {
    if (!QFileInfo::exists(filePath)) {
        return false;
    }
    return QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
}

bool ShellAdapter::revealInExplorer(const QString &filePath) {
    if (!QFileInfo::exists(filePath)) {
        return false;
    }
#ifdef Q_OS_WIN
    const QString nativePath = QDir::toNativeSeparators(QFileInfo(filePath).absoluteFilePath());
    return QProcess::startDetached("explorer.exe", {"/select," + nativePath});
#else
    return QDesktopServices::openUrl(
        QUrl::fromLocalFile(QFileInfo(filePath).absolutePath()));
#endif
}
