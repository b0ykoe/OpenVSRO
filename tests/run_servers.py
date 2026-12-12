"""Starts the servers for real, lets a scripted client play on them and stops them again.

    python tests/run_servers.py --bin build/bin --run <folder> [options]

--run is a server folder: server.cfg, the data folder and the DLLs the servers load at run time.
The exes (and GFXFileManager.dll) of --bin are copied into it. The certification server and the
databases are not part of the repository (docs/INSTALL.md); with --cert the runner starts
Replace.Certification.exe of that folder too.

What it does: start, wait until every server reports "ready", put the farm into service
(service_manager.py), play (world_client.py), ask every server for its commands, stop, and check
that every process ended by itself with exit code 0. The exit code is the number of failed steps.
Dump files are listed only: a failed assertion of the original code writes one and goes on
(docs/original-bugs).

--ui console  the servers run in console mode (-console)
    --io pipe       input and output redirected, as under a service wrapper (default)
    --io console    each server in a console window of its own
--ui window   the servers run with their windows; what they log cannot be read then
--stop        quit (console command), ctrlc (needs --io console), event (what MachineManager
              uses) or close (WM_CLOSE, window mode)
--replace     NAME=FOLDER: take this server from another build, to mix compilers or x86 and x64
--restart     NAME,...: after the client these servers are stopped and started again by
              MachineManager (the service manager's commands), then the client plays again. They
              get no command line there: --ui console needs ServerUI "console" in server.cfg
--dry         stop after the start, without a client
"""
import argparse
import ctypes as C
import ctypes.wintypes as W
import glob
import os
import re
import shutil
import subprocess
import sys
import threading
import time

ORDER = ['GlobalManager', 'MachineManager', 'DownloadServer', 'GatewayServer', 'FarmManager',
         'AgentServer', 'SR_ShardManager', 'SR_GameServer']
HERE = os.path.dirname(os.path.abspath(__file__))
CREATE_NEW_CONSOLE, DETACHED_PROCESS = 0x10, 8
BODY = dict(zip(ORDER, 'global machine download gateway farm agent shard game'.split()))
# SERVER_BODY::nState: 4 ready (waits for the service manager), 5 in service.
READY = re.compile('state [45] ')

k = C.WinDLL('kernel32', use_last_error=True)
u = C.WinDLL('user32', use_last_error=True)
k.CreateJobObjectW.restype = k.OpenEventW.restype = k.CreateFileW.restype = W.HANDLE
k.CreateFileW.argtypes = [W.LPCWSTR, W.DWORD, W.DWORD, C.c_void_p, W.DWORD, W.DWORD, W.HANDLE]
k.AssignProcessToJobObject.argtypes = [W.HANDLE, W.HANDLE]
k.SetInformationJobObject.argtypes = [W.HANDLE, C.c_int, C.c_void_p, W.DWORD]
k.SetEvent.argtypes = k.CloseHandle.argtypes = [W.HANDLE]


def make_job():
    """Everything started here ends with this script, even when it is killed."""
    class Limits(C.Structure):
        _fields_ = [('times', C.c_int64 * 2), ('flags', W.DWORD), ('sizes', C.c_size_t * 2),
                    ('count', W.DWORD), ('affinity', C.c_size_t), ('classes', W.DWORD * 2),
                    ('io', C.c_uint64 * 6), ('memory', C.c_size_t * 4)]
    job = k.CreateJobObjectW(None, None)
    limits = Limits(flags=0x2000)               # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
    if not k.SetInformationJobObject(job, 9, C.byref(limits), C.sizeof(limits)):
        raise C.WinError(C.get_last_error())
    return job


class Console:
    """The console of another process, while the with block runs (one at a time)."""
    def __init__(self, pid):
        self.pid = pid

    def __enter__(self):
        k.FreeConsole()
        if not k.AttachConsole(self.pid):
            raise C.WinError(C.get_last_error())
        return self

    def __exit__(self, *_):
        k.FreeConsole()

    def text(self):
        class Info(C.Structure):
            _fields_ = [('size', W._COORD), ('cursor', W._COORD), ('attr', W.WORD),
                        ('win', W.SMALL_RECT), ('max', W._COORD)]
        h = k.CreateFileW('CONOUT$', 0xC0000000, 3, None, 3, 0, None)
        info = Info()
        k.GetConsoleScreenBufferInfo(W.HANDLE(h), C.byref(info))
        lines, n = [], W.DWORD()
        for y in range(info.cursor.Y + 1):
            line = C.create_unicode_buffer(info.size.X + 1)
            k.ReadConsoleOutputCharacterW(W.HANDLE(h), line, W.DWORD(info.size.X),
                                          W._COORD(0, y), C.byref(n))
            lines.append(line.value.rstrip())
        k.CloseHandle(h)
        return '\n'.join(lines)

    def type(self, text):
        class Key(C.Structure):
            _fields_ = [('type', W.WORD), ('down', W.BOOL), ('repeat', W.WORD), ('vk', W.WORD),
                        ('scan', W.WORD), ('char', W.WCHAR), ('state', W.DWORD)]
        h = k.CreateFileW('CONIN$', 0xC0000000, 3, None, 3, 0, None)
        keys = (Key * len(text))(*[Key(1, 1, 1, 13 if c == '\r' else 0, 0, c, 0) for c in text])
        n = W.DWORD()
        k.WriteConsoleInputW(W.HANDLE(h), keys, W.DWORD(len(keys)), C.byref(n))
        k.CloseHandle(h)

    def ctrl_c(self):
        k.SetConsoleCtrlHandler(None, True)     # not this process
        k.GenerateConsoleCtrlEvent(0, 0)
        time.sleep(0.2)


def find_process(exe):
    """The IDs of the running processes of this exe file."""
    k.OpenProcess.restype = W.HANDLE
    ids, size = (W.DWORD * 4096)(), W.DWORD()
    k.K32EnumProcesses(ids, C.sizeof(ids), C.byref(size))
    found = []
    for pid in ids[:size.value // 4]:
        h = k.OpenProcess(0x1000, False, pid)
        if h:
            path, n = C.create_unicode_buffer(1024), W.DWORD(1024)
            if (k.QueryFullProcessImageNameW(W.HANDLE(h), 0, path, C.byref(n))
                    and path.value.lower() == exe.lower()):
                found.append(pid)
            k.CloseHandle(h)
    return found


class Restarted:
    """A server that MachineManager started: no pipes, no exit code."""
    def __init__(self, server):
        self.name, self.exe = server.name, server.exe
        self.lines = server.lines

    def running(self):
        return bool(find_process(self.exe))


class Server:
    def __init__(self, name, args, job):
        self.name, self.args, self.lines = name, args, []
        exe = self.exe = os.path.join(args.run, name + '.exe')
        si = subprocess.STARTUPINFO()
        si.dwFlags, si.wShowWindow = 1, 7       # minimized, not activated
        pipe = args.ui == 'console' and args.io == 'pipe'
        self.p = subprocess.Popen(
            [exe, '-' + args.ui], cwd=args.run, startupinfo=si,
            creationflags=DETACHED_PROCESS if args.io == 'pipe' or args.ui == 'window'
            else CREATE_NEW_CONSOLE,
            stdin=subprocess.PIPE if pipe else None, stdout=subprocess.PIPE if pipe else None,
            stderr=subprocess.STDOUT if pipe else None)
        k.AssignProcessToJobObject(job, W.HANDLE(int(self.p._handle)))
        if pipe:
            threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        for line in self.p.stdout:
            self.lines.append(line.decode('cp1252', 'replace').rstrip())

    def log(self):
        if self.args.ui == 'window':
            return ''
        if self.args.io == 'pipe':
            return '\n'.join(self.lines)
        if self.p.poll() is None:
            with Console(self.p.pid) as c:
                self.lines = [c.text()]
        return '\n'.join(self.lines)

    def command(self, text):
        if self.p.poll() is not None:
            return
        if self.args.io == 'pipe':
            self.p.stdin.write(text.encode() + b'\r\n')
            self.p.stdin.flush()
        else:
            with Console(self.p.pid) as c:
                c.type(text + '\r')

    def ask(self, text, answer, timeout=10):
        """Sends a command until its answer contains the text."""
        before = self.log().count(answer)
        self.command(text)
        end = time.time() + timeout
        while time.time() < end:
            if self.log().count(answer) > before:
                return True
            time.sleep(0.1)
        return False

    def stop(self):
        how = self.args.stop
        if how == 'quit':
            self.command('quit')
            # PromptAtClose asks once.
            for _ in range(10):
                time.sleep(0.1)
                if 'type quit again' in self.log():
                    self.command('quit')
                    break
                if self.p.poll() is not None:
                    break
        elif how == 'ctrlc':
            with Console(self.p.pid) as c:
                c.ctrl_c()
        elif how == 'event':
            h = k.OpenEventW(2, False, 'Global\\OpenVSRO.Stop.%d' % self.p.pid)
            if not h:
                return 'no stop event'
            k.SetEvent(h)
            k.CloseHandle(h)
        else:
            found = []
            proc = C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)

            def check(hwnd, _):
                pid = W.DWORD()
                u.GetWindowThreadProcessId(W.HWND(hwnd), C.byref(pid))
                if pid.value == self.p.pid and u.IsWindowVisible(W.HWND(hwnd)):
                    found.append(hwnd)
                return True
            u.EnumWindows(proc(check), 0)
            for hwnd in found:
                u.PostMessageW(W.HWND(hwnd), 0x10, 0, 0)
        return None


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--bin', required=True)
    ap.add_argument('--run', required=True)
    ap.add_argument('--cert')
    ap.add_argument('--servers', default=','.join(ORDER))
    ap.add_argument('--replace', action='append', default=[], metavar='NAME=FOLDER')
    ap.add_argument('--ui', choices=['console', 'window'], default='console')
    ap.add_argument('--io', choices=['pipe', 'console'], default='pipe')
    ap.add_argument('--stop', choices=['quit', 'ctrlc', 'event', 'close'])
    ap.add_argument('--gateway', default='127.0.0.1:15779')
    ap.add_argument('--manager', default='127.0.0.1:15880')
    ap.add_argument('--play', metavar='ACCOUNT', help='world_play.py with this GM account')
    ap.add_argument('--clients', type=int, default=0, help='parallel clients after the first one')
    ap.add_argument('--stay', type=int, default=10)
    ap.add_argument('--gap', type=float, default=1.0, help='seconds between two starts')
    ap.add_argument('--timeout', type=float, default=300, help='seconds until the farm is ready')
    ap.add_argument('--log', help='folder for the output of the servers')
    ap.add_argument('--restart', default='')
    ap.add_argument('--dry', action='store_true')
    args = ap.parse_args()
    args.stop = args.stop or ('quit' if args.ui == 'console' else 'event')
    if args.stop == 'ctrlc' and (args.ui, args.io) != ('console', 'console'):
        ap.error('--stop ctrlc needs --ui console --io console')
    args.run = os.path.abspath(args.run)
    names = args.servers.split(',')
    folders = dict.fromkeys(names, args.bin)
    folders.update(r.split('=', 1) for r in args.replace)
    if args.log:
        os.makedirs(args.log, exist_ok=True)
    failed = []

    def step(ok, text):
        print('%-6s %s' % ('ok' if ok else 'FAILED', text), flush=True)
        if not ok:
            failed.append(text)
        return ok

    dumps = set(glob.glob(os.path.join(args.run, '*.dmp')))
    job, servers, cert = make_job(), [], None
    try:
        if args.cert:
            si = subprocess.STARTUPINFO()
            si.dwFlags, si.wShowWindow = 1, 7
            cert = subprocess.Popen([os.path.join(args.cert, 'Replace.Certification.exe')],
                                    cwd=args.cert, startupinfo=si,
                                    creationflags=CREATE_NEW_CONSOLE)
            k.AssignProcessToJobObject(job, W.HANDLE(int(cert._handle)))
            time.sleep(3)
            step(cert.poll() is None, 'certification server runs')
        for name in names:
            src = folders[name]
            shutil.copy2(os.path.join(src, name + '.exe'), args.run)
            if name == 'SR_GameServer':
                shutil.copy2(os.path.join(src, 'GFXFileManager.dll'), args.run)
            servers.append(Server(name, args, job))
            time.sleep(args.gap)
        step(all(s.p.poll() is None for s in servers), '%d servers started from %s' % (
            len(servers), ', '.join(sorted(set(folders.values())))))

        begin = time.time()
        if args.ui == 'console':
            ready = set()
            while (len(ready) < len(servers) and time.time() - begin < args.timeout
                   and any(s.p.poll() is None for s in servers)):
                for s in servers:
                    if s.name in ready or s.p.poll() is not None:
                        continue
                    if s.ask('status', 'body ', 1) and READY.search(s.log()):
                        ready.add(s.name)
                time.sleep(1)
            for s in servers:
                step(s.name in ready, '%s is ready' % s.name)
            print('       after %.0f s' % (time.time() - begin))
        else:
            time.sleep(60)                      # the log is in the windows

        def script(text, *line):
            r = subprocess.run([sys.executable, os.path.join(HERE, line[0])] + list(line[1:]),
                               capture_output=True, text=True)
            if not step(r.returncode == 0, text):
                print(r.stdout + r.stderr)
            return r.returncode == 0

        def manage(text, command, body):
            return script(text, 'service_manager.py', command, body, '--manager', args.manager)

        def play():
            manage('farm put into service', 'in', 'all')
            script('client: login, world, walk, chat, logout', 'world_client.py', '--gateway',
                   args.gateway)

        if not args.dry:
            play()
            if args.play:
                script('play: GM commands, items, monsters, shops, party', 'world_play.py',
                       '--gateway', args.gateway, '--id', args.play, '--name',
                       args.play.capitalize() + 'Player', '--results',
                       os.path.join(args.log, 'play.txt'), '--log',
                       os.path.join(args.log, 'play_packets.txt'))
            if args.clients:
                script('%d clients at once' % args.clients, 'world_client.py', '--gateway',
                       args.gateway, '--clients', str(args.clients), '--stay', str(args.stay))
        for name in filter(None, args.restart.split(',')):
            s = next(s for s in servers if s.name == name)
            t = time.time()
            if not manage('MachineManager stops %s' % name, 'stop', BODY[name]):
                continue
            try:
                code = s.p.wait(10)
            except subprocess.TimeoutExpired:
                code = None
            step(code == 0, '%s ended with exit code %s after %.1f s' % (name, code,
                                                                         time.time() - t))
            manage('MachineManager starts %s' % name, 'start', BODY[name])
            time.sleep(10)
            servers[servers.index(s)] = Restarted(s)
            step(servers[[x.name for x in servers].index(name)].running(), '%s runs' % name)
        if args.restart:
            play()

        if args.ui == 'console':
            for s in [s for s in servers if isinstance(s, Server) and s.p.poll() is None]:
                ok = [s.ask('help', 'log save | clear'), s.ask('servers', 'links:'),
                      s.ask('log save', 'successfully log saved'),
                      s.ask('nonsense', 'unknown command')]
                step(all(ok), '%s answers help, servers, log save' % s.name)
        # MachineManager first stops what it started.
        for s in [s for s in reversed(servers) if isinstance(s, Restarted)]:
            manage('MachineManager stops %s' % s.name, 'stop', BODY[s.name])
            step(not s.running(), '%s is gone' % s.name)
        servers = [s for s in servers if isinstance(s, Server)]
        for s in reversed(servers):
            if s.p.poll() is not None:
                step(False, '%s ended by itself with exit code %s\n%s' % (
                    s.name, s.p.poll(), '\n'.join(s.log().split('\n')[-10:])))
                continue
            log, t = s.log(), time.time()
            error = s.stop()
            try:
                code = s.p.wait(180) if not error else None
            except subprocess.TimeoutExpired:
                code = None
            step(code == 0, '%s stopped by %s: %s after %.1f s' % (
                s.name, args.stop, error or ('exit code %s' % code), time.time() - t))
            if args.log:
                os.makedirs(args.log, exist_ok=True)
                with open(os.path.join(args.log, s.name + '.txt'), 'w', encoding='utf-8') as f:
                    f.write(log if args.io == 'console' else '\n'.join(s.lines))
        new = sorted(set(glob.glob(os.path.join(args.run, '*.dmp'))) - dumps)
        for f in new:
            print('note   dump file ' + os.path.basename(f))
    finally:
        for p in [s.p for s in servers if isinstance(s, Server)] + ([cert] if cert else []):
            if p.poll() is None:
                p.kill()
    print('%d failed' % len(failed))
    return len(failed)


if __name__ == '__main__':
    sys.exit(main())
