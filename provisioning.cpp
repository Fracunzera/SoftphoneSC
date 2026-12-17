#include "provisioning.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

Provisioning::Provisioning(QObject *parent)
    : QObject(parent), m_net(new QNetworkAccessManager(this)) {}

void Provisioning::request(const QString &baseUrl, const QString &extension, const QString &pin) {
    QString base = baseUrl.trimmed();
    while (base.endsWith('/')) base.chop(1);
    QUrl url(base + "/aprovisionar");
    if (!url.isValid() || url.scheme().isEmpty()) {
        emit failed(tr("La dirección del servidor de aprovisionamiento no es válida."));
        return;
    }
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setTransferTimeout(10000);
    QJsonObject body{{"interno", extension.trimmed()}, {"pin", pin}};
    QNetworkReply *reply = m_net->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));

    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray data = reply->readAll();
        if (http == 401 || http == 403) { emit failed(tr("Interno o PIN incorrectos.")); return; }
        if (reply->error() != QNetworkReply::NoError) {
            emit failed(tr("No se pudo contactar al servidor de aprovisionamiento:\n%1").arg(reply->errorString()));
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(data).object();
        ProvConfig c;
        c.server = o.value("servidor").toString();
        c.extension = o.value("interno").toString();
        c.user = o.value("usuario").toString(c.extension);
        c.password = o.value("clave").toString();
        c.displayName = o.value("nombre").toString();
        c.directoryUrl = o.value("directorio").toString();
        if (c.server.isEmpty() || c.extension.isEmpty() || c.password.isEmpty()) {
            emit failed(tr("La respuesta del servidor está incompleta."));
            return;
        }
        emit done(c);
    });
}
