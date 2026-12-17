// credstore.h - Guarda la clave SIP en el llavero del sistema
// (GNOME Keyring / KWallet en Linux, Administrador de credenciales en Windows).
// Si el programa se compiló sin QtKeychain, usa el archivo de configuración.
#pragma once
#include <QString>

namespace CredStore {
bool savePassword(const QString &account, const QString &password, QString *error = nullptr);
QString loadPassword(const QString &account, bool *found = nullptr);
void removePassword(const QString &account);
bool isSecure();   // true si usa el llavero del sistema
}
