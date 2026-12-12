"""The commands of the service manager console (SMC) for scripts: puts the servers of a test set in
or out of service, asks a MachineManager to start or stop a server.

  python tests/service_manager.py <in|out|start|stop|end> <body IDs, "gateway,agent,..." or all>
                                  [--manager 127.0.0.1:15880] [--id smc] [--pw test] [--key 0]

in / out     service mode of the server (0x7008)
start / stop launches / shuts down the server through the MachineManager of its machine
             (0x7006 / 0x7007)
end          asks the server itself to stop (0x7308)
"""
import argparse, hashlib, struct, sys

from world_client import Connection, Failed, string

BODIES = {'global': 2, 'machine': 3, 'gateway': 4, 'download': 5, 'farm': 6, 'shard': 7,
          'agent': 8, 'game': 9}
VERSION = 24


def md5(s):
    return hashlib.md5(s.encode()).hexdigest()


def main():
    p = argparse.ArgumentParser()
    p.add_argument('command', choices=['in', 'out', 'start', 'stop', 'end'])
    p.add_argument('bodies')
    p.add_argument('--manager', default='127.0.0.1:15880')
    p.add_argument('--id', default='smc')
    p.add_argument('--pw', default='test')
    p.add_argument('--key', default='0')
    a = p.parse_args()
    host, port = a.manager.split(':')
    c = Connection(host, int(port), 'manager', None, 'ServiceManager')
    c.send(0x7001, string(a.id) + string(md5(a.pw)) + string(md5(a.key))
           + struct.pack('<I', VERSION))
    data = c.expect(0xB001)
    if data[0] != 1:
        raise Failed('service manager login refused: ' + data.hex())
    c.send(0x7002)
    c.expect(0xB002)

    names = ['agent', 'shard', 'game', 'gateway'] if a.bodies == 'all' else a.bodies.split(',')
    failed = 0
    for name in names:
        body = BODIES.get(name) or int(name)
        if a.command in ('in', 'out'):
            c.send(0x7008, struct.pack('<BH', 1 if a.command == 'in' else 2, body))
            data = c.expect(0xB008)
        else:
            request = {'start': 0x7006, 'stop': 0x7007, 'end': 0x7308}[a.command]
            c.send(request, struct.pack('<H', body))
            data = c.expect(request + 0x4000, timeout=180)
        # Error 0x0103 for "in": the server is in that state already.
        already = a.command in ('in', 'out') and data[:3] == b'\x02\x03\x01'
        ok = data[0] == 1 or already
        failed += not ok
        print('%s %s: %s' % (a.command, name, 'already' if already else 'done' if ok
                             else 'refused ' + data.hex()))
    c.close()
    return 1 if failed else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (Failed, OSError) as e:
        print('FAILED: %s' % e)
        sys.exit(1)
