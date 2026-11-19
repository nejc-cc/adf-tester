"""Upload a Nextion .tft to the display through the tester over WiFi (the same protocol as the web page).

usage:  python upload_tft.py <file.tft | http://.../file.tft> [--host adf-tester.local] [--baud 921600]

The ESP32 takes the file in 4096-byte blocks (/api/nex/begin, /api/nex/chunk?off=N) and answers each one on its
web socket with {"ev":"nex_up","next":N} - the display may ask to skip blocks it already has. Standard library only.
"""
import argparse, base64, json, os, queue, socket, struct, sys, threading, time, urllib.request

CHUNK = 4096


def ws_open(host, path="/ws"):
    s = socket.create_connection((host, 80), timeout=30)
    key = base64.b64encode(os.urandom(16)).decode()
    s.sendall(("GET %s HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
               "Sec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n\r\n" % (path, host, key)).encode())
    buf = b""
    while b"\r\n\r\n" not in buf:
        d = s.recv(1024)
        if not d:
            raise OSError("web socket closed during the handshake")
        buf += d
    head, rest = buf.split(b"\r\n\r\n", 1)
    if b" 101 " not in head.split(b"\r\n")[0]:
        raise OSError("web socket refused: %r" % head[:80])
    return s, rest


def ws_send(s, op, payload=b""):  # client frames are masked
    mask = os.urandom(4)
    n = len(payload)
    hdr = bytes([0x80 | op]) + (bytes([0x80 | n]) if n < 126 else bytes([0x80 | 126]) + struct.pack(">H", n))
    s.sendall(hdr + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(payload)))


def ws_reader(s, buf, out):
    def need(n):
        nonlocal buf
        while len(buf) < n:
            d = s.recv(65536)
            if not d:
                raise OSError("closed")
            buf += d
    try:
        while True:
            need(2)
            op, ln, i = buf[0] & 0x0F, buf[1] & 0x7F, 2
            if ln == 126:
                need(4)
                ln, i = struct.unpack(">H", buf[2:4])[0], 4
            elif ln == 127:
                need(10)
                ln, i = struct.unpack(">Q", buf[2:10])[0], 10
            need(i + ln)
            payload, buf = buf[i:i + ln], buf[i + ln:]
            if op == 1:
                out.put(payload.decode("utf-8", "replace"))
            elif op == 9:
                ws_send(s, 10, payload)
            elif op == 8:
                break
    except OSError:
        pass
    out.put(None)


def post(host, path, data, ctype):
    req = urllib.request.Request("http://%s%s" % (host, path), data=data, headers={"Content-Type": ctype}, method="POST")
    with urllib.request.urlopen(req, timeout=30) as r:
        return r.status


def next_up(events, timeout=15.0):
    end = time.time() + timeout
    while time.time() < end:
        try:
            m = events.get(timeout=max(0.1, end - time.time()))
        except queue.Empty:
            break
        if m is None:
            return {"error": "web socket closed"}
        try:
            ev = json.loads(m)
        except ValueError:
            continue
        if ev.get("ev") == "nex_up":
            return ev
    return {"error": "no answer"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("tft")
    ap.add_argument("--host", default="adf-tester.local")
    ap.add_argument("--baud", type=int, default=921600, choices=(115200, 921600))
    a = ap.parse_args()
    if a.tft.startswith(("http://", "https://")):
        with urllib.request.urlopen(a.tft, timeout=60) as r:
            data = r.read()
    else:
        data = open(a.tft, "rb").read()
    print("%s: %d bytes" % (a.tft, len(data)))

    s, rest = ws_open(a.host)
    events = queue.Queue()
    threading.Thread(target=ws_reader, args=(s, rest, events), daemon=True).start()
    time.sleep(0.5)  # the hello_web event first
    post(a.host, "/api/nex/begin", json.dumps({"size": len(data), "baud": a.baud}).encode(), "application/json")
    ev = next_up(events)
    sent, t0 = 0, time.time()
    while not ev.get("error") and not ev.get("done"):
        off = ev["next"]
        block = data[off:off + CHUNK]
        post(a.host, "/api/nex/chunk?off=%d" % off, block, "application/octet-stream")
        sent += len(block)
        ev = next_up(events)
        if not ev.get("error"):
            sys.stdout.write("\r%3d %%  sent %d KB" % (100 * ev.get("next", len(data)) // len(data), sent // 1024))
            sys.stdout.flush()
    print()
    if ev.get("error"):
        sys.exit("error: %s" % ev["error"])
    print("done in %.0f s: sent %d of %d KB, the display had the rest" % (time.time() - t0, sent // 1024, len(data) // 1024))


if __name__ == "__main__":
    main()
