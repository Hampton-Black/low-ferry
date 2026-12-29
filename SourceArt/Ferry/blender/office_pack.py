manifest = "office"
origin = shop
include("studio")
wash("Street", (-170, -406, 235), (1, 0.714, 0.489), 1940000, 245, (-41, 178, 68))
wash("Last light", (122, -358, 203), (1, 0.72, 0.53), 1100000, 137, (61, 67, 105))
for x, label in [(-237, "The board"), (96, "The key")]:
    wash(label, (x, -18, 215), (1, 0.683, 0.361), 409000, 50, (x, 87, 52))
wash("Sky", (-91, -86, 156), (0.611, 0.743, 1), 344000, 324, (-60, 272, 145))
wash("Notice", (-233, 117, 210), (1, 0.819, 0.61), 179000, 102, (-250, 263, 150))
scene.camera = lens("01  At the counter", (79, -239, 158), (-46, 130, 141), 17)
lens("02  Spring", (-250, 137, 160), (-250, 263, 160), 31.2)
lens("03  The key", (62, -52, 161), (24, 14, 110), 35)
lens("04  The clerk's side", (-109, 218, 167), (8, 9, 121), 24)
for name in ["OfficeDraft", "OfficeBeyond", "OfficeBelt"]:
    ob = parts["SM_" + name][0]
    ob.hide_render = True
    ob.hide_set(True)
pack_scene("Telegraph", (-46,130,141))
