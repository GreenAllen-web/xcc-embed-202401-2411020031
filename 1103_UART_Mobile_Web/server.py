#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""串口上报 + 手机网页监测 上位机

用法：
    py server.py --list
    py server.py --port COM3 --http 8765
"""

import argparse
import json
import threading
import time
from collections import deque
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
import sys

try:
    import serial
    from serial.tools import list_ports
except ImportError:                                      # pragma: no cover
    print("缺少 pyserial：py -m pip install pyserial")
    sys.exit(1)

ROOT = os.path.dirname(os.path.abspath(__file__))
STALE_SECONDS = 6.0          # 超过 6 s 无有效样本视为过期
HISTORY_MAX = 180            # 趋势图保留 180 个样本


class Station(object):
    """串口状态 + 缓存，供网页读取"""

    def __init__(self):
        self.lock = threading.Lock()
        self.ser = None
        self.port = None
        self.connected = False
        self.temp = None
        self.humi = None
        self.seq = None
        self.received_at = None
        self.sensor_status = "无数据"
        self.history = deque(maxlen=HISTORY_MAX)
        self.last_seq = None
        self.sync = {"ok": None, "detail": "未校时", "at": None}
        self.events = []                       # 校时握手期间的串口事件
        self.ev_cv = threading.Condition()
        self.running = True

    # ---------------------------------------------------------------- 串口
    def open(self, port, baud=115200):
        self.port = port
        self.ser = serial.Serial(port, baud, timeout=0.1)
        self.connected = True
        threading.Thread(target=self._reader, daemon=True).start()

    def _reader(self):
        buf = b""
        while self.running:
            try:
                chunk = self.ser.read(256)
            except Exception:
                self.connected = False
                time.sleep(0.5)
                continue
            if not chunk:
                continue
            if not self.connected:
                self.connected = True
            buf += chunk
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                text = line.decode("ascii", "replace").strip()
                if text:
                    self._handle(text)

    def _handle(self, text):
        parts = text.split(",")
        tag = parts[0].upper()

        with self.lock:
            if tag == "ENV" and len(parts) >= 5:
                try:
                    seq = int(parts[1])
                    temp = float(parts[2])
                    humi = float(parts[3])
                    ok = parts[4].upper() == "OK"
                except ValueError:
                    return
                if ok:
                    self.temp, self.humi, self.seq = temp, humi, seq
                    self.received_at = time.time()
                    self.sensor_status = "采集正常"
                    self.history.append((self.received_at, temp, humi))
                    # 序号回退说明开发板复位过，清掉旧校时提示
                    if self.last_seq is not None and seq < self.last_seq:
                        self.sync = {"ok": None, "detail": "开发板已复位，请重新校时", "at": None}
                    self.last_seq = seq
            elif tag == "ERR":
                code = parts[-1] if parts else "?"
                self.sensor_status = "采集异常(ERR %s)，保留上次有效读数" % code
            elif tag in ("ACK", "INVALID", "TIME"):
                self._push_event(text, parts)

        if tag in ("ACK", "INVALID", "TIME"):
            with self.ev_cv:
                self.events.append((time.time(), tag, parts))
                self.ev_cv.notify_all()

    def _push_event(self, text, parts):
        pass

    # ---------------------------------------------------------------- 快照
    def snapshot(self):
        now = time.time()
        with self.lock:
            age = None if self.received_at is None else round(now - self.received_at, 1)
            stale = (self.received_at is None) or (age > STALE_SECONDS)
            hist = [{"t": t, "temp": tp, "humi": hm} for (t, tp, hm) in self.history]
            return {
                "connected": bool(self.connected),
                "stale": bool(stale),
                "age": age,
                "sensor_status": self.sensor_status,
                "temp": self.temp,
                "humi": self.humi,
                "seq": self.seq,
                "received_at": (datetime.fromtimestamp(self.received_at).strftime("%H:%M:%S")
                                if self.received_at else None),
                "history": hist,
                "sync": self.sync,
                "port": self.port,
                "server_time": datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
            }

    # ---------------------------------------------------------------- 校时
    def sync_time(self, deadline=3.0):
        """0xFF 探测 → 补 6 字节 → 真实 7 字节日期 → 等 TIME,OK"""
        t_start = time.time()
        with self.ev_cv:
            self.events.clear()

        def wait_for(kind, timeout):
            end = time.time() + timeout
            with self.ev_cv:
                while True:
                    for ev in self.events:
                        if ev[1] == kind:
                            return ev
                    left = end - time.time()
                    if left <= 0:
                        return None
                    self.ev_cv.wait(left)

        def remaining():
            return deadline - (time.time() - t_start)

        try:
            self.ser.reset_input_buffer()
            self.ser.write(b"\xff")
            if wait_for("INVALID", min(0.8, remaining())) is None:
                return self._sync_fail("探测无响应（开发板未连接或串口被占用）")

            # 探测已让开发板把分组位置清零，丢弃探测产生的应答后直接发真实日期包
            time.sleep(0.05)
            self.ser.reset_input_buffer()

            now = datetime.now()
            iso = now.isoweekday()
            pkt = bytes([now.year - 2000, now.month, now.day, iso,
                         now.hour, now.minute, now.second])
            self.ser.write(pkt)

            ev = wait_for("TIME", max(0.2, remaining()))
            if ev is None:
                return self._sync_fail("等不到 TIME 确认（超时 %.1f s）" % deadline)
            ok = "OK" in [p.upper() for p in ev[2]]
            stamp = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
            if ok:
                self.sync = {"ok": True, "detail": "开发板已确认校时成功：" + stamp, "at": stamp}
                return {"ok": True, "detail": "开发板已确认校时成功", "time": stamp}
            self.sync = {"ok": False, "detail": "开发板返回 TIME,ERR（日期包不合法）", "at": stamp}
            return {"ok": False, "detail": "开发板返回 TIME,ERR（日期包不合法）"}
        except Exception as exc:                        # 串口异常
            return self._sync_fail("串口异常：%s" % exc)

    def _sync_fail(self, detail):
        self.sync = {"ok": False, "detail": detail, "at": datetime.now().strftime("%Y-%m-%d %H:%M:%S")}
        return {"ok": False, "detail": detail}


STATION = Station()


class Handler(BaseHTTPRequestHandler):
    server_version = "EnvStation/1.0"

    def log_message(self, fmt, *args):
        pass

    def _send(self, code, body, ctype="application/json; charset=utf-8"):
        data = body.encode("utf-8") if isinstance(body, str) else body
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path in ("/", "/index.html"):
            page = os.path.join(ROOT, "web", "index.html")
            with open(page, "rb") as f:
                self._send(200, f.read(), "text/html; charset=utf-8")
        elif self.path.startswith("/api/data"):
            self._send(200, json.dumps(STATION.snapshot(), ensure_ascii=False))
        else:
            self._send(404, "not found", "text/plain; charset=utf-8")

    def do_POST(self):
        if self.path.startswith("/api/sync"):
            length = int(self.headers.get("Content-Length") or 0)
            if length:
                self.rfile.read(length)
            result = STATION.sync_time()
            self._send(200 if result.get("ok") else 409, json.dumps(result, ensure_ascii=False))
        else:
            self._send(404, "not found", "text/plain; charset=utf-8")


def main():
    ap = argparse.ArgumentParser(description="串口上报 + 网页监测 上位机")
    ap.add_argument("--port", help="串口号，如 COM3")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--http", type=int, default=8765)
    ap.add_argument("--list", action="store_true", help="列出可用串口")
    args = ap.parse_args()

    if args.list or not args.port:
        ports = list(list_ports.comports())
        if not ports:
            print("未发现串口。请确认 USB 线已连接、开发板已上电。")
        for p in ports:
            print("%-8s %s" % (p.device, p.description))
        if args.list:
            return

    STATION.open(args.port, args.baud)
    srv = ThreadingHTTPServer(("0.0.0.0", args.http), Handler)
    print("串口 %s @ %d 已打开" % (args.port, args.baud))
    print("本机访问： http://127.0.0.1:%d/" % args.http)
    print("手机访问： http://<本机局域网IP>:%d/" % args.http)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        STATION.running = False
        if STATION.ser:
            STATION.ser.close()


if __name__ == "__main__":
    main()
