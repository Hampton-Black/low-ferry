manifest = "street"
origin = hut
include("studio")
# A removable patch for contact shadows in the art file. In play SM_Basin
# provides the actual lake surface and road. Keep this out of the FBX kit.
start("StudyGround", O, "07   Light and views")
quad(
    Mt,
    [(-8400, -3700, -0.15), (5000, -3700, -0.15), (5000, 3700, -0.15), (-8400, 3700, -0.15)],
    (0.61, 0.485, 0.36),
    uv=[(0, 0), (29.65, 0), (29.65, 16.37), (0, 16.37)],
)
finish().hide_select = True
parts["SM_StreetLeaf"][0].rotation_euler.z = pi
for count in [5, 6, 7, 8, 10]:
    parts["SM_StreetPop" + str(count)][0].hide_set(True)
    parts["SM_StreetPop" + str(count)][0].hide_render = True
parts["SM_StreetDusk"][0].hide_set(True)
parts["SM_StreetDusk"][0].hide_render = True
wash("Last light", (-730, -735, 685), (1, 0.74, 0.52), 25000000, 665, (0, 0, 120))
wash("Sky", (477, 405, 614), (0.6, 0.71, 1), 5500000, 540, (83, 13, 101))
scene.camera = lens("01   Ticket office", (-589, -798, 229), (0, 0, 191), 35)
lens("02   Population", (131, -349, 234), (820, -170, 221), 39)


def away(key):
    ob = parts["SM_Street" + key][0]
    ob.hide_set(True)
    ob.hide_render = True


away("Watcher")
origin = skiff_at
lens("11   The waterline", (-575, 368, 196), (18, 57, 65), 38)
origin = house_at
wash("Side light", (-825, 425, 662), (1, 0.73, 0.51), 22200000, 576, (0, 80, 141))
wash("Porch", (-88, 620, 255), (0.86, 0.9, 1), 2540000, 341, (-108, 191, 127))
wash("Kitchen", (-120, 76, 190), (1, 0.68, 0.48), 730000, 94, (-120, 75, 50))
lens("03   The empty house", (-774, 957, 221), (0, 71, 180), 32)
lens("04   A place laid", (-114, 330, 163), (-118, 41, 104), 34)
for index, name, at, normal in [
    (5, "Wheelwright", wright, Y),
    (6, "Feed", feed, -Y),
    (7, "Dry goods", goods, Y),
]:
    origin = at
    wash(
        name + " dusk",
        normal * 845 - X * 574 + Z * 634,
        (1, 0.76, 0.59),
        16790000,
        534,
        normal * 128 + Z * 176,
    )
    wash(name + " lamp", normal * 42 + Z * 224, (1, 0.77, 0.49), 1010000, 150, Z * 74)
    lens("0" + str(index) + "   " + name, normal * 1112 - X * 324 + Z * 209, normal * 161 + Z * 183, 32)
# The sculpted washer body lives in the well kit. Link it only after the
# street export. One insert in each of the other three slots belongs to its owner.
include("washer")
parts["SM_WellDrum"][0].location = B(spin_axis)
for name in ("WellDrum", "StreetPaddle", "StreetCoat", "StreetDial"):
    ob = parts["SM_" + name][0]
    if name != "StreetDial":
        ob.rotation_euler.y = -pi / 2
    if name == "StreetCoat":
        away("Coat")
        continue
    for i in [1, 2, 3]:
        inst = ob.copy()
        inst.location = B(spin_axis + Y * 150 * i)
        ob.users_collection[0].objects.link(inst)
origin = laundry
for i, j in product(sides, repeat=2):
    wash("Fluorescents", (225 * i, 175 * j, 275), (0.85, 0.956, 1), 690000, 134, (142 * i, 143 * j, 45))
lens("08   Coin wash", (-368, 308, 194), (260, -126, 121), 23)
lens("09   Exchange", (-240, 14, 146), (-443, 0, 145), 26)
lens("10   Drum", (222, -221, 79), (379, -225, 58), 32)
pack_scene("Street", hut - origin + Z * 168)
