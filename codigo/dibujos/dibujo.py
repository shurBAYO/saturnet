# SATURNET - Copyright (C) 2026 shurBAYO - SPDX-License-Identifier: GPL-3.0-only
# Hace montaje_*.svg y conector_*.svg / draws them:  python3 dibujo.py
import os
T={'es':dict(t='SATURNET: montaje con conversor de niveles',sat='SATURN',p='puerto de mando 2', np='nº = pin de la consola',con='CONVERSOR',con2='de niveles, 8 canales',l5='lado HV (5 V)',l3='lado LV (3,3 V)',esp='ESP32',esp2='placa de 30 o 38 patas',
  a1='NUNCA el USB del PC y la Saturn a la vez.',a2='Los colores son los de MI cable. En el tuyo pueden ser otros: compruébalo con el multímetro.',a3='VIN va a los 5 V. 3V3 va a LV. Si los cruzas, quemas el ESP32.',a4='Cable corto: 30 a 50 cm.',ch='canal',of='alimenta el ESP32',libre='8 · D2, gris: sin usar, aislado', pt='Pines del puerto de mando de la Saturn y colores de MI cable', npt='El número es el pin de la consola al que va cada hilo. Se cuenta desde el +5V.', n=['azul','verde','negro','naranja','rojo','marrón','amarillo','gris','blanco'], av1='Tu cable puede tener otros colores. Los que nunca puedes confundir son el +5V y la masa:', av2='mídelos siempre. En la mayoría de aparatos el rojo es +5V; en mi cable, NO.', nu='sin usar', ma='masa'),
 'en':dict(t='SATURNET: wiring with a level shifter',sat='SATURN',p='controller port 2', np='number = console pin',con='LEVEL SHIFTER',con2='8 channels',l5='HV side (5 V)',l3='LV side (3.3 V)',esp='ESP32',esp2='30 or 38 pin board',
  a1='NEVER the PC\'s USB and the Saturn at the same time.',a2='The colours are those of MY cable. Yours may differ: check it with the multimeter.',a3='VIN goes to 5 V. 3V3 goes to LV. Swap them and the ESP32 burns.',a4='Short cable: 30 to 50 cm.',ch='channel',of='powers the ESP32',libre='8 · D2, grey: not used, insulate it', pt='Pins of the Saturn controller port and colours of MY cable', npt='The number is the console pin each wire goes to. Count from +5V.', n=['blue','green','black','orange','red','brown','yellow','grey','white'], av1='Your cable may have other colours. The two you must never mix up are +5V and ground:', av2='always measure them. In most devices red is +5V; in my cable it is NOT.', nu='not used', ma='ground')}
S=[('4','TH','D22','GPIO22','#f28c28'),('5','TR','VP','GPIO36','#e5383b'),('6','TL','RX2','GPIO16','#a0673c'),('7','D3','D25','GPIO25','#e8c52a'),('2','D1','D19','GPIO19','#3cab5a'),('3','D0','D21','GPIO21','#000000')]
def dib(l):
    t=T[l]; o=[]; a=o.append
    def x(px,py,s,c='#e8ebff',z=17,w=400,an='start'): a(f'<text x="{px}" y="{py}" font-size="{z}" fill="{c}" font-weight="{w}" text-anchor="{an}">{s}</text>')
    def ln(p,c,g=6): a(f'<path d="{p}" fill="none" stroke="{"#9aa3c8" if c=="#000000" else "#0b1030"}" stroke-width="{g+(3 if c=="#000000" else 5)}"/><path d="{p}" fill="none" stroke="{c}" stroke-width="{g}" stroke-linejoin="round"/>')
    def dot(px,py,c): a(f'<circle cx="{px}" cy="{py}" r="8" fill="{c}" stroke="#fff" stroke-width="2"/>')
    a('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1200 860" font-family="DejaVu Sans, Verdana, sans-serif"><rect width="1200" height="860" fill="#0b1030"/>')
    x(40,48,t['t'],'#ffd23f',26,700)
    for bx,w,n,s in ((40,210,t['sat'],t['p']),(470,260,t['con'],t['con2']),(940,220,t['esp'],t['esp2'])):
        a(f'<rect x="{bx}" y="80" width="{w}" height="610" rx="14" fill="#1a2350" stroke="#5a6ab8" stroke-width="2"/>'); x(bx+w/2,112,n,'#fff',21,700,'middle'); x(bx+w/2,134,s,'#aab4e8',14,400,'middle')
    x(482,160,t['l5'],'#8ab8ff',13,700); x(718,160,t['l3'],'#7fe3d8',13,700,'end')
    x(145,157,t['np'],'#ffd23f',14,700,'middle')
    R,A,N='#2f7bff','#35d0c0','#ffffff'
    # 5 V
    ln('M250 190 H470',R); ln('M340 190 V730 H1185 V190 H1160',R); dot(340,190,R)
    x(235,196,'1 · +5V','#fff',17,700,'end'); x(486,196,'HV','#fff',17,700); x(955,196,'VIN','#fff',17,700); x(620,722,'+5V → VIN: '+t['of'],'#8ab8ff',14,700)
    ln('M730 240 H940',A); x(714,246,'LV','#fff',17,700,'end'); x(955,246,'3V3','#fff',17,700)
    for i,(p,n,e,g,c) in enumerate(S):
        y=300+i*55; ln(f'M250 {y} H470',c); ln(f'M730 {y} H940',c); a(f'<path d="M560 {y} H640" stroke="{"#9aa3c8" if c=="#000000" else c}" stroke-width="3" stroke-dasharray="5 5"/>')
        x(235,y+6,f'{p} · {n}','#fff',17,700,'end'); x(486,y+6,f'HV{i+1}','#fff'); x(714,y+6,f'LV{i+1}','#fff',17,400,'end'); x(955,y+6,e,'#fff',17,700); x(1148,y+6,g,'#aab4e8',14,400,'end')
        for q in(470,730,250,940): dot(q,y,c)
    y=640; ln(f'M250 {y} H470',N); ln(f'M730 {y} H940',N); x(235,y+6,'9 · GND','#fff',17,700,'end'); x(486,y+6,'GND','#fff',17,700); x(714,y+6,'GND','#fff',17,700,'end'); x(955,y+6,'GND','#fff',17,700); a(f'<path d="M545 {y} H655" stroke="{N}" stroke-width="5"/>')
    for q,py,c in((250,190,R),(470,190,R),(1160,190,R),(730,240,A),(940,240,A),(250,640,N),(470,640,N),(730,640,N),(940,640,N)): dot(q,py,c)
    x(145,676,t['libre'],'#aab4e8',12,400,'middle')
    for i,k in enumerate(('a1','a3','a2','a4')): x(40,768+i*25,('⚠ ' if i<2 else '• ')+t[k],'#ffd23f' if i<2 else '#e8ebff',17,700 if i<2 else 400)
    a('</svg>'); open(os.path.join(os.path.dirname(os.path.abspath(__file__)),f'montaje_{l}.svg'),'w').write('\n'.join(o))
def conector(l):
    t=T[l]; C=['#2f7bff','#2f9e4f','#000000','#f28c28','#e5383b','#8a5a34','#e8c52a','#8d94a8','#ffffff']; S=['+5V','D1','D0','TH','TR','TL','D3','D2','GND']
    o=['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1200 372" font-family="DejaVu Sans, Verdana, sans-serif"><rect width="1200" height="372" fill="#0b1030"/>',f'<text x="40" y="44" font-size="24" fill="#ffd23f" font-weight="700">{t["pt"]}</text>',f'<text x="40" y="74" font-size="18" fill="#e8ebff">{t["npt"]}</text>','<rect x="40" y="94" width="1120" height="184" rx="26" fill="#dfe3f2"/>']
    for i in range(9):
        x=102+i*124.5
        if i in(0,8): o.append(f'<rect x="{x-54}" y="100" width="108" height="172" rx="16" fill="none" stroke="#d00020" stroke-width="4"/>')
        for y,s,z,w in((130,'pin '+str(i+1),22,700),(232,S[i],20,700),(258,t['n'][i],16,400)): o.append(f'<text x="{x}" y="{y}" font-size="{z}" font-weight="{w}" fill="#111737" text-anchor="middle">{s}</text>')
        o.append(f'<circle cx="{x}" cy="176" r="28" fill="{C[i]}" stroke="#111737" stroke-width="3"/>')
    o+=[f'<text x="40" y="{y}" font-size="18" font-weight="700" fill="#ffd23f">{s}</text>' for y,s in((314,'⚠ '+t['av1']),(342,'    '+t['av2']))]
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)),f'conector_{l}.svg'),'w').write('\n'.join(o)+'</svg>')
for l in T: dib(l); conector(l)
