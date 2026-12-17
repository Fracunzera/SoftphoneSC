// portable.h - Cómo se está usando el programa (instalado, portable o AppImage).
#pragma once
#include <QString>

namespace Portable {
enum class Forma { Instalador, Portable, AppImage, Paquete };
Forma forma();
bool activo();                 // versión portable: hay un "portable.txt" al lado del .exe
QString carpetaPrograma();     // carpeta del ejecutable
QString carpetaDatos();        // portable: <programa>/datos ; si no, la carpeta de datos del usuario
void configurar();             // llamar al inicio: en portable, la configuración va a datos/
}
