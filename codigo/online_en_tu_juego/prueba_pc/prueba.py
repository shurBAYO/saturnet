# SATURNET - Copyright (C) 2026 shurBAYO - SPDX-License-Identifier: GPL-3.0-only
# Dos consolas en el PC, con internet malo entre medias:  python3 prueba.py
import ctypes, os, random, shutil, subprocess, sys, tempfile
A = os.path.dirname(os.path.abspath(__file__)); t = tempfile.mkdtemp()
subprocess.check_call(['g++', '-w', '-O2', '-shared', '-fPIC', '-fpermissive', '-o', t + '/a.so', A + '/consola.cpp']); shutil.copy(t + '/a.so', t + '/b.so')
VS = 'BUSCANDO PREPARANDO LLAMANDO ESPERANDO SALUDANDO JUGANDO NADIE CORTADO'.split()
k = 0
def partida(nombre, D=4, ida=2, baile=0, pierde=0, ruido=0, juegos=(1, 1), pasos=1500, corta=0, rompe=0, desfase=7, espera=None):
    global k
    k += 1; R = random.Random(k); C = []
    for i in range(2):
        f = f'{t}/{k}_{i}.so'; shutil.copy(t + '/a.so', f); c = ctypes.CDLL(f); c.c_sem.restype = ctypes.c_uint; C.append(c)
        c.c_empieza(1 - i, D if i == 0 else 9, juegos[i], 1000 + i, ruido, k * 7 + i)
    est = [0, 0]; red = [[], []]; dado = [[], []]; estado = [None, None]; n = 0; unidos = 0; ini = None; pads = [[], []]
    while n < 60000:
        n += 1
        for i in range(2):
            c = C[i]
            if n < (desfase if i else 0): continue
            c.c_fotograma(n)
            while red[i] and red[i][0][0] <= n: b = red[i].pop(0)[1]; c.c_mete(b, len(b))
            if est[i] < 5: est[i] = c.c_vuelta()
            elif est[i] == 5:
                a, b = ctypes.c_ushort(), ctypes.c_ushort(); m = R.getrandbits(16)
                r = c.c_mandos(m, ctypes.byref(a), ctypes.byref(b))
                if r < 0: est[i] = 7
                elif r:
                    dado[i].append((a.value, b.value))
                    s = estado[i] = ((estado[i] or c.c_sem()) * 31 + a.value * 7 + b.value + (1 if rompe and i and len(dado[i]) == rompe else 0)) & 0xffffffff
                    c.c_suma(s)
            q = (ctypes.c_ubyte * 64)(); l = c.c_saca(q)
            if l and R.random() >= pierde: red[1 - i].append((n + ida + (R.randrange(baile) if baile else 0), bytes(q[:l])))
            red[1 - i].sort(key=lambda x: x[0])
        if not unidos and C[0].c_marcado() and C[1].c_marcado(): unidos = 1; [c.c_enlace(1) for c in C]
        if est[0] == est[1] == 5 and ini is None: ini = n
        if corta and min(map(len, dado)) >= corta: C[0].c_cuelga(); corta = 0; est[0] = 7; pasos = 1 << 30; C[1].c_enlace(2)
        if min(map(len, dado)) >= pasos or min(est) >= 6: break
        if all(c.c_sep() for c in C): break
    m = min(map(len, dado)); igual = dado[0][:m] == dado[1][:m]; sep = [c.c_sep() for c in C]; q = n - (ini or n)
    bien = igual and (espera(est, m, sep) if espera else m >= pasos and sep == [0, 0] and C[0].c_sem() == C[1].c_sem())
    print(f"{'BIEN' if bien else 'MAL '} {nombre:42s} pasos {m:5d} en {q:5d} fotogramas | iguales {igual} | separados {sep} | {VS[est[0]]}/{VS[est[1]]} | visitas malas {C[0].c_malas()}/{C[1].c_malas()}")
    return bien
r = [partida('misma casa, D=2', D=2, ida=1), partida('ping 60 ms, D=4'), partida('ping 60 ms y baile, D=5', baile=3, D=5), partida('ping 130 ms, D=8', ida=4, D=8),
     partida('pierde el 5 %', pierde=.05), partida('pierde el 30 %', pierde=.3, pasos=600), partida('cable con ruido', ruido=3), partida('ruido, baile y perdidas', ruido=2, baile=3, pierde=.05, D=6),
     partida('el que espera llega 5 s despues', desfase=300), partida('D=1', D=1), partida('D=12, ping 330 ms', D=12, ida=10),
     partida('uno cuelga: el otro se entera', corta=200, espera=lambda e, m, s: e == [7, 7]), partida('juegos distintos: no conecta', juegos=(1, 2), espera=lambda e, m, s: m == 0 and 6 in e),
     partida('se separan: avisa', rompe=300, espera=lambda e, m, s: s == [1, 1])]
shutil.rmtree(t); print(sum(r), 'de', len(r)); sys.exit(not all(r))
