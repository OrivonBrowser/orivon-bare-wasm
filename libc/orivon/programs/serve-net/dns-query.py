# dns-query.py <port> <name> [tcp]: asks 127.0.0.1 for the name's A record and prints the addresses of the answer.
import socket, struct, sys
port, name = int(sys.argv[1]), sys.argv[2]
ask = struct.pack(">6H", 0x1234, 0x0100, 1, 0, 0, 0) + b"".join(bytes([len(p)]) + p.encode() for p in name.split(".")) + b"\0" + struct.pack(">2H", 1, 1)
if sys.argv[3:] == ["tcp"]:
    s = socket.create_connection(("127.0.0.1", port), 30)
    s.sendall(struct.pack(">H", len(ask)) + ask)
    file = s.makefile("rb")
    reply = file.read(struct.unpack(">H", file.read(2))[0])
else:
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(30)
    s.sendto(ask, ("127.0.0.1", port))
    reply = s.recv(4096)
count = struct.unpack(">H", reply[6:8])[0]
def skip(at):
    while reply[at]:
        if reply[at] >= 0xC0:
            return at + 2
        at += reply[at] + 1
    return at + 1
at = skip(12) + 4
for _ in range(count):
    at = skip(at)
    kind, _, _, length = struct.unpack(">2HIH", reply[at:at + 10])
    at += 10
    if kind == 1:
        print(socket.inet_ntoa(reply[at:at + length]))
    at += length
print("rcode", reply[3] & 15)
