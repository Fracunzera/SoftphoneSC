// main.cpp - Softphone del Gobierno de Santa Cruz
#include <QApplication>
#include <QDir>
#include <QLibraryInfo>
#include <QLockFile>
#include <QTranslator>
#include <QMessageBox>
#include <QStandardPaths>
#include "mainwindow.h"
#include "portable.h"
#include "tema.h"
#include <QStyleFactory>
#include "sipengine.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("GobiernoSantaCruz");
    QApplication::setApplicationName("SoftphoneSC");
    QApplication::setApplicationDisplayName("Softphone Santa Cruz");
    QApplication::setApplicationVersion(SOFTPHONE_VERSION);
    QApplication::setWindowIcon(QIcon(":/app.png"));
    QApplication::setQuitOnLastWindowClosed(false);   // sigue en la bandeja
    Portable::configurar();                            // portable: datos en su carpeta
    QApplication::setStyle(QStyleFactory::create("Fusion"));   // se ve igual en Windows y Linux
    app.setStyleSheet(Tema::hojaDeEstilo());

    // Botones estándar de Qt (Aceptar, Cancelar, Sí, No) en español
    QTranslator qtEs;
    if (qtEs.load("qtbase_es", QLibraryInfo::path(QLibraryInfo::TranslationsPath))
        || qtEs.load("qtbase_es", QApplication::applicationDirPath() + "/translations"))
        app.installTranslator(&qtEs);

    // Una sola instancia: dos programas registrando el mismo interno se pisan
    QLockFile lock(QDir::temp().filePath("softphone-sc-" + qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME")) + ".lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(100)) {
        QMessageBox::information(nullptr, "Softphone Santa Cruz",
                                 QObject::tr("El softphone ya está abierto.\nBuscalo en la bandeja del sistema, junto al reloj."));
        return 0;
    }

    qRegisterMetaType<SipEngine::RegState>();
    qRegisterMetaType<SipEngine::CallState>();

    SipEngine engine;
    QString err;
    if (!engine.start(&err)) {
        QMessageBox::critical(nullptr, "Softphone Santa Cruz",
                              QObject::tr("No se pudo iniciar el motor SIP:\n%1").arg(err));
        return 1;
    }

    MainWindow w(&engine);
    if (!app.arguments().contains("--minimizado")) w.show();
    w.autoRegister();
    return app.exec();
}
