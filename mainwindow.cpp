// mainwindow.cpp - Interfaz Qt: encabezado con logo, teclado, directorio, historial,
// cuenta, audio y bandeja del sistema.
// Los estados siempre se muestran con símbolo + texto, nunca solo con color.
#include "mainwindow.h"
#include "credstore.h"
#include "dialogs.h"
#include "statsdialog.h"
#include "updater.h"
#include "portable.h"
#include "tema.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QInputDialog>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTextDocumentFragment>
#include <QToolButton>
#include <QVBoxLayout>

static const int kMaxHistory = 100;

// Pasa a minúsculas y saca tildes, para buscar "jose" y encontrar "José"
static QString fold(const QString &s) {
    QString n = s.normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(n.size());
    for (QChar c : n)
        if (c.category() != QChar::Mark_NonSpacing) out.append(c.toLower());
    return out;
}

static QString cacheFile() {
    QString dir = Portable::carpetaDatos();
    QDir().mkpath(dir);
    return dir + "/directorio.json";
}

MainWindow::MainWindow(SipEngine *engine, QWidget *parent)
    : QMainWindow(parent), m_engine(engine), m_net(new QNetworkAccessManager(this)) {
    setWindowTitle(tr("Softphone - Gobierno de Santa Cruz"));

    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(8, 8, 8, 8);
    root->addWidget(buildHeader());

    // Aviso de versión nueva (oculto hasta que haya una)
    m_updateBar = new QFrame;
    m_updateBar->setObjectName("aviso");
    auto *ub = new QHBoxLayout(m_updateBar);
    ub->setContentsMargins(8, 4, 8, 4);
    m_updateLabel = new QLabel;
    m_updateLabel->setStyleSheet("border:none; background:transparent;");
    m_updateBtn = new QPushButton(tr("Actualizar ahora"));
    m_updateBtn->setObjectName("principal");
    ub->addWidget(m_updateLabel, 1);
    ub->addWidget(m_updateBtn);
    m_updateBar->hide();
    root->addWidget(m_updateBar);

    m_tabs = new QTabWidget;
    m_tabs->addTab(buildDialPage(), tr("☎ Teclado"));
    m_tabs->addTab(buildDirectoryPage(), tr("👥 Directorio"));
    m_tabs->addTab(buildHistoryPage(), tr("🕘 Historial"));
    root->addWidget(m_tabs, 1);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int i) {
        if (i == 0) m_number->setFocus();
        if (i == 1) m_dirSearch->setFocus();
    });

    // Botones de llamada, siempre visibles (texto + símbolo; el color es un extra)
    auto *callRow = new QHBoxLayout;
    m_callBtn = new QPushButton;
    m_hangupBtn = new QPushButton;
    m_muteBtn = new QPushButton(tr("🎤 Silenciar"));
    m_muteBtn->setCheckable(true);
    for (auto *b : {m_callBtn, m_hangupBtn, m_muteBtn}) b->setMinimumHeight(42);
    m_callBtn->setStyleSheet(QStringLiteral("QPushButton:enabled { background:%1; color:white; border:none; font-weight:600; }"
                                            "QPushButton:enabled:hover { background:#15803d; }").arg(Tema::kVerde));
    m_hangupBtn->setStyleSheet(QStringLiteral("QPushButton:enabled { background:%1; color:white; border:none; font-weight:600; }"
                                              "QPushButton:enabled:hover { background:#b91c1c; }").arg(Tema::kRojo));
    connect(m_callBtn, &QPushButton::clicked, this, &MainWindow::onCallButton);
    connect(m_hangupBtn, &QPushButton::clicked, this, &MainWindow::onHangupButton);
    connect(m_muteBtn, &QPushButton::toggled, this, [this](bool on) {
        m_engine->setMuted(on);
        m_muteBtn->setText(on ? tr("🔇 Micrófono apagado") : tr("🎤 Silenciar"));
    });
    callRow->addWidget(m_callBtn);
    callRow->addWidget(m_hangupBtn);
    root->addLayout(callRow);
    m_xferBtn = new QPushButton(tr("↪ Transferir"));
    m_xferBtn->setMinimumHeight(42);
    connect(m_xferBtn, &QPushButton::clicked, this, &MainWindow::onTransferButton);
    auto *extraRow = new QHBoxLayout;
    extraRow->addWidget(m_muteBtn);
    extraRow->addWidget(m_xferBtn);
    root->addLayout(extraRow);

    m_callLabel = new QLabel(tr("○ Sin llamada"));
    m_callLabel->setAlignment(Qt::AlignCenter);
    root->addWidget(m_callLabel);

    setCentralWidget(central);
    resize(400, 680);

    buildTray();
    loadHistory();
    loadDirectoryCache();
    applyAudio();

    connect(m_engine, &SipEngine::registrationChanged, this, &MainWindow::onRegistration);
    connect(m_engine, &SipEngine::callStateChanged, this, &MainWindow::onCallState);
    connect(m_engine, &SipEngine::incomingCall, this, &MainWindow::onIncoming);
    connect(m_engine, &SipEngine::callEnded, this, &MainWindow::onCallEnded);
    connect(m_engine, &SipEngine::transferResult, this, [this](bool ok, const QString &info) {
        if (ok) { if (m_tray) m_tray->showMessage(tr("↪ Transferencia"), info, QSystemTrayIcon::Information, 6000); }
        else { m_callNote.clear(); QMessageBox::warning(this, tr("Transferir"), QStringLiteral("✖ ") + info); }
    });
    connect(&m_clock, &QTimer::timeout, this, [this] {
        qint64 s = QDateTime::currentSecsSinceEpoch() - m_callStart;
        QString txt = tr("● En llamada  %1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
        const Verdict q = StatsDialog::overall(m_engine->callStats());
        if (q.level != Verdict::Unknown)
            txt += QStringLiteral("  ·  <span style='color:%1'><b>%2 %3</b></span>").arg(q.color(), q.symbol(), q.text);
        if (!m_callNote.isEmpty()) txt += QStringLiteral("<br>↪ ") + m_callNote.toHtmlEscaped();
        m_callLabel->setText(txt);
    });

    onRegistration(SipEngine::RegState::Unregistered, 0, QString());
    refreshDirectory();

    // ---- Actualizaciones (GitHub Releases)
    m_updater = new Updater(this);
    connect(m_updater, &Updater::updateAvailable, this, [this](const QString &v, const QString &) {
        m_updateLabel->setText(tr("<b>⬆ Versión %1 disponible</b> (tenés la %2)").arg(v, SOFTPHONE_VERSION));
        m_updateBtn->setEnabled(true);
        m_updateBtn->setText(tr("Actualizar ahora"));
        m_updateBar->show();
    });
    connect(m_updater, &Updater::upToDate, this, [this] {
        QMessageBox::information(this, tr("Actualizaciones"), tr("✔ Tenés la última versión (%1).").arg(SOFTPHONE_VERSION));
    });
    connect(m_updater, &Updater::checkFailed, this, [this](const QString &e) {
        QMessageBox::warning(this, tr("Actualizaciones"), tr("✖ No se pudo consultar si hay versiones nuevas:\n%1").arg(e));
    });
    connect(m_updater, &Updater::downloadProgress, this, [this](int p) {
        m_updateBtn->setText(tr("Descargando %1 %").arg(p));
    });
    connect(m_updater, &Updater::installFailed, this, [this](const QString &e) {
        m_updateBtn->setEnabled(true);
        m_updateBtn->setText(tr("Actualizar ahora"));
        if (e.isEmpty()) return;          // se abrió la página de descarga
        QMessageBox::warning(this, tr("Actualizaciones"), tr("✖ No se pudo actualizar:\n%1").arg(e));
    });
    connect(m_updateBtn, &QPushButton::clicked, this, [this] {
        if (m_engine->callState() != SipEngine::CallState::Idle) {
            QMessageBox::information(this, tr("Actualizaciones"), tr("Terminá la llamada antes de actualizar."));
            return;
        }
        if (QMessageBox::question(this, tr("Actualizar"), m_updater->explanation() + tr("\n\n¿Seguimos?"))
            != QMessageBox::Yes)
            return;
        m_updateBtn->setEnabled(false);
        m_updateBtn->setText(tr("Descargando..."));
        m_updater->installLatest();
    });
}

// ------------------------------------------------------------------ Armado de la interfaz
QWidget *MainWindow::buildHeader() {
    auto *w = new QWidget;
    auto *lay = new QGridLayout(w);
    lay->setContentsMargins(0, 0, 0, 4);

    auto *logo = new QLabel;
    QPixmap pm(":/logo.png");
    logo->setPixmap(pm.scaledToHeight(60, Qt::SmoothTransformation));
    logo->setToolTip(tr("Gobierno de la Provincia de Santa Cruz"));

    auto *titleBox = new QVBoxLayout;
    titleBox->setSpacing(0);
    auto *rotulo = new QLabel(tr("SOFTPHONE"));
    rotulo->setObjectName("rotulo");
    auto *titulo = new QLabel(tr("Gobierno de Santa Cruz"));
    titulo->setObjectName("titulo");
    titleBox->addWidget(rotulo);
    titleBox->addWidget(titulo);
    m_regLabel = new QLabel;
    m_regLabel->setTextFormat(Qt::RichText);
    m_regLabel->setWordWrap(true);

    auto *menuBtn = new QToolButton;
    menuBtn->setText(tr("⚙ Opciones"));
    menuBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    menuBtn->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(menuBtn);
    menu->addAction(tr("Cuenta..."), this, &MainWindow::editAccount);
    menu->addAction(tr("Audio..."), this, &MainWindow::editAudio);
    menu->addAction(tr("📊 Estadísticas de conexión..."), this, [this] {
        auto *dlg = new StatsDialog(m_engine, this);
        dlg->show();
    });
    menu->addAction(tr("Actualizar directorio"), this, &MainWindow::refreshDirectory);
    QAction *autoAct = menu->addAction(tr("Abrir al iniciar sesión"));
    autoAct->setCheckable(true);
    // La primera vez queda activado: un teléfono tiene que estar siempre escuchando
#ifdef Q_OS_WIN
    if (!QSettings().contains("ui/autostart")) QSettings().setValue("ui/autostart", autostartEnabled());
#else
    if (!QSettings().contains("ui/autostart")) setAutostart(true);
#endif
    autoAct->setChecked(autostartEnabled());
    connect(autoAct, &QAction::toggled, this, &MainWindow::setAutostart);
    menu->addSeparator();
    menu->addAction(tr("Buscar actualizaciones"), this, [this] { m_updater->checkNow(true); });
    menu->addAction(tr("Acerca de..."), this, &MainWindow::showAbout);
    menu->addAction(tr("Salir"), this, [this] { m_quitting = true; qApp->quit(); });
    menuBtn->setMenu(menu);

    lay->addWidget(logo, 0, 0, 2, 1);
    lay->addLayout(titleBox, 0, 1);
    lay->addWidget(menuBtn, 0, 2, Qt::AlignRight | Qt::AlignTop);
    lay->addWidget(m_regLabel, 1, 1, 1, 2);
    lay->setColumnStretch(1, 1);
    return w;
}

QWidget *MainWindow::buildDialPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);

    auto *numRow = new QHBoxLayout;
    m_number = new QLineEdit;
    m_number->setPlaceholderText(tr("Interno o número"));
    QFont f = m_number->font(); f.setPointSize(f.pointSize() + 6); m_number->setFont(f);
    m_number->setClearButtonEnabled(true);
    connect(m_number, &QLineEdit::returnPressed, this, &MainWindow::onCallButton);
    auto *backBtn = new QPushButton(QStringLiteral("⌫"));
    backBtn->setToolTip(tr("Borrar"));
    backBtn->setFixedWidth(48);
    connect(backBtn, &QPushButton::clicked, this, [this] { m_number->backspace(); });
    numRow->addWidget(m_number, 1);
    numRow->addWidget(backBtn);
    lay->addLayout(numRow);

    auto *pad = new QGridLayout;
    const QStringList keys = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#"};
    for (int i = 0; i < keys.size(); ++i) {
        auto *b = new QPushButton(keys[i]);
        b->setObjectName("tecla");
        b->setMinimumHeight(48);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QPushButton::clicked, this, [this, k = keys[i]] { onDialKey(k); });
        pad->addWidget(b, i / 3, i % 3);
    }
    lay->addLayout(pad);
    lay->addStretch();
    return w;
}

QWidget *MainWindow::buildDirectoryPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    m_dirSearch = new QLineEdit;
    m_dirSearch->setPlaceholderText(tr("🔍 Buscar por nombre, organismo o interno"));
    m_dirSearch->setClearButtonEnabled(true);
    connect(m_dirSearch, &QLineEdit::textChanged, this, &MainWindow::filterDirectory);
    connect(m_dirSearch, &QLineEdit::returnPressed, this, [this] {
        if (m_dirList->count() > 0) callNumber(m_dirList->item(0)->data(Qt::UserRole).toString());
    });
    m_dirList = new QListWidget;
    m_dirList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_dirList->setTextElideMode(Qt::ElideRight);
    connect(m_dirList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        callNumber(it->data(Qt::UserRole).toString());
    });
    m_dirStatus = new QLabel;
    m_dirStatus->setWordWrap(true);
    lay->addWidget(m_dirSearch);
    lay->addWidget(m_dirList, 1);
    lay->addWidget(m_dirStatus);
    return w;
}

QWidget *MainWindow::buildHistoryPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    m_history = new QListWidget;
    m_history->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_history->setTextElideMode(Qt::ElideRight);
    connect(m_history, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        callNumber(it->data(Qt::UserRole).toString());
    });
    auto *clear = new QPushButton(tr("Borrar historial"));
    connect(clear, &QPushButton::clicked, this, [this] {
        m_history->clear();
        QSettings().remove("history");
    });
    lay->addWidget(new QLabel(tr("Doble clic para volver a llamar.")));
    lay->addWidget(m_history, 1);
    lay->addWidget(clear, 0, Qt::AlignRight);
    return w;
}

QIcon MainWindow::stateIcon(const QString &symbol, const QColor &color) const {
    // Ícono de la app con una marca de estado (símbolo, no solo color) en la esquina
    QPixmap pm(64, 64);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.drawPixmap(0, 0, 64, 64, QPixmap(":/app.png"));
    p.setBrush(color);
    p.setPen(QPen(Qt::white, 3));
    p.drawEllipse(34, 34, 28, 28);
    p.setPen(Qt::white);
    QFont f = p.font(); f.setPixelSize(20); f.setBold(true); p.setFont(f);
    p.drawText(QRect(34, 34, 28, 28), Qt::AlignCenter, symbol);
    return QIcon(pm);
}

void MainWindow::buildTray() {
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
    m_tray = new QSystemTrayIcon(this);
    auto *menu = new QMenu(this);
    menu->addAction(tr("Mostrar"), this, &MainWindow::showWindow);
    menu->addSeparator();
    menu->addAction(tr("Salir"), this, [this] { m_quitting = true; qApp->quit(); });
    m_tray->setContextMenu(menu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) showWindow();
    });
    m_tray->show();
}

void MainWindow::showWindow() {
    show();
    setWindowState((windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
    raise();
    activateWindow();
}

void MainWindow::closeEvent(QCloseEvent *e) {
    // Cerrar la ventana la manda a la bandeja; "Salir" cierra de verdad
    if (m_tray && m_tray->isVisible() && !m_quitting) {
        hide();
        e->ignore();
        QSettings st;
        if (!st.value("ui/trayHintShown").toBool()) {
            m_tray->showMessage(tr("Softphone sigue activo"),
                                tr("Sigue recibiendo llamadas. Para cerrarlo: clic derecho en el ícono → Salir."));
            st.setValue("ui/trayHintShown", true);
        }
    } else {
        e->accept();
    }
}

void MainWindow::showAbout() {
    QMessageBox box(this);
    box.setWindowTitle(tr("Acerca de"));
    box.setIconPixmap(QPixmap(":/logo.png").scaledToHeight(96, Qt::SmoothTransformation));
    box.setText(tr("<b>Softphone - Gobierno de Santa Cruz</b><br>Versión %1").arg(SOFTPHONE_VERSION));
    box.setInformativeText(tr("Subsecretaría de Informática<br>Secretaría General de la Gobernación<br><br>"
                              "Basado en PJSIP y Qt. Software libre (GPL v2 o posterior).<br>"
                              "Clave guardada en: %1")
                               .arg(CredStore::isSecure() ? tr("llavero del sistema") : tr("archivo de configuración")));
    box.exec();
}

// ------------------------------------------------------------------ Cuenta
QString MainWindow::accountKey() const {
    QSettings st;
    return st.value("account/extension").toString() + "@" + st.value("account/server").toString();
}

void MainWindow::editAccount() {
    AccountDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted) return;
    ProvConfig c = dlg.result();

    QSettings st;
    const QString oldKey = accountKey();
    st.setValue("account/mode", dlg.automatic() ? "auto" : "manual");
    if (dlg.automatic()) st.setValue("account/provUrl", dlg.provUrl());
    st.setValue("account/server", c.server);
    st.setValue("account/extension", c.extension);
    st.setValue("account/user", c.user);
    st.setValue("account/displayName", c.displayName);
    st.setValue("account/directoryUrl", c.directoryUrl);

    QString password = c.password;
    if (password.isEmpty()) password = CredStore::loadPassword(oldKey);   // manual sin cambiar clave
    QString err;
    if (!CredStore::savePassword(accountKey(), password, &err))
        QMessageBox::warning(this, tr("Cuenta"), tr("No se pudo guardar la clave en el llavero:\n%1").arg(err));
    if (oldKey != accountKey()) CredStore::removePassword(oldKey);

    m_engine->registerAccount(c.server, c.extension, c.user, password, c.displayName);
    refreshDirectory();
}

void MainWindow::autoRegister() {
    QSettings st;
    const QString server = st.value("account/server").toString();
    const QString ext = st.value("account/extension").toString();
    if (server.isEmpty() || ext.isEmpty()) { editAccount(); return; }

    bool found = false;
    QString pass = CredStore::loadPassword(accountKey(), &found);
    if (!found && st.contains("account/password")) {          // migración desde la v0.1
        pass = st.value("account/password").toString();
        if (CredStore::savePassword(accountKey(), pass)) st.remove("account/password");
        found = true;
    }
    if (!found) { editAccount(); return; }
    m_engine->registerAccount(server, ext, st.value("account/user", ext).toString(), pass,
                              st.value("account/displayName").toString());
}

void MainWindow::onRegistration(SipEngine::RegState state, int code, const QString &reason) {
    m_regState = state;
    QSettings st;
    QString who = tr("interno %1").arg(st.value("account/extension").toString());
    const QString name = st.value("account/displayName").toString();
    if (!name.isEmpty()) who = QStringLiteral("%1 · %2").arg(name.toHtmlEscaped(), who);

    QString html;
    QIcon icon;
    switch (state) {
    case SipEngine::RegState::Registered:
        html = tr("<span style='color:#16a34a'><b>✔ Registrado</b></span> · %1").arg(who);
        icon = stateIcon(QStringLiteral("✔"), QColor("#16a34a"));
        break;
    case SipEngine::RegState::Registering:
        html = tr("<span style='color:#b45309'><b>⟳ Conectando...</b></span> · %1").arg(who);
        icon = stateIcon(QStringLiteral("⟳"), QColor("#b45309"));
        break;
    case SipEngine::RegState::Failed:
        html = tr("<span style='color:#dc2626'><b>✖ Sin conexión con la central</b></span> %1 %2")
                   .arg(code ? QString::number(code) : QString(), reason.toHtmlEscaped());
        icon = stateIcon(QStringLiteral("✖"), QColor("#dc2626"));
        break;
    case SipEngine::RegState::Unregistered:
        html = tr("<b>○ Sin registrar</b>");
        icon = stateIcon(QStringLiteral("○"), QColor("#555555"));
        break;
    }
    if (!m_engine->hasAudio()) html += tr("<br><span style='color:#dc2626'><b>✖ Sin dispositivo de audio</b></span>");
    m_regLabel->setText(html);
    setWindowIcon(icon);
    if (m_tray) {
        m_tray->setIcon(icon);
        m_tray->setToolTip(tr("Softphone Santa Cruz - %1").arg(QTextDocumentFragment::fromHtml(html).toPlainText()));
    }
    updateButtons();
}

// ------------------------------------------------------------------ Inicio automático
#ifdef Q_OS_WIN
static const char *kRunKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
#else
static QString autostartFile() {
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation).section('/', 0, -1)
           + "/autostart/softphone-sc.desktop";
}
#endif

bool MainWindow::autostartEnabled() const {
#ifdef Q_OS_WIN
    return QSettings(kRunKey, QSettings::NativeFormat).contains("SoftphoneSantaCruz");
#else
    return QFile::exists(autostartFile());
#endif
}

void MainWindow::setAutostart(bool on) {
    QSettings().setValue("ui/autostart", on);
    const QString exe = QDir::toNativeSeparators(QApplication::applicationFilePath());
#ifdef Q_OS_WIN
    QSettings run(kRunKey, QSettings::NativeFormat);
    if (on) run.setValue("SoftphoneSantaCruz", QStringLiteral("\"%1\" --minimizado").arg(exe));
    else run.remove("SoftphoneSantaCruz");
#else
    const QString file = autostartFile();
    if (!on) { QFile::remove(file); return; }
    QDir().mkpath(QFileInfo(file).absolutePath());
    QFile f(file);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=Softphone Santa Cruz\n"
                               "Exec=\"%1\" --minimizado\nIcon=softphone-sc\nTerminal=false\n"
                               "X-GNOME-Autostart-enabled=true\n").arg(exe).toUtf8());
    }
#endif
}

// ------------------------------------------------------------------ Audio
void MainWindow::applyAudio() {
    QSettings st;
    m_engine->setAudioDevices(st.value("audio/capture").toString(), st.value("audio/playback").toString());
}

void MainWindow::editAudio() {
    if (m_engine->callState() != SipEngine::CallState::Idle) {
        QMessageBox::information(this, tr("Audio"), tr("Cambiá el audio cuando no haya una llamada en curso."));
        return;
    }
    QSettings st;
    AudioDialog dlg(m_engine->audioDevices(), st.value("audio/capture").toString(),
                    st.value("audio/playback").toString(), this);
    if (dlg.exec() != QDialog::Accepted) return;
    st.setValue("audio/capture", dlg.capture());
    st.setValue("audio/playback", dlg.playback());
    applyAudio();
}

// ------------------------------------------------------------------ Directorio
// Formato: [{"nombre":"Mesa de entradas","interno":"2105","organismo":"Ministerio de Salud"}, ...]
void MainWindow::loadDirectoryCache() {
    QFile f(cacheFile());
    if (f.open(QIODevice::ReadOnly)) setDirectory(f.readAll());
    else filterDirectory(QString());
}

void MainWindow::refreshDirectory() {
    const QString url = QSettings().value("account/directoryUrl").toString();
    if (url.isEmpty()) {
        if (m_directory.isEmpty()) m_dirStatus->setText(tr("Sin directorio configurado."));
        return;
    }
    m_dirStatus->setText(tr("⟳ Actualizando directorio..."));
    QNetworkRequest req{QUrl(url)};
    req.setTransferTimeout(10000);
    QNetworkReply *reply = m_net->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            m_dirStatus->setText(tr("✖ No se pudo actualizar el directorio (se muestra el guardado)."));
            return;
        }
        const QByteArray data = reply->readAll();
        if (!QJsonDocument::fromJson(data).isArray()) {
            m_dirStatus->setText(tr("✖ El directorio recibido no es válido."));
            return;
        }
        QFile f(cacheFile());
        if (f.open(QIODevice::WriteOnly)) f.write(data);
        setDirectory(data);
    });
}

void MainWindow::setDirectory(const QByteArray &json) {
    m_directory.clear();
    for (const QJsonValue &v : QJsonDocument::fromJson(json).array()) {
        const QJsonObject o = v.toObject();
        DirEntry e;
        e.name = o.value("nombre").toString();
        e.ext = o.value("interno").toVariant().toString();
        e.org = o.value("organismo").toString();
        if (e.ext.isEmpty()) continue;
        e.haystack = fold(e.name + ' ' + e.org + ' ' + e.ext);
        m_directory.append(e);
    }
    std::sort(m_directory.begin(), m_directory.end(), [](const DirEntry &a, const DirEntry &b) {
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });
    m_dirStatus->setText(tr("%n contacto(s).", nullptr, int(m_directory.size())));
    filterDirectory(m_dirSearch->text());
}

void MainWindow::filterDirectory(const QString &text) {
    m_dirList->clear();
    const QStringList words = fold(text).split(' ', Qt::SkipEmptyParts);
    for (const DirEntry &e : m_directory) {
        bool ok = true;
        for (const QString &w : words)
            if (!e.haystack.contains(w)) { ok = false; break; }
        if (!ok) continue;
        QString line = QStringLiteral("%1  ·  %2").arg(e.ext, e.name);
        if (!e.org.isEmpty()) line += QStringLiteral("  (%1)").arg(e.org);
        auto *it = new QListWidgetItem(line, m_dirList);
        it->setData(Qt::UserRole, e.ext);
        it->setToolTip(line);
    }
    if (m_directory.isEmpty())
        new QListWidgetItem(tr("(directorio vacío)"), m_dirList);
}

QString MainWindow::nameForNumber(const QString &number) const {
    for (const DirEntry &e : m_directory)
        if (e.ext == number) return e.name;
    return QString();
}

// ------------------------------------------------------------------ Llamadas
void MainWindow::callNumber(const QString &number) {
    if (number.isEmpty()) return;
    m_number->setText(number);
    m_tabs->setCurrentIndex(0);
    onCallButton();
}

void MainWindow::onDialKey(const QString &key) {
    if (m_engine->callState() == SipEngine::CallState::Connected)
        m_engine->sendDtmf(key);           // durante la llamada: tonos DTMF
    else
        m_number->insert(key);
}

void MainWindow::onCallButton() {
    if (m_engine->callState() == SipEngine::CallState::Incoming) { m_engine->answer(); return; }
    if (m_engine->callState() != SipEngine::CallState::Idle) return;
    if (m_regState != SipEngine::RegState::Registered) return;
    m_engine->makeCall(m_number->text());
}

void MainWindow::onHangupButton() { m_engine->hangup(); }

void MainWindow::onTransferButton() {
    const bool ringing = m_engine->callState() == SipEngine::CallState::Incoming;
    bool ok = false;
    const QString dest = QInputDialog::getText(
        this, ringing ? tr("Desviar llamada") : tr("Transferir llamada"),
        ringing ? tr("Desviar sin atender al interno:") : tr("Transferir al interno:"),
        QLineEdit::Normal, QString(), &ok).trimmed();
    if (ok && !dest.isEmpty()) m_engine->transfer(dest);
}

// Si la central no manda nombre, lo buscamos en el directorio
static QString withDirName(const QString &remote, const QString &dirName) {
    if (dirName.isEmpty() || remote.contains('(')) return remote;
    return QStringLiteral("%1 (%2)").arg(dirName, remote);
}

void MainWindow::onIncoming(const QString &remote) {
    showWindow();
    QApplication::alert(this);
    QString who = withDirName(remote, nameForNumber(remote));
    if (m_tray) m_tray->showMessage(tr("📞 Llamada entrante"), who, QSystemTrayIcon::Information, 15000);
}

void MainWindow::onCallState(SipEngine::CallState state, const QString &remote, const QString &info) {
    const QString who = withDirName(remote, nameForNumber(remote)).toHtmlEscaped();
    switch (state) {
    case SipEngine::CallState::Idle:
        m_clock.stop();
        m_callNote.clear();
        m_muteBtn->setChecked(false);
        m_callLabel->setText(tr("○ %1").arg(info.isEmpty() ? tr("Sin llamada") : info.toHtmlEscaped()));
        break;
    case SipEngine::CallState::Calling:
        m_callLabel->setText(tr("↗ Llamando a %1...").arg(who));
        break;
    case SipEngine::CallState::Ringing:
        m_callLabel->setText(tr("↗ %1 - sonando...").arg(who));
        break;
    case SipEngine::CallState::Incoming:
        m_callLabel->setText(tr("<b>↙ Llamada de %1</b>").arg(who));
        break;
    case SipEngine::CallState::Connected:
        m_callNote = (info == tr("En llamada")) ? QString() : info;
        if (!m_clock.isActive()) {                 // no reiniciar el contador al transferir
            m_callStart = QDateTime::currentSecsSinceEpoch();
            m_callLabel->setText(tr("● En llamada  0:00"));
            m_clock.start(1000);
        }
        break;
    }
    updateButtons();
}

void MainWindow::onCallEnded(const QString &remote, bool incoming, bool answered, int seconds) {
    const QString number = remote.contains('(') ? remote.section('(', -1).remove(')') : remote;
    const QString who = withDirName(remote, nameForNumber(number));
    QString sym = incoming ? (answered ? QStringLiteral("↙") : QStringLiteral("✖↙")) : QStringLiteral("↗");
    QString kind = incoming ? (answered ? tr("entrante") : tr("perdida")) : tr("saliente");
    QString dur = answered ? QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'))
                           : QStringLiteral("-");
    QString line = QStringLiteral("%1 %2  ·  %3  ·  %4  ·  %5")
                       .arg(sym, who, kind, QDateTime::currentDateTime().toString("dd/MM HH:mm"), dur);
    addHistory(line + QChar('\t') + number);
    if (incoming && !answered && m_tray)
        m_tray->showMessage(tr("✖ Llamada perdida"), who, QSystemTrayIcon::Warning, 15000);
}

void MainWindow::updateButtons() {
    const auto cs = m_engine->callState();
    const bool registered = m_regState == SipEngine::RegState::Registered;
    const bool idle = cs == SipEngine::CallState::Idle;
    const bool incoming = cs == SipEngine::CallState::Incoming;
    m_callBtn->setText(incoming ? tr("📞 Atender") : tr("📞 Llamar"));
    m_hangupBtn->setText(incoming ? tr("✖ Rechazar") : tr("✖ Colgar"));
    m_callBtn->setEnabled((idle && registered) || incoming);
    m_hangupBtn->setEnabled(!idle);
    m_muteBtn->setEnabled(cs == SipEngine::CallState::Connected);
    m_xferBtn->setEnabled(cs == SipEngine::CallState::Connected || incoming);
    m_xferBtn->setText(incoming ? tr("↪ Desviar") : tr("↪ Transferir"));
}

// ------------------------------------------------------------------ Historial
void MainWindow::loadHistory() {
    const QStringList items = QSettings().value("history").toStringList();
    for (int i = items.size() - 1; i >= 0; --i) addHistory(items[i], false);
}

void MainWindow::addHistory(const QString &entry, bool save) {
    // entry = "texto visible\tnúmero para rellamar"
    auto *it = new QListWidgetItem(entry.section('\t', 0, 0));
    it->setData(Qt::UserRole, entry.section('\t', 1, 1));
    it->setData(Qt::UserRole + 1, entry);
    it->setToolTip(it->text());
    m_history->insertItem(0, it);
    while (m_history->count() > kMaxHistory) delete m_history->takeItem(m_history->count() - 1);
    if (!save) return;
    QStringList items;
    for (int i = 0; i < m_history->count(); ++i)
        items << m_history->item(i)->data(Qt::UserRole + 1).toString();
    QSettings().setValue("history", items);
}
