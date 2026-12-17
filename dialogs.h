// dialogs.h - Ventanas de configuración: cuenta (automática o manual) y audio.
#pragma once
#include <QDialog>
#include "provisioning.h"
#include "sipengine.h"

class QLineEdit;
class QLabel;
class QRadioButton;
class QStackedWidget;
class QComboBox;
class QPushButton;

class AccountDialog : public QDialog {
    Q_OBJECT
public:
    explicit AccountDialog(QWidget *parent = nullptr);
    ProvConfig result() const { return m_result; }
    bool automatic() const;
    QString provUrl() const;

protected:
    void accept() override;

private:
    void setBusy(bool busy, const QString &msg = QString());

    QRadioButton *m_autoRadio, *m_manualRadio;
    QStackedWidget *m_pages;
    // automática
    QLineEdit *m_provUrl, *m_autoExt, *m_pin;
    // manual
    QLineEdit *m_server, *m_ext, *m_user, *m_pass, *m_name;
    QLabel *m_status;
    QPushButton *m_ok;
    Provisioning *m_prov;
    ProvConfig m_result;
    bool m_busy = false;
};

class AudioDialog : public QDialog {
    Q_OBJECT
public:
    AudioDialog(const QList<SipEngine::AudioDev> &devs, const QString &capture,
                const QString &playback, QWidget *parent = nullptr);
    QString capture() const;
    QString playback() const;

private:
    QComboBox *m_cap, *m_play;
};
