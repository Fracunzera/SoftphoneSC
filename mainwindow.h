// mainwindow.h - Ventana principal del softphone.
#pragma once

#include <QMainWindow>
#include <QSystemTrayIcon>
#include <QTimer>
#include "sipengine.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QListWidget;
class QTabWidget;
class QNetworkAccessManager;
class Updater;
class QFrame;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(SipEngine *engine, QWidget *parent = nullptr);
    void autoRegister();          // registra con la cuenta guardada, o pide una

protected:
    void closeEvent(QCloseEvent *e) override;

private slots:
    void editAccount();
    void editAudio();
    void showAbout();
    void onRegistration(SipEngine::RegState state, int code, const QString &reason);
    void onCallState(SipEngine::CallState state, const QString &remote, const QString &info);
    void onIncoming(const QString &remote);
    void onCallEnded(const QString &remote, bool incoming, bool answered, int seconds);
    void onDialKey(const QString &key);
    void onCallButton();
    void onHangupButton();
    void onTransferButton();

private:
    QWidget *buildHeader();
    QWidget *buildDialPage();
    QWidget *buildDirectoryPage();
    QWidget *buildHistoryPage();
    void buildTray();
    void applyAudio();
    void setAutostart(bool on);
    bool autostartEnabled() const;
    void callNumber(const QString &number);

    // Directorio
    void loadDirectoryCache();
    void refreshDirectory();
    void setDirectory(const QByteArray &json);
    void filterDirectory(const QString &text);
    QString nameForNumber(const QString &number) const;

    // Historial
    void loadHistory();
    void addHistory(const QString &entry, bool save = true);

    void updateButtons();
    void showWindow();
    QIcon stateIcon(const QString &symbol, const QColor &color) const;
    QString accountKey() const;

    SipEngine *m_engine;
    Updater *m_updater = nullptr;
    QFrame *m_updateBar = nullptr;
    QLabel *m_updateLabel = nullptr;
    QPushButton *m_updateBtn = nullptr;
    SipEngine::RegState m_regState = SipEngine::RegState::Unregistered;
    QNetworkAccessManager *m_net;

    QLabel *m_regLabel = nullptr;
    QLabel *m_callLabel = nullptr;
    QLineEdit *m_number = nullptr;
    QPushButton *m_callBtn = nullptr;
    QPushButton *m_hangupBtn = nullptr;
    QPushButton *m_muteBtn = nullptr;
    QPushButton *m_xferBtn = nullptr;
    QTabWidget *m_tabs = nullptr;
    QListWidget *m_history = nullptr;
    QListWidget *m_dirList = nullptr;
    QLineEdit *m_dirSearch = nullptr;
    QLabel *m_dirStatus = nullptr;

    struct DirEntry { QString name, ext, org, haystack; };
    QList<DirEntry> m_directory;

    QSystemTrayIcon *m_tray = nullptr;
    QTimer m_clock;
    qint64 m_callStart = 0;
    QString m_callNote;           // p. ej. "Transfiriendo a 2001..."
    bool m_quitting = false;
};
