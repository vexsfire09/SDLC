#pragma once

#include <QByteArray>
#include <QString>

class QAtomicInt;

// Расчёт частичного (64 КБ) и полного хэша содержимого файла (SHA-256 / MD5)
class HashService {
public:
    static constexpr qint64 PartialBytes = 64 * 1024;
    static constexpr qint64 BlockBytes = 1024 * 1024;

    static QByteArray computePartialHash(const QString &path, bool useMd5, bool &ok);
    static QByteArray computeFullHash(const QString &path,
                                      bool useMd5,
                                      QAtomicInt *pausedFlag,
                                      QAtomicInt *cancelledFlag,
                                      bool &ok);
};
