import socket
import re
from threading import Thread
from zeroconf import Zeroconf, ServiceInfo

sockets = []

def broadcast(msg):
    for s in list(sockets):
        try:
            s.send(msg)
        except Exception:
            sockets.remove(s)

# What each loco is doing. Every throttle is told of any change, as on a real station.
locos = {}

def loco_state(addr: int) -> dict:
    return locos.setdefault(addr, {"speed": 0, "forward": True, "functions": 0})

def broadcast_loco(addr: int):
    # <l cab reg speedByte functions>: bit 7 is forward, then 0 = stop, 1 = emergency stop, speed + 1
    l = loco_state(addr)
    speed = {0: 0, -1: 1}.get(l["speed"], l["speed"] + 1)
    reply = f"<l {addr} 0 {speed + 128 * l['forward']} {l['functions']}>\n"
    print(">> " + reply.strip())
    broadcast(reply.encode())

def split_commands(raw: str) -> list[str]:
    """Split a raw DCC-EX stream into individual <...> commands."""
    return re.findall(r'<[^>]+>', raw)

def handle_cmd(c: socket.socket, cmd: str):
    if len(cmd) < 2:
        c.send(b"<X>\n")
        return

    print("<< " + cmd)

    match cmd[1]:
        case "0":
            if len(cmd) > 3 and cmd[3] == "M":
                c.send(b"<p0 MAIN>\n")
            elif len(cmd) > 3 and cmd[3] == "P":
                c.send(b"<p0 PROG>\n")
            else:
                c.send(b"<p0>\n")

        case "1":
            if len(cmd) > 3 and cmd[3] == "M":
                c.send(b"<p1 MAIN>\n")
            elif len(cmd) > 3 and cmd[3] == "P":
                c.send(b"<p1 PROG>\n")
            elif len(cmd) > 3 and cmd[3] == "J":
                c.send(b"<p1 JOIN>\n")
            else:
                c.send(b"<p1>\n")

        case "s":
            c.send(b"<iDCC-EX V-5.2.76 / MEGA / STANDARD_MOTOR_SHIELD / 12345>\n")

        case "W":
            c.send(b"<w 4321>\n")

        case "R":
            c.send(b"<r 1423>\n")

        case "B":
            c.send(b"<r12345|32767|3 2 1 >\n")

        case "F":
            # <F ADDR FUNCTION ON>
            r = re.fullmatch(r"<F (\d+) (\d+) ([01])>", cmd)
            if not r:
                c.send(b"<X>\n")
                return
            addr, fn, on = map(int, r.groups())
            bit = 1 << fn
            l = loco_state(addr)
            l["functions"] = l["functions"] | bit if on else l["functions"] & ~bit
            broadcast_loco(addr)

        case "t":
            # <t ADDR> asks; <t ADDR SPEED DIR> drives, and speed -1 is an emergency stop
            r = re.fullmatch(r"<t (\d+)(?: (-?\d+) ([01]))?>", cmd)
            if not r:
                c.send(b"<X>\n")
                return
            addr = int(r[1])
            if r[2]:
                loco_state(addr).update(speed=max(-1, min(126, int(r[2]))), forward=r[3] == "1")
            broadcast_loco(addr)

        case "!":
            # Emergency stop for every loco
            for addr, l in list(locos.items()):
                l["speed"] = -1
                broadcast_loco(addr)

        case "-":
            # <- ADDR> forgets a loco. A real station sends no reply
            r = re.fullmatch(r"<- (\d+)>", cmd)
            if r:
                locos.pop(int(r[1]), None)

        case "#":
            c.send(b"<# 50>\n") # how many locos it can run; throttles use this as a heartbeat

        case "U":
            c.send(b"<p1 MAIN>\n")

        case "^":
            # CS consist: <^ addr1 [-]addr2 ...> = create/update, <^ addr> = delete
            inner = cmd[3:-1].strip()
            parts = inner.split()
            if len(parts) >= 2:
                # Echo back as CS confirmation so the library processes the consist
                reply = cmd + "\n"
                print(">> " + cmd)
                broadcast(reply.encode())
            elif len(parts) == 1:
                c.send(b"<O>\n")
            else:
                c.send(b"<X>\n")

        case _:
            c.send(b"<X>\n")

def throttle(c: socket.socket):
    sockets.append(c)
    buf = ""

    while True:
        try:
            data = c.recv(1024)
        except (ConnectionAbortedError, ConnectionResetError):
            break
        if not data:
            break

        buf += data.decode(errors="replace")
        cmds = split_commands(buf)
        # Trim processed commands from buffer; keep any partial tail
        last = buf.rfind('>')
        buf = buf[last + 1:] if last >= 0 else buf

        for cmd in cmds:
            handle_cmd(c, cmd)

    c.close()
    if c in sockets:
        sockets.remove(c)


s = socket.socket()
port = 2560

s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(('', port))
s.listen(5)

# Advertise via mDNS as _dccex._tcp, matching real DCC-EX CommandStation behaviour
local_ip = socket.gethostbyname(socket.gethostname())
zc = Zeroconf()
mdns_info = ServiceInfo(
    "_dccex._tcp.local.",
    "DCC-EX._dccex._tcp.local.",
    addresses=[socket.inet_aton(local_ip)],
    port=port,
    properties={"version": "5.2.76"},
)
zc.register_service(mdns_info)
print(f"CS emulator listening on port {port}, mDNS advertising as DCC-EX._dccex._tcp.local ({local_ip})")

try:
    while True:
        c, addr = s.accept()
        print("Got connection from", addr)
        Thread(target=throttle, args=(c,), daemon=True).start()
finally:
    zc.unregister_service(mdns_info)
    zc.close()
