#include "dialogs.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStackedWidget>
#include <QVBoxLayout>

// =============================================================== Cuenta
AccountDialog::AccountDialog(QWidget *parent)
    : QDialog(parent), m_prov(new Provisioning(this)) {
    setWindowTitle(tr("Cuenta"));
    setMinimumWidth(380);
    QSettings st;
    auto *root = new QVBoxLayout(this);

    m_autoRadio = new QRadioButton(tr("Automática (con interno y PIN)"));
    m_manualRadio = new QRadioButton(tr("Manual (datos SIP completos)"));
    root->addWidget(m_autoRadio);
    root->addWidget(m_manualRadio);

    m_pages = new QStackedWidget;

    // --- automática
    auto *autoPage = new QWidget;
    auto *af = new QFormLayout(autoPage);
    const QString builtin = QStringLiteral(SOFTPHONE_PROV_URL);
    m_provUrl = new QLineEdit(st.value("account/provUrl", builtin).toString());
    m_provUrl->setPlaceholderText("http://192.168.1.10:8080");
    m_autoExt = new QLineEdit(st.value("account/extension").toString());
    m_pin = new QLineEdit;
    m_pin->setEchoMode(QLineEdit::Password);
    if (builtin.isEmpty()) af->addRow(tr("Servidor:"), m_provUrl);   // si viene compilada, no se muestra
    af->addRow(tr("Interno:"), m_autoExt);
    af->addRow(tr("PIN:"), m_pin);
    auto *hint = new QLabel(tr("El PIN lo entrega la Subsecretaría de Informática."));
    hint->setWordWrap(true);
    af->addRow(hint);
    m_pages->addWidget(autoPage);

    // --- manual
    auto *manPage = new QWidget;
    auto *mf = new QFormLayout(manPage);
    m_server = new QLineEdit(st.value("account/server").toString());
    m_server->setPlaceholderText("192.168.1.10");
    m_ext = new QLineEdit(st.value("account/extension").toString());
    m_user = new QLineEdit(st.value("account/user").toString());
    m_user->setPlaceholderText(tr("(igual al interno si se deja vacío)"));
    m_pass = new QLineEdit;
    m_pass->setEchoMode(QLineEdit::Password);
    m_pass->setPlaceholderText(tr("(sin cambios si se deja vacío)"));
    m_name = new QLineEdit(st.value("account/displayName").toString());
    m_name->setPlaceholderText(tr("Nombre que ven los demás (opcional)"));
    mf->addRow(tr("Central:"), m_server);
    mf->addRow(tr("Interno:"), m_ext);
    mf->addRow(tr("Usuario:"), m_user);
    mf->addRow(tr("Clave:"), m_pass);
    mf->addRow(tr("Nombre:"), m_name);
    m_pages->addWidget(manPage);
    root->addWidget(m_pages);

    m_status = new QLabel;
    m_status->setWordWrap(true);
    root->addWidget(m_status);

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_ok = bb->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("Conectar"));
    bb->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(bb, &QDialogButtonBox::accepted, this, &AccountDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(bb);

    connect(m_autoRadio, &QRadioButton::toggled, this, [this](bool on) {
        m_pages->setCurrentIndex(on ? 0 : 1);
        m_status->clear();
        (on ? m_autoExt : m_server)->setFocus();
    });
    // Sin servidor de aprovisionamiento conocido, arranca en modo manual
    const bool manual = st.value("account/mode").toString() == "manual"
                        || (builtin.isEmpty() && st.value("account/provUrl").toString().isEmpty());
    (manual ? m_manualRadio : m_autoRadio)->setChecked(true);
    m_pages->setCurrentIndex(manual ? 1 : 0);
    QWidget *first = manual ? static_cast<QWidget *>(m_server) : m_autoExt;
    if (!manual && !m_autoExt->text().isEmpty()) first = m_pin;
    first->setFocus();

    connect(m_prov, &Provisioning::done, this, [this](const ProvConfig &c) {
        m_result = c;
        setBusy(false);
        QDialog::accept();
    });
    connect(m_prov, &Provisioning::failed, this, [this](const QString &e) {
        setBusy(false, QStringLiteral("✖ ") + e);
    });
}

bool AccountDialog::automatic() const { return m_autoRadio->isChecked(); }
QString AccountDialog::provUrl() const { return m_provUrl->text().trimmed(); }

void AccountDialog::setBusy(bool busy, const QString &msg) {
    m_busy = busy;
    m_ok->setEnabled(!busy);
    m_status->setText(msg);
}

void AccountDialog::accept() {
    if (m_busy) return;
    if (automatic()) {
        if (provUrl().isEmpty() || m_autoExt->text().trimmed().isEmpty() || m_pin->text().isEmpty()) {
            m_status->setText(tr("✖ Completá el interno y el PIN."));
            return;
        }
        setBusy(true, tr("⟳ Pidiendo la configuración..."));
        m_prov->request(provUrl(), m_autoExt->text(), m_pin->text());
        return;
    }
    if (m_server->text().trimmed().isEmpty() || m_ext->text().trimmed().isEmpty()) {
        m_status->setText(tr("✖ Completá la central y el interno."));
        return;
    }
    m_result = ProvConfig{};
    m_result.server = m_server->text().trimmed();
    m_result.extension = m_ext->text().trimmed();
    m_result.user = m_user->text().trimmed().isEmpty() ? m_result.extension : m_user->text().trimmed();
    m_result.password = m_pass->text();          // vacío = conservar la guardada
    m_result.displayName = m_name->text().trimmed();
    m_result.directoryUrl = QSettings().value("account/directoryUrl").toString();
    QDialog::accept();
}

// =============================================================== Audio
AudioDialog::AudioDialog(const QList<SipEngine::AudioDev> &devs, const QString &capture,
                         const QString &playback, QWidget *parent)
    : QDialog(parent) {
    setWindowTitle(tr("Audio"));
    setMinimumWidth(420);
    auto *form = new QFormLayout(this);
    m_cap = new QComboBox;
    m_play = new QComboBox;
    m_cap->addItem(tr("Predeterminado del sistema"), QString());
    m_play->addItem(tr("Predeterminado del sistema"), QString());
    for (const auto &d : devs) {
        if (d.input) m_cap->addItem(d.name, d.name);
        if (d.output) m_play->addItem(d.name, d.name);
    }
    int i = m_cap->findData(capture);  m_cap->setCurrentIndex(i < 0 ? 0 : i);
    i = m_play->findData(playback);    m_play->setCurrentIndex(i < 0 ? 0 : i);
    form->addRow(tr("🎤 Micrófono:"), m_cap);
    form->addRow(tr("🔊 Parlante / auricular:"), m_play);
    if (devs.isEmpty()) {
        auto *w = new QLabel(tr("✖ No se encontraron dispositivos de audio."));
        form->addRow(w);
    }
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText(tr("Guardar"));
    bb->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    form->addRow(bb);
}

QString AudioDialog::capture() const { return m_cap->currentData().toString(); }
QString AudioDialog::playback() const { return m_play->currentData().toString(); }
