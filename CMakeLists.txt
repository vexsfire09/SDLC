cmake_minimum_required(VERSION 3.16)

project(Dvoinik VERSION 0.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Подключаются только локальные модули без сетевых библиотек (REQ-SEC-001)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

add_executable(Dvoinik WIN32
    src/main.cpp
    src/core/Types.h
    src/core/FileEnumerator.h
    src/core/FileEnumerator.cpp
    src/core/HashService.h
    src/core/HashService.cpp
    src/core/HashCache.h
    src/core/HashCache.cpp
    src/core/DuplicateFinder.h
    src/core/DuplicateFinder.cpp
    src/core/ScanWorker.h
    src/core/ScanWorker.cpp
    src/core/AutoSelector.h
    src/core/AutoSelector.cpp
    src/core/Logger.h
    src/core/Logger.cpp
    src/core/ActionService.h
    src/core/ActionService.cpp
    src/core/CsvExporter.h
    src/core/CsvExporter.cpp
    src/core/SettingsStore.h
    src/core/SettingsStore.cpp
    src/platform/ITrashBackend.h
    src/platform/TrashAdapter.h
    src/platform/TrashAdapter.cpp
    src/platform/ShellAdapter.h
    src/platform/ShellAdapter.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
)

target_include_directories(Dvoinik PRIVATE src)

target_link_libraries(Dvoinik PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)
