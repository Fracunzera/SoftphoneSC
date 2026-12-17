// updater.h - Actualización desde la propia app, según cómo se usa el softphone (igual que Redportes):
//  - Instalador de Windows: baja el instalador nuevo, lo corre en modo silencioso y se vuelve a abrir.
//  - Portable de Windows: reemplaza los archivos del programa (no toca datos\) y se vuelve a abrir.
//  - AppImage (Linux): reemplaza el archivo y se vuelve a abrir.
//  - Paquete .rpm/.deb: abre la página de la versión para bajarlo.
#pragma once
#include <QObject>
#include <QString>
#include <QTimer>
#include <QHash>

class QNetworkAccessManager;

class Updater : public QObject {
    Q_OBJECT
public:
    static constexpr const char *kRepo = "Fracunzera/SoftphoneSC";

    explicit Updater(QObject *parent = nullptr);
    void checkNow(bool manual = false);       // manual: avisa también si no hay nada nuevo
    void installLatest();
    QString explanation() const;              // qué va a pasar al tocar "Actualizar ahora"

    static bool isNewer(const QString &remote, const QString &local);

signals:
    void updateAvailable(const QString &version, const QString &notes);
    void upToDate();
    void checkFailed(const QString &error);
    void downloadProgress(int percent);
    void installFailed(const QString &error);

private:
    QString assetName() const;
    void apply(const QString &file);

    QNetworkAccessManager *m_net;
    QTimer m_timer;
    QString m_latestVersion, m_pageUrl;
    QHash<QString, QString> m_assets;         // nombre -> URL de descarga
};
