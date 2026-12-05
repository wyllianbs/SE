cmake_minimum_required(VERSION 3.16)

project(slayer-editor VERSION 1.0.1 LANGUAGES CXX)

# Sem tipo de build (cmake -S . -B build), o binário sairia sem otimização.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)

find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Widgets Network LinguistTools)
find_package(qtermwidget6 REQUIRED)

# Fontes do app (sem o main.cpp): o executável e o tst_mainwindow.
set(APP_SOURCES
    src/MainWindow.cpp src/MainWindow.h
    src/CodeEditor.cpp src/CodeEditor.h
    src/SyntaxHighlighter.cpp src/SyntaxHighlighter.h
    src/Language.cpp src/Language.h
    src/Theme.cpp src/Theme.h
    src/TerminalDock.cpp src/TerminalDock.h
    src/FindBar.cpp src/FindBar.h
    src/Icons.cpp src/Icons.h
    src/ToolbarDialog.cpp src/ToolbarDialog.h
    src/NewFileDialog.cpp src/NewFileDialog.h
    src/ThemeEditor.cpp src/ThemeEditor.h
    src/DapClient.cpp src/DapClient.h
    src/DebugSession.cpp src/DebugSession.h
    src/DebugPanel.cpp src/DebugPanel.h
    src/HelpDialog.cpp src/HelpDialog.h
    src/LspClient.cpp src/LspClient.h
    src/LspManager.cpp src/LspManager.h
    src/Folding.cpp src/Folding.h
    src/Document.cpp src/Document.h
    src/ViewSpace.cpp src/ViewSpace.h
    src/Settings.cpp src/Settings.h
    src/SettingsDialog.cpp src/SettingsDialog.h
    src/PreviewServer.cpp src/PreviewServer.h
    src/Project.cpp src/Project.h
    src/ProjectPanel.cpp src/ProjectPanel.h
    src/ProjectSearch.cpp src/ProjectSearch.h
    src/QuickOpen.cpp src/QuickOpen.h
)

add_executable(slayer-editor src/main.cpp ${APP_SOURCES} resources/resources.qrc)

target_compile_definitions(slayer-editor PRIVATE
    SLAYER_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(slayer-editor PRIVATE Qt6::Widgets Qt6::Network qtermwidget6)

# Ganchos SLAYER_DEBUG_* (capturas de tela/automação). Desligados no pacote Debian.
option(SLAYER_DEBUG_HOOKS "Enable the SLAYER_DEBUG_* screenshot/automation hooks" ON)
if(SLAYER_DEBUG_HOOKS)
    target_compile_definitions(slayer-editor PRIVATE SLAYER_DEBUG_HOOKS)
endif()

# Traduções: os .qm vão embutidos no binário, em :/i18n.
qt_add_translations(slayer-editor
    TS_FILES translations/slayer-editor_pt_BR.ts
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -locations none -no-obsolete)

install(TARGETS slayer-editor RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/io.github.wyllianbs.SlayerEditor.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/io.github.wyllianbs.SlayerEditor.metainfo.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES data/slayer-editor.1
        DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
foreach(size 16 22 24 32 48 64 128 256 512)
    install(FILES resources/icons/hicolor/${size}.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
            RENAME io.github.wyllianbs.SlayerEditor.png)
endforeach()

# Testes (ctest). Desligue com -DBUILD_TESTING=OFF.
option(BUILD_TESTING "Build the unit tests" ON)
if(BUILD_TESTING)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test Gui)
    add_executable(tst_folding tests/tst_folding.cpp src/Folding.cpp)
    target_link_libraries(tst_folding PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME folding COMMAND tst_folding)
    add_executable(tst_project tests/tst_project.cpp src/Project.cpp)
    target_link_libraries(tst_project PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME project COMMAND tst_project)
    find_package(Qt6 REQUIRED COMPONENTS Network)
    add_executable(tst_preview tests/tst_preview.cpp src/PreviewServer.cpp)
    target_link_libraries(tst_preview PRIVATE Qt6::Network Qt6::Test)
    add_test(NAME preview COMMAND tst_preview)
    add_executable(tst_mainwindow tests/tst_mainwindow.cpp ${APP_SOURCES} resources/resources.qrc)
    target_compile_definitions(tst_mainwindow PRIVATE SLAYER_VERSION="${PROJECT_VERSION}")
    target_link_libraries(tst_mainwindow PRIVATE Qt6::Widgets Qt6::Network Qt6::Test qtermwidget6)
    add_test(NAME mainwindow COMMAND tst_mainwindow)
    add_executable(tst_document tests/tst_document.cpp src/Document.cpp src/Folding.cpp
                   src/SyntaxHighlighter.cpp src/Language.cpp src/Theme.cpp)
    target_link_libraries(tst_document PRIVATE Qt6::Widgets Qt6::Test)
    add_test(NAME document COMMAND tst_document)
    add_executable(tst_lsp tests/tst_lsp.cpp src/Document.cpp src/Folding.cpp src/SyntaxHighlighter.cpp
                   src/Language.cpp src/Theme.cpp src/Settings.cpp src/LspManager.cpp src/LspClient.cpp)
    target_link_libraries(tst_lsp PRIVATE Qt6::Widgets Qt6::Test)
    add_test(NAME lsp COMMAND tst_lsp)
    add_executable(tst_help tests/tst_help.cpp src/HelpDialog.cpp src/Icons.cpp resources/resources.qrc)
    target_link_libraries(tst_help PRIVATE Qt6::Widgets Qt6::Test)
    add_test(NAME help COMMAND tst_help)
    add_executable(tst_highlight tests/tst_highlight.cpp src/SyntaxHighlighter.cpp src/Language.cpp src/Theme.cpp)
    target_link_libraries(tst_highlight PRIVATE Qt6::Gui Qt6::Test)
    add_test(NAME highlight COMMAND tst_highlight)
    add_executable(tst_themes tests/tst_themes.cpp src/Theme.cpp)
    target_link_libraries(tst_themes PRIVATE Qt6::Gui Qt6::Test)
    add_test(NAME themes COMMAND tst_themes)
    add_executable(tst_languages tests/tst_languages.cpp src/Language.cpp src/Settings.cpp src/LspManager.cpp
                   src/LspClient.cpp src/Document.cpp src/Folding.cpp src/SyntaxHighlighter.cpp src/Theme.cpp)
    target_link_libraries(tst_languages PRIVATE Qt6::Widgets Qt6::Test)
    add_test(NAME languages COMMAND tst_languages)
    add_executable(tst_settings tests/tst_settings.cpp src/SettingsDialog.cpp src/TerminalDock.cpp src/ThemeEditor.cpp src/Settings.cpp
                   src/LspManager.cpp src/LspClient.cpp src/Language.cpp src/Theme.cpp src/Icons.cpp
                   src/SyntaxHighlighter.cpp src/Document.cpp src/Folding.cpp resources/resources.qrc)
    target_link_libraries(tst_settings PRIVATE Qt6::Widgets Qt6::Test qtermwidget6)
    add_test(NAME settings COMMAND tst_settings)
    add_executable(tst_viewspace tests/tst_viewspace.cpp src/ViewSpace.cpp src/CodeEditor.cpp src/Document.cpp
                   src/Folding.cpp src/SyntaxHighlighter.cpp src/Language.cpp src/Theme.cpp src/Icons.cpp
                   resources/resources.qrc)
    target_link_libraries(tst_viewspace PRIVATE Qt6::Widgets Qt6::Test)
    add_test(NAME viewspace COMMAND tst_viewspace)
    # Benchmark (não é teste do ctest): bench_editor arquivo... — calibra o modo desempenho.
    add_executable(bench_editor tests/bench_editor.cpp src/CodeEditor.cpp src/Document.cpp src/Folding.cpp
                   src/SyntaxHighlighter.cpp src/Language.cpp src/Theme.cpp src/Icons.cpp resources/resources.qrc)
    target_link_libraries(bench_editor PRIVATE Qt6::Widgets Qt6::Test)
    add_executable(tst_debug tests/tst_debug.cpp src/DebugSession.cpp src/DapClient.cpp src/LspClient.cpp
                   src/TerminalDock.cpp src/Theme.cpp src/Icons.cpp src/Settings.cpp src/LspManager.cpp
                   src/Document.cpp src/Folding.cpp src/SyntaxHighlighter.cpp src/Language.cpp
                   resources/resources.qrc)
    target_link_libraries(tst_debug PRIVATE Qt6::Widgets Qt6::Test qtermwidget6)
    add_test(NAME debug COMMAND tst_debug)
endif()
