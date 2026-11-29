#include "ui/MainWindow.h"

#include <QCheckBox>
#include <QFileDialog>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QThread>
#include <QTreeWidget>
#include <QVBoxLayout>
#include "core/ScanWorker.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent) {
    setWindowTitle("Двойник — поиск дубликатов файлов");
    setMinimumSize(960, 600);
    resize(1040, 660);

    qRegisterMetaType<FileEntry>();
    qRegisterMetaType<DuplicateGroup>();
    qRegisterMetaType<QVector<DuplicateGroup>>();
    qRegisterMetaType<ScanOptions>();

    // Инициализация единственного фонового потока (ADR-0003)
    m_workerThread = new QThread(this);
    m_worker = new ScanWorker();
    m_worker->moveToThread(m_workerThread);

    connect(this, &MainWindow::requestStartScan,
            m_worker, &ScanWorker::startScan, Qt::QueuedConnection);
    connect(m_worker, &ScanWorker::progressUpdated,
            this, &MainWindow::onProgressUpdated, Qt::QueuedConnection);
    connect(m_worker, &ScanWorker::scanFinished,
            this, &MainWindow::onScanFinished, Qt::QueuedConnection);
    connect(m_worker, &ScanWorker::scanCancelled,
            this, &MainWindow::onScanCancelled, Qt::QueuedConnection);
    connect(m_workerThread, &QThread::finished,
            m_worker, &QObject::deleteLater);

    m_workerThread->start();

    // Центральная компоновка: левая панель навигации и рабочая область (REQ-INT-001)
    QWidget *central = new QWidget(this);
    QHBoxLayout *rootLayout = new QHBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    QFrame *sidebar = new QFrame(central);
    sidebar->setFixedWidth(220);
    sidebar->setStyleSheet(
        "QFrame { background-color: #f3f4f6; border-right: 1px solid #d1d5db; }"
        "QListWidget { background: transparent; border: none; font-size: 14px; }"
        "QListWidget::item { padding: 10px 14px; border-radius: 6px; margin: 2px 8px; }"
        "QListWidget::item:selected { background-color: #2563eb; color: white; font-weight: bold; }");

    QVBoxLayout *sideLayout = new QVBoxLayout(sidebar);
    QLabel *appTitle = new QLabel("Двойник", sidebar);
    appTitle->setStyleSheet("font-size: 18px; font-weight: bold; padding: 12px 10px 6px 10px; border: none;");
    sideLayout->addWidget(appTitle);

    m_navList = new QListWidget(sidebar);
    m_navList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_navList->addItem("Поиск дублей");
    m_navList->addItem("Сравнение папок");
    m_navList->addItem("Настройки");
    m_navList->setCurrentRow(0);
    sideLayout->addWidget(m_navList, 1);

    QLabel *versionLabel = new QLabel("Версия 0.1 (Итерация 1)", sidebar);
    versionLabel->setStyleSheet("color: #6b7280; font-size: 12px; padding: 8px 10px; border: none;");
    sideLayout->addWidget(versionLabel);

    // Стек экранов раздела «Поиск дублей»: Поиск -> Сканирование -> Результаты
    m_searchFlowStack = new QStackedWidget(central);
    m_searchFlowStack->addWidget(createSearchPage());
    m_searchFlowStack->addWidget(createScanPage());
    m_searchFlowStack->addWidget(createResultsPage());

    m_mainStack = new QStackedWidget(central);
    m_mainStack->addWidget(m_searchFlowStack);
    m_mainStack->addWidget(createComparePlaceholderPage());
    m_mainStack->addWidget(createSettingsPlaceholderPage());

    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(m_mainStack, 1);
    setCentralWidget(central);

    connect(m_navList, &QListWidget::currentRowChanged,
            this, &MainWindow::onNavigationChanged);
}

MainWindow::~MainWindow() {
    if (m_worker) {
        m_worker->cancel();
    }
    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait(3000);
    }
}

QWidget *MainWindow::createSearchPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(14);

    QLabel *title = new QLabel("Поиск дубликатов файлов", page);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");
    layout->addWidget(title);

    QGroupBox *foldersBox = new QGroupBox("Папки для поиска (REQ-FUNC-001)", page);
    QVBoxLayout *foldersLayout = new QVBoxLayout(foldersBox);

    m_foldersList = new QListWidget(foldersBox);
    foldersLayout->addWidget(m_foldersList);

    QHBoxLayout *folderBtns = new QHBoxLayout();
    QPushButton *addBtn = new QPushButton("Добавить папку...", foldersBox);
    QPushButton *removeBtn = new QPushButton("Убрать выбранную", foldersBox);
    folderBtns->addWidget(addBtn);
    folderBtns->addWidget(removeBtn);
    folderBtns->addStretch();
    foldersLayout->addLayout(folderBtns);
    layout->addWidget(foldersBox, 1);

    QGroupBox *optsBox = new QGroupBox("Параметры обхода", page);
    QHBoxLayout *optsLayout = new QHBoxLayout(optsBox);
    m_subfoldersCheck = new QCheckBox("Включая вложенные подпапки (REQ-FUNC-002)", optsBox);
    m_subfoldersCheck->setChecked(true);
    m_hiddenCheck = new QCheckBox("Учитывать скрытые файлы", optsBox);
    optsLayout->addWidget(m_subfoldersCheck);
    optsLayout->addWidget(m_hiddenCheck);
    optsLayout->addStretch();
    layout->addWidget(optsBox);

    QHBoxLayout *bottomBar = new QHBoxLayout();
    bottomBar->addStretch();
    m_startBtn = new QPushButton("Найти дубликаты", page);
    m_startBtn->setMinimumHeight(38);
    m_startBtn->setMinimumWidth(190);
    m_startBtn->setStyleSheet(
        "QPushButton { background-color: #2563eb; color: white; font-weight: bold; "
        "padding: 8px 18px; border-radius: 6px; }");
    bottomBar->addWidget(m_startBtn);
    layout->addLayout(bottomBar);

    connect(addBtn, &QPushButton::clicked, this, &MainWindow::onAddFolder);
    connect(removeBtn, &QPushButton::clicked, this, &MainWindow::onRemoveFolder);
    connect(m_startBtn, &QPushButton::clicked, this, &MainWindow::onStartScan);

    return page;
}

QWidget *MainWindow::createScanPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(14);

    QLabel *title = new QLabel("Выполнение сканирования", page);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");
    layout->addWidget(title);

    m_stageLabel = new QLabel("Этап 1 из 3: подготовка", page);
    m_stageLabel->setStyleSheet("font-size: 14px; font-weight: bold;");
    layout->addWidget(m_stageLabel);

    m_progressBar = new QProgressBar(page);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    layout->addWidget(m_progressBar);

    m_checkedCountLabel = new QLabel("Обработано объектов: 0", page);
    layout->addWidget(m_checkedCountLabel);

    m_currentFileLabel = new QLabel("Текущий файл: —", page);
    m_currentFileLabel->setWordWrap(true);
    m_currentFileLabel->setStyleSheet("color: #4b5563;");
    layout->addWidget(m_currentFileLabel);

    layout->addStretch();

    QHBoxLayout *controls = new QHBoxLayout();
    controls->addStretch();
    m_pauseBtn = new QPushButton("Пауза", page);
    m_cancelBtn = new QPushButton("Отмена", page);
    controls->addWidget(m_pauseBtn);
    controls->addWidget(m_cancelBtn);
    layout->addLayout(controls);

    connect(m_pauseBtn, &QPushButton::clicked, this, &MainWindow::onTogglePause);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::onCancelScan);

    return page;
}

QWidget *MainWindow::createResultsPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(12);

    QHBoxLayout *topBar = new QHBoxLayout();
    QLabel *title = new QLabel("Результаты поиска дубликатов", page);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");
    QPushButton *newSearchBtn = new QPushButton("Новый поиск", page);
    topBar->addWidget(title);
    topBar->addStretch();
    topBar->addWidget(newSearchBtn);
    layout->addLayout(topBar);

    m_summaryLabel = new QLabel("Групп не найдено", page);
    m_summaryLabel->setStyleSheet("font-size: 14px; color: #1f2937;");
    layout->addWidget(m_summaryLabel);

    m_resultsTree = new QTreeWidget(page);
    m_resultsTree->setColumnCount(3);
    m_resultsTree->setHeaderLabels({"Группа / Путь к файлу", "Размер", "Дата изменения"});
    m_resultsTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_resultsTree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_resultsTree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    layout->addWidget(m_resultsTree, 1);

    connect(newSearchBtn, &QPushButton::clicked, this, &MainWindow::onNewSearch);
    return page;
}

QWidget *MainWindow::createComparePlaceholderPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 24);
    QLabel *title = new QLabel("Сравнение двух папок", page);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");
    QLabel *hint = new QLabel(
        "Раздел запланирован к реализации в итерации 6 на общем ядре трёхэтапного поиска (plan-v2).",
        page);
    hint->setWordWrap(true);
    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addStretch();
    return page;
}

QWidget *MainWindow::createSettingsPlaceholderPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 24);
    QLabel *title = new QLabel("Настройки приложения", page);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");
    QLabel *hint = new QLabel(
        "Выбор алгоритма SHA-256 / MD5, кэш хэшей cache.bin и защищённые папки "
        "реализуются в итерациях 4–5 согласно согласованному плану (plan-v2).",
        page);
    hint->setWordWrap(true);
    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addStretch();
    return page;
}

void MainWindow::onNavigationChanged(int row) {
    if (row >= 0 && row < m_mainStack->count()) {
        m_mainStack->setCurrentIndex(row);
    }
}

void MainWindow::onAddFolder() {
    const QString dir = QFileDialog::getExistingDirectory(
        this, "Выберите папку для поиска дубликатов");
    if (dir.isEmpty()) {
        return;
    }
    const QString nativeDir = QDir::toNativeSeparators(dir);
    for (int i = 0; i < m_foldersList->count(); ++i) {
        if (m_foldersList->item(i)->text().compare(nativeDir, Qt::CaseInsensitive) == 0) {
            return;
        }
    }
    m_foldersList->addItem(nativeDir);
}

void MainWindow::onRemoveFolder() {
    delete m_foldersList->takeItem(m_foldersList->currentRow());
}

void MainWindow::onStartScan() {
    if (m_isScanning) {
        return;
    }
    if (m_foldersList->count() == 0) {
        QMessageBox::warning(this, "Не выбраны папки",
                             "Добавьте хотя бы одну папку для запуска поиска дубликатов.");
        return;
    }

    ScanOptions opts;
    for (int i = 0; i < m_foldersList->count(); ++i) {
        opts.rootFolders.append(m_foldersList->item(i)->text());
    }
    opts.includeSubfolders = m_subfoldersCheck->isChecked();
    opts.includeHidden = m_hiddenCheck->isChecked();

    m_isScanning = true;
    m_pauseBtn->setText("Пауза");
    m_progressBar->setValue(0);
    m_stageLabel->setText("Этап 1 из 3: обход каталогов и группировка по размеру");
    m_currentFileLabel->setText("Текущий файл: —");
    m_checkedCountLabel->setText("Обработано объектов: 0");

    m_searchFlowStack->setCurrentIndex(1);
    emit requestStartScan(opts);
}

void MainWindow::onTogglePause() {
    if (!m_isScanning || !m_worker) {
        return;
    }
    const bool nextPaused = !m_worker->isPaused();
    m_worker->setPaused(nextPaused);
    m_pauseBtn->setText(nextPaused ? "Продолжить" : "Пауза");
    if (nextPaused) {
        m_stageLabel->setText("Статус: Пауза (чтение диска приостановлено)");
    }
}

void MainWindow::onCancelScan() {
    if (m_isScanning && m_worker) {
        m_worker->cancel();
    }
}

void MainWindow::onProgressUpdated(int stage, int percent,
                                   const QString &currentPath, int checkedCount) {
    QString stageTitle;
    if (stage == 1) {
        stageTitle = "Этап 1 из 3: группировка по точному размеру";
    } else if (stage == 2) {
        stageTitle = "Этап 2 из 3: расчёт частичного хэша первых 64 КБ";
    } else {
        stageTitle = "Этап 3 из 3: расчёт полного хэша (SHA-256)";
    }
    if (!m_worker->isPaused()) {
        m_stageLabel->setText(stageTitle);
    }
    m_progressBar->setValue(percent);
    m_currentFileLabel->setText("Текущий файл: " + currentPath);
    m_checkedCountLabel->setText(QString("Обработано объектов: %1").arg(checkedCount));
}

void MainWindow::onScanFinished(const QVector<DuplicateGroup> &groups,
                                const QStringList &skippedFiles) {
    m_isScanning = false;
    m_resultsTree->clear();

    if (groups.isEmpty()) {
        QMessageBox::information(this, "Результат поиска",
                                 "Дубликаты в выбранных папках не найдены.");
        m_searchFlowStack->setCurrentIndex(0);
        return;
    }

    qint64 totalReclaim = 0;
    int totalExtraCopies = 0;

    for (int g = 0; g < groups.size(); ++g) {
        const DuplicateGroup &grp = groups[g];
        totalReclaim += grp.reclaimableBytes();
        totalExtraCopies += (grp.files.size() - 1);

        QTreeWidgetItem *groupItem = new QTreeWidgetItem(m_resultsTree);
        groupItem->setText(0, QString("Группа %1 (%2 файла, можно освободить %3)")
                                  .arg(g + 1)
                                  .arg(grp.files.size())
                                  .arg(formatSize(grp.reclaimableBytes())));
        groupItem->setText(1, formatSize(grp.fileSize));

        for (const FileEntry &fe : grp.files) {
            QTreeWidgetItem *fileItem = new QTreeWidgetItem(groupItem);
            fileItem->setText(0, fe.path);
            fileItem->setText(1, formatSize(fe.size));
            fileItem->setText(2, fe.modified.toString("dd.MM.yyyy HH:mm"));
        }
        groupItem->setExpanded(true);
    }

    m_summaryLabel->setText(
        QString("Найдено групп: %1 | Лишних копий: %2 | Можно освободить: %3 | Пропущено файлов: %4")
            .arg(groups.size())
            .arg(totalExtraCopies)
            .arg(formatSize(totalReclaim))
            .arg(skippedFiles.size()));

    m_searchFlowStack->setCurrentIndex(2);
}

void MainWindow::onScanCancelled() {
    m_isScanning = false;
    m_searchFlowStack->setCurrentIndex(0);
}

void MainWindow::onNewSearch() {
    m_searchFlowStack->setCurrentIndex(0);
}

QString MainWindow::formatSize(qint64 bytes) {
    if (bytes < 1024) {
        return QString("%1 Б").arg(bytes);
    }
    if (bytes < 1024 * 1024) {
        return QString("%1 КБ").arg(bytes / 1024.0, 0, 'f', 1);
    }
    if (bytes < 1024LL * 1024LL * 1024LL) {
        return QString("%1 МБ").arg(bytes / (1024.0 * 1024.0), 0, 'f', 2);
    }
    return QString("%1 ГБ").arg(bytes / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
}
