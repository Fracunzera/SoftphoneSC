#!/usr/bin/env python3
"""Servidor de aprovisionamiento y directorio del Softphone Santa Cruz.

Lee los internos de un CSV y atiende:
  POST /aprovisionar     {"interno": "1001", "pin": "1234"}  -> configuración de la cuenta
  GET  /directorio.json  lista de internos publicados (nombre, interno, organismo)

Uso:
  python3 prov_server.py --central IP-DE-LA-CENTRAL --csv internos.csv --puerto 8080 \
      --url-publica http://192.168.1.20:8080

Solo usa la biblioteca estándar de Python. El CSV tiene claves SIP:
dejalo legible solo por el usuario que corre el servicio (chmod 600).
"""
import argparse, csv, hmac, json, os, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

MAX_FALLOS = 5          # intentos fallidos de PIN por IP...
VENTANA = 300           # ...cada 5 minutos

args = None
internos = {}           # interno -> fila del CSV
csv_mtime = 0
lock = threading.Lock()
fallos = {}             # ip -> [timestamps]


def cargar_csv():
    """Recarga el CSV si cambió (se puede editar sin reiniciar el servicio)."""
    global internos, csv_mtime
    m = os.path.getmtime(args.csv)
    if m == csv_mtime:
        return
    nuevos = {}
    with open(args.csv, newline="", encoding="utf-8") as f:
        for fila in csv.DictReader(f):
            fila = {k.strip(): (v or "").strip() for k, v in fila.items() if k}
            if fila.get("interno"):
                nuevos[fila["interno"]] = fila
    internos, csv_mtime = nuevos, m
    print(f"[csv] {len(internos)} internos cargados")


def bloqueado(ip):
    ahora = time.time()
    lista = [t for t in fallos.get(ip, []) if ahora - t < VENTANA]
    fallos[ip] = lista
    return len(lista) >= MAX_FALLOS


class Handler(BaseHTTPRequestHandler):
    server_version = "SoftphoneSC-Prov/1.0"

    def responder(self, codigo, datos):
        cuerpo = json.dumps(datos, ensure_ascii=False).encode("utf-8")
        self.send_response(codigo)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(cuerpo)))
        self.end_headers()
        self.wfile.write(cuerpo)

    def do_GET(self):
        if self.path.split("?")[0] != "/directorio.json":
            return self.responder(404, {"error": "no encontrado"})
        with lock:
            cargar_csv()
            lista = [
                {"nombre": r.get("nombre", ""), "interno": r["interno"], "organismo": r.get("organismo", "")}
                for r in internos.values()
                if r.get("publicar", "si").lower() in ("si", "sí", "1", "true", "")
            ]
        lista.sort(key=lambda r: r["nombre"].lower())
        self.responder(200, lista)

    def do_POST(self):
        if self.path != "/aprovisionar":
            return self.responder(404, {"error": "no encontrado"})
        ip = self.client_address[0]
        with lock:
            if bloqueado(ip):
                return self.responder(429, {"error": "demasiados intentos, esperá unos minutos"})
            try:
                largo = min(int(self.headers.get("Content-Length", 0)), 4096)
                pedido = json.loads(self.rfile.read(largo) or b"{}")
            except Exception:
                return self.responder(400, {"error": "pedido inválido"})
            cargar_csv()
            interno = str(pedido.get("interno", "")).strip()
            pin = str(pedido.get("pin", ""))
            fila = internos.get(interno)
            if not fila or not fila.get("pin") or not hmac.compare_digest(fila["pin"], pin):
                fallos.setdefault(ip, []).append(time.time())
                print(f"[prov] PIN incorrecto: interno={interno!r} desde {ip}")
                return self.responder(401, {"error": "interno o PIN incorrectos"})
            fallos.pop(ip, None)
        print(f"[prov] aprovisionado interno {interno} desde {ip}")
        self.responder(200, {
            "servidor": args.central,
            "interno": interno,
            "usuario": fila.get("usuario") or interno,
            "clave": fila.get("clave", ""),
            "nombre": fila.get("nombre", ""),
            "directorio": args.url_publica.rstrip("/") + "/directorio.json" if args.url_publica else "",
        })

    def log_message(self, fmt, *a):
        pass   # los eventos importantes ya se imprimen arriba


def main():
    global args
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--central", required=True, help="IP o nombre de la central SIP (ej. 192.168.1.10)")
    p.add_argument("--csv", default="internos.csv", help="archivo con los internos")
    p.add_argument("--puerto", type=int, default=8080)
    p.add_argument("--escuchar", default="0.0.0.0", help="IP donde escuchar")
    p.add_argument("--url-publica", default="", help="URL con la que los softphones llegan a este servidor")
    args = p.parse_args()
    cargar_csv()
    print(f"Escuchando en {args.escuchar}:{args.puerto} - central {args.central}")
    ThreadingHTTPServer((args.escuchar, args.puerto), Handler).serve_forever()


if __name__ == "__main__":
    main()
