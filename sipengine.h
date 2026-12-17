// sipengine.h - Motor SIP (PJSIP/pjsua2) separado de la interfaz.
// Todo PJSIP corre en el hilo de Qt: un QTimer llama a libHandleEvents(),
// así no hay que sincronizar hilos entre PJSIP y la interfaz.
#pragma once

#include <QObject>
#include <QTimer>
#include <QString>
#include <memory>
#include <QList>
#include <QElapsedTimer>

namespace pj { class Endpoint; class ToneGenerator; }
class SipAccount;
class SipCall;

class SipEngine : public QObject {
    Q_OBJECT
public:
    enum class RegState { Unregistered, Registering, Registered, Failed };
    enum class CallState { Idle, Calling, Ringing, Incoming, Connected };

    struct AudioDev { QString name; bool input; bool output; };

    // Rango de puertos UDP para el audio (RTP/RTCP): hay que permitirlo en los firewalls
    static constexpr int kRtpPortStart = 4000;
    static constexpr int kRtpPortRange = 200;

    struct LinkInfo {
        QString server, sipLocal, account;
        bool registered = false;
        int regCode = 0;
        QString regReason;
        int regExpiresSec = 0;
        int serverRttMs = -1;        // último tiempo de respuesta medido (-1 = sin medir)
    };

    struct CallStats {
        bool active = false;
        int seconds = 0;
        QString remote, codec;
        unsigned clockRate = 0;
        QString localRtp, remoteRtp, srcRtp;   // srcRtp: de dónde llega el audio de verdad
        unsigned rxPkt = 0, txPkt = 0;
        unsigned rxLoss = 0, txLoss = 0;       // txLoss: lo que informa el otro extremo por RTCP
        bool remoteReports = false;            // llegaron reportes RTCP del otro extremo
        double rxJitterMs = 0, txJitterMs = 0;
        double rttMs = -1, rttMaxMs = -1;
        int jbufDelayMs = 0;
    };

    explicit SipEngine(QObject *parent = nullptr);
    ~SipEngine() override;

    bool start(QString *error = nullptr);
    void registerAccount(const QString &server, const QString &extension,
                         const QString &user, const QString &password,
                         const QString &displayName = QString());
    void unregisterAccount();

    void makeCall(const QString &number);
    void answer();
    void hangup();
    void sendDtmf(const QString &digits);
    // En llamada: transferencia ciega (REFER). Sonando: desvío sin atender (302).
    void transfer(const QString &number);
    void setMuted(bool muted);

    // Audio: nombre vacío = dispositivo predeterminado del sistema
    QList<AudioDev> audioDevices() const;
    void setAudioDevices(const QString &capture, const QString &playback);
    bool hasAudio() const { return m_hasAudio; }

    // Diagnóstico
    LinkInfo linkInfo() const;
    CallStats callStats() const;
    void testServer();               // re-registra y mide cuánto tarda la central

    CallState callState() const { return m_callState; }
    QString server() const { return m_server; }

signals:
    void registrationChanged(SipEngine::RegState state, int code, const QString &reason);
    void callStateChanged(SipEngine::CallState state, const QString &remote, const QString &info);
    void incomingCall(const QString &remote);
    void callEnded(const QString &remote, bool incoming, bool answered, int seconds);
    void serverTested(int ms, int code, const QString &reason);
    void transferResult(bool ok, const QString &info);

private:
    friend class SipAccount;
    friend class SipCall;

    // Llamados desde los callbacks de pjsua2
    void onRegState(bool active, int code, const QString &reason);
    void onIncoming(SipCall *call);
    void onCallState(SipCall *call);
    void onCallMedia(SipCall *call);
    void onTransferStatus(SipCall *call, int code, const QString &reason, bool final);

    void setCallState(CallState s, const QString &info = QString());
    void startRinging();
    void stopRinging();
    void dropCall();

    std::unique_ptr<pj::Endpoint> m_ep;
    std::unique_ptr<SipAccount> m_account;
    SipCall *m_call = nullptr;
    std::unique_ptr<pj::ToneGenerator> m_ring;
    QTimer m_poll;
    QString m_server;
    QString m_remote;
    CallState m_callState = CallState::Idle;
    bool m_incoming = false;
    bool m_answered = false;
    qint64 m_connectedAt = 0;
    bool m_muted = false;
    bool m_hasAudio = true;
    int m_sipTransport = -1;
    QElapsedTimer m_regTimer;
    bool m_regPending = false;
    int m_serverRttMs = -1;
    QString m_transferTo;
};
