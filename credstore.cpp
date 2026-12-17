#include "credstore.h"
#include <QEventLoop>
#include <QSettings>

#ifdef HAVE_QTKEYCHAIN
#include <qt6keychain/keychain.h>
static const char *kService = "SoftphoneSantaCruz";

bool CredStore::isSecure() { return true; }

bool CredStore::savePassword(const QString &account, const QString &password, QString *error) {
    QKeychain::WritePasswordJob job{QString::fromLatin1(kService)};
    job.setAutoDelete(false);
    job.setKey(account);
    job.setTextData(password);
    QEventLoop loop;
    QObject::connect(&job, &QKeychain::Job::finished, &loop, &QEventLoop::quit);
    job.start();
    loop.exec();
    if (job.error() != QKeychain::NoError) {
        // Sin llavero disponible (p. ej. sesión sin GNOME Keyring/KWallet): usamos el archivo
        qWarning("Llavero no disponible (%s): la clave se guarda en la configuración",
                 qPrintable(job.errorString()));
        QSettings().setValue("account/fallback/" + account, password);
        if (error) *error = job.errorString();
        return true;
    }
    QSettings st;
    st.remove("account/password");             // por si quedó de una versión vieja
    st.remove("account/fallback/" + account);
    return true;
}

QString CredStore::loadPassword(const QString &account, bool *found) {
    QKeychain::ReadPasswordJob job{QString::fromLatin1(kService)};
    job.setAutoDelete(false);
    job.setKey(account);
    QEventLoop loop;
    QObject::connect(&job, &QKeychain::Job::finished, &loop, &QEventLoop::quit);
    job.start();
    loop.exec();
    if (job.error() == QKeychain::NoError) {
        if (found) *found = true;
        return job.textData();
    }
    QSettings st;
    const QString key = "account/fallback/" + account;
    if (found) *found = st.contains(key);
    return st.value(key).toString();
}

void CredStore::removePassword(const QString &account) {
    QKeychain::DeletePasswordJob job{QString::fromLatin1(kService)};
    job.setAutoDelete(false);
    job.setKey(account);
    QEventLoop loop;
    QObject::connect(&job, &QKeychain::Job::finished, &loop, &QEventLoop::quit);
    job.start();
    loop.exec();
    QSettings().remove("account/fallback/" + account);
}

#else  // ------------------------------------------------ sin llavero

bool CredStore::isSecure() { return false; }

bool CredStore::savePassword(const QString &account, const QString &password, QString *) {
    QSettings().setValue("account/password/" + account, password);
    return true;
}

QString CredStore::loadPassword(const QString &account, bool *found) {
    QSettings st;
    const QString key = "account/password/" + account;
    if (found) *found = st.contains(key);
    return st.value(key).toString();
}

void CredStore::removePassword(const QString &account) {
    QSettings().remove("account/password/" + account);
}
#endif
