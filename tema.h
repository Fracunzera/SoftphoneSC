// tema.h - Estilo visual (misma paleta que Redportes: azul #2563eb, pizarra #0f172a).
#pragma once
#include <QString>

namespace Tema {
inline const char *kAzul = "#2563eb";
inline const char *kVerde = "#16a34a";
inline const char *kRojo = "#dc2626";
inline const char *kAmbar = "#b45309";

inline QString hojaDeEstilo() {
    return QStringLiteral(R"(
QWidget { color: #0f172a; font-size: 10pt; }
QMainWindow, QDialog { background: #f8fafc; }
QLabel#rotulo { color: #2563eb; font-weight: 700; font-size: 8pt; letter-spacing: 2px; }
QLabel#titulo { font-weight: 700; font-size: 13pt; }
QLabel#sutil, QLabel[sutil="true"] { color: #64748b; }
QTabWidget::pane { border: 1px solid #e2e8f0; border-radius: 10px; background: white; top: -1px; }
QTabBar::tab { background: transparent; color: #64748b; padding: 7px 12px; border: none;
               border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: #2563eb; border-bottom: 2px solid #2563eb; font-weight: 600; }
QTabBar::tab:hover { color: #0f172a; }
QPushButton, QToolButton { background: white; border: 1px solid #cbd5e1; border-radius: 8px; padding: 6px 12px; }
QPushButton:hover, QToolButton:hover { border-color: #2563eb; }
QPushButton:pressed, QToolButton:pressed { background: #eff6ff; }
QPushButton:disabled { color: #94a3b8; background: #f1f5f9; border-color: #e2e8f0; }
QPushButton:checked { background: #eff6ff; border-color: #2563eb; }
QPushButton#tecla { font-size: 16pt; border-radius: 12px; }
QPushButton#principal { background: #2563eb; color: white; border: none; font-weight: 600; }
QPushButton#principal:hover { background: #1d4ed8; }
QLineEdit, QComboBox { background: white; border: 1px solid #cbd5e1; border-radius: 8px; padding: 6px 8px; }
QLineEdit:focus, QComboBox:focus { border-color: #2563eb; }
QListWidget { background: white; border: none; }
QListWidget::item { padding: 5px 4px; border-bottom: 1px solid #f1f5f9; }
QListWidget::item:selected { background: #eff6ff; color: #0f172a; }
QMenu { background: white; border: 1px solid #e2e8f0; padding: 4px; }
QMenu::item { padding: 6px 18px; border-radius: 6px; }
QMenu::item:selected { background: #eff6ff; color: #0f172a; }
QScrollArea { border: 1px solid #e2e8f0; border-radius: 10px; background: white; }
QScrollArea > QWidget > QWidget { background: white; }
QFrame#aviso { background: #eff6ff; border: 1px solid #bfdbfe; border-radius: 10px; }
QRadioButton, QCheckBox { spacing: 6px; }
)");
}
}
