#!/usr/bin/env python3
"""Asks the game on a 3DS (a build with RE_3DS_DEBUG=ON, src/n3ds/n3ds_debug.c).

  debug.py ADDRESS log | mem | files | shot OUT.png | get PATH [OUT] | put FILE PATH | update CIA
  debug.py ADDRESS crash ELF     the last crash, with the names of the functions
"""
import socket, subprocess, sys


def ask(host, line, data=b'', wait=60):
    with socket.create_connection((host, 5555), 5) as s:
        s.settimeout(wait)
        s.sendall(line.encode() + b'\n' + data)
        out = b''
        while part := s.recv(65536):
            out += part
        return out


def main():
    host, what, *rest = sys.argv[1:]
    if what == 'log':
        sys.stdout.write(ask(host, 'get rogue_re.log').decode(errors='replace'))
    elif what == 'crash':
        text = ask(host, 'get crash.log').decode(errors='replace')
        print(text)
        places = [w for w in text.replace('(from', '').replace('),', '').split('\nsp')[0].split() if len(w) == 8] + \
            text.partition('stack:')[2].split()
        subprocess.run(['/opt/devkitpro/devkitARM/bin/arm-none-eabi-addr2line', '-pfse', rest[0], *places[:60]])
    elif what == 'shot':
        bgr = ask(host, 'shot')
        if len(bgr) != 400 * 240 * 3:
            sys.exit('no picture: %d bytes' % len(bgr))
        rows = [bgr[y * 1200:(y + 1) * 1200] for y in range(239, -1, -1)]
        rgb = b''.join(bytes(v for x in range(0, 1200, 3) for v in (r[x + 2], r[x + 1], r[x])) for r in rows)
        subprocess.run(['magick', '-size', '400x240', '-depth', '8', 'rgb:-', rest[0]], input=rgb, check=True)
    elif what == 'get':
        data = ask(host, 'get ' + rest[0])
        open(rest[1], 'wb').write(data) if len(rest) > 1 else sys.stdout.buffer.write(data)
    elif what in ('put', 'update'):
        data = open(rest[0], 'rb').read()
        path = rest[1] if what == 'put' else 'update.cia'
        print(ask(host, 'put %s %d' % (path, len(data)), data, 300).decode(), end='')
        if what == 'update':
            answer = ask(host, 'install update.cia', wait=300).decode()
            print(answer, end='')
            if not answer.startswith('ok'):
                sys.exit(1)
    else:
        sys.stdout.write(ask(host, what).decode(errors='replace'))


main()
