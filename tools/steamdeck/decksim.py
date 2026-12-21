#!/usr/bin/env python3
"""Steam Deck stand-in for testing XIII without the hardware.

  decksim.py start <game-dir> [--proton DIR] [--prefix DIR] [--asi]   headless 1280x800 gamescope + Proton
  decksim.py do <steps...>      drive the controls (see below)
  decksim.py shot <file.png>    screenshot of the gamescope output
  decksim.py stop

Two Deck input modes, matching Steam's templates:
  kbm:<x>  "Keyboard (WASD) and Mouse", the Deck default for games without controller support.
           Injected on gamescope's Xwayland as Steam Input does.
  pad:<x>  a Gamepad template. A uinput pad with the ids of Steam's virtual controller (28de:11ff).
Steps: kbm:a  pad:a  pad:a+500 (hold ms)  kbm:rs=0.5,-1+300  pad:ls=0,1+800  wait:1000
       type:text (on-screen keyboard)  touch:640,400
"""
import argparse, ctypes, fcntl, os, pathlib, signal, socket, struct, subprocess, sys, time

STATE = pathlib.Path(os.environ.get('XDG_RUNTIME_DIR', '/tmp')) / 'xiii-decksim'
SOCK = STATE / 'pad.sock'
STEAM = pathlib.Path.home() / '.local/share/Steam'

# controller_neptune_wasd.vdf
KBM = dict(a='space', b='e', x='r', y='f', start='Escape', select='Tab', lsc='shift',
           up='Up', down='Down', left='Left', right='Right')
MOUSE = dict(rt=1, rsc=1, lt=3, rb=4, lb=5)
BTN = dict(a=0x130, b=0x131, x=0x133, y=0x134, lb=0x136, rb=0x137, select=0x13a, start=0x13b,
           guide=0x13c, lsc=0x13d, rsc=0x13e)
ABS = dict(lsx=0, lsy=1, lt=2, rsx=3, rsy=4, rt=5, hx=16, hy=17)


class Pad:
    def __init__(self):
        self.fd = os.open('/dev/uinput', os.O_WRONLY | os.O_NONBLOCK)
        for bit in (1, 3): fcntl.ioctl(self.fd, 0x40045564, bit)            # EV_KEY, EV_ABS
        for code in BTN.values(): fcntl.ioctl(self.fd, 0x40045565, code)
        for name, code in ABS.items():
            fcntl.ioctl(self.fd, 0x40045567, code)
            lo, hi = (0, 255) if name in ('lt', 'rt') else (-1, 1) if name[0] == 'h' else (-32768, 32767)
            fcntl.ioctl(self.fd, 0x401c5504, struct.pack('H2x6i', code, 0, lo, hi, 0, 0, 0))
        fcntl.ioctl(self.fd, 0x405c5503, struct.pack('4H80sI', 3, 0x28de, 0x11ff, 1, b'Microsoft X-Box 360 pad 0', 0))
        fcntl.ioctl(self.fd, 0x5501)

    def emit(self, *events):
        for t, c, v in (*events, (0, 0, 0)):
            os.write(self.fd, struct.pack('qqHHi', 0, 0, t, c, v))

    def set(self, name, on, xy=(0, 0)):
        if name in BTN: self.emit((1, BTN[name], int(on)))
        elif name in ('lt', 'rt'): self.emit((3, ABS[name], 255 * on))
        elif name in ('up', 'down'): self.emit((3, 17, (-1 if name == 'up' else 1) * on))
        elif name in ('left', 'right'): self.emit((3, 16, (-1 if name == 'left' else 1) * on))
        elif name in ('ls', 'rs'):
            x, y = xy if on else (0, 0)
            self.emit((3, ABS[name + 'x'], int(x * 32767)), (3, ABS[name + 'y'], int(-y * 32767)))
        else: raise SystemExit(f'unknown control {name}')


def paddaemon():
    pad = Pad()
    s = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM); SOCK.unlink(missing_ok=True); s.bind(str(SOCK))
    while True:
        name, on, x, y = s.recv(200).decode().split()
        pad.set(name, int(on), (float(x), float(y)))


def display(): return (STATE / 'display').read_text().split()


def xdo(*args):
    env = dict(os.environ, DISPLAY=display()[0]); env.pop('XAUTHORITY', None)
    subprocess.run(['xdotool', *map(str, args)], env=env, check=True)


def kbm(name, on, xy, ms):
    if name == 'ls':
        for key, active in (('w', xy[1] > .5), ('s', xy[1] < -.5), ('d', xy[0] > .5), ('a', xy[0] < -.5)):
            if active: xdo('keydown' if on else 'keyup', key)
    elif name == 'rs':
        if on:                                      # joystick_mouse: speed proportional to deflection
            for _ in range(max(1, ms // 16)):
                xdo('mousemove_relative', '--', round(xy[0] * 12), round(-xy[1] * 12)); time.sleep(.012)
    elif name in MOUSE: xdo('mousedown' if on else 'mouseup', MOUSE[name])
    else: xdo('keydown' if on else 'keyup', KBM[name])


def do(steps):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
    for step in steps:
        mode, _, arg = step.partition(':')
        if mode == 'wait': time.sleep(int(arg) / 1000); continue
        if mode == 'type': xdo('type', '--delay', 80, arg); continue
        if mode == 'touch':
            xdo('mousemove', *arg.split(',')); time.sleep(.1); xdo('click', 1); continue
        arg, _, ms = arg.partition('+'); ms = int(ms or 90)
        name, _, xy = arg.partition('='); xy = tuple(map(float, xy.split(','))) if xy else (0., 0.)
        if mode == 'kbm':
            kbm(name, True, xy, ms)
            if name != 'rs': time.sleep(ms / 1000)
            kbm(name, False, xy, ms)
        elif mode == 'pad':
            s.sendto(f'{name} 1 {xy[0]} {xy[1]}'.encode(), str(SOCK)); time.sleep(ms / 1000)
            s.sendto(f'{name} 0 0 0'.encode(), str(SOCK))
        else: raise SystemExit(f'unknown step {step}')
        time.sleep(.12)


def start(a):
    if (STATE / 'pids').exists(): raise SystemExit('already running, use stop')
    STATE.mkdir(parents=True, exist_ok=True)
    game = pathlib.Path(a.game).resolve() / 'system'
    prefix = pathlib.Path(a.prefix).resolve(); prefix.mkdir(parents=True, exist_ok=True)
    pad = subprocess.Popen([sys.executable, __file__, '_pad'], start_new_session=True)
    env = dict(os.environ, SteamDeck='1', SteamAppId='1170760', SteamGameId='1170760', PROTON_LOG='1',
               PROTON_LOG_DIR=str(STATE), STEAM_COMPAT_CLIENT_INSTALL_PATH=str(STEAM),
               STEAM_COMPAT_DATA_PATH=str(prefix), WINEDEBUG=os.environ.get('WINEDEBUG', '-all'))
    for k in ('PROTON_ENABLE_WAYLAND', 'WAYLAND_DISPLAY', 'DISPLAY', 'WINEDLLOVERRIDES'): env.pop(k, None)
    if a.asi: env['WINEDLLOVERRIDES'] = 'dinput8=n,b'
    (STATE / 'display').unlink(missing_ok=True)
    inner = f'echo "$DISPLAY $GAMESCOPE_WAYLAND_DISPLAY" > {STATE}/display; exec "$@"'
    gs = subprocess.Popen(['gamescope', '--backend', 'headless', '-W', '1280', '-H', '800', '-w', '1280', '-h', '800',
        '-r', '60', '--', 'bash', '-c', inner, 'deck', str(pathlib.Path(a.proton) / 'proton'), 'waitforexitandrun',
        str(game / 'XIII.exe'), *a.args], cwd=game, env=env, start_new_session=True,
        stdout=open(STATE / 'gamescope.log', 'w'), stderr=subprocess.STDOUT)
    (STATE / 'pids').write_text(f'{pad.pid} {gs.pid} {prefix}\n{a.proton}')


def stop():
    f = STATE / 'pids'
    if not f.exists(): return
    line, proton = f.read_text().split('\n'); pad, gs, prefix = line.split(' ', 2)
    for server in pathlib.Path(proton).glob('files/bin/wineserver'):
        subprocess.run([server, '-k'], env=dict(os.environ, WINEPREFIX=prefix + '/pfx'))
    for pid in (gs, pad):
        try: os.killpg(int(pid), signal.SIGTERM)
        except ProcessLookupError: pass
    f.unlink()


def shot(path):
    path = pathlib.Path(path).resolve(); path.unlink(missing_ok=True)
    subprocess.run(['gamescopectl', 'screenshot', str(path)], stdout=subprocess.DEVNULL,
                   env=dict(os.environ, GAMESCOPE_WAYLAND_DISPLAY=display()[1]), check=True)
    for _ in range(50):
        if path.exists() and path.stat().st_size: time.sleep(.3); return
        time.sleep(.1)
    raise SystemExit('no screenshot')


if __name__ == '__main__':
    if sys.argv[1:] == ['_pad']: paddaemon()
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest='cmd', required=True)
    q = sub.add_parser('start'); q.add_argument('game'); q.add_argument('--asi', action='store_true')
    q.add_argument('--proton', default=str(STEAM / 'steamapps/common/Proton 11.0'))
    q.add_argument('--prefix', default=str(pathlib.Path.home() / '.cache/xiii-decksim')); q.add_argument('args', nargs='*')
    q = sub.add_parser('do'); q.add_argument('steps', nargs='+')
    q = sub.add_parser('shot'); q.add_argument('file'); sub.add_parser('stop')
    a = p.parse_args()
    {'start': lambda: start(a), 'do': lambda: do(a.steps), 'shot': lambda: shot(a.file), 'stop': stop}[a.cmd]()
