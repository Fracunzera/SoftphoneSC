// statsdialog.h - Ventana de estadísticas y diagnóstico: central, puertos y calidad de la voz.
#pragma once
#include <QDialog>
#include <QTimer>
#include "sipengine.h"

class QLabel;
class QPushButton;

// Evaluación de una medición: símbolo + texto (nunca solo color)
struct Verdict {
    enum Level { Ok, Warn, Bad, Unknown } level = Unknown;
    QString text;
    QString symbol() const;
    QString color() const;
};

class StatsDialog : public QDialog {
    Q_OBJECT
public:
    explicit StatsDialog(SipEngine *engine, QWidget *parent = nullptr);

    // Calidad general de la llamada (la usa también la ventana principal)
    static Verdict overall(const SipEngine::CallStats &s);

private:
    void refresh();
    QString buildReport(bool html) const;

    SipEngine *m_engine;
    QLabel *m_view;
    QPushButton *m_testBtn;
    QTimer m_timer;
    QString m_testResult;
};
