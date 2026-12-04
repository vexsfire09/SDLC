#include "core/AutoSelector.h"

int AutoSelector::applyRule(QVector<DuplicateGroup> &groups, AutoSelectRule rule) {
    int markedCount = 0;

    for (DuplicateGroup &group : groups) {
        if (group.files.size() < 2) {
            continue;
        }

        // Если в группе уже есть файл из защищённой папки, он остаётся эталоном (BR-02)
        int keepIndex = -1;
        for (int i = 0; i < group.files.size(); ++i) {
            if (group.files[i].isProtected) {
                keepIndex = i;
                break;
            }
        }

        if (keepIndex < 0) {
            keepIndex = 0;
            for (int i = 1; i < group.files.size(); ++i) {
                const FileEntry &cur = group.files[i];
                const FileEntry &best = group.files[keepIndex];
                if (rule == AutoSelectRule::KeepNewest && cur.modified > best.modified) {
                    keepIndex = i;
                } else if (rule == AutoSelectRule::KeepOldest && cur.modified < best.modified) {
                    keepIndex = i;
                } else if (rule == AutoSelectRule::KeepShortestPath
                           && cur.path.length() < best.path.length()) {
                    keepIndex = i;
                }
            }
        }

        // Гарантируется сохранение минимум одной копии в каждой группе (BR-01)
        for (int i = 0; i < group.files.size(); ++i) {
            if (i == keepIndex || group.files[i].isProtected) {
                group.files[i].checked = false;
            } else {
                group.files[i].checked = true;
                ++markedCount;
            }
        }
    }

    return markedCount;
}

void AutoSelector::clearSelection(QVector<DuplicateGroup> &groups) {
    for (DuplicateGroup &group : groups) {
        for (FileEntry &entry : group.files) {
            entry.checked = false;
        }
    }
}
