#pragma once

#include <QString>

// Платформенный адаптер оболочки Проводника Windows (REQ-FUNC-012, REQ-FUNC-013)
class ShellAdapter {
public:
    static bool openWithDefaultApp(const QString &filePath);
    static bool revealInExplorer(const QString &filePath);
};
