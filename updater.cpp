#include "updater.h"
#include "portable.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <QVersionNumber>

Updater::Updater(QObject *parent) : QObject(parent), m_net(new QNetworkAccessManager(this)) {
    // Primera revisión al minuto de abrir, después una vez por día
    QTimer::singleShot(60 * 1000, this, [this] { checkNow(false); });
    connect(&m_timer, &QTimer::timeout, this, [this] { checkNow(false); });
    m_timer.start(24 * 60 * 60 * 1000);
}

bool Updater::isNewer(const QString &remote, const QString &local) {
    auto clean = [](QString v) { if (v.startsWith('v')) v.remove(0, 1); return QVersionNumber::fromString(v); };
    return QVersionNumber::compare(clean(remote), clean(local)) > 0;
}

QString Updater::assetName() const {
    switch (Portable::forma()) {
    case Portable::Forma::Instalador: return "SoftphoneSC-Windows-instalador.exe";
    case Portable::Forma::Portable:
#ifdef Q_OS_WIN
        return "SoftphoneSC-Windows-portable.zip";
#else
        return QString();
#endif
    case Portable::Forma::AppImage: return "SoftphoneSC-Linux-x86_64.AppImage";
    default: return QString();
    }
}

QString Updater::explanation() const {
    switch (Portable::forma()) {
    case Portable::Forma::Instalador:
        return tr("El softphone se va a cerrar, se instala la versión nueva (verás una barra de progreso) "
                  "y se vuelve a abrir solo.");
    case Portable::Forma::Portable:
        return tr("El softphone se va a cerrar, se reemplazan los archivos del programa (tu cuenta e historial "
                  "quedan) y se vuelve a abrir solo.");
    case Portable::Forma::AppImage:
        return tr("El softphone se va a cerrar y abrir de nuevo con la versión nueva.");
    default:
        return tr("Se abre la página de la versión nueva para bajar el paquete.");
    }
}

void Updater::checkNow(bool manual) {
    QNetworkRequest req(QUrl(QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(kRepo)));
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("SoftphoneSC/%1").arg(SOFTPHONE_VERSION));
    req.setTransferTimeout(15000);
    QNetworkReply *reply = m_net->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, manual] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            if (manual) emit checkFailed(reply->errorString());
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        const QString tag = o.value("tag_name").toString();
        m_pageUrl = o.value("html_url").toString();
        m_assets.clear();
        for (const QJsonValue &a : o.value("assets").toArray())
            m_assets.insert(a.toObject().value("name").toString(),
                            a.toObject().value("browser_download_url").toString());
        if (!tag.isEmpty() && isNewer(tag, SOFTPHONE_VERSION)) {
            m_latestVersion = tag.startsWith('v') ? tag.mid(1) : tag;
            emit updateAvailable(m_latestVersion, o.value("body").toString());
        } else if (manual) {
            emit upToDate();
        }
    });
}

void Updater::installLatest() {
    const QString name = assetName();
    const QString url = m_assets.value(name);
    if (name.isEmpty() || url.isEmpty()) {   // paquete del sistema o falta el archivo: a la página
        QDesktopServices::openUrl(QUrl(m_pageUrl.isEmpty()
            ? QStringLiteral("https://github.com/%1/releases/latest").arg(kRepo) : m_pageUrl));
        emit installFailed(QString());
        return;
    }
    const QString dest = Portable::forma() == Portable::Forma::AppImage
        ? qEnvironmentVariable("APPIMAGE") + ".nuevo"
        : QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath(name);

    QNetworkRequest req{QUrl(url)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_net->get(req);
    auto *file = new QFile(dest, reply);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        reply->abort();
        emit installFailed(tr("no se pudo escribir %1: %2").arg(dest, file->errorString()));
        return;
    }
    connect(reply, &QNetworkReply::readyRead, this, [reply, file] { file->write(reply->readAll()); });
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total) {
        if (total > 0) emit downloadProgress(int(got * 100 / total));
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, dest] {
        reply->deleteLater();
        file->write(reply->readAll());
        file->close();
        if (reply->error() != QNetworkReply::NoError) {
            QFile::remove(dest);
            emit installFailed(reply->errorString());
            return;
        }
        apply(dest);
    });
}

#ifdef Q_OS_WIN
static bool lanzarCmd(const QString &cmdLine) {
    QProcess p;
    p.setProgram("cmd.exe");
    p.setNativeArguments(QStringLiteral("/s /c \"%1\"").arg(cmdLine));   // sin re-escapar comillas
    return p.startDetached();
}
#endif

void Updater::apply(const QString &file) {
    const QString pid = QString::number(QCoreApplication::applicationPid());
    switch (Portable::forma()) {
#ifdef Q_OS_WIN
    case Portable::Forma::Instalador: {
        // /SILENT: solo muestra el progreso; al terminar, el instalador vuelve a abrir el softphone
        if (!QProcess::startDetached(file, {"/SILENT", "/SUPPRESSMSGBOXES", "/NORESTART"})) {
            emit installFailed(tr("no se pudo iniciar el instalador"));
            return;
        }
        qApp->quit();
        return;
    }
    case Portable::Forma::Portable: {
        // Descomprime y, cuando el programa se cerró, copia encima sin tocar datos\ ni portable.txt
        const QString tmp = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                                .filePath("SoftphoneSC-actualizacion");
        const QString prog = QDir::toNativeSeparators(Portable::carpetaPrograma());
        const QString origen = QDir::toNativeSeparators(tmp + "/Softphone Santa Cruz");
        QFile script(tmp + ".cmd");
        if (!script.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            emit installFailed(script.errorString());
            return;
        }
        script.write(QStringLiteral(
            "@echo off\r\n"
            "rd /s /q \"%1\" 2>nul\r\n"
            "powershell -NoProfile -Command \"Expand-Archive -LiteralPath '%2' -DestinationPath '%1' -Force\"\r\n"
            ":espera\r\n"
            "tasklist /fi \"PID eq %3\" | find \"%3\" >nul && (timeout /t 1 /nobreak >nul & goto espera)\r\n"
            "robocopy \"%4\" \"%5\" /E /XD datos /XF portable.txt /R:5 /W:1 /NFL /NDL /NJH /NJS /NP >nul\r\n"
            "start \"\" \"%5\\softphone-sc.exe\"\r\n"
            "rd /s /q \"%1\"\r\n"
            "del \"%2\"\r\n")
                         .arg(QDir::toNativeSeparators(tmp), QDir::toNativeSeparators(file), pid, origen, prog)
                         .toLocal8Bit());
        script.close();
        if (!lanzarCmd(QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(script.fileName())))) {
            emit installFailed(tr("no se pudo iniciar la actualización"));
            return;
        }
        qApp->quit();
        return;
    }
#endif
    case Portable::Forma::AppImage: {
        const QString actual = qEnvironmentVariable("APPIMAGE");
        QFile::setPermissions(file, QFile::permissions(file) | QFileDevice::ExeOwner | QFileDevice::ExeUser
                                        | QFileDevice::ExeGroup | QFileDevice::ExeOther);
        QFile::remove(actual + ".viejo");
        // El que está corriendo sigue funcionando hasta cerrarse
        if (!QFile::rename(actual, actual + ".viejo") || !QFile::rename(file, actual)) {
            emit installFailed(tr("no se pudo reemplazar %1").arg(actual));
            return;
        }
        QFile::remove(actual + ".viejo");
        QProcess::startDetached(actual, {});
        qApp->quit();
        return;
    }
    default:
        break;
    }
}
