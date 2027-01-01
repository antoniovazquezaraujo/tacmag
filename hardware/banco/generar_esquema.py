#!/usr/bin/env python3
"""Genera el esquema de interconexión de banco; sin huellas de PCB."""
from pathlib import Path
from uuid import uuid5, NAMESPACE_URL
import json
import xml.etree.ElementTree as ET
import argparse

ROOT = Path(__file__).parent
def uid(s): return str(uuid5(NAMESPACE_URL, "tacmag/banco/v1/"+s))
def q(v): return json.dumps(str(v),ensure_ascii=False)
def f(v): return f"{v:.4f}".rstrip("0").rstrip(".") or "0"
def xy(x,y): return f"{f(x)} {f(y)}"
def eff(size=1.27,justify="",hide=False):
    return f'(effects (font (size {size} {size}))'+(f' (justify {justify})' if justify else '')+(' (hide yes)' if hide else '')+')'
def prop(k,v,x,y,hide=False):
    return f'(property {q(k)} {q(v)} (at {xy(x,y)} 0) {eff(1.27,hide=hide)})'
libs={}; elems=[]; expected={}; root=uid("sheet")
# coordinates in mm, snapped to 1.27 mm grid
def grid(x): return round(x/1.27)*1.27
def block(name,left,right,w=18,spacing=5.08):
    """Lists (physical number, name, electrical type). Names on WeAct are header labels."""
    hw=grid(w/2); hh=grid(max(len(left),len(right))*spacing/2+2.54)
    if name in ("Resistencia","Condensador","Condensador_polarizado","Fusible_PTC","Diodo_Schottky"): hh=2.54
    pins=[]
    for side,items in [(-1,left),(1,right)]:
        for i,(num,nm,typ) in enumerate(items):
            y=(len(items)-1)*spacing/2-i*spacing
            pins.append((str(num),nm,typ,side*(hw+5.08),y,0 if side==-1 else 180))
    libs[name]=(hw,hh,pins)
    return name

def render_lib(name):
    hw,hh,pins=libs[name]
    return (f'(symbol "TacMag:{name}" (pin_names (offset 0.762)) (exclude_from_sim no) (in_bom yes) (on_board yes) '
        +prop("Reference","U",0,hh+3.81)+prop("Value",name,0,-hh-3.81)
        +prop("Footprint","",0,0,True)+prop("Datasheet","",0,0,True)
        +f'(symbol "{name}_0_1" (rectangle (start {xy(-hw,hh)}) (end {xy(hw,-hh)}) (stroke (width 0.254) (type default)) (fill (type background))))'
        +f'(symbol "{name}_1_1" '+''.join(
          f'(pin {typ} line (at {xy(px,py)} {ang}) (length 5.08) (name {q(nm)} {eff(1.02)}) (number {q(num)} {eff(1.02)}))'
          for num,nm,typ,px,py,ang in pins)+'))')

def wire(a,b,key):
    elems.append(f'(wire (pts (xy {xy(*a)}) (xy {xy(*b)})) (stroke (width 0) (type default)) (uuid "{uid("wire/"+key)}"))')
def label(net,a,side,key):
    # left labels start at the outer end; right labels at the pin stub end.
    elems.append(f'(label {q(net)} (at {xy(*a)} 0) {eff(1.27,"left bottom")} (uuid "{uid("label/"+key)}"))')
def add(name,ref,value,x,y,nets,stub=15.24):
    x,y=grid(x),grid(y); hw,hh,pins=libs[name]
    expected[ref]={str(k):v for k,v in nets.items() if v}
    pinitems=[]
    for num,nm,typ,px,py,ang in pins:
        key=ref+"/"+num
        pinitems.append(f'(pin {q(num)} (uuid "{uid(key)}"))')
        a=(x+px,y-py)
        net=nets.get(num)
        if net:
            delta=-stub if px<0 else stub/2
            b=(a[0]+delta,a[1])
            wire(a,b,key);label(net,b,-1 if px<0 else 1,key)
        else:
            elems.append(f'(no_connect (at {xy(*a)}) (uuid "{uid("nc/"+key)}"))')
    elems.append(f'(symbol (lib_id "TacMag:{name}") (at {xy(x,y)} 0) (unit 1) (exclude_from_sim no) (in_bom {"no" if ref.startswith("#") else "yes"}) (on_board {"no" if ref.startswith("#") else "yes"}) (dnp no) (uuid "{uid(ref)}") '
       +prop("Reference",ref,x,y-hh-5.08)+prop("Value",value,x,y-hh-2.54)+prop("Footprint","",x,y,True)+prop("Datasheet","",x,y,True)+''.join(pinitems)
       +f'(instances (project "tacmag-banco" (path "/{root}" (reference {q(ref)}) (unit 1)))))')
def note(t,x,y,size=2):
    elems.append(f'(text {q(t)} (at {xy(grid(x),grid(y))} 0) {eff(size,"left")} (uuid "{uid("note/"+t)}"))')
p=lambda num,name,typ="passive":(num,name,typ)
def two(n,a,b):return block(n,[p("1",a)],[p("2",b)],10.16,2.54)
r=two("Resistencia","1","2"); c=two("Condensador","1","2"); cap=two("Condensador_polarizado","+","-"); fuse=two("Fusible_PTC","IN","OUT"); diode=two("Diodo_Schottky","A","K")
src=block("Fuente_banco",[],[p("1","+5V","power_out"),p("2","GND","power_out")],24)
pico=block("Pico2_cabecera",[p("39","VSYS","power_in"),p("38","GND","power_in"),p("36","3V3 OUT","power_out"),p("40","VBUS")],[p("4","GP2 N"),p("5","GP3 E"),p("6","GP4 S"),p("7","GP5 O"),p("9","GP6 LED"),p("31","GP26 ADC0")],35.56)
weact=block("WeAct_CH32V203",[p("5V","5V","power_in"),p("G","GND","power_in"),p("3V3","3V3 OUT","power_out")],[p("PA9","PA9 N"),p("PA2","PA2 E"),p("PB10","PB10 S"),p("PB0","PB0 O"),p("PA8","PA8 LED"),p("PA1","PA1 TouchKey"),p("PA4","PA4 ADC")],40.64)
sw=block("TMUX1511PWR",[p("2","S1"),p("5","S2"),p("9","S3"),p("12","S4"),p("14","VDD"),p("7","GND")],[p("3","D1"),p("6","D2"),p("8","D3"),p("11","D4"),p("1","SEL1"),p("4","SEL2"),p("10","SEL3"),p("13","SEL4")],24.13)
sup=block("TLV809EA29DCKR",[p("3","VDD"),p("1","GND")],[p("2","RESET")],20.32)
buf=block("SN74LVC1T45DBV",[p("3","A"),p("5","DIR"),p("1","VCCA"),p("2","GND")],[p("4","B"),p("6","VCCB")],24.13)
# Worldsemi WS2812B-V6, encapsulado físico 5050, ficha V1.1 p.2:
# 1 VDD, 2 DOUT, 3 VSS, 4 DIN. Las etiquetas de un módulo no son estos pines.
led=block("LED_WS2812B_V6_5050",[p("1","VDD"),p("3","VSS"),p("4","DIN")],[p("2","DOUT")],25.4)
touch=block("Electrodo_cobre",[p("1","Cobre")],[],20.32)
flag=block("Potencia_protegida",[],[p("1","PWR","power_out")],10.16,2.54)
note("TACMAG | PLANO ELÉCTRICO DE BANCO | 1 MAESTRO + 2 ESCLAVOS",20,19,3.8)
note("5 V CC regulados y limitados en corriente. Masa común. No es el esquema de fabricación de una PCB.",20,27,2)
add(src,"J1","Fuente 5V (banco)",57,47,{"1":"BUS_5V","2":"GND"})
note("Único origen de 5 V de la malla. VBUS de Pico no se une al bus. No USB ni VCC del programador en las WeAct durante el ensayo.",110,45,2)
for i,(prefix,board,links) in enumerate([("M",pico,{"E":"D12"}),("S1",weact,{"E":"D23","O":"D12"}),("S2",weact,{"O":"D23"})]):
    y=90+i*111.76
    n=lambda v:prefix+"_"+v
    note(f"{prefix} | {'Raspberry Pi Pico 2' if i==0 else 'WeAct BluePill Plus CH32V203C8T6'}",20,y-25.4,2.8)
    add(fuse,f"F{i+1}","PTC 500 mA (candidato)",48,y-13.97,{"1":"BUS_5V","2":n("5V")})
    add(flag,f"#FLG{i+1}","PWR_FLAG",175,y-13.97,{"1":n("5V")})
    if i==0:
        add(diode,"D1","SS14 (A-K)",118,y-13.97,{"1":n("5V"),"2":n("VSYS")})
        add(flag,"#FLG4","PWR_FLAG",175,y,{"1":n("VSYS")})
        bn={"39":n("VSYS"),"38":"GND","36":n("3V3"),"5":n("E"),"9":n("LED_GPIO"),"31":n("TOUCH")}
    else:
        bn={"5V":n("5V"),"G":"GND","3V3":n("3V3"),"PA8":n("LED_GPIO"),"PA1":n("TOUCH"),"PA4":n("ADC")}
        for side in links: bn[{"E":"PA2","O":"PB0"}[side]]=n(side)
    add(board,f"A{i+1}","Pico 2" if i==0 else "WeAct V1.1",69,y+25.4,bn)
    add(touch,f"E{i+1}","Cinta Cu (aislada)",143,y+25.4,{"1":n("TOUCH")})
    # Link conditioner. S2/D2 = E, S4/D4 = west, N/S disabled on this fixture.
    sm={"14":n("3V3"),"7":"GND","1":"GND","10":"GND"}
    for j,(side,s,d,sel) in enumerate([("E","5","6","4"),("O","12","11","13")]):
        sm[sel]=n("PG") if side in links else "GND"
        if side in links:
            sm[s]=n(side); sm[d]=n(side+"ISO")
            add(r,f"R{i+1}{j+1}1","10k",184,y+45.72+j*12.7,{"1":n("3V3"),"2":n(side)})
            add(r,f"R{i+1}{j+1}2","1k",324,y+45.72+j*12.7,{"1":n(side+"ISO"),"2":links[side]})
    add(sw,f"U{i+1}1","TMUX1511PWR",255,y+10.16,sm)
    add(sup,f"U{i+1}2","TLV809E 2,93V",333,y-10.16,{"3":n("3V3"),"1":"GND","2":n("PG")})
    add(r,f"R{i+1}3","100k",333,y+8.89,{"1":n("PG"),"2":"GND"})
    add(c,f"C{i+1}1","100nF (TMUX)",183,y+73.66,{"1":n("3V3"),"2":"GND"})
    add(c,f"C{i+1}2","100nF (supervisor)",255,y+73.66,{"1":n("3V3"),"2":"GND"})
    # LED level translator with isolation when either supply is at ground.
    add(buf,f"U{i+1}3","SN74LVC1T45",414,y+8.89,{"3":n("LED_GPIO"),"5":n("3V3"),"1":n("3V3"),"2":"GND","6":n("5V"),"4":n("LED_5V")})
    add(c,f"C{i+1}7","100nF (VCCA)",414,y-13.97,{"1":n("3V3"),"2":"GND"})
    add(r,f"R{i+1}8","100k (DIN)",516,y-13.97,{"1":n("DIN"),"2":"GND"})
    add(r,f"R{i+1}4","330R",505,y+8.89,{"1":n("LED_5V"),"2":n("DIN")})
    add(led,f"LED{i+1}","WS2812B-V6 (5050)",516,y+32,{"1":n("5V"),"3":"GND","4":n("DIN")})
    add(c,f"C{i+1}3","100nF (VCCB)",414,y+37.46,{"1":n("5V"),"2":"GND"})
    add(cap,f"C{i+1}4","100uF / >=10V",414,y+55.88,{"1":n("5V"),"2":"GND"})
    add(c,f"C{i+1}5","100nF (LED)",516,y+55.88,{"1":n("5V"),"2":"GND"})
    add(r,f"R{i+1}5","100k (GPIO reposo)",414,y+73.66,{"1":n("LED_GPIO"),"2":"GND"})
    if i:
        add(r,f"R{i+1}6","47k 1%",47,y+58.42,{"1":n("5V"),"2":n("ADC")})
        add(r,f"R{i+1}7","47k 1%",47,y+73.66,{"1":n("ADC"),"2":"GND"})
        add(c,f"C{i+1}6","10nF",117,y+73.66,{"1":n("ADC"),"2":"GND"})
    else:
        note("VBUS pin 40 SIN conectar. USB del PC solo con fuente de banco activa.",20,y+59.69,1.55)
        note("GP26: electrodo directo; pull-up interno por firmware.",20,y+66.04,1.55)

note("D12 = M este - S1 oeste  |  D23 = S1 este - S2 oeste. Cada D tiene aislamiento y resistencia en ambos extremos.",20,405,1.7)
schem='(kicad_sch (version 20250114) (generator "tacmag_banco") (uuid "'+root+'") (paper "A2")\n(title_block (title "TacMag · Banco de pruebas") (rev "B0") (company "Propuesta no validada en placa"))\n(lib_symbols '+ '\n'.join(render_lib(k) for k in libs)+')\n'+'\n'.join(elems)+'\n(sheet_instances (path "/" (page "1")))\n)\n'
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--check-netlist",type=Path)
    args=parser.parse_args()
    if args.check_netlist:
        tree=ET.parse(args.check_netlist)
        observed={}
        for net in tree.findall(".//nets/net"):
            name=net.get("name","").lstrip("/")
            for pin in net.findall("node"):
                if not name.startswith("unconnected-"):
                    observed.setdefault(pin.get("ref"),{})[pin.get("pin")]=name
        # Verificación de patillas físicas contra ficha, independiente de add(led,...).
        for i, prefix in enumerate(("M","S1","S2"), 1):
            ref = f"LED{i}"
            pinout = {"1": prefix+"_5V", "3":"GND", "4":prefix+"_DIN"}
            if observed.get(ref) != pinout:
                raise SystemExit(f"ERROR: {ref} WS2812B-V6 debe tener 1 VDD, 2 DOUT (NC), 3 VSS, 4 DIN")
        expected_physical={ref:d for ref,d in expected.items() if not ref.startswith("#")}
        observed={ref:d for ref,d in observed.items() if not ref.startswith("#")}
        if observed != expected_physical:
            for ref in sorted(set(observed)|set(expected_physical)):
                if observed.get(ref)!=expected_physical.get(ref):print(ref,"expected",expected_physical.get(ref),"got",observed.get(ref))
            raise SystemExit("ERROR: conexiones exportadas diferentes")
        print(f"OK: {len(expected_physical)} referencias físicas; {sum(map(len,expected_physical.values()))} pines conectados; {len(set(n for d in expected_physical.values() for n in d.values()))} redes.")
    else:
        (ROOT/"tacmag-banco.kicad_sch").write_text(schem)
        (ROOT/"TacMag.kicad_sym").write_text('(kicad_symbol_lib (version 20231120) (generator "tacmag_banco")\n'+'\n'.join(render_lib(k).replace('"TacMag:'+k+'"', q(k),1) for k in libs)+'\n)\n')
        (ROOT/"sym-lib-table").write_text('(sym_lib_table (version 7) (lib (name "TacMag") (type "KiCad") (uri "${KIPRJMOD}/TacMag.kicad_sym") (options "") (descr "Símbolos de interconexión de banco TacMag")))\n')
if __name__=="__main__":main()
