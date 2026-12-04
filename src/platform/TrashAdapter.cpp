#include "platform/TrashAdapter.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

bool TrashAdapter::isTrashSupportedOnVolume(const QString &filePath) const {
#ifdef Q_OS_WIN
    const QString absPath = QDir::toNativeSeparators(QFileInfo(filePath).absoluteFilePath());
    if (absPath.length() >= 3 && absPath[1] == ':' && absPath[2] == '\\') {
        const QString root = absPath.left(3);
        const UINT driveType = GetDriveTypeW(reinterpret_cast<LPCWSTR>(root.utf16()));
        return driveType == DRIVE_FIXED;
    }
    return false;
#else
    Q_UNUSED(filePath);
    return true;
#endif
}

bool TrashAdapter::moveToTrash(const QString &filePath, QString &pathInTrash) {
    QFile file(filePath);
    if (!file.exists()) {
        return false;
    }
    const bool ok = file.moveToTrash();
    if (ok) {
        pathInTrash = file.fileName();
    }
    return ok;
}
