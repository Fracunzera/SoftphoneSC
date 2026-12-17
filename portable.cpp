#include "portable.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QStandardPaths>

QString Portable::carpetaPrograma() { return QApplication::applicationDirPath(); }

bool Portable::activo() {
    return qEnvironmentVariable("SOFTPHONE_PORTABLE") == "1"
           || QFile::exists(QDir(carpetaPrograma()).filePath("portable.txt"));
}

Portable::Forma Portable::forma() {
    if (!qEnvironmentVariableIsEmpty("APPIMAGE")) return Forma::AppImage;
#ifdef Q_OS_WIN
    return activo() ? Forma::Portable : Forma::Instalador;
#else
    return activo() ? Forma::Portable : Forma::Paquete;
#endif
}

QString Portable::carpetaDatos() {
    if (activo()) return QDir(carpetaPrograma()).filePath("datos");
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

void Portable::configurar() {
    if (!activo()) return;
    // Todo (cuenta, historial, directorio) queda en la carpeta del pendrive
    QDir().mkpath(carpetaDatos());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, carpetaDatos());
}
