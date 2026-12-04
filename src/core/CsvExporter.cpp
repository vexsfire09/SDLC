#include "core/CsvExporter.h"

#include <QFile>
#include <QTextStream>

static QString escapeCsvField(const QString &value) {
    QString escaped = value;
    escaped.replace('"', "\"\"");
    if (escaped.contains(';') || escaped.contains('"') || escaped.contains('\n')) {
        return "\"" + escaped + "\"";
    }
    return escaped;
}

bool CsvExporter::exportGroups(const QString &filePath,
                               const QVector<DuplicateGroup> &groups) {
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }

    // Метка UTF-8 BOM для корректного открытия русских путей в табличных редакторах
    file.write("\xEF\xBB\xBF", 3);

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << "Номер группы;Путь к файлу;Размер (байт);Дата изменения;Хэш;Отмечен\r\n";

    for (int g = 0; g < groups.size(); ++g) {
        const DuplicateGroup &group = groups[g];
        for (const FileEntry &entry : group.files) {
            out << (g + 1) << ";"
                << escapeCsvField(entry.path) << ";"
                << entry.size << ";"
                << entry.modified.toString("dd.MM.yyyy HH:mm:ss") << ";"
                << QString::fromLatin1(group.fullHash) << ";"
                << (entry.checked ? "Да" : "Нет") << "\r\n";
        }
    }
    return true;
}
