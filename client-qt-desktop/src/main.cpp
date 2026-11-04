#include <QApplication>
#include <QIcon>
#include <QThread>
#include "ui/MainWindow.h"
#include "application/ApplicationContext.h"
#include "core/utils/MemoryMonitor.h"
#include "utils/Logger.hpp"
#include <iostream>

#if 1
#include <Windows.h>
#include <cstdio>
static void setupDebugConsole() {
    if (!AllocConsole()) return;
    FILE* dummy;
    freopen_s(&dummy, "CONOUT$", "w", stdout);
    freopen_s(&dummy, "CONOUT$", "w", stderr);
    freopen_s(&dummy, "CONIN$",  "r", stdin);
    std::cout.clear();
    std::cerr.clear();
    std::cin.clear();
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& msg) {
        fputs(msg.toLocal8Bit().constData(), stdout);
        fputs("\n", stdout);
        fflush(stdout);
    });
}
#endif

int main(int argc, char* argv[])
{
#if 1
    setupDebugConsole();
#endif
    QApplication app(argc, argv);
    app.setApplicationName("SonicCoveradio");
    app.setOrganizationName("SonicCoveradio");
    app.setWindowIcon(QIcon(":/icon-dark.png"));

    Logger::instance().setLogLevel(LogLevel::Debug);
    Logger::instance().enableFileLogging("logs/soniccoveradio.log");
    LOG_INFO("[Main]" << "===== SonicCoveradio Qt Client Starting =====");
    LOG_INFO("[Main]" << "UI Thread ID:" << QThread::currentThreadId());
    LOG_INFO("[Main]" << "Log file: logs/soniccoveradio.log");

    auto appContext = std::make_unique<ApplicationContext>();
    appContext->initialize();

    appContext->memoryMonitor()->start();

    MainWindow w(appContext.get());
    w.show();
    LOG_INFO("[Main]" << "MainWindow shown");

    return app.exec();
}
