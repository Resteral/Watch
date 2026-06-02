import uuid
import os

def guuid(): return str(uuid.uuid4())

def make_symbol_def(name, pins):
    # pins is a list of tuples: (number, name)
    h = max(len(pins) * 2.54 + 5.08, 10.16)
    out = []
    out.append(f'    (symbol "{name}" (pin_names (offset 1.016)) (in_bom yes) (on_board yes)')
    out.append(f'      (property "Reference" "U" (id 0) (at 0 {h/2 + 2.54} 0) (effects (font (size 1.27 1.27))))')
    out.append(f'      (property "Value" "{name}" (id 1) (at 0 {-h/2 - 2.54} 0) (effects (font (size 1.27 1.27))))')
    out.append(f'      (property "Footprint" "" (id 2) (at 0 0 0) (effects (font (size 1.27 1.27)) hide))')
    out.append(f'      (property "Datasheet" "" (id 3) (at 0 0 0) (effects (font (size 1.27 1.27)) hide))')
    out.append(f'      (symbol "{name}_0_1"')
    out.append(f'        (rectangle (start -10.16 {h/2}) (end 10.16 {-h/2}) (stroke (width 0.254) (type default)) (fill (type background)))')
    out.append(f'      )')
    out.append(f'      (symbol "{name}_1_1"')
    
    y = h/2 - 2.54
    for pin_num, pin_name in pins:
        out.append(f'        (pin bidirectional line (at -15.24 {y} 0) (length 5.08)')
        out.append(f'          (name "{pin_name}" (effects (font (size 1.27 1.27))))')
        out.append(f'          (number "{pin_num}" (effects (font (size 1.27 1.27))))')
        out.append(f'        )')
        y -= 2.54
        
    out.append(f'      )')
    out.append(f'    )')
    return "\n".join(out)

def make_instance(name, ref, x, y):
    out = []
    out.append(f'  (symbol (lib_id "{name}") (at {x} {y} 0) (unit 1)')
    out.append(f'    (in_bom yes) (on_board yes) (dnp no) (fields_autoplaced)')
    out.append(f'    (uuid "{guuid()}")')
    out.append(f'    (property "Reference" "{ref}" (id 0) (at {x} {y+20} 0) (effects (font (size 1.27 1.27))))')
    out.append(f'    (property "Value" "{name}" (id 1) (at {x} {y-20} 0) (effects (font (size 1.27 1.27))))')
    out.append(f'    (property "Footprint" "" (id 2) (at {x} {y} 0) (effects (font (size 1.27 1.27)) hide))')
    out.append(f'  )')
    return "\n".join(out)

parts = {
    "ESP32-S3-WROOM-1": [("1", "GND"), ("2", "3V3"), ("3", "EN"), ("4", "IO4"), ("5", "IO5"), ("6", "IO6"), ("7", "IO7"), ("8", "IO15"), ("9", "IO16"), ("10", "IO17"), ("11", "IO18"), ("12", "IO8"), ("13", "IO19"), ("14", "IO20"), ("15", "IO3"), ("16", "IO46"), ("17", "IO9"), ("18", "IO10"), ("19", "IO11"), ("20", "IO12"), ("21", "IO13"), ("22", "IO14"), ("23", "IO21"), ("24", "IO47"), ("25", "IO48"), ("26", "IO45"), ("27", "IO0"), ("28", "IO35"), ("29", "IO36"), ("30", "IO37"), ("31", "IO38"), ("32", "IO39"), ("33", "IO34"), ("34", "IO40"), ("35", "IO41"), ("36", "IO42"), ("37", "RXD0"), ("38", "TXD0"), ("39", "IO43"), ("40", "IO44"), ("41", "GND")],
    "ST7789V": [("1", "GND"), ("2", "VCC"), ("3", "SCL"), ("4", "SDA"), ("5", "RES"), ("6", "DC"), ("7", "CS"), ("8", "BLK")],
    "CST816S": [("1", "GND"), ("2", "VCC"), ("3", "SCL"), ("4", "SDA"), ("5", "RST"), ("6", "INT")],
    "MPU-6050": [("1", "VCC"), ("2", "GND"), ("3", "SCL"), ("4", "SDA"), ("5", "XDA"), ("6", "XCL"), ("7", "AD0"), ("8", "INT")],
    "MAX30102": [("1", "VIN"), ("2", "SCL"), ("3", "SDA"), ("4", "INT"), ("5", "IRD"), ("6", "RD"), ("7", "GND")],
    "MAX98357A": [("1", "DIN"), ("2", "BCLK"), ("3", "LRCLK"), ("4", "GAIN"), ("5", "SD_MODE"), ("6", "VCC"), ("7", "GND")],
    "INMP441": [("1", "SCK"), ("2", "SD"), ("3", "WS"), ("4", "L/R"), ("5", "GND"), ("6", "VDD")],
    "TP4056": [("1", "TEMP"), ("2", "PROG"), ("3", "GND"), ("4", "VCC"), ("5", "BAT"), ("6", "STDBY"), ("7", "CHRG"), ("8", "CE")],
    "IP5306": [("1", "VIN"), ("2", "SW"), ("3", "BAT"), ("4", "GND"), ("5", "VOUT"), ("6", "LED1"), ("7", "LED2"), ("8", "KEY")]
}

sch = []
sch.append(f'(kicad_sch (version 20230121) (generator eeschema)')
sch.append(f'  (uuid "{guuid()}")')
sch.append(f'  (paper "A2")')
sch.append(f'  (title_block (title "Kids AI Smartwatch") (date "2026-05-25") (comment 1 "Generated for EasyEDA"))')
sch.append(f'  (lib_symbols')
for k, v in parts.items():
    sch.append(make_symbol_def(k, v))
sch.append(f'  )')

x = 50
y = 100
i = 1
for k in parts.keys():
    sch.append(make_instance(k, f"U{i}", x, y))
    i += 1
    x += 70
    if x > 350:
        x = 50
        y += 150

sch.append(f')')

filepath = os.path.join(os.path.dirname(__file__), "kids_ai_watch.kicad_sch")
with open(filepath, "w") as f:
    f.write("\n".join(sch))
print("Successfully generated full schematic with all components!")
