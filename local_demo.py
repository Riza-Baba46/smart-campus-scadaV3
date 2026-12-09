"""Offline dashboard demo: Python 3.10+, standard library only, no real Telegram calls."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import argparse
import json
import threading
import time
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parent
FULL, EMPTY = 70, 130


def reading(distance):
    if distance < 0:
        return 'MEASURING', None
    if distance <= FULL:
        return 'FULL', 100
    if distance >= EMPTY:
        return 'EMPTY', 0
    return 'MEDIUM', ((EMPTY - distance) * 100 + (EMPTY - FULL)//2)//(EMPTY-FULL)


class Demo:
    def __init__(self):
        self.lock = threading.Lock()
        self.distance = 91
        self.started = time.monotonic()
        self.wifi = True
        self.pending = 0
        self.confirmed_empty = False
        self.last_valid = self.started

    def set_distance(self, value):
        if value < -1 or value > 1999:
            raise ValueError('Mesafe -1 veya 0–1999 mm olmalı.')
        with self.lock:
            self.distance = value
            if value >= 0:
                empty = value >= EMPTY
                if empty != self.confirmed_empty:
                    if not self.wifi:
                        self.pending += 1
                    self.confirmed_empty = empty

    def set_wifi(self, connected):
        with self.lock:
            self.wifi = connected
            if connected:
                self.pending = 0

    def snapshot(self):
        with self.lock:
            now = time.monotonic()
            s, pct = reading(self.distance)
            if pct is not None:
                self.last_valid = now
            return dict(device='node-towel-demo', location='Mühendislik Fakültesi / Peçetelik istasyonu (demo)',
                        distance_mm=self.distance,status=s,is_empty=s=='EMPTY',rssi=-56 if self.wifi else None,
                        level_percent=pct,sensor_valid=pct is not None,full_mm=FULL,empty_mm=EMPTY,
                        wifi_connected=self.wifi,ap_active=True,ip='127.0.0.1',telegram_state='DEMO',pending=self.pending,
                        dropped=0,uptime_s=int(now-self.started),sequence=int(now-self.started),
                        sample_age_ms=int((now-self.last_valid)*1000))


def make_server(demo, host='127.0.0.1', port=8080):
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            path = urlsplit(self.path).path
            if path == '/':
                body = (ROOT/'dashboard.html').read_bytes()
                kind = 'text/html; charset=utf-8'
            elif path == '/api/reading':
                body = json.dumps(demo.snapshot(), ensure_ascii=False).encode('utf-8')
                kind = 'application/json; charset=utf-8'
            else:
                self.send_error(404)
                return
            self.send_response(200)
            self.send_header('Content-Type',kind)
            self.send_header('Cache-Control','no-store')
            self.send_header('Content-Length',str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *args):
            pass
    return ThreadingHTTPServer((host,port),Handler)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host', default='127.0.0.1', help='Use 0.0.0.0 to test from your phone on a trusted LAN')
    parser.add_argument('--port', type=int, default=8080)
    args = parser.parse_args()
    demo = Demo()
    server = make_server(demo,args.host,args.port)
    worker = threading.Thread(target=server.serve_forever,daemon=True)
    worker.start()
    print(f'Panel: http://{args.host}:{args.port}  |  Simülasyon; gerçek Telegram mesajı gönderilmez.')
    print('d 100: 100 mm | p 25: %25 | error: sensör hatası | offline/online: Wi-Fi simülasyonu | 5: JSON | 0: çıkış')
    try:
        while True:
            parts = input('Komut: ').strip().lower().split()
            if not parts: continue
            try:
                if parts == ['0']: break
                elif len(parts)==2 and parts[0]=='d': demo.set_distance(int(parts[1]))
                elif len(parts)==2 and parts[0]=='p':
                    p=int(parts[1]);
                    if not 0<=p<=100: raise ValueError('Yüzde 0–100 olmalı.')
                    demo.set_distance(round(EMPTY-p*(EMPTY-FULL)/100))
                elif parts==['error']: demo.set_distance(-1)
                elif parts==['offline']: demo.set_wifi(False)
                elif parts==['online']: demo.set_wifi(True)
                elif parts==['5']: print(json.dumps(demo.snapshot(),ensure_ascii=False,indent=2))
                else: print('Geçersiz komut.')
            except ValueError as exc: print(exc)
    except (EOFError, KeyboardInterrupt): pass
    finally: server.shutdown(); server.server_close(); worker.join()

if __name__ == '__main__': main()
