# GROUND STATION receiving code: PC receiver for the ESP32-CAM WiFi feed. Saves the person frames the ESP32-CAM sends over WiFi (TCP),
# plus an annotated copy with the detection boxes drawn, and a detections.csv log.
# Tested end to end with the ESP32-CAM -> STM32N6 pipeline in this repo (Nov and Dec 2026).
#
# How anyone can run it:
#   1. Flash the ESP32-CAM sketch from this repo (it starts a WiFi access point "ESP32CAM", password 12345678).
#   2. Join your PC to the "ESP32CAM" WiFi network. The PC must get the address 192.168.4.2
#      (check with ipconfig); if it differs, change PC_IP in the ESP32-CAM sketch to match.
#   3. Allow python.exe through Windows Firewall (Private and Public networks), otherwise nothing arrives.
#   4. pip install pillow
#   5. python pc_receiver.py
# Frames are saved in a folder called "victim_frames" next to this script (created automatically).
import os, socket, csv, datetime
from PIL import Image, ImageDraw

SAVE_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "victim_frames")   # change if you want another folder
HOST = "0.0.0.0"
PORT = 5005                                          # same as PC_PORT in the ESP32 sketch

os.makedirs(SAVE_DIR, exist_ok=True)
CSV_PATH = os.path.join(SAVE_DIR, "detections.csv")
if not os.path.exists(CSV_PATH):
    with open(CSV_PATH, "w", newline="") as f:
        csv.writer(f).writerow(["time", "id", "infer_ms", "n", "boxes(x y w h score%)"])


def recv_exact(conn, n):
    buf = b""
    while len(buf) < n:
        chunk = conn.recv(n - len(buf))
        if not chunk:
            raise ConnectionError("connection closed early")
        buf += chunk
    return buf


def recv_line(conn):
    buf = b""
    while not buf.endswith(b"\n"):
        c = conn.recv(1)
        if not c:
            raise ConnectionError("connection closed early")
        buf += c
        if len(buf) > 200:
            raise ValueError("header too long")
    return buf.decode().strip()


def parse_boxes(line):
    # line: F,<id>,<ms>,<W>,<H>,<n>[,x,y,w,h,score]*
    p = line.strip().split(",")
    fid, ms, n = int(p[1]), int(p[2]), int(p[5])
    boxes = []
    for i in range(n):
        x, y, w, h, s = (int(v) for v in p[6 + 5 * i: 11 + 5 * i])
        boxes.append((x, y, w, h, s))
    return fid, ms, n, boxes


def handle(conn):
    head = recv_line(conn)                      # PERSON,<id>,<jpeg_len>,<box_len>
    tag, fid, jlen, blen = head.split(",")
    jlen, blen = int(jlen), int(blen)
    box_line = recv_exact(conn, blen).decode().strip()
    jpeg = recv_exact(conn, jlen)
    fid, ms, n, boxes = parse_boxes(box_line)

    raw_path = os.path.join(SAVE_DIR, "person_%07d.jpg" % fid)
    ann_path = os.path.join(SAVE_DIR, "person_%07d_boxes.jpg" % fid)
    with open(raw_path, "wb") as f:
        f.write(jpeg)

    img = Image.open(raw_path).convert("RGB")
    d = ImageDraw.Draw(img)
    for (x, y, w, h, s) in boxes:
        d.rectangle([x, y, x + w, y + h], outline=(255, 0, 0), width=2)
        d.text((x + 2, max(0, y - 11)), "person %d%%" % s, fill=(255, 255, 0))
    img.save(ann_path, quality=92)

    with open(CSV_PATH, "a", newline="") as f:
        csv.writer(f).writerow([datetime.datetime.now().isoformat(timespec="seconds"), fid, ms, n,
                                " | ".join("%d %d %d %d %d" % b for b in boxes)])
    print("saved id=%d n=%d (%d bytes)" % (fid, n, jlen))


def main():
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((HOST, PORT))
    srv.listen(5)
    print("Listening on port %d, saving to %s" % (PORT, SAVE_DIR))
    while True:
        conn, addr = srv.accept()
        conn.settimeout(3)
        try:
            handle(conn)
        except Exception as e:
            print("bad frame from", addr, ":", e)
        finally:
            conn.close()


main()
