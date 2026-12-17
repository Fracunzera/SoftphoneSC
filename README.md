<p align="center">
  <img src="docs/icono.png" width="96" alt="">
</p>

<h1 align="center">Softphone Santa Cruz</h1>

<p align="center">
  <b>Teléfono de escritorio (SIP) para la red del Gobierno de la Provincia de Santa Cruz.</b><br>
  Se instala con un par de clics, se configura con el interno y un PIN,<br>
  y trae estadísticas para ver si la voz pasa bien: latencia, jitter, pérdida y puertos.
</p>

<p align="center">
  <a href="https://github.com/Fracunzera/SoftphoneSC/releases/latest/download/SoftphoneSC-Windows-instalador.exe">
    <img src="https://img.shields.io/badge/%E2%AC%87%20DESCARGAR%20PARA%20WINDOWS-instalador-2563eb?style=for-the-badge" alt="Descargar para Windows (instalador)" height="44">
  </a>
  &nbsp;
  <a href="https://github.com/Fracunzera/SoftphoneSC/releases/latest/download/SoftphoneSC-Windows-portable.zip">
    <img src="https://img.shields.io/badge/%E2%AC%87%20VERSI%C3%93N%20PORTABLE-sin%20instalar-0f172a?style=for-the-badge" alt="Descargar versión portable" height="44">
  </a>
  &nbsp;
  <a href="https://github.com/Fracunzera/SoftphoneSC/releases/latest/download/SoftphoneSC-Linux-x86_64.AppImage">
    <img src="https://img.shields.io/badge/%E2%AC%87%20LINUX-AppImage-16a34a?style=for-the-badge" alt="Descargar para Linux (AppImage)" height="44">
  </a>
</p>

<p align="center">
  Hecho por <a href="https://github.com/Fracunzera"><b>Fracunzera</b></a> · Subsecretaría de Informática
</p>

<p align="center">
  <sub>Gratis y de código abierto (GPL v2) · Windows 10/11 · Linux (AppImage, .deb, .rpm) ·
  <a href="https://github.com/Fracunzera/SoftphoneSC/releases">versiones anteriores</a></sub>
</p>

---

## Cómo descargarlo e instalarlo

No hace falta saber nada de GitHub: tocá uno de los botones de arriba y listo.

**Opción 1 — Instalador** (lo más simple)

1. Tocá **«Descargar para Windows»**. Se baja el archivo `SoftphoneSC-Windows-instalador.exe`.
2. Abrilo desde la carpeta *Descargas*.
3. Si aparece **«Windows protegió su PC»**, tocá **Más información** y después **Ejecutar de todas formas**. Aparece porque el programa es nuevo y no está firmado digitalmente: es normal en programas gratuitos.
4. Tocá **Siguiente** hasta terminar. No pide permisos de administrador. Si lo instalás *para todos los usuarios* (como administrador), además agrega la regla del Firewall de Windows.
5. Se abre solo y te pide la cuenta: **interno y PIN** (te los da Informática), o los datos SIP completos en *Manual*.

**Opción 2 — Portable** (para llevar en un pendrive, sin instalar)

1. Tocá **«Versión portable»**. Se baja `SoftphoneSC-Windows-portable.zip`.
2. Clic derecho sobre el archivo → **Extraer todo…** (en el pendrive o donde quieras).
3. Entrá a la carpeta y abrí **`softphone-sc.exe`**. La cuenta y el historial se guardan en la carpeta `datos`, al lado del programa.

**Linux — AppImage** (Debian 12, Ubuntu 22.04 o más nuevo, Mint, Fedora…)

1. Tocá **«Linux»**. Se baja `SoftphoneSC-Linux-x86_64.AppImage`.
2. Dale permiso de ejecución: clic derecho → *Propiedades* → *Permisos* → **Permitir ejecutar como programa**. O en la terminal: `chmod +x SoftphoneSC-Linux-x86_64.AppImage`.
3. Doble clic para abrirlo. También están el [`.rpm`](https://github.com/Fracunzera/SoftphoneSC/releases/latest/download/SoftphoneSC-Linux.rpm) (Fedora) y el [`.deb`](https://github.com/Fracunzera/SoftphoneSC/releases/latest/download/SoftphoneSC-Linux.deb) (Debian/Ubuntu).

**Actualizaciones:** el softphone revisa solo si hay una versión nueva y muestra **«Actualizar ahora»**. Se cierra, se actualiza y se vuelve a abrir. También en *⚙ Opciones → Buscar actualizaciones*.

![Softphone Santa Cruz](docs/captura.png)

## Qué hace

- **Llamar y atender** con teclado, tonos DTMF para los menús de la central, silenciar y contador.
- **Transferir** una llamada en curso a otro interno, o **desviarla** sin atender mientras suena.
- **Directorio** de internos con búsqueda (sin importar tildes ni mayúsculas): doble clic y llama. Cuando te llaman, muestra el nombre.
- **Historial**: ↗ salientes, ↙ entrantes, ✖↙ perdidas. Doble clic para volver a llamar.
- **Estadísticas de conexión** (*⚙ Opciones → Estadísticas*):
  - si la central responde y en cuántos milisegundos;
  - puertos que usa (SIP y audio) para abrir en los firewalls;
  - en llamada: **si la voz entra y si sale** (paquetes RTP y confirmación RTCP del otro lado), **latencia** ida y vuelta, **jitter**, **pérdida** en los dos sentidos, códec y si hay **NAT** en el camino;
  - cada dato con ✔ ⚠ ✖ y una explicación en castellano;
  - **Copiar informe** para pegarlo en WhatsApp, Telegram o un ticket.
- **Calidad en vivo** al lado del contador: ✔ Buena, ⚠ Regular o ✖ Mala.
- **Configuración automática** con interno y PIN (servidor de aprovisionamiento propio, ver abajo).
- **Clave en el llavero del sistema** (Administrador de credenciales de Windows, GNOME Keyring o KWallet).
- **Elección de micrófono y parlante**, para auriculares USB.
- **Queda en la bandeja** junto al reloj para seguir recibiendo llamadas, y se abre al iniciar sesión.
- **Accesible**: los estados nunca se distinguen solo por color; siempre llevan símbolo y texto.

## Puertos

| Qué | Protocolo | Puerto |
|---|---|---|
| Señalización SIP | UDP | 5060 (si está ocupado, uno libre) |
| Audio (RTP/RTCP) | UDP | 4000 a 4199 |

El softphone manda un *keepalive* cada 15 segundos y audio continuo (sin supresión de silencios), así el firewall de Windows y los NAT no cierran el puerto y siguen entrando llamadas.

## Configuración automática (aprovisionamiento)

Para no cargar PC por PC: el usuario pone **interno y PIN**, y la central, la clave, el nombre y el directorio bajan solos.

El servidor es un solo archivo de Python sin dependencias, [`tools/prov_server.py`](tools/prov_server.py), que lee una planilla [`internos.csv`](tools/internos.ejemplo.csv):

```
interno,pin,usuario,clave,nombre,organismo,publicar
1001,4821,1001,clave-sip,Juan Pérez,Subsecretaría de Informática,si
```

**En el servidor Linux:**

```bash
sudo useradd -r -s /sbin/nologin softphone
sudo mkdir -p /opt/softphone-prov
sudo cp tools/prov_server.py /opt/softphone-prov/
sudo cp tools/internos.ejemplo.csv /opt/softphone-prov/internos.csv   # y cargarlo
sudo chown -R softphone: /opt/softphone-prov && sudo chmod 600 /opt/softphone-prov/internos.csv
sudo cp tools/softphone-prov.service /etc/systemd/system/
sudo nano /etc/systemd/system/softphone-prov.service   # IP-DE-LA-CENTRAL e IP-DEL-SERVIDOR
sudo systemctl daemon-reload && sudo systemctl enable --now softphone-prov
```

- El CSV se puede editar con el servicio andando: se recarga solo.
- Bloquea una IP después de 5 PIN incorrectos en 5 minutos.
- Funciona por HTTP, pensado para la red interna. Desde afuera, ponelo detrás de un proxy con HTTPS.

Para que el instalador ya traiga la dirección del servidor: en GitHub, *Settings → Secrets and variables → Actions → Variables*, creá `SOFTPHONE_PROV_URL` (por ejemplo `http://192.168.1.20:8080`) y publicá una versión.

## Para instalar en muchas PC

El instalador acepta los parámetros de Inno Setup. Por ejemplo, desde un script de inicio de GPO, para todos los usuarios y sin preguntas:

```bat
SoftphoneSC-Windows-instalador.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /ALLUSERS /TASKS="desktopicon,inicio"
```

## Compilar

### Windows (MSYS2)

En una PC con Windows 10/11, ejecutá:

```bat
powershell -NoExit -ExecutionPolicy Bypass -File tools\windows\build.ps1
```

Instala lo necesario (MSYS2 en `C:\msys64` e Inno Setup en `C:\dev\inno`), compila PJSIP y el softphone en `C:\dev`, y deja el instalador y el portable junto al script. La primera vez tarda unos 20 minutos.

### Linux

```bash
# Fedora
sudo dnf install gcc-c++ make cmake git openssl-devel libuuid-devel alsa-lib-devel \
     pulseaudio-libs-devel qt6-qtbase-devel qtkeychain-qt6-devel
# Debian/Ubuntu
sudo apt install build-essential cmake git libssl-dev uuid-dev libasound2-dev \
     libpulse-dev qt6-base-dev qtkeychain-qt6-dev

# PJSIP
git clone https://github.com/pjsip/pjproject.git && cd pjproject
echo '#define PJMEDIA_HAS_VIDEO 0' > pjlib/include/pj/config_site.h
./configure --prefix=$HOME/pjsip --disable-video CFLAGS="-fPIC"
make dep && make -j$(nproc) && make install && cd ..

# Softphone
export PKG_CONFIG_PATH=$HOME/pjsip/lib/pkgconfig
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/softphone-sc
```

### Publicar una versión

1. Cambiá el número en [`VERSION`](VERSION) y anotá los cambios en [`CHANGELOG.md`](CHANGELOG.md).
2. Commit y push.
3. En GitHub: *Releases → Draft a new release*, etiqueta `vX.Y.Z` (igual a `VERSION`) y *Publish*.
4. GitHub Actions compila el instalador, el portable, el AppImage, el `.deb` y el `.rpm`, prueba que arranquen y los sube a la versión. Los softphones instalados avisan solos.

## Estructura

```
├── main.cpp            arranque, instancia única, estilo
├── sipengine.*         motor SIP (PJSIP/pjsua2): registro, llamadas, transferencia, estadísticas
├── mainwindow.*        ventana principal
├── dialogs.*           cuenta y audio
├── statsdialog.*       estadísticas de conexión
├── provisioning.*      configuración con interno y PIN
├── updater.*           actualizaciones desde GitHub Releases
├── portable.*          instalado, portable o AppImage
├── credstore.*         clave en el llavero del sistema
├── tema.h              colores y estilo
├── recursos/           escudo, íconos, guía rápida, licencia
├── empaquetado/        instalador de Windows (Inno Setup)
└── tools/              servidor de aprovisionamiento y compilación en Windows
```

## Licencia

GPL v2 o posterior (ver [LICENSE](LICENSE)). Usa [PJSIP](https://www.pjsip.org) (GPL v2+) y [Qt 6](https://www.qt.io) (LGPL v3).
