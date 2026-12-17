// provisioning.h - Pide la configuración de la cuenta al servidor de aprovisionamiento.
// POST <url>/aprovisionar  {"interno":"1001","pin":"1234"}
//  -> {"servidor":"192.168.1.10","interno":"1001","usuario":"1001","clave":"...",
//      "nombre":"Juan Pérez","directorio":"http://.../directorio.json"}
#pragma once
#include <QObject>
#include <QString>

class QNetworkAccessManager;

struct ProvConfig {
    QString server, extension, user, password, displayName, directoryUrl;
};

class Provisioning : public QObject {
    Q_OBJECT
public:
    explicit Provisioning(QObject *parent = nullptr);
    void request(const QString &baseUrl, const QString &extension, const QString &pin);

signals:
    void done(const ProvConfig &cfg);
    void failed(const QString &error);

private:
    QNetworkAccessManager *m_net;
};
