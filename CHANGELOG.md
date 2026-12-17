# Cambios

## [1.0.0] - 2026-12-17

Primera versión.

- **Llamadas SIP**: registro en la central, llamar, atender, rechazar, colgar, silenciar y tonos DTMF.
- **Transferir** una llamada en curso (REFER) o **desviar** una llamada que está sonando (302).
- **Estadísticas de conexión**: respuesta de la central en ms, puertos SIP y de audio, y en llamada voz entrante y saliente, latencia, jitter, pérdida, códec y detección de NAT, con ✔ ⚠ ✖ y explicación. **Copiar informe** para mandar por chat.
- **Calidad en vivo** al lado del contador de la llamada.
- **Configuración automática** con interno y PIN (`tools/prov_server.py`).
- **Directorio** con búsqueda e **historial** de llamadas.
- **Clave en el llavero del sistema**.
- **Elección de micrófono y parlante**.
- **Bandeja del sistema** e inicio con la sesión.
- **Actualizaciones** desde la app: instalador, portable y AppImage se actualizan solos.
- Instalador de Windows (Inno Setup), versión portable, AppImage, `.deb` y `.rpm`.
- Keepalive cada 15 s y audio continuo: el firewall y los NAT no cortan las llamadas entrantes.
