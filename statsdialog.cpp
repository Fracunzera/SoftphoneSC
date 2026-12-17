#include "statsdialog.h"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

// Umbrales usados en telefonía IP (recomendación ITU-T G.114 y práctica habitual)
static const double kRttOk = 150, kRttWarn = 300;        // ms, ida y vuelta
static const double kJitOk = 30, kJitWarn = 50;          // ms
static const double kLossOk = 1, kLossWarn = 3;          // %

QString Verdict::symbol() const {
    switch (level) {
    case Ok: return QStringLiteral("✔");
    case Warn: return QStringLiteral("⚠");
    case Bad: return QStringLiteral("✖");
    default: return QStringLiteral("…");
    }
}
QString Verdict::color() const {
    switch (level) {
    case Ok: return "#16a34a";
    case Warn: return "#b45309";
    case Bad: return "#dc2626";
    default: return "#64748b";
    }
}

static Verdict grade(double v, double ok, double warn, const QString &okTxt,
                     const QString &warnTxt, const QString &badTxt) {
    if (v < 0) return {Verdict::Unknown, QObject::tr("midiendo...")};
    if (v < ok) return {Verdict::Ok, okTxt};
    if (v < warn) return {Verdict::Warn, warnTxt};
    return {Verdict::Bad, badTxt};
}

static double pct(unsigned lost, unsigned total) {
    return total + lost == 0 ? -1 : 100.0 * lost / double(total + lost);
}

// Solo la IP de "ip:puerto"
static QString hostOf(const QString &addr) { return addr.section(':', 0, -2); }

Verdict StatsDialog::overall(const SipEngine::CallStats &s) {
    if (!s.active) return {Verdict::Unknown, tr("sin llamada")};
    if (s.seconds >= 3 && s.rxPkt == 0) return {Verdict::Bad, tr("no llega audio")};
    QList<Verdict> v = {
        grade(s.rttMs, kRttOk, kRttWarn, "", "", ""),
        grade(s.rxJitterMs, kJitOk, kJitWarn, "", "", ""),
        grade(pct(s.rxLoss, s.rxPkt), kLossOk, kLossWarn, "", "", ""),
    };
    if (s.remoteReports) v << grade(pct(s.txLoss, s.txPkt), kLossOk, kLossWarn, "", "", "");
    Verdict::Level worst = Verdict::Ok;
    for (const auto &x : v)
        if (x.level != Verdict::Unknown && x.level > worst) worst = x.level;
    switch (worst) {
    case Verdict::Bad: return {Verdict::Bad, tr("Mala calidad")};
    case Verdict::Warn: return {Verdict::Warn, tr("Calidad regular")};
    default: return {Verdict::Ok, tr("Buena calidad")};
    }
}

StatsDialog::StatsDialog(SipEngine *engine, QWidget *parent)
    : QDialog(parent), m_engine(engine) {
    setWindowTitle(tr("Estadísticas de conexión"));
    setAttribute(Qt::WA_DeleteOnClose);
    resize(560, 640);

    auto *root = new QVBoxLayout(this);
    m_view = new QLabel;
    m_view->setTextFormat(Qt::RichText);
    m_view->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_view->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_view->setWordWrap(true);
    auto *scroll = new QScrollArea;
    scroll->setWidget(m_view);
    scroll->setWidgetResizable(true);
    root->addWidget(scroll, 1);

    auto *row = new QHBoxLayout;
    m_testBtn = new QPushButton(tr("⟳ Probar conexión con la central"));
    auto *copyBtn = new QPushButton(tr("📋 Copiar informe"));
    auto *closeBtn = new QPushButton(tr("Cerrar"));
    row->addWidget(m_testBtn);
    row->addWidget(copyBtn);
    row->addStretch();
    row->addWidget(closeBtn);
    root->addLayout(row);

    connect(m_testBtn, &QPushButton::clicked, this, [this] {
        m_testResult = tr("⟳ Probando...");
        m_testBtn->setEnabled(false);
        m_engine->testServer();
        refresh();
    });
    connect(m_engine, &SipEngine::serverTested, this, [this](int ms, int code, const QString &reason) {
        m_testBtn->setEnabled(true);
        if (ms < 0) m_testResult = tr("✖ %1").arg(reason);
        else if (code / 100 == 2) m_testResult = tr("✔ La central respondió en %1 ms").arg(ms);
        else m_testResult = tr("✖ La central respondió %1 %2 (en %3 ms)").arg(code).arg(reason).arg(ms);
        refresh();
    });
    connect(copyBtn, &QPushButton::clicked, this, [this, copyBtn] {
        QApplication::clipboard()->setText(buildReport(false));
        copyBtn->setText(tr("✔ Copiado"));
        QTimer::singleShot(2000, copyBtn, [copyBtn] { copyBtn->setText(tr("📋 Copiar informe")); });
    });
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::close);
    connect(&m_timer, &QTimer::timeout, this, &StatsDialog::refresh);
    m_timer.start(1000);
    refresh();
}

void StatsDialog::refresh() { m_view->setText(buildReport(true)); }

// Arma el informe en HTML (pantalla) o texto plano (para pegar en WhatsApp/Telegram)
QString StatsDialog::buildReport(bool html) const {
    const SipEngine::LinkInfo li = m_engine->linkInfo();
    const SipEngine::CallStats s = m_engine->callStats();
    QString out;

    auto section = [&](const QString &title) {
        out += html ? QStringLiteral("<p style='color:#2563eb;font-weight:700;font-size:8pt;letter-spacing:2px;margin:14px 0 4px 0'>%1</p><table cellspacing=0 cellpadding=3 width='100%'>").arg(title)
                    : QStringLiteral("\n== %1 ==\n").arg(title);
    };
    auto endSection = [&] { if (html) out += "</table>"; };
    // fila: nombre | valor | evaluación
    auto line = [&](const QString &name, const QString &value, const Verdict &v = Verdict{}) {
        const bool hasV = !v.text.isEmpty();
        if (html) {
            out += QStringLiteral("<tr><td style='color:#64748b' width='38%'>%1</td><td><b>%2</b>").arg(name, value.toHtmlEscaped());
            if (hasV) out += QStringLiteral("<br><span style='color:%1'><b>%2</b> %3</span>").arg(v.color(), v.symbol(), v.text.toHtmlEscaped());
            out += "</td></tr>";
        } else {
            out += QStringLiteral("%1: %2").arg(name, value);
            if (hasV) out += QStringLiteral("  [%1 %2]").arg(v.symbol(), v.text);
            out += '\n';
        }
    };

    if (!html) out += tr("Softphone Santa Cruz %1 - informe %2\n")
                          .arg(SOFTPHONE_VERSION, QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm:ss"));

    // ---- Central
    section(tr("CENTRAL TELEFÓNICA"));
    line(tr("Central"), li.server.isEmpty() ? tr("(sin configurar)") : li.server);
    line(tr("Cuenta"), li.account.isEmpty() ? "-" : li.account);
    Verdict reg = li.registered ? Verdict{Verdict::Ok, tr("Registrado (vence en %1 s)").arg(li.regExpiresSec)}
                                : Verdict{Verdict::Bad, tr("No registrado")};
    line(tr("Registro"), li.regCode ? QStringLiteral("%1 %2").arg(li.regCode).arg(li.regReason) : "-", reg);
    line(tr("Respuesta de la central"),
         li.serverRttMs < 0 ? tr("sin medir") : tr("%1 ms").arg(li.serverRttMs),
         grade(li.serverRttMs, 100, 400, tr("rápida"), tr("lenta"), tr("muy lenta")));
    if (!m_testResult.isEmpty()) line(tr("Última prueba"), m_testResult);
    endSection();

    // ---- Este equipo
    section(tr("ESTE EQUIPO"));
    line(tr("Señalización SIP"), li.sipLocal.isEmpty() ? "-" : tr("%1 (UDP)").arg(li.sipLocal));
    line(tr("Puertos de audio"), tr("UDP %1 a %2 (RTP/RTCP)")
                                     .arg(SipEngine::kRtpPortStart)
                                     .arg(SipEngine::kRtpPortStart + SipEngine::kRtpPortRange - 1));
    line(tr("Audio"), m_engine->hasAudio() ? tr("dispositivo OK") : tr("sin dispositivo"),
         m_engine->hasAudio() ? Verdict{Verdict::Ok, tr("micrófono y parlante disponibles")}
                              : Verdict{Verdict::Bad, tr("no se encontró placa de sonido")});
    endSection();

    // ---- Llamada
    section(tr("LLAMADA EN CURSO"));
    if (!s.active) {
        line(tr("Estado"), tr("sin llamada"),
             {Verdict::Unknown, tr("hacé una llamada (por ejemplo, a otro interno) para medir la voz")});
        endSection();
        return out;
    }
    const Verdict all = overall(s);
    line(tr("Calidad general"), all.text, all);
    line(tr("Con"), s.remote);
    line(tr("Duración"), QStringLiteral("%1:%2").arg(s.seconds / 60).arg(s.seconds % 60, 2, 10, QLatin1Char('0')));
    line(tr("Códec"), QStringLiteral("%1 · %2 kHz").arg(s.codec).arg(s.clockRate / 1000.0));

    // Audio que entra: si no llega nada, son puertos bloqueados o NAT
    Verdict rx;
    if (s.rxPkt > 0) rx = {Verdict::Ok, tr("llega audio desde %1").arg(s.srcRtp.isEmpty() ? "?" : s.srcRtp)};
    else if (s.seconds < 3) rx = {Verdict::Unknown, tr("esperando paquetes...")};
    else rx = {Verdict::Bad, tr("no llega ningún paquete de voz: revisar firewall/NAT, puertos UDP de audio hacia %1")
                                 .arg(s.localRtp)};
    line(tr("Voz entrante"), tr("%1 paquetes recibidos").arg(s.rxPkt), rx);

    // Audio que sale: sólo lo confirma el otro extremo con sus reportes RTCP
    Verdict tx;
    if (s.remoteReports) tx = {Verdict::Ok, tr("el otro extremo confirma que recibe (RTCP)")};
    else if (s.seconds < 10) tx = {Verdict::Unknown, tr("esperando confirmación del otro extremo...")};
    else tx = {Verdict::Warn, tr("sin confirmación del otro extremo (no manda RTCP o no le llega la voz)")};
    line(tr("Voz saliente"), tr("%1 paquetes enviados").arg(s.txPkt), tx);

    // NAT: el audio llega de una IP distinta a la que se negoció en el SDP
    if (!s.srcRtp.isEmpty() && !s.remoteRtp.isEmpty() && hostOf(s.srcRtp) != hostOf(s.remoteRtp))
        line(tr("NAT"), tr("negociado %1, llega de %2").arg(s.remoteRtp, s.srcRtp),
             {Verdict::Warn, tr("hay NAT en el camino; si se corta el audio, revisar el NAT de la central o del router")});
    else
        line(tr("Direcciones de audio"), tr("local %1 · remoto %2").arg(s.localRtp, s.remoteRtp));

    line(tr("Latencia (ida y vuelta)"),
         s.rttMs < 0 ? tr("midiendo...") : tr("%1 ms (máx. %2 ms)").arg(s.rttMs, 0, 'f', 0).arg(s.rttMaxMs, 0, 'f', 0),
         grade(s.rttMs, kRttOk, kRttWarn, tr("buena"), tr("se nota la demora"), tr("demora alta: se pisan al hablar")));
    line(tr("Jitter entrante"), tr("%1 ms").arg(s.rxJitterMs, 0, 'f', 1),
         grade(s.rxPkt ? s.rxJitterMs : -1, kJitOk, kJitWarn, tr("estable"), tr("algo irregular"), tr("muy irregular: voz entrecortada")));
    if (s.remoteReports)
        line(tr("Jitter saliente"), tr("%1 ms").arg(s.txJitterMs, 0, 'f', 1),
             grade(s.txJitterMs, kJitOk, kJitWarn, tr("estable"), tr("algo irregular"), tr("muy irregular")));
    const double rxl = pct(s.rxLoss, s.rxPkt);
    line(tr("Pérdida entrante"), rxl < 0 ? "-" : tr("%1 % (%2 paquetes)").arg(rxl, 0, 'f', 1).arg(s.rxLoss),
         grade(rxl, kLossOk, kLossWarn, tr("sin pérdidas"), tr("algunas pérdidas"), tr("muchas pérdidas: voz cortada")));
    if (s.remoteReports) {
        const double txl = pct(s.txLoss, s.txPkt);
        line(tr("Pérdida saliente"), txl < 0 ? "-" : tr("%1 % (%2 paquetes)").arg(txl, 0, 'f', 1).arg(s.txLoss),
             grade(txl, kLossOk, kLossWarn, tr("sin pérdidas"), tr("algunas pérdidas"), tr("muchas pérdidas")));
    }
    line(tr("Búfer de jitter"), tr("%1 ms de retardo agregado").arg(s.jbufDelayMs));
    endSection();
    return out;
}
