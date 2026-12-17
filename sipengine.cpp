// sipengine.cpp - Implementación del motor SIP sobre pjsua2.
#include "sipengine.h"

#include <pjsua2.hpp>
#include <QDateTime>
#include <QRegularExpression>

using namespace pj;

// ---------------------------------------------------------------- Cuenta SIP
class SipAccount : public Account {
public:
    explicit SipAccount(SipEngine *e) : m_engine(e) {}
    ~SipAccount() override { shutdown(); }

    void onRegState(OnRegStateParam &prm) override {
        AccountInfo ai = getInfo();
        m_engine->onRegState(ai.regIsActive, prm.code, QString::fromStdString(prm.reason));
    }
    void onIncomingCall(OnIncomingCallParam &prm) override;

private:
    SipEngine *m_engine;
};

// ---------------------------------------------------------------- Llamada
class SipCall : public Call {
public:
    SipCall(SipEngine *e, Account &acc, int callId = PJSUA_INVALID_ID)
        : Call(acc, callId), m_engine(e) {}

    void onCallState(OnCallStateParam &) override { m_engine->onCallState(this); }
    void onCallMediaState(OnCallMediaStateParam &) override { m_engine->onCallMedia(this); }
    void onCallTransferStatus(OnCallTransferStatusParam &prm) override {
        m_engine->onTransferStatus(this, prm.statusCode, QString::fromStdString(prm.reason), prm.finalNotify);
        prm.cont = !prm.finalNotify;
    }

private:
    SipEngine *m_engine;
};

void SipAccount::onIncomingCall(OnIncomingCallParam &prm) {
    auto *call = new SipCall(m_engine, *this, prm.callId);
    m_engine->onIncoming(call);
}

// Saca "2001" de "\"Juan\" <sip:2001@192.168.1.10>"
static QString prettyUri(const std::string &uri) {
    QString s = QString::fromStdString(uri);
    QRegularExpression re(QStringLiteral("^\\s*\"?([^\"<]*)\"?\\s*<?sips?:([^@>;]+)"));
    auto m = re.match(s);
    if (!m.hasMatch()) return s;
    QString name = m.captured(1).trimmed();
    QString num = m.captured(2);
    return name.isEmpty() || name == num ? num : QStringLiteral("%1 (%2)").arg(name, num);
}

// ---------------------------------------------------------------- Motor
SipEngine::SipEngine(QObject *parent) : QObject(parent) {
    connect(&m_poll, &QTimer::timeout, this, [this] {
        if (m_ep) m_ep->libHandleEvents(0);
    });
}

SipEngine::~SipEngine() {
    m_poll.stop();
    try {
        stopRinging();
        if (m_call) { CallOpParam op; op.statusCode = PJSIP_SC_DECLINE; try { m_call->hangup(op); } catch (...) {} }
        delete m_call; m_call = nullptr;
        m_ring.reset();
        m_account.reset();
        if (m_ep) m_ep->libDestroy();
    } catch (...) {}
}

bool SipEngine::start(QString *error) {
    try {
        m_ep = std::make_unique<Endpoint>();
        m_ep->libCreate();

        EpConfig cfg;
        cfg.uaConfig.threadCnt = 0;          // sin hilos propios: los eventos los atiende el QTimer
        cfg.uaConfig.mainThreadOnly = false;
        cfg.uaConfig.userAgent = "Softphone Santa Cruz 0.1";
        cfg.logConfig.level = 3;
        cfg.logConfig.consoleLevel = 3;
        cfg.medConfig.ecTailLen = 200;       // cancelación de eco
        cfg.medConfig.noVad = true;          // audio continuo: mantiene abierto el NAT y mide bien
        m_ep->libInit(cfg);

        TransportConfig tcfg;
        tcfg.port = 5060;                     // puerto SIP estándar; si está ocupado, uno libre
        try { m_sipTransport = m_ep->transportCreate(PJSIP_TRANSPORT_UDP, tcfg); }
        catch (Error &) { tcfg.port = 0; m_sipTransport = m_ep->transportCreate(PJSIP_TRANSPORT_UDP, tcfg); }
        m_ep->libStart();

        // Si no hay placa de sonido usable, seguimos sin audio para no colgar la app
        // Sin placa de sonido usamos un dispositivo nulo: así el audio (RTP) igual circula
        // y las estadísticas de red siguen sirviendo.
        try {
            AudDevManager &mgr = m_ep->audDevManager();
            bool in = false, out = false;
            for (const AudioDevInfo &d : mgr.enumDev2()) { in |= d.inputCount > 0; out |= d.outputCount > 0; }
            if (!in || !out) { mgr.setNullDev(); m_hasAudio = false; }
        } catch (Error &) { m_ep->audDevManager().setNullDev(); m_hasAudio = false; }

        m_poll.start(10);
        return true;
    } catch (Error &err) {
        if (error) *error = QString::fromStdString(err.info());
        return false;
    }
}

void SipEngine::registerAccount(const QString &server, const QString &extension,
                                const QString &user, const QString &password,
                                const QString &displayName) {
    if (!m_ep) return;
    m_server = server.trimmed();
    try {
        m_account.reset();   // si había una cuenta, se des-registra y se borra

        AccountConfig acfg;
        QString uri = "sip:" + extension.trimmed() + "@" + m_server;
        QString name = displayName.trimmed().remove('"');
        acfg.idUri = (name.isEmpty() ? uri : QStringLiteral("\"%1\" <%2>").arg(name, uri)).toStdString();
        acfg.regConfig.registrarUri = ("sip:" + m_server).toStdString();
        acfg.regConfig.timeoutSec = 300;
        acfg.regConfig.retryIntervalSec = 30;     // reintenta solo si se cae la central
        acfg.natConfig.udpKaIntervalSec = 15;     // mantiene abierto el firewall/NAT para llamadas entrantes
        acfg.mediaConfig.transportConfig.port = kRtpPortStart;      // audio en UDP 4000-4199
        acfg.mediaConfig.transportConfig.portRange = kRtpPortRange;
        acfg.sipConfig.authCreds.push_back(
            AuthCredInfo("digest", "*", user.trimmed().toStdString(), 0, password.toStdString()));

        m_account = std::make_unique<SipAccount>(this);
        emit registrationChanged(RegState::Registering, 0, tr("Conectando..."));
        m_regTimer.start();
        m_regPending = true;
        m_account->create(acfg);
    } catch (Error &err) {
        emit registrationChanged(RegState::Failed, 0, QString::fromStdString(err.reason));
    }
}

void SipEngine::unregisterAccount() {
    m_account.reset();
    emit registrationChanged(RegState::Unregistered, 0, tr("Sin registrar"));
}

void SipEngine::onRegState(bool active, int code, const QString &reason) {
    if (!m_account) return;   // eventos de una cuenta que ya borramos
    if (m_regPending) {
        m_regPending = false;
        m_serverRttMs = int(m_regTimer.elapsed());
        emit serverTested(m_serverRttMs, code, reason);
    }
    if (active && code / 100 == 2)
        emit registrationChanged(RegState::Registered, code, reason);
    else if (code / 100 == 2)  // 200 a un des-registro
        emit registrationChanged(RegState::Unregistered, code, reason);
    else
        emit registrationChanged(RegState::Failed, code, reason);
}

// ---------------------------------------------------------------- Diagnóstico
void SipEngine::testServer() {
    if (!m_account) { emit serverTested(-1, 0, tr("No hay cuenta configurada")); return; }
    try {
        m_regTimer.start();
        m_regPending = true;
        m_account->setRegistration(true);       // REGISTER nuevo: mide la respuesta de la central
    } catch (Error &err) {
        m_regPending = false;
        emit serverTested(-1, 0, QString::fromStdString(err.reason));
    }
}

SipEngine::LinkInfo SipEngine::linkInfo() const {
    LinkInfo li;
    li.server = m_server;
    li.serverRttMs = m_serverRttMs;
    try {
        if (m_ep && m_sipTransport >= 0)
            li.sipLocal = QString::fromStdString(m_ep->transportGetInfo(m_sipTransport).localName);
        if (m_account) {
            AccountInfo ai = m_account->getInfo();
            li.account = QString::fromStdString(ai.uri);
            li.registered = ai.regIsActive;
            li.regCode = ai.regStatus;
            li.regReason = QString::fromStdString(ai.regStatusText);
            li.regExpiresSec = int(ai.regExpiresSec);
        }
    } catch (...) {}
    return li;
}

SipEngine::CallStats SipEngine::callStats() const {
    CallStats s;
    if (!m_call || m_callState != CallState::Connected) return s;
    try {
        CallInfo ci = m_call->getInfo();
        int idx = -1;
        for (unsigned i = 0; i < ci.media.size(); ++i)
            if (ci.media[i].type == PJMEDIA_TYPE_AUDIO) { idx = int(i); break; }
        if (idx < 0) return s;
        s.active = true;
        s.remote = m_remote;
        s.seconds = int(QDateTime::currentSecsSinceEpoch() - m_connectedAt);

        StreamInfo si = m_call->getStreamInfo(unsigned(idx));
        s.codec = QString::fromStdString(si.codecName);
        s.clockRate = si.codecClockRate;
        s.remoteRtp = QString::fromStdString(si.remoteRtpAddress);

        MediaTransportInfo mt = m_call->getMedTransportInfo(unsigned(idx));
        s.localRtp = QString::fromStdString(mt.localRtpName);
        s.srcRtp = QString::fromStdString(mt.srcRtpName);

        StreamStat st = m_call->getStreamStat(unsigned(idx));
        s.rxPkt = st.rtcp.rxStat.pkt;
        s.rxLoss = st.rtcp.rxStat.loss;
        s.rxJitterMs = st.rtcp.rxStat.jitterUsec.mean / 1000.0;
        s.txPkt = st.rtcp.txStat.pkt;
        s.txLoss = st.rtcp.txStat.loss;
        s.remoteReports = st.rtcp.txStat.updateCount > 0;
        s.txJitterMs = st.rtcp.txStat.jitterUsec.mean / 1000.0;
        if (st.rtcp.rttUsec.n > 0) {
            s.rttMs = st.rtcp.rttUsec.mean / 1000.0;
            s.rttMaxMs = st.rtcp.rttUsec.max / 1000.0;
        }
        s.jbufDelayMs = int(st.jbuf.avgDelayMsec);
    } catch (...) {}
    return s;
}

// ---------------------------------------------------------------- Audio
static QString devName(const AudioDevInfo &d) {
    return QStringLiteral("%1 [%2]").arg(QString::fromStdString(d.name), QString::fromStdString(d.driver));
}

QList<SipEngine::AudioDev> SipEngine::audioDevices() const {
    QList<AudioDev> out;
    if (!m_ep || !m_hasAudio) return out;
    try {
        m_ep->audDevManager().refreshDevs();
        for (const AudioDevInfo &d : m_ep->audDevManager().enumDev2())
            out.append({devName(d), d.inputCount > 0, d.outputCount > 0});
    } catch (...) {}
    return out;
}

void SipEngine::setAudioDevices(const QString &capture, const QString &playback) {
    if (!m_ep || !m_hasAudio) return;
    int cap = PJMEDIA_AUD_DEFAULT_CAPTURE_DEV, play = PJMEDIA_AUD_DEFAULT_PLAYBACK_DEV;
    try {
        AudDevManager &mgr = m_ep->audDevManager();
        mgr.refreshDevs();
        AudioDevInfoVector2 devs = mgr.enumDev2();
        for (int i = 0; i < int(devs.size()); ++i) {
            const QString n = devName(devs[size_t(i)]);
            if (!capture.isEmpty() && n == capture && devs[size_t(i)].inputCount > 0) cap = i;
            if (!playback.isEmpty() && n == playback && devs[size_t(i)].outputCount > 0) play = i;
        }
        mgr.setCaptureDev(cap);
        mgr.setPlaybackDev(play);
    } catch (Error &err) {
        qWarning("No se pudo cambiar el dispositivo de audio: %s", err.info().c_str());
    }
}

// ---------------------------------------------------------------- Llamadas
void SipEngine::makeCall(const QString &number) {
    if (!m_account || m_call) return;
    QString num = number.trimmed();
    if (num.isEmpty()) return;
    QString uri = num.startsWith("sip:") ? num : QStringLiteral("sip:%1@%2").arg(num, m_server);

    m_call = new SipCall(this, *m_account);
    m_remote = num;
    m_incoming = false;
    m_answered = false;
    try {
        CallOpParam prm(true);
        setCallState(CallState::Calling, tr("Llamando..."));
        m_call->makeCall(uri.toStdString(), prm);
    } catch (Error &err) {
        setCallState(CallState::Idle, QString::fromStdString(err.reason));
        delete m_call; m_call = nullptr;
    }
}

void SipEngine::onIncoming(SipCall *call) {
    if (m_call) {   // ya hay una llamada: respondemos ocupado
        CallOpParam op; op.statusCode = PJSIP_SC_BUSY_HERE;
        try { call->hangup(op); } catch (...) {}
        delete call;
        return;
    }
    m_call = call;
    m_incoming = true;
    m_answered = false;
    m_remote = prettyUri(call->getInfo().remoteUri);
    try { CallOpParam op; op.statusCode = PJSIP_SC_RINGING; call->answer(op); } catch (...) {}
    setCallState(CallState::Incoming, tr("Llamada entrante"));
    startRinging();
    emit incomingCall(m_remote);
}

void SipEngine::answer() {
    if (!m_call || m_callState != CallState::Incoming) return;
    stopRinging();
    try { CallOpParam op; op.statusCode = PJSIP_SC_OK; m_call->answer(op); }
    catch (Error &err) { setCallState(m_callState, QString::fromStdString(err.reason)); }
}

void SipEngine::hangup() {
    if (!m_call) return;
    stopRinging();
    try {
        CallOpParam op;
        op.statusCode = (m_callState == CallState::Incoming) ? PJSIP_SC_DECLINE : PJSIP_SC_OK;
        m_call->hangup(op);
    } catch (Error &) {
        dropCall();   // la llamada ya no existía del lado de PJSIP
    }
}

void SipEngine::sendDtmf(const QString &digits) {
    if (!m_call || m_callState != CallState::Connected) return;
    try { m_call->dialDtmf(digits.toStdString()); } catch (...) {}
}

static QString toUri(const QString &number, const QString &server) {
    QString n = number.trimmed();
    return n.startsWith("sip:") ? n : QStringLiteral("sip:%1@%2").arg(n, server);
}

void SipEngine::transfer(const QString &number) {
    if (!m_call || number.trimmed().isEmpty()) return;
    const QString uri = toUri(number, m_server);
    m_transferTo = number.trimmed();
    try {
        if (m_callState == CallState::Incoming) {
            // Desvío: respondemos 302 con el nuevo destino; la central llama ahí
            stopRinging();
            CallOpParam op;
            op.statusCode = PJSIP_SC_MOVED_TEMPORARILY;
            SipHeader h;
            h.hName = "Contact";
            h.hValue = ("<" + uri + ">").toStdString();
            op.txOption.headers.push_back(h);
            m_call->hangup(op);
            emit transferResult(true, tr("Llamada desviada a %1").arg(m_transferTo));
        } else if (m_callState == CallState::Connected) {
            CallOpParam op(true);
            m_call->xfer(uri.toStdString(), op);
            setCallState(CallState::Connected, tr("Transfiriendo a %1...").arg(m_transferTo));
        }
    } catch (Error &err) {
        emit transferResult(false, tr("No se pudo transferir: %1").arg(QString::fromStdString(err.reason)));
    }
}

void SipEngine::onTransferStatus(SipCall *call, int code, const QString &reason, bool final) {
    if (call != m_call) return;
    if (code / 100 == 1 && !final) return;           // todavía sonando del otro lado
    if (code / 100 == 2) {
        emit transferResult(true, tr("Llamada transferida a %1").arg(m_transferTo));
        try { CallOpParam op; op.statusCode = PJSIP_SC_OK; m_call->hangup(op); } catch (...) {}
    } else if (final || code >= 300) {
        emit transferResult(false, tr("No se pudo transferir a %1 (%2 %3). Seguís en la llamada.")
                                       .arg(m_transferTo).arg(code).arg(reason));
    }
}

void SipEngine::setMuted(bool muted) {
    m_muted = muted;
    if (!m_call || m_callState != CallState::Connected) return;
    onCallMedia(m_call);   // reconecta el micrófono según el estado
}

void SipEngine::onCallState(SipCall *call) {
    if (call != m_call) return;
    CallInfo ci = call->getInfo();
    switch (ci.state) {
    case PJSIP_INV_STATE_CALLING:
        setCallState(CallState::Calling, tr("Llamando..."));
        break;
    case PJSIP_INV_STATE_EARLY:
        if (!m_incoming) setCallState(CallState::Ringing, tr("Sonando..."));
        break;
    case PJSIP_INV_STATE_CONFIRMED:
        stopRinging();
        m_answered = true;
        m_connectedAt = QDateTime::currentSecsSinceEpoch();
        setCallState(CallState::Connected, tr("En llamada"));
        break;
    case PJSIP_INV_STATE_DISCONNECTED: {
        stopRinging();
        int secs = m_answered ? int(QDateTime::currentSecsSinceEpoch() - m_connectedAt) : 0;
        QString why = (ci.lastStatusCode / 100 == 2 || m_answered)
                          ? tr("Llamada finalizada")
                          : QStringLiteral("%1 %2").arg(int(ci.lastStatusCode)).arg(QString::fromStdString(ci.lastReason));
        emit callEnded(m_remote, m_incoming, m_answered, secs);
        dropCall();
        setCallState(CallState::Idle, why);
        break;
    }
    default:
        break;
    }
}

void SipEngine::onCallMedia(SipCall *call) {
    if (call != m_call) return;
    CallInfo ci = call->getInfo();
    for (unsigned i = 0; i < ci.media.size(); ++i) {
        if (ci.media[i].type != PJMEDIA_TYPE_AUDIO) continue;
        if (ci.media[i].status != PJSUA_CALL_MEDIA_ACTIVE &&
            ci.media[i].status != PJSUA_CALL_MEDIA_REMOTE_HOLD) continue;
        try {
            AudioMedia aud = call->getAudioMedia(int(i));
            AudDevManager &mgr = m_ep->audDevManager();
            if (m_hasAudio && !mgr.sndIsActive()) {
                try { mgr.setCaptureDev(mgr.getCaptureDev()); }       // fuerza abrir la placa
                catch (Error &) { mgr.setNullDev(); m_hasAudio = false; }
            }
            aud.startTransmit(mgr.getPlaybackDevMedia());          // lo que llega -> parlante
            if (m_muted) mgr.getCaptureDevMedia().stopTransmit(aud);
            else         mgr.getCaptureDevMedia().startTransmit(aud); // micrófono -> llamada
        } catch (...) {}
    }
}

void SipEngine::dropCall() {
    // Borramos la llamada fuera del callback de PJSIP
    SipCall *c = m_call;
    m_call = nullptr;
    m_muted = false;
    if (c) QTimer::singleShot(0, this, [c] { delete c; });
}

void SipEngine::setCallState(CallState s, const QString &info) {
    m_callState = s;
    emit callStateChanged(s, m_remote, info);
}

// ---------------------------------------------------------------- Timbre
void SipEngine::startRinging() {
    try {
        if (!m_ring) {
            m_ring = std::make_unique<ToneGenerator>();
            m_ring->createToneGenerator();
        }
        ToneDesc t;
        t.freq1 = 440; t.freq2 = 480;          // timbre clásico
        t.on_msec = 1000; t.off_msec = 3000;
        t.volume = 0;
        ToneDescVector tones; tones.push_back(t);
        m_ring->play(tones, true);
        m_ring->startTransmit(m_ep->audDevManager().getPlaybackDevMedia());
    } catch (...) {}
}

void SipEngine::stopRinging() {
    if (!m_ring) return;
    try {
        m_ring->stop();
        m_ring->stopTransmit(m_ep->audDevManager().getPlaybackDevMedia());
    } catch (...) {}
}
