#!/usr/bin/env python3
"""Guía visual de banco en A4 apaisado."""
from pathlib import Path
from reportlab.pdfgen import canvas
from reportlab.lib.pagesizes import A4, landscape
from reportlab.lib.colors import HexColor
from reportlab.lib.utils import simpleSplit
W,H=landscape(A4)
p=Path(__file__).parent
out=canvas.Canvas(str(p/"guia-conexiones.pdf"),pagesize=(W,H))
out.setTitle("TacMag | Conexiones de banco B0")
out.setAuthor("TacMag")
ink="#173547"; muted="#48616D"; teal="#087F7A"; blue="#215BA6"; red="#B84337"; paper="#F2F6F6"
def color(x):return HexColor(x)
def txt(x,y,t,size=11,bold=False,c=ink):
 out.setFillColor(color(c));out.setFont("Helvetica-Bold" if bold else "Helvetica",size);out.drawString(x,y,t)
def para(x,y,t,width,size=11,line=15,c=ink):
 for s in simpleSplit(t,"Helvetica",size,width):txt(x,y,s,size,c=c);y-=line
 return y
def line(x1,y1,x2,y2,c=ink,w=1.6):
 out.setStrokeColor(color(c));out.setLineWidth(w);out.line(x1,y1,x2,y2)
def rect(x,y,w,h,c=paper,border="#C8D7DA"):
 out.setFillColor(color(c));out.setStrokeColor(color(border));out.roundRect(x,y,w,h,7,stroke=1,fill=1)
def heading(n,title,sub):
 txt(34,H-34,"TACMAG  /  BANCO B0",12,True,teal);txt(34,H-67,title,24,True)
 txt(34,H-85,sub,11,False,muted)
 line(34,33,W-34,33,"#C8D7DA",.6)
 txt(34,18,"PROPUESTA SIN VALIDACIÓN FÍSICA · no es plano de fabricación",9,True,red)
 txt(W-70,18,f"{n} / 3",9,c=muted)
def bullets(x,y,items,width,size=10.4):
 for t in items:
  txt(x,y,"•",size,True,teal);y=para(x+14,y,t,width-14,size,14)-8
 return y
heading(1,"Tres placas, una fuente","Pico 2 + dos WeAct CH32V203 · empezar con una placa, después dos y tres")
rect(270,440,302,52,"#E2F3F0");txt(292,472,"FUENTE REGULADA 5 V CC",14,True,teal);txt(292,453,"Límite de corriente activo · GND común",11,c=muted)
# power rails top, branches
line(421,440,421,415,red,2.4);line(156,415,686,415,red,2.4)
for x,name,desc,net,sub in [(156,"M · PICO 2","VSYS 39 vía Schottky D1","GP3 (E)","GP6 LED / GP26 tacto"),(421,"S1 · WEACT","5V mediante F2","PB0 (O)  /  PA2 (E)","PA8 LED / PA1 tacto"),(686,"S2 · WEACT","5V mediante F3","PB0 (O)","PA8 LED / PA1 tacto")]:
 line(x,415,x,390,red,2.4)
 rect(x-110,279,220,111)
 txt(x-96,368,name,14,True)
 txt(x-96,348,desc,11)
 txt(x-96,328,net,11,True,blue)
 txt(x-96,308,sub,10.5)
 txt(x-96,288,"3V3 local: NO unir a otros 3V3",9.5,c=muted)
 txt(x+4,399,"F"+str([156,421,686].index(x)+1),9,True,red)
line(266,326,311,326,blue,2.4);txt(273,338,"D12",10,True,blue)
line(531,326,576,326,blue,2.4);txt(538,338,"D23",10,True,blue)
for x in [156,421,686]:line(x,279,x,250,ink,1.8)
line(156,250,686,250,ink,1.8);txt(269,235,"GND: unir todas las masas a la misma fuente",11,True)
rect(34,50,774,162,"#F9EFEB","#E8C7BD")
txt(50,189,"Antes de conectar",15,True,red)
bullets(52,170,["Un fusible rearmable candidato de 500 mA por rama. La fuente es la protección inicial; comenzar con corriente limitada.","Pico: 5 V protegido a VSYS 39 a través de D1 (ánodo hacia fuente, cátodo hacia VSYS). VBUS 40 sin cable; USB de depuración solo con banco activo, quitarlo primero.","WeAct: no USB ni alimentación del WCH-LinkE mientras estén conectadas al banco. Programar por separado.","Ningún D ni GPIO admite 5 V. Las líneas D12 y D23 llevan acondicionamiento en ambos extremos (página 2)."],738,10.3)
out.showPage()
heading(2,"Detalle de un enlace D","Repetir el circuito en ambos extremos de D12 y D23 · UART 19200 8N1, open-drain")
# chain row
for x,w,title,sub in [(42,139,"Pin TX del MCU","3,3 V / open-drain"),(225,181,"TMUX1511","SPST bilateral / Ioff"),(449,120,"1 kΩ","serie"),(612,179,"Cable D","D12 o D23")]:
 rect(x,350,w,75);txt(x+12,397,title,13,True);txt(x+12,374,sub,10,c=muted)
for a,b in [(181,225),(406,449),(569,612)]:line(a,383,b,383,blue,2)
line(203,383,203,454,blue,1.8);txt(92,465,"10 kΩ → 3V3 LOCAL",10.8,True,blue)
line(316,350,316,313,teal,1.8);rect(225,261,181,52,"#E2F3F0");txt(238,291,"TLV809E · PG",13,True,teal);txt(238,273,"2,93 V / pull-down 100 kΩ",9.5,c=muted)
txt(435,309,"SEL alto abre el camino al tráfico.",11,True)
para(435,292,"Si la placa se apaga, SEL queda bajo; el TMUX1511 especifica aislamiento con VDD=0 para señales hasta 3,6 V. Pull-up del lado MCU.",350,10.4,14)
# tables
txt(35,230,"Terminales reales de los enlaces",14,True)
for y,t in [(206,"D12: M GP3 (pin 5)  →  S1 PB0"),(187,"D23: S1 PA2  →  S2 PB0"),(168,"TMUX1511PWR: E = S2/D2/SEL2 (5/6/4); O = S4/D4/SEL4 (12/11/13).")]:txt(42,y,t,11)
rect(35,55,772,84)
bullets(50,117,["VDD del TMUX (pin 14) a 3V3 local; GND (7). Supervisor SC70: pin 3 VDD, 1 GND, 2 RESET/PG. 100 nF de desacoplo por integrado. SEL sin usar a masa.","Montar los integrados en adaptadores ya soldados y comprobar la variante exacta. La guarda no autoriza aplicar 5 V a D ni elimina la necesidad de probar ESD."],733,10.2)
out.showPage()
heading(3,"Luz, tacto y prueba inicial","Repetir estos bloques en M, S1 y S2; el divisor de raíl solo en las dos WeAct")
for x,w,title,sub in [(34,151,"GPIO LED","GP6 / PA8"),(220,206,"SN74LVC1T45","3V3 → 5 V · DIR a 3V3"),(461,125,"330 Ω","serie a DIN"),(621,187,"WS2812B-V6","5V local + GND")]:
 rect(x,381,w,75);txt(x+12,427,title,14,True);txt(x+12,403,sub,10.3,c=muted)
for a,b in [(185,220),(426,461),(586,621)]:line(a,416,b,416,teal,2.1)
para(34,360,"100 kΩ a GND en GPIO y DIN; 100 nF junto a cada alimentación del traductor; 100 µF polarizado y 100 nF junto al LED. LED 5050: 1 VDD (+5 V), 3 VSS (GND), 4 DIN, 2 DOUT libre. Con módulo/tira, seguir sus etiquetas, no números de patilla.",774,10.5,14)
rect(34,233,375,93);txt(49,304,"Tacto · electrodo de cobre",14,True)
para(49,284,"GP26 (Pico 2, pin 31) o PA1 (WeAct) → hilo corto → cinta de cobre aislada bajo el difusor. No unir a masa. Probar sombra y sensibilidad.",342,10.5,14)
rect(432,233,376,93);txt(448,304,"Medida de raíl · solo WeAct",14,True)
txt(448,281,"5V local → 47 kΩ → PA4 → 47 kΩ → GND",10.4,True)
para(448,264,"10 nF de PA4 a GND; a 5 V medir unos 2,5 V. No unir PA4 directamente a 5 V.",340,10.5,14)
txt(35,207,"Orden de puesta en marcha",15,True)
bullets(37,185,["1. Grabar cada placa aislada. Medir que no haya cortos antes de alimentar. Con 5 V limitados, comprobar 3V3, PG y PA4.","2. El firmware Pico habitual arranca con brillo cero sin fuente anunciada. El ensayo requiere compilación de diagnóstico con bench_power habilitado únicamente para el banco.","3. Probar LED y tacto local, después D12 y finalmente D23. Verificar con analizador lógico el reposo a 3,3 V y la comunicación a 19200 baudios.","4. Sin muestras ni mediciones reales, no fabricar las PCB. No conectar aún en caliente; la prueba de aislamiento con un nodo apagado requiere instrumentación."],768,10.3)
out.showPage();out.save()
