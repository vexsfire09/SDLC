#include "core/HashService.h"

#include <QAtomicInt>
#include <QCryptographicHash>
#include <QFile>
#include <QThread>

QByteArray HashService::computePartialHash(const QString &path, bool useMd5, bool &ok) {
    ok = false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }

    const QByteArray chunk = file.read(PartialBytes);
    if (chunk.isEmpty() && file.size() > 0) {
        return QByteArray();
    }

    QCryptographicHash::Algorithm alg = useMd5
        ? QCryptographicHash::Md5
        : QCryptographicHash::Sha256;
    QCryptographicHash hasher(alg);
    hasher.addData(chunk);
    ok = true;
    return hasher.result().toHex();
}

QByteArray HashService::computeFullHash(const QString &path,
                                        bool useMd5,
                                        QAtomicInt *pausedFlag,
                                        QAtomicInt *cancelledFlag,
                                        bool &ok) {
    ok = false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }

    QCryptographicHash::Algorithm alg = useMd5
        ? QCryptographicHash::Md5
        : QCryptographicHash::Sha256;
    QCryptographicHash hasher(alg);

    QByteArray buffer;
    buffer.resize(static_cast<qsizetype>(BlockBytes));

    while (!file.atEnd()) {
        if (cancelledFlag && cancelledFlag->loadAcquire() != 0) {
            return QByteArray();
        }
        while (pausedFlag && pausedFlag->loadAcquire() != 0) {
            if (cancelledFlag && cancelledFlag->loadAcquire() != 0) {
                return QByteArray();
            }
            QThread::msleep(100);
        }

        const qint64 bytesRead = file.read(buffer.data(), BlockBytes);
        if (bytesRead < 0) {
            return QByteArray();
        }
        if (bytesRead == 0) {
            break;
        }
        hasher.addData(QByteArrayView(buffer.constData(), static_cast<qsizetype>(bytesRead)));
    }

    ok = true;
    return hasher.result().toHex();
}
