"""Generate the TM2334 case. Units: mm, +Z points from touch surface to desk."""
from pathlib import Path
import argparse
import shutil
import tempfile

import cadquery as cq

W, D, R = 106.62, 71.67, 0.75
FRONT, SPLIT, COVER, BACK = 0.48, 7.35, 7.50, 8.70
LCD_X, LCD_Y = 29.5, 18.0
LCD_BOARD_W, LCD_BOARD_D = 30.0, 24.04
LCD_MOUNT_X, LCD_MOUNT_Y = 12.4, 9.4
LCD_PANEL_W, LCD_PANEL_D = 27.95, 13.50
LCD_ENVELOPE_W = 28.40
LCD_PANEL_X, LCD_PANEL_Y = LCD_X-0.085, LCD_Y+0.02
LCD_ACTIVE_W, LCD_ACTIVE_D = 21.70, 10.80
LCD_ACTIVE_X, LCD_ACTIVE_Y = LCD_X-1.56, LCD_Y+0.02
LCD_PANEL_TOP, LCD_MODULE_H, LCD_BOARD_H = BACK, 3.00, 1.10
LCD_BOARD_BOTTOM = LCD_PANEL_TOP-LCD_MODULE_H
LCD_BOARD_TOP = LCD_BOARD_BOTTOM+LCD_BOARD_H
LCD_WINDOW_CLEARANCE = 0.20
LCD_WINDOW_X = LCD_PANEL_X-(LCD_ENVELOPE_W-LCD_PANEL_W)/2
LCD_REAR_CLEARANCE = 1.50
BAT_X, BAT_Y = -24.0, -3.0
BAT_LENGTH, BAT_WIDTH, BAT_THICKNESS = 51.0, 34.0, 4.2
BAT_BACK = 7.22
ESP_X, ESP_Y, ESP_Z = 39.62, -18.0, 2.62
ESP_BOARD_THICKNESS = 1.57
ESP_TAIL_X = ESP_X-11.75
ESP_TAIL_STOP_GAP = 0.10
ESP_CHIP_TOP = ESP_Z+2.57
ESP_CHIP_PAD_GAP = 0.15
USB_Y, USB_Z = ESP_Y + 0.14, ESP_Z + 3.30
USB_MOUTH_WIDTH, USB_MOUTH_HEIGHT = 8.75, 3.10
USB_SHROUD_START = 52.94
TACT_POSITIONS = ((-33.0, 25.0), (-15.0, 25.0), (3.0, 25.0))
TACT_SWITCH_TOP = 7.28
TACT_TRIGGER_Z = 7.46
TACT_STOP_Z = 7.34
TACT_LEAF_Z = 7.83
TACT_LEAF_WIDTH = 4.0
TACT_SLOT = 0.64
TACT_TIP_X = 2.16
POWER_X, POWER_Z = -36.5, 4.50
POWER_TIP_Y = -D/2-0.70
POWER_FACE_Y = POWER_TIP_Y+4.00
POWER_BODY_DEPTH = 4.00
SCREW_CENTERS = ((-48.0,-32.55),(48.0,-32.55),(-48.0,32.55),(48.0,32.55))
SCREW_PILOT_D, SCREW_PILOT_BOTTOM = 1.65, 3.80
SCREW_CLEAR_D, SCREW_SINK_Z = 2.30, 7.78
SCREW_HEAD_D, SCREW_LENGTH = 3.80, 4.00
SCREW_HEAD_Z = SCREW_SINK_Z+(SCREW_HEAD_D-SCREW_CLEAR_D)/2
CLICK_X, CLICK_Y, STRIKE_Z = 0.26, -30.095, 1.66
PANEL_STOP_Z = 1.49

def box(w, d, a, b, x=0, y=0):
    return cq.Solid.makeBox(w, d, b-a, cq.Vector(x-w/2, y-d/2, a))

def battery_wire_envelope():
    """Reference volume for the 1 mm high route beneath the SuperMini."""
    return box(32.0,2.5,1.52,2.52,35.0,ESP_Y)

def rr(w, d, r, a, b, x=0, y=0):
    solid = box(w, d, a, b, x, y)
    return solid.fillet(r, [edge for edge in solid.Edges() if edge.BoundingBox().zlen > b-a-1e-5])

def esp_chip_press():
    # The lid post lines up with the chip face. A thin insulating pad takes up the gap.
    return rr(4.30,3.90,0.54,ESP_CHIP_TOP+ESP_CHIP_PAD_GAP,7.62,ESP_X-3.75,ESP_Y)

def esp_tail_stop():
    # One flat-ended rail on the lid restrains the board in X without wrapping a corner.
    width = 1.45
    return rr(width,2.85,0.33,ESP_Z+.10,7.62,
              ESP_TAIL_X-ESP_TAIL_STOP_GAP-width/2,ESP_Y-2.72)

def cylinder(d, a, b, x, y):
    return cq.Solid.makeCylinder(d/2, b-a, cq.Vector(x,y,a))

def cone(d1,d2,a,b,x,y):
    return cq.Solid.makeCone(d1/2,d2/2,b-a,cq.Vector(x,y,a))

def cover_screw_openings(x,y):
    # The through hole ends in a 90 degree countersink. A 3.8 mm head rests below the desk face.
    top = BACK+0.24
    return [
        cylinder(SCREW_CLEAR_D,SPLIT-.14,BACK+.23,x,y),
        cone(SCREW_CLEAR_D,SCREW_CLEAR_D+2*(top-SCREW_SINK_Z),SCREW_SINK_Z,top,x,y),
    ]

def screw_reference(x,y):
    # Render the screw core and head. The engagement diameter and thread pitch are hardware specs.
    neck=SCREW_HEAD_Z-(SCREW_HEAD_D-2.0)/2
    stem=cylinder(1.5,SCREW_HEAD_Z-SCREW_LENGTH,neck+.05,x,y)
    head=cone(2.0,SCREW_HEAD_D,neck,SCREW_HEAD_Z,x,y)
    drive=[
        box(1.74,.50,SCREW_HEAD_Z-.31,SCREW_HEAD_Z+.1,x,y),
        box(.50,1.74,SCREW_HEAD_Z-.31,SCREW_HEAD_Z+.1,x,y),
    ]
    return cut(stem.fuse(head),drive)

def lcd_fpc_clearance():
    # The left bend is included in the measured 28.40 mm envelope.
    extra = LCD_ENVELOPE_W-LCD_PANEL_W
    x = LCD_PANEL_X-(LCD_PANEL_W+extra)/2
    return rr(extra,LCD_PANEL_D,0.10,LCD_BOARD_TOP+.025,LCD_PANEL_TOP,x,LCD_PANEL_Y)

def lcd_window():
    return rr(LCD_ENVELOPE_W+2*LCD_WINDOW_CLEARANCE,LCD_PANEL_D+2*LCD_WINDOW_CLEARANCE,
              0.40,6.65,BACK+0.22,LCD_WINDOW_X,LCD_PANEL_Y)

def lcd_rear_keepout():
    return box(LCD_BOARD_W,LCD_BOARD_D,LCD_BOARD_BOTTOM-LCD_REAR_CLEARANCE,
               LCD_BOARD_BOTTOM,LCD_X,LCD_Y)

def on_y(w,h,r,ya,yb,x,z):
    """Rounded side opening in the XZ plane."""
    return rr(w,h,r,0,yb-ya).rotate((0,0,0),(1,0,0),90).translate((x,yb,z))

def on_x(w,h,r,xa,xb,y,z):
    """Rounded side opening in the YZ plane."""
    return on_y(w,h,r,xa,xb,0,z).rotate((0,0,0),(0,0,1),-90).translate((0,y,0))

def usb_openings():
    # Follow the actual socket mouth. The narrower outer step conceals the PCB.
    return [
        on_x(9.54,3.76,1.20,50.90,USB_SHROUD_START,USB_Y,USB_Z),
        on_x(USB_MOUTH_WIDTH,USB_MOUTH_HEIGHT,1.15,52.75,54.0,USB_Y,USB_Z),
    ]

def fuse(base, additions):
    return base.fuse(*additions).clean()

def cut(base, tools):
    return base.cut(*tools).clean()

def chamfer_end(shape, z, size):
    edges = [e for e in shape.Edges() if abs(e.Center().z-z)<1e-6 and e.BoundingBox().zlen<1e-5]
    return shape.chamfer(size, None, edges)

def button_slot(x, y):
    # A single curved slot wraps around the tip and terminates in two rounded roots.
    inner = TACT_LEAF_WIDTH / 2
    outer = inner + TACT_SLOT
    tip = x + TACT_TIP_X
    root = x - 11.68
    radius = TACT_SLOT / 2
    return (
        cq.Workplane("XY", origin=(0,0,7.05))
        .moveTo(tip,y+outer)
        .threePointArc((tip+outer,y),(tip,y-outer))
        .lineTo(root,y-outer)
        .threePointArc((root-radius,y-inner-radius),(root,y-inner))
        .lineTo(tip,y-inner)
        .threePointArc((tip+inner,y),(tip,y+inner))
        .lineTo(root,y+inner)
        .threePointArc((root-radius,y+inner+radius),(root,y+outer))
        .close().extrude(1.86).val()
    )

def make_frame():
    # The cap rests above the frame. The asymmetric rebate clears its moving rear PCB.
    wall = rr(W,D,R,FRONT,SPLIT)
    wall = cut(wall, [
        rr(104.58,69.58,0.97,-0.4,1.72,0.25,0.24),
        rr(103.42,68.47,1.1,1.72,SPLIT+0.3,0.25,0.295),
    ])
    pieces = []
    for x,y in SCREW_CENTERS:
        side = 1 if y>0 else -1
        boss_y = y + side*.41
        brace = (cq.Workplane("YZ",origin=(x-2.2,0,0))
                 .polyline([(side*35.5,1.95),(side*33.1,1.95),
                            (side*30.58,4.27),(side*35.5,4.27)])
                 .close().extrude(4.4).val())
        pieces.extend([rr(5.60,5.70,1.20,4.20,SPLIT,x,boss_y),brace])
    for x in (-31.0,31.0):
        # Fixed rear pivots use 0.12 mm compressible transfer tape against the board.
        pieces.append(rr(9.0,5.08,0.65,1.23,2.55,x,33.19))
    for direction,y in ((-1,-23.8),(1,-30.15)):
        # A long printed leaf carries each front bonding island. It bends with the panel.
        pieces.append(rr(15.8,3.8,0.78,1.65,2.47,direction*44.60,y))
        pieces.append(rr(5.0,4.5,0.78,1.23,2.46,direction*38.25,y))
    # The raised edge pads leave the underside open across the center toward the battery.
    for y in (ESP_Y-7.8, ESP_Y+7.8):
        pieces.append(box(8.7,1.55,1.70,ESP_Z,47.9,y))
    for y in (ESP_Y-9.65, ESP_Y+9.65):
        pieces.append(box(5.2,0.9,1.70,ESP_Z+ESP_BOARD_THICKNESS+0.18,49.9,y))
    # Grow a riser out of the side wall so the USB pads print on solid material.
    for y in (ESP_Y-7.8,ESP_Y+7.8):
        pieces.append(box(1.7,1.6,1.62,1.86,52.29,y))
    for x,y in TACT_POSITIONS:
        # Rear-facing switch seat and a thicker rib along its wall-side root.
        pieces.extend([
            rr(10.6,14.45,0.75,3.10,4.62,x,28.35),
            rr(9.6,7.80,0.75,2.54,4.61,x,31.65),
        ])
        # The stop catches the rounded tip beyond the switch body.
        pieces.append(rr(2.0,3.15,0.54,4.55,TACT_STOP_Z,x+4.22,y))
    pieces.extend([
        # Power switch face aligns to this ledge; the uncut lever extends past the sidewall.
        box(12.4,4.65,1.70,2.17,POWER_X,-32.75),
        box(1.25,7.70,1.70,6.65,POWER_X-5.25,-31.67),
        box(1.25,7.70,1.70,6.65,POWER_X+5.25,-31.67),
        box(10.5,3.21,1.71,6.7,POWER_X,-33.18),
    ])
    wall = fuse(wall,pieces)
    ports = []
    for x,y in SCREW_CENTERS:
        ports.extend([
            cylinder(SCREW_PILOT_D,SCREW_PILOT_BOTTOM,SPLIT+.10,x,y),
            cone(SCREW_PILOT_D,2.15,SPLIT-.20,SPLIT+.05,x,y),
        ])
    ports.extend(usb_openings())
    ports.extend([
        # Recessed side actuator. The inner counterbore reduces the local wall to a lip.
        on_y(7.40,3.32,0.76,-36.7,-34.98,POWER_X,POWER_Z),
        on_y(6.20,2.13,0.50,-35.12,POWER_FACE_Y+.22,POWER_X,POWER_Z),
        box(9.25,POWER_BODY_DEPTH+.52,2.15,7.47,POWER_X,POWER_FACE_Y+POWER_BODY_DEPTH/2+.08),
    ])
    frame = cut(wall, ports)
    # An inward return below the connector blocks downward sightlines to the PCB edge.
    return fuse(frame,[rr(1.56,12.10,0.23,3.74,4.31,52.30,USB_Y)])

def make_cover():
    floor = chamfer_end(rr(W,D,R,COVER,BACK),BACK,0.53)
    additions = [
        rr(W,D,R,SPLIT+0.13,COVER+0.14),
        rr(0.52,11.0,0.22,SPLIT,COVER+0.14,53.03,USB_Y),
    ]
    for x,y in SCREW_CENTERS:
        additions.append(cylinder(4.95,SPLIT,COVER+.15,x,y))
    for x in (-33.0,33.0):
        additions.append(rr(5.20,0.80,0.38,SPLIT,COVER+0.18,x,-35.12))
    # Battery corner rails, with a large wire exit on the protection-board end.
    for x in (BAT_X-20.6,BAT_X+20.6):
        for y in (BAT_Y-18.15,BAT_Y+18.15):
            additions.append(rr(8.5,1.35,0.55,5.75,7.58,x,y))
    additions.append(rr(0.95,12,0.44,5.77,7.58,BAT_X-26.30,BAT_Y))
    for y in (BAT_Y-13,BAT_Y+13):
        additions.append(rr(1.3,4.2,0.5,5.85,7.58,BAT_X+26.75,y))
    # Four corner lands carry the PCB on insulating tabs. The mid-left side stays open for the FPC.
    for sx in (-1,1):
        for sy in (-1,1):
            x,y = LCD_X+sx*LCD_MOUNT_X,LCD_Y+sy*LCD_MOUNT_Y
            additions.append(rr(3.6,3.2,0.62,LCD_BOARD_TOP+0.20,7.62,x,y))
            edge_x = LCD_X+sx*(LCD_BOARD_W/2+0.30+0.48)
            additions.append(rr(0.96,3.0,0.39,5.36,7.60,edge_x,y))
    for sy in (-1,1):
        edge_y = LCD_Y+sy*(LCD_BOARD_D/2+0.30+0.46)
        additions.append(rr(7.4,0.92,0.41,5.36,7.60,LCD_X,edge_y))
    # PCB pressure pads are spaced off the SuperMini's electrical surfaces using thin insulation.
    for y in (ESP_Y-7.75,ESP_Y+7.75):
        additions.append(rr(2.6,1.2,0.45,ESP_Z+ESP_BOARD_THICKNESS+0.21,7.62,48.7,y))
    additions.extend([esp_chip_press(),esp_tail_stop()])
    # Two tape saddles for the wire run, open toward the center.
    for x,y in ((7.4,6.3),(9.9,-14.5)):
        additions.append(rr(5.0,1.25,0.45,5.92,7.62,x,y))
    # Back cover reacts against the TM2334 original click switch.
    additions.extend([
        cylinder(4.25,STRIKE_Z,7.63,CLICK_X,CLICK_Y),
        rr(10.1,6.9,2.2,3.92,7.63,CLICK_X,-29.7),
    ])
    for x in (-26.3,27.0):
        additions.extend([
            cylinder(4.2,PANEL_STOP_Z,7.60,x,-29.55),
            cylinder(5.9,4.1,7.63,x,-29.55),
        ])
    cover = fuse(floor,additions)
    openings = [
        lcd_window(),
        # Shallow relief above the original metal shell, behind the rounded side opening.
        rr(7.50,9.72,0.54,7.29,7.86,48.98,USB_Y),
    ]
    openings.extend(usb_openings())
    for x,y in TACT_POSITIONS:
        # The slot and inner thinning leave a 4 mm-wide, integral flush leaf.
        openings.extend([
            button_slot(x,y),
            rr(17.23,TACT_LEAF_WIDTH+1.12,0.72,7.29,TACT_LEAF_Z,x-3.68,y),
        ])
    for x,y in SCREW_CENTERS:
        openings.extend(cover_screw_openings(x,y))
    cover = cut(cover,openings)
    return fuse(cover,[cylinder(2.75,TACT_TRIGGER_Z,7.96,x,y) for x,y in TACT_POSITIONS])

def read_step(path):
    # STEPControl can use an ASCII relative basename even when the input name is Unicode.
    with tempfile.TemporaryDirectory() as temp:
        friendly_path = Path(temp) / "input.step"
        shutil.copyfile(path,friendly_path)
        return cq.importers.importStep(str(friendly_path)).val()

def esp_position(shape):
    return (shape.rotate((0,0,0),(1,0,0),90)
            .rotate((0,0,0),(0,0,1),-90).translate((ESP_X,ESP_Y,ESP_Z)))

def lcd_reference_parts():
    board = rr(LCD_BOARD_W,LCD_BOARD_D,0.68,LCD_BOARD_BOTTOM,LCD_BOARD_TOP,LCD_X,LCD_Y)
    mounting = [(LCD_X+sx*LCD_MOUNT_X,LCD_Y+sy*LCD_MOUNT_Y) for sx in (-1,1) for sy in (-1,1)]
    contacts = [(LCD_X+(i-3.5)*2.54,LCD_Y+LCD_BOARD_D/2-1.44) for i in range(8)]
    pad_holes = [
        cylinder(d,LCD_BOARD_BOTTOM-.03,LCD_BOARD_TOP+.06,x,y)
        for d,centers in [(2.0,mounting),(1.0,contacts)] for x,y in centers
    ]
    solder_annuli = [
        cylinder(d,LCD_BOARD_TOP,LCD_BOARD_TOP+.022,x,y)
        for d,centers in [(3.5,mounting),(1.85,contacts)] for x,y in centers
    ]
    pcb_holes = cut(board,pad_holes)
    pads = cut(cq.Compound.makeCompound(solder_annuli),pad_holes)
    panel = rr(LCD_PANEL_W,LCD_PANEL_D,0.26,LCD_BOARD_TOP,LCD_PANEL_TOP,
               LCD_PANEL_X,LCD_PANEL_Y)
    active = rr(LCD_ACTIVE_W,LCD_ACTIVE_D,0.22,LCD_PANEL_TOP-.012,LCD_PANEL_TOP,
                LCD_ACTIVE_X,LCD_ACTIVE_Y)
    # Rear component positions are estimated from the board photo, with the underside mirrored.
    passives = cq.Compound.makeCompound([
        rr(2.30,1.10,0.15,LCD_BOARD_BOTTOM-height,LCD_BOARD_BOTTOM,LCD_X+4.65,LCD_Y+dy)
        for dy,height in [(3.15,.85),(1.55,.75),(-.05,.70),(-1.65,.65)]
    ])
    device = rr(3.15,1.95,0.22,LCD_BOARD_BOTTOM-1.25,LCD_BOARD_BOTTOM,LCD_X+4.65,LCD_Y-3.5)
    tail = rr(11.70,10.75,0.42,LCD_BOARD_BOTTOM-.35,LCD_BOARD_BOTTOM,LCD_X-8.80,LCD_Y+.10)
    return [
        ("LCD_board_reference",pcb_holes,(0.13,0.32,0.52)),
        ("LCD_pads_reference",pads,(0.76,0.59,0.31)),
        ("LCD_panel_reference",panel.cut(active).clean(),(0.09,0.12,0.16)),
        ("LCD_active_reference",active,(0.19,0.38,0.51)),
        ("LCD_rear_passives_reference",passives,(0.50,0.39,0.27)),
        ("LCD_rear_device_reference",device,(0.08,0.10,0.12)),
        ("LCD_rear_FPC_reference",tail,(0.68,0.37,0.14)),
    ]

def parts(touch_path, esp_path, frame, cover):
    touch = read_step(touch_path)
    esp_source = read_step(esp_path)
    esp = esp_position(esp_source)
    battery = rr(BAT_LENGTH-4.0,BAT_WIDTH,1.6,BAT_BACK-BAT_THICKNESS,BAT_BACK,BAT_X-2,BAT_Y)
    protection = rr(4.01,BAT_WIDTH-4.2,0.51,BAT_BACK-3.9,BAT_BACK-0.18,BAT_X+(BAT_LENGTH-4.0)/2,BAT_Y)
    slide = on_y(8.8,4.5,0.35,POWER_FACE_Y,POWER_FACE_Y+POWER_BODY_DEPTH,POWER_X,POWER_Z)
    lever = on_y(2.0,1.48,0.19,POWER_TIP_Y,POWER_FACE_Y+.01,POWER_X,POWER_Z)
    highlights = [
        ("Touch_surface_TM2334",touch,(0.19,0.23,0.28)),
        ("Case_frame",frame,(0.21,0.25,0.28)),
        ("Service_cover",cover,(0.21,0.25,0.28)),
        ("Battery_423450",battery,(0.50,0.57,0.63)),
        ("Battery_protection",protection,(0.13,0.17,0.22)),
        *lcd_reference_parts(),
        ("Slide_switch_reference",slide,(0.44,0.49,0.53)),
        ("Slide_lever_reference",lever,(0.05,0.07,0.08)),
    ]
    for i,(x,y) in enumerate(TACT_POSITIONS,start=1):
        tactile = box(6,6,TACT_SWITCH_TOP-2.5,TACT_SWITCH_TOP-0.25,x,y)
        tactile_cap = cylinder(3.2,TACT_SWITCH_TOP-0.25,TACT_SWITCH_TOP,x,y)
        highlights.extend([
            (f"Tact_switch_{i}_reference",tactile,(0.44,0.49,0.53)),
            (f"Tact_plunger_{i}_reference",tactile_cap,(0.08,0.10,0.12)),
        ])
    for i,(x,y) in enumerate(SCREW_CENTERS,start=1):
        highlights.append((f"Screw_M2_{i}_reference",screw_reference(x,y),(0.55,0.57,0.59)))
    return highlights,esp,esp_source

def print_parts(highlights,out):
    for label,shape,_ in highlights:
        if label not in ("Case_frame","Service_cover"):
            continue
        if label=="Case_frame":
            oriented = shape.translate((0,0,-FRONT))
        else:
            oriented = shape.rotate((0,0,0),(1,0,0),180).translate((0,0,BACK))
        assert shape.isValid() and len(shape.Solids())==1, label
        cq.exporters.export(shape,str(out/(label+".step")))
        oriented.exportStl(str(out/(label+".stl")), 0.012, 0.12, relative=False)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--touch", type=Path, help="optional TM2334 reference STEP")
    parser.add_argument("--esp", type=Path, help="optional ESP32-S3 SuperMini reference STEP")
    parser.add_argument("--out",type=Path,required=True)
    parser.add_argument("--review-mesh",type=Path)
    args=parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    if bool(args.touch) != bool(args.esp):
        parser.error("--touch and --esp must be supplied together for the full assembly")
    frame, cover = make_frame(), make_cover()
    models = [
        ("Case_frame", frame, (0.21, 0.25, 0.28)),
        ("Service_cover", cover, (0.21, 0.25, 0.28)),
    ]
    if args.touch:
        models, esp, _ = parts(args.touch, args.esp, frame, cover)
    print("FRAME",len(frame.Solids()), frame.isValid(),frame.Volume(),flush=True)
    print("COVER",len(cover.Solids()), cover.isValid(),cover.Volume(),flush=True)
    if args.touch:
        for name, shape, _ in models:
            for reference, primary in (("frame", frame), ("cover", cover)):
                if shape is not primary:
                    print(name, reference, round(shape.intersect(primary).Volume(), 4), flush=True)
        print("ESP frame", esp.intersect(frame).Volume(), flush=True)
        print("ESP cover", esp.intersect(cover).Volume(), flush=True)
        print("Assembly intersection volumes in mm^3. Verify real component fit independently.")
    print_parts(models,args.out)
    opening=lcd_window().translate((-LCD_WINDOW_X,-LCD_PANEL_Y,-(BACK+.22)))
    outline=next(f for f in opening.Faces() if abs(f.Center().z)<1e-6).outerWire()
    cq.exporters.export(cq.Workplane("XY").newObject([outline]),str(args.out/"LCD_Window.dxf"))
    if args.touch:
        assembly = cq.Assembly(name="TM2334_case")
        for name, shape, color in models:
            assembly.add(shape, name=name, color=cq.Color(*color))
        assembly.add(esp, name="ESP32_S3_Original_STEP", color=cq.Color(0.14, 0.24, 0.21))
        assembly.export(str(args.out/"TM2334_Assembly.step"))
    if args.review_mesh:
        args.review_mesh.mkdir(parents=True,exist_ok=True)
        battery_wire_envelope().exportStl(
            str(args.review_mesh/"Battery_Wire_Clearance.stl"),0.018,0.16,relative=False
        )
        lcd_fpc_clearance().exportStl(
            str(args.review_mesh/"LCD_FPC_Clearance.stl"),0.018,0.16,relative=False
        )
        for name,shape,_ in models:
            shape.exportStl(str(args.review_mesh/(name+".stl")),0.018,0.16, relative=False)
        assignments = {"ESP_PCB":[],"ESP_Metal":[],"ESP_Chip":[],"ESP_Antenna":[],"ESP_SMD":[]}
        for solid in esp_source.Solids():
            b = solid.BoundingBox()
            name = "ESP_SMD"
            if b.zlen>20:
                name="ESP_PCB"
            elif b.zmin<-5.7 and (b.xlen>3 or b.zmin<-10):
                name="ESP_Metal"
            elif b.zmin>9 and b.ymin>1.56:
                name="ESP_Antenna"
            elif 47<solid.Volume()<50:
                name="ESP_Chip"
            elif b.ymax<1.571:
                name="ESP_Metal"
            assignments[name].append(esp_position(solid))
        for name,solids in assignments.items():
            if solids:
                cq.Compound.makeCompound(solids).exportStl(str(args.review_mesh/(name+".stl")),0.028,0.18,relative=False)

if __name__=="__main__":
    main()
