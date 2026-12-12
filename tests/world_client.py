"""A small game client for testing the servers: it logs in, creates a character when the account
has none, enters the world, walks, speaks and leaves again.

  python tests/world_client.py --id test --pw test [--gateway 127.0.0.1:15779] [--captcha 0]
                               [--rounds 1] [--clients 1] [--log packets.txt] [--stay seconds]

It shares no code with the servers: handshake, cipher, count and CRC are written again here (only
the tables are read from the sources), so it also checks the bytes on the wire. --log writes every
packet (direction, opcode, size, bytes) for comparing two builds. Exit code 0: every step worked.
Use it with a test database only.
"""
import argparse, os, random, re, socket, struct, sys, threading, time

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
SECURITY = os.path.join(ROOT, 'JMX_Library', 'BSNet', 'security')
M32 = 0xFFFFFFFF


def read_tables():
    text = open(os.path.join(SECURITY, 'BlowFish.cpp'), encoding='latin-1').read()
    out = []
    for name in ('s_InitP', 's_InitS'):
        body = re.search(name + r'\[\d+\]\s*=\s*\{(.*?)\};', text, re.S).group(1)
        out.append([int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]+', body)])
    text = open(os.path.join(SECURITY, 'SecurityConstantsVSRO.inl'), encoding='latin-1').read()
    seeds = [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]+',
                                            re.search(r'\{(.*?)\}', text, re.S).group(1))]
    default = int(re.search(r'DEFAULT_COUNT_SEED\s+(0x[0-9A-Fa-f]+)', text).group(1), 16)
    return out[0], out[1], seeds, default


INIT_P, INIT_S, CRC_SEEDS, DEFAULT_COUNT_SEED = read_tables()


class BlowFish:
    def __init__(self, key):
        self.P = list(INIT_P)
        self.S = list(INIT_S)
        for i in range(18):
            self.P[i] ^= struct.unpack('>I', bytes(key[(i * 4 + j) % len(key)] for j in range(4)))[0]
        l = r = 0
        for table in (self.P, self.S):
            for i in range(0, len(table), 2):
                l, r = self.block(l, r, self.P)
                table[i], table[i + 1] = l, r
        self.back = self.P[::-1]

    def block(self, l, r, p):
        s = self.S
        for i in range(0, 16, 2):
            l ^= p[i]
            r ^= ((((s[l >> 24] + s[256 + (l >> 16 & 255)]) & M32) ^ s[512 + (l >> 8 & 255)])
                  + s[768 + (l & 255)]) & M32
            r ^= p[i + 1]
            l ^= ((((s[r >> 24] + s[256 + (r >> 16 & 255)]) & M32) ^ s[512 + (r >> 8 & 255)])
                  + s[768 + (r & 255)]) & M32
        return r ^ p[17], l ^ p[16]

    def run(self, data, p):
        data = data + b'\0' * (-len(data) % 8)
        out = b''
        for i in range(0, len(data), 8):
            out += struct.pack('<II', *self.block(*struct.unpack_from('<II', data, i), p))
        return out

    def encrypt(self, data):
        return self.run(data, self.P)

    def decrypt(self, data):
        return self.run(data, self.back)


def transform(key, salt, value):
    v = struct.pack('<I', value)
    return bytes(k ^ (k + v[i % 4] + salt & 255) for i, k in enumerate(key))


def lfsr(v):
    for _ in range(32):
        bit = (v ^ v >> 1 ^ v >> 2 ^ v >> 3 ^ v >> 5 ^ v >> 7) & 1
        v = ((v >> 1 | v << 31) & 0xFFFFFFFE) | bit
    return v


def string(s):
    b = s.encode('latin-1')
    return struct.pack('<H', len(b)) + b


class Reader:
    def __init__(self, data):
        self.data, self.pos = data, 0

    def get(self, fmt):
        v = struct.unpack_from('<' + fmt, self.data, self.pos)
        self.pos += struct.calcsize('<' + fmt)
        return v[0] if len(v) == 1 else v

    def string(self):
        n = self.get('H')
        self.pos += n
        return self.data[self.pos - n:self.pos].decode('latin-1')


class Failed(Exception):
    pass


class Connection:
    def __init__(self, host, port, name, log, identity='SR_Client'):
        self.name, self.log = name, log
        self.sock = socket.create_connection((host, port), 10)
        self.buf = b''
        self.massive = None
        self.options = 0
        self.seen = {}
        self.handshake()
        self.send(0x2001, string(identity) + b'\0')
        self.expect(0x2001)

    def recv_raw(self, timeout):
        end = time.time() + timeout
        while True:
            if len(self.buf) >= 6:
                size = struct.unpack_from('<H', self.buf)[0]
                n = size & 0x7FFF
                total = (n + 4 + 7 & ~7) + 2 if size & 0x8000 else n + 6
                if len(self.buf) >= total:
                    body = self.buf[2:total]
                    self.buf = self.buf[total:]
                    if size & 0x8000:
                        body = self.cipher.decrypt(body)
                    opcode, count, crc = struct.unpack_from('<HBB', body)
                    if count or crc:
                        raise Failed('%s: a packet to the client has a count or CRC' % self.name)
                    return opcode, body[4:4 + n]
            left = end - time.time()
            if left <= 0:
                return None
            self.sock.settimeout(left)
            try:
                data = self.sock.recv(65536)
            except socket.timeout:
                return None
            if not data:
                raise Failed('%s: connection closed by the server' % self.name)
            self.buf += data

    def recv(self, timeout=15.0):
        """The next message (opcode, data), massive ones put together; None after the timeout."""
        while True:
            m = self.recv_raw(timeout)
            if m is None:
                return None
            opcode, data = m
            if opcode == 0x600D:
                if data[0] == 1:
                    count, inner = struct.unpack_from('<HH', data, 1)
                    self.massive = [inner, count, b'']
                    if count:
                        continue
                else:
                    self.massive[1] -= 1
                    self.massive[2] += data[1:]
                    if self.massive[1]:
                        continue
                opcode, data = self.massive[0], self.massive[2]
            self.note('<', opcode, data)
            self.seen[opcode] = self.seen.get(opcode, 0) + 1
            return opcode, data

    def note(self, way, opcode, data):
        if self.log:
            self.log.write('%s %s %04X %5d %s\n' % (self.name, way, opcode, len(data), data.hex()))

    def expect(self, *opcodes, timeout=20.0, also=None):
        end = time.time() + timeout
        while time.time() < end:
            m = self.recv(max(0.1, end - time.time()))
            if m is None:
                break
            if m[0] in opcodes:
                return m if len(opcodes) > 1 else m[1]
            if also:
                also(*m)
        raise Failed('%s: no answer %s; got %s' % (
            self.name, '/'.join('%04X' % o for o in opcodes),
            ' '.join('%04X' % o for o in sorted(self.seen))))

    def send(self, opcode, data=b'', encrypt=False):
        self.note('>', opcode, data)
        size = len(data) | (0x8000 if encrypt and self.options & 2 else 0)
        count = crc = 0
        if self.options & 4:
            c = (~self.count + self.mul & 255) * self.add & 255
            count = self.count = c ^ c >> 4
            v = M32
            for b in struct.pack('<HHBB', size, opcode, count, 0) + data:
                v = self.crc[(v ^ b) & 255] ^ v >> 8
            crc = sum(struct.pack('<I', v)) & 255
        body = struct.pack('<HBB', opcode, count, crc) + data
        if size & 0x8000:
            body = self.cipher.encrypt(body)
        self.sock.sendall(struct.pack('<H', size) + body)

    def handshake(self):
        r = Reader(self.expect(0x5000))
        options = r.get('B')
        self.options = 0 if options & 1 else options
        if options & 2:
            self.cipher = BlowFish(r.get('8s'))
        if options & 4:
            seed, crc = r.get('II')
            v = [seed or DEFAULT_COUNT_SEED]
            for _ in range(4):
                v.append(lfsr(v[-1]))
            self.mul = (v[1] ^ v[2]) & 255 or 1
            self.add = (v[3] ^ v[4]) & 255 or 1
            self.count = self.mul ^ self.add
            poly = CRC_SEEDS[crc & 255 or 1]
            self.crc = []
            for i in range(256):
                for _ in range(8):
                    i = i >> 1 ^ poly if i & 1 else i >> 1
                self.crc.append(i)
        if options & 8:
            key, g, p, server = r.get('8sIII')
            private = random.getrandbits(31)
            client = pow(g, private, p)
            secret = pow(server, private, p)
            proof = BlowFish(transform(struct.pack('<II', server, client), secret & 3, secret))
            self.send(0x5000, struct.pack('<I', client) + proof.encrypt(
                transform(struct.pack('<II', client, server), client & 7, secret)))
            answer = Reader(self.expect(0x5000))
            want = proof.encrypt(transform(struct.pack('<II', server, client), server & 7, secret))
            if answer.get('B') != 0x10 or answer.get('8s') != want:
                raise Failed('%s: wrong proof of the key exchange' % self.name)
            self.cipher = BlowFish(transform(key, 3, secret))
        self.send(0x9000)

    def close(self):
        self.sock.close()


class Client:
    def __init__(self, args, number, log):
        self.args, self.number, self.log = args, number, log
        self.id = args.id + (str(number) if number else '')
        self.steps = []
        self.entities = set()

    def step(self, text):
        self.steps.append(text)
        print('[%s] %s' % (self.id, text), flush=True)

    def login(self):
        a = self.args
        host, port = a.gateway.split(':')
        g = Connection(host, int(port), 'gateway', self.log)
        self.step('gateway: handshake done')
        g.send(0x6100, struct.pack('<B', a.content) + string('SR_Client')
               + struct.pack('<I', a.version), True)
        r = Reader(g.expect(0xA100))
        if r.get('B') != 1:
            raise Failed('gateway: version %d refused (code %d)' % (a.version, r.get('B')))
        g.send(0x6101, b'', True)
        data = g.expect(0xA101)
        self.step('gateway: version accepted, shard list of %d bytes' % len(data))
        g.send(0x6102, struct.pack('<B', a.content) + string(self.id) + string(a.pw)
               + struct.pack('<H', a.shard), True)
        while True:
            opcode, data = g.expect(0xA102, 0x2322, 0xA323)
            if opcode == 0x2322:
                g.send(0x6323, string(a.captcha))
            elif opcode == 0xA323 and data[0] != 1:
                raise Failed('gateway: captcha refused: ' + data.hex())
            elif opcode == 0xA102:
                break
        r = Reader(data)
        if r.get('B') != 1:
            raise Failed('gateway: login refused: ' + data.hex())
        token, host, port = r.get('I'), r.string(), r.get('H')
        g.close()
        self.step('gateway: login accepted, agent %s:%d' % (host, port))

        self.agent = Connection(host, port, 'agent', self.log)
        self.agent.send(0x6103, struct.pack('<I', token) + string(self.id) + string(a.pw)
                        + struct.pack('<B', a.content) + bytes(6), True)
        data = self.agent.expect(0xA103)
        if data[0] != 1:
            raise Failed('agent: login refused: ' + data.hex())
        self.step('agent: login accepted')

    def list_characters(self):
        self.agent.send(0x7007, b'\x02')
        data = self.agent.expect(0xB007)
        if data[:2] != b'\x02\x01':
            raise Failed('character list refused: ' + data.hex())
        return data

    def choose(self):
        a = self.args
        name = a.name + (str(self.number) if self.number else '')
        if not self.list_characters()[2]:
            items = [int(x) for x in a.items.split(',')]
            self.agent.send(0x7007, b'\x01' + string(name) + struct.pack('<IB4I', a.model, 0x22, *items))
            data = self.agent.expect(0xB007)
            if data[:2] != b'\x01\x01':
                raise Failed('character refused: ' + data.hex())
            self.step('character %s created' % name)
        data = self.list_characters()
        r = Reader(data)
        r.pos = 3
        r.get('I')
        name = r.string()
        self.step('%d character(s), taking %s' % (data[2], name))
        self.agent.send(0x7001, string(name))
        data = self.agent.expect(0xB001)
        if data[0] != 1:
            raise Failed('character %s not accepted: %s' % (name, data.hex()))

    def on_message(self, opcode, data):
        if opcode == 0x2001:
            return

    def enter(self):
        data = self.agent.expect(0x3013, timeout=40, also=self.on_message)
        self.agent.expect(0x34A6, also=self.on_message)
        spawn = self.agent.expect(0x3020, timeout=20, also=self.on_message)
        self.uid = struct.unpack_from('<I', spawn)[0]
        self.agent.send(0x3012)
        self.agent.send(0x750E)
        # region and position of the player: after its ID in the character data
        at = data.find(struct.pack('<I', self.uid))
        self.region, self.x, self.y, self.z, angle = struct.unpack_from('<HfffH', data, at + 4)
        self.step('in the world: object %d, region %d (%.1f %.1f %.1f), %d bytes of character data'
                  % (self.uid, self.region, self.x, self.y, self.z, len(data)))

    def walk(self):
        """Four moves; each must come back as 0xB021 for this player. The first ones after the
        entry may be ignored while the server still puts the player into its region."""
        for dx, dz in ((40, 0), (0, 40), (-40, 0), (0, -40)):
            for attempt in range(8):
                self.agent.send(0x7021, struct.pack('<BHhhh', 1, self.region, int(self.x) + dx,
                                                    int(self.y), int(self.z) + dz))
                if self.wait_for_move(2.0):
                    break
            else:
                raise Failed('move not answered')
            time.sleep(0.5)
        self.step('walked: 4 moves confirmed')

    def wait_for_move(self, seconds):
        end = time.time() + seconds
        while time.time() < end:
            m = self.agent.recv(max(0.05, end - time.time()))
            if m and m[0] == 0xB021 and struct.unpack_from('<I', m[1])[0] == self.uid:
                return True
        return False

    def speak(self):
        text = 'hello from the test client'
        self.agent.send(0x7025, struct.pack('<BB', 1, 1) + struct.pack('<H', len(text))
                        + text.encode('utf-16-le'))
        data = self.agent.expect(0xB025, also=self.on_message)
        if data[0] != 1:
            raise Failed('chat refused: ' + data.hex())
        self.step('spoke: chat line accepted')

    def stay(self):
        end = time.time() + self.args.stay
        beat = 0
        while time.time() < end:
            if time.time() > beat:
                self.agent.send(0x2002)
                beat = time.time() + 5
            self.agent.recv(0.5)

    def leave(self):
        self.agent.send(0x7005, b'\x01')
        data = self.agent.expect(0xB005, also=self.on_message)
        if data[0] != 1:
            raise Failed('logout refused: ' + data.hex())
        self.agent.expect(0x300A, timeout=40, also=self.on_message)
        self.agent.close()
        self.step('logged out')

    def run(self):
        for n in range(self.args.rounds):
            self.login()
            self.choose()
            self.enter()
            self.walk()
            self.speak()
            self.stay()
            self.leave()
            time.sleep(1)


def parser():
    p = argparse.ArgumentParser()
    p.add_argument('--gateway', default='127.0.0.1:15779')
    p.add_argument('--id', default='test')
    p.add_argument('--pw', default='test')
    p.add_argument('--name', default='Tester')
    p.add_argument('--captcha', default='0')
    p.add_argument('--content', type=int, default=22)
    p.add_argument('--version', type=int, default=188)
    p.add_argument('--shard', type=int, default=3)
    p.add_argument('--model', type=int, default=1907)
    p.add_argument('--items', default='3643,3644,3645,3632')
    p.add_argument('--rounds', type=int, default=1)
    p.add_argument('--clients', type=int, default=1)
    p.add_argument('--stay', type=float, default=2)
    p.add_argument('--log')
    return p


def main():
    a = parser().parse_args()
    log = open(a.log, 'w') if a.log else None
    failed = []

    def one(n):
        c = Client(a, n, log)
        try:
            c.run()
        except (Failed, OSError, struct.error) as e:
            print('[%s] FAILED: %s' % (c.id, e), flush=True)
            failed.append(c.id)

    threads = [threading.Thread(target=one, args=(n,)) for n in range(a.clients)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    if log:
        log.close()
    print('%d client(s), %d failed' % (a.clients, len(failed)))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
