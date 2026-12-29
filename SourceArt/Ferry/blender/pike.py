"""A small home with a seamstress's open sash facing the street. Coordinates in cm."""

home = V((-600, -750, 0))
walnut = (0.275, 0.166, 0.101)
pine = (0.58, 0.387, 0.229)
madder = (0.53, 0.124, 0.067)
lichen = (0.354, 0.50, 0.384)
blue = (0.13, 0.228, 0.29)
milk = (0.98, 0.83, 0.614)
brass = (0.93, 0.641, 0.318)
sash = (0.226, 0.358, 0.301)
plum = (0.34, 0.068, 0.045)
china = "Foolscap"
iron = (0.37, 0.37, 0.31)
shell = "01   Carpenter"
yard = "02   At the window"
room = "03   Warm room"
trade = "04   Hester's work"
basting = "05   Odell's cap"


def boards(lo, hi, step):
    n = max(1, round((hi - lo) / step))
    w = (hi - lo) / n
    for i in range(n):
        yield lo + (i + .5) * w, w


def shade(c, low=.79, high=1.05):
    return mul(c, u(low, high))


# The solid back of each wall catches the light between boards. Rear boards are
# cheaper. The irons, apron mouldings and the edge of the sash take the close work.
start("PikeShell", home, shell)
box(W, (0, 0, -3), (698, 599, 6), walnut)
for x, w in boards(-327, 327, 20):
    split = u(-175, 175)
    for lo, hi in ((-276, split), (split, 276)):
        box(W, (x, (lo + hi) / 2, -.71), (w - .18, hi - lo - .22, 2.62), shade(pine, .64), .12)
    for y in (-266, split - 3, split + 3, 266):
        disc(Fe, (x + 4, y, .6), .4, .08, .31, 6)


def wall(axis, normal, position, lo, hi, low=0, high=318):
    def board(mat, x, y, z, w, d, h, tint, bevel=0):
        dims = (w, d, h) if axis == X else (d, w, h)
        box(mat, position + axis * x + normal * y + Z * z, dims, tint, bevel)

    length = hi - lo
    m = (hi + lo) / 2
    board(W, m, -12.5, (low + high) / 2, length, 19, high - low, walnut)
    for z, h in boards(low, high, 18):
        board(P, m, -23.4, z, length, 4.7, h - .12, shade(lichen, .62), .32)
        board(W, m, -25.74, z - h / 2 + .91, length, .81, 1.54, mul(sash, .62))
    if low < 96:
        top = min(high, 96)
        for x, w in boards(lo, hi, 13):
            board(P, x, -.9, (low + top) * .5, w - .14, 4.4, top - low, shade(sash), .24)
        board(W, m, 1.56, 6, length, 4.5, 12, walnut, .42)
        board(W, m, 1.8, 12.8, length, 3.3, 1.7, Cedar, .34)
        if high >= 96:
            board(W, m, 1.1, 91, length, 6.4, 10, walnut, .5)
            board(W, m, 1.7, 96, length, 8.1, 3.8, pine, .4)
            board(W, m, 4.4, 91, length, 1, 1.35, milk, .19)
    if high > 96:
        for z, h in boards(max(96, low), high, 28):
            board(K, m, -1.1, z, length, 4, h - .08, shade((.77, .635, .485), .9), .12)
        board(W, m, .52, 304, length, 7, 16, walnut, .6)
        board(W, m, 1.6, 295, length, 8, 3, pine, .45)


for s in (-1, 1):
    wall(Y, -s * X, s * 325 * X, -300, 300)
    for y in (-275, 275):
        box(W, (320 * s, y, 155), (16, 16, 310), walnut, .8)
        box(P, (345 * s, y * 1.079, 158), (19, 17, 316), milk, .78)
wall(X, Y, -275 * Y, -325, 325)
for a, b, lo, hi in [(-325, -300, 0, 318), (-300, 10, 0, 84), (-300, 10, 222, 318),
                     (10, 60, 0, 318), (60, 220, 230, 318), (220, 325, 0, 318)]:
    wall(X, -Y, 275 * Y, a, b, lo, hi)
for x, w in boards(-334, 334, 24):
    box(W, (x, 0, 313), (w - .12, 593, 5), shade(Oak), .26)
for y in range(-260, 266, 104):
    box(W, (0, y, 302), (650, 15, 18), walnut, .63)
    for s in (-1, 1):
        beam(W, (s * 319, y, 253), (s * 269, y, 299), 9, 8, pine, .42)
finish()

start("PikeRoof", home, shell)
# Short gables, ridge flashing and a covered stoop.
box(W, (0, 0, 319), (706, 610, 14), walnut)
for s in (-1, 1):
    for x, w in boards(-350, 350, 22):
        h = 127 - abs(x) * .35
        box(P, (x, 296 * s, 319 + h / 2), (w - .21, 8, h), shade(lichen, .6), .19)
    box(W, (0, 302 * s, 316), (714, 14, 16), walnut, .52)
    box(P, (0, 311 * s, 314), (716, 6, 7), milk, .35)
    beam(P, (0, 321 * s, 446), (0, 321 * s, 321), 11, 10, milk, .69)
    for side in (-1, 1):
        beam(P, (0, 324 * s, 448), (side * 384, 324 * s, 313), 12, 14, milk, .52)
        beam(W, (0, 323 * s, 436), (side * 376, 323 * s, 304), 11, 6, walnut, .35)
        beam(P, (0, 315 * s, 322), (side * 126, 315 * s, 401), 9, 9, milk, .22)
        for k in range(3):
            box(K, (side * 57, s * 302, 347 + k * 10), (69, 7, 5), walnut, .15)
    beam(W, (0, 0, 443), (s * 381, 0, 310), 646, 9, walnut, .4)
    for k in range(14):
        dx = 381 / 14
        beam(M, (s * k * dx, 0, 449 - k * dx * .349), (s * (k + 1) * dx, 0, 449 - (k + 1) * dx * .349), 650, 3, shade(iron), .4)
        box(Fe, (s * dx * k, 0, 452 - k * dx * .349), (2.7, 655, 4.9), iron, .27)
    box(P, (381 * s, 0, 310), (6, 655, 17), milk, .51)
box(Fe, (0, 0, 450), (14, 659, 9), iron, 1.2)
# Chimney and flue.
lathe(Fe, (222, -193, 358), [(0, 15), (26, 15), (30, 11), (127, 11), (128, 12), (134, 12)], iron, 16)
for a in range(4):
    t = a * pi / 2
    rod(Fe, (222+10*cos(t), -193+10*sin(t), 490), (222+10*cos(t), -193+10*sin(t), 506), 1.6, iron, 6)
lathe(Fe, (222, -193, 501), [(0, 19), (3, 19), (13, 2)], iron)
finish()

start("PikePorch", home, yard)
for x, w in boards(-364, 364, 18):
    box(W, (x, 363, -1.85), (w-.21, 130, 5.3), shade(Oak), .27)
    for y in (309, 414):
        disc(Fe, (x + 4.2, y, .82), .51, .11, .44, 7)
box(W, (0, 429, -2.29), (731, 4, 6), Dark, .32)
for x in (-334, 35, 331):
    box(P, (x, 407, 133), (13.6, 13.6, 266), milk, .55)
    for z, w, h, c in [(23,19,46,sash), (47,21,5,walnut),(52,17,5,milk),(226,16,5,milk),(233,19,9,milk),(242,23,10,walnut)]:
        box(P, (x,407,z), (w,w,h), c, .52)
    for direction in (-1, 1):
        if abs(x + direction * 58) > 352:
            continue
        beam(P, (x,407,203), (x+direction*52,407,249), 8, 10, milk, .54)
        hoop(W, (x+direction*18,407,230), 11, 2.1, pine, axis=Y, n=18)
    beam(P, (x,402,210), (x,340,259), 8, 11, milk, .46)
    bolt((x, 416.5, 35), Y, 2, .41)
box(W, (0, 407, 256), (715, 16, 19), walnut, .64)
box(P, (0, 415, 251), (716, 7, 7), milk, .32)
for x, w in boards(-370, 370, 23):
    beam(W, (x, 291, 286), (x, 447, 256), w-.24, 5, shade(pine), .31)
    beam(M, (x, 291, 290), (x, 447, 260), w-.15, 3.7, shade((.42,.34,.30)), .24)
for x in range(-352, 354, 88):
    beam(W, (x, 294, 278), (x, 444, 249), 10, 11, walnut, .59)
box(P, (0, 445, 253), (744, 10, 14), milk, .6)
box(P, (0, 451, 251), (745, 3, 2.1), madder, .21)
# Large open lower sash with little panes above it. Nothing crosses either face.
for y in (273, 303):
    for x in (-306,16,54,226):
        box(P,(x,y,116),(12,8,232),milk,.39)
        box(W,(x,y+(-4 if y<280 else 4),116),(2.4,2,232),walnut,.26)
    for x,w,h in [(-145,344,228),(140,190,236)]:
        box(P,(x,y,h),(w,11,13),milk,.48)
        box(W,(x,y,h+7),(w+6,16,4.1),walnut,.61)
box(W, (-145, 290, 84), (342, 44, 7.4), walnut, .56)
box(P, (-145, 302, 79), (322, 11, 6.2), milk, .36)
for x in (-300, 10, 60, 220):
    box(W, (x, 287.5, 115), (3, 26, 230), walnut, .16)
box(W, (-145, 286, 220), (311,30,5), walnut, .41)
for z in (198, 218):
    box(W, (-145, 294, z), (314,8,4.3), pine, .25)
for x in range(-300, 11, 31):
    box(P, (x,294,208), (2.5,7,18), milk,.2)
for x,w in boards(-300,10,31):
    box("Glass",(x,294,208),(w-2.5,1.6,16),(.49,.31,.16))
box(W,(140,287,230),(160,30,3),walnut,.25)
box(W,(140,287,.12),(163,36,1.6),Oak,.17)
# Panelled door secured open against the inner wall.
box(P, (227,193,112), (6,157,222), sash, .67)
for z,h in [(47,69),(153,109)]:
    for y in [158,228]:
        box(W,(223, y, z), (3,55,h), walnut,.21)
        box(P,(221,y,z),(3,51,h-5),lichen,.43)
for z in (23,195):
    disc(Fe, (221,270,z),1.7,15,iron,9)
for s in (-1,1):
    rod(Bz,(227,126,96),(227+9*s,126,96),1.15,brass,10)
    disc(Bz,(227+9*s,126,96),3.4,4.7,brass,14,X,1.27)
finish()


# Linen at the edges. Each curtain gathers to one side, making one clear sight
# line all the way from the telegraph office to the two people in the window.
start("PikeLinen", home, yard)
rod(Bz, (-319,266,229), (32,266,229), 1.43, brass, 12)
for s,edge in ((1,-300),(-1,10)):
    vs,fs,cs=[],[],[]
    for i in range(33):
        a = i / 32
        for k in range(26):
            t=k/25
            pull = (1 - abs(t-.68))**7
            phase = a*9*pi + sin(5*t)*.34
            x = edge + s * (-7 + a*(30 - 15*t - 19*pull))
            y = 265 - (2.45 - 1.4*pull)*cos(phase) - 5*sin(t*pi)
            z = 227 - 136*t + (cos(phase)*1.4 - 4*sin(a*pi))*t
            vs.append(V((x,y,z)))
            cs.append(mul(milk if k not in (22,24) and i!=29 else madder,.83 + .15*cos(phase)))
            j = i*26+k
            if i and k: fs.append((j-27,j-1,j,j-26))
    part.add(vs,fs,C,cs,smooth=True)
    for j in range(6):
        hoop(Bz, (edge+s*(j*5-7),266,228),2.3,.38,brass,X,9,5)
    hoop(C,(edge+s*(-6),262,134),6,.99,madder,n=15)
    sag(C,(edge+s*(-10),269,134),(edge+s*(-3),259,126),6,.69,madder)
finish()

# Keep the approach to the portrait and both conversation marks clear.
start("PikeFurniture", home, room)


def turned(x,y,h,r=2.4):
    lathe(W,(x,y,0),[(.6,r), (3,r*1.15), (6,r*.83), (h*.46,r*.70),
          (h*.50,r*1.14), (h*.53,r), (h*.58,r*1.12), (h*.62,r*.88), (h,r*1.24)], pine, 10)


def bench(x,y,width,depth,h):
    for s in (-1,1):
        for q in (-1,1):
            turned(x+s*(width/2-7), y+q*(depth/2-6), h-3)
        box(W,(x+s*(width/2-7),y,22),(3.5,depth-12,4.1),walnut,.42)
    box(W,(x,y,20),(width-13,4,5.1),Oak,.5)
    box(W,(x,y,h-10),(width-10,depth-9,15),walnut,.6)
    box(W,(x,y,h-3.3),(width-3,depth-1,3.4),Dark,.7)
    for cy,w in boards(y-depth/2,y+depth/2,17):
        box(W,(x,cy,h-1.6),(width,w-.08,3.2),shade(pine),.33)


bench(-207,246,162,56,94)
for x in (-242,-173):
    box(W,(x,221.2,83.5),(66,5.6,11.5),Oak,.57)
    disc(Bz,(x,216.8,83),1.61,4.9,brass,10,Y,.5)
# Dining chair. Seat at 45 cm, enough clear timber forward of the spindles.
for s in (-1,1):
    for k in (-1,1):
        x,y=-76+s*19,162+k*19
        turned(x,y,44,2.1)
        if k<0:
            rod(W,(x,y,41),(x,135,95),2.12,pine,10)
            disc(W,(x,134.8,96),2.72,6,Oak,10,e=1.24)
    rod(W,(-76+s*19,143,18),(-76+s*19,181,18),1.87,Oak,10)
for x in (-88,-82,-76,-70,-64):
    rod(W,(x,144,44),(x,137,88),1.13,Oak,8)
box(W,(-76,136,86),(43,5,10),Oak,.66,rot(8,"X"))
box(W,(-76,162,41.7),(46,46,6.6),pine,1.3)
rod(W,(-94,179,15),(-57,179,15),1.95,walnut,10)
# Pigeonholes and drawers against the back wall. Preparatory cuts of cloth.
box(W,(-6,-231,92),(171,70,183),walnut,.84)
for z in (11,41,71):
    for x in (-46,34):
        box(W,(x,-194,z+5),(76,5,25),shade(pine),.62)
        box(W,(x,-191,z+5),(68,2.2,18),Oak,.27)
        disc(Bz,(x,-187,z+5),2.5,5.9,brass,12,Y,.57)
box(W,(-6,-192,138),(156,11,86),mul(walnut,.41),.57)
for z in (92,135,180,185):
    box(W,(-6,-196,z),(179,26,4.5),pine,.71)
for x in (-86,-35,21,74):
    box(W,(x,-196,136),(6,28,90),Oak,.44)
for r in range(2):
    for q in range(3):
        for i in range(R.randint(1,4)):
            box(C,(-59+q*52+u(-3,3),-180,98+43*r+7*i),(u(31,42),21,7.2),
                R.choice([madder,blue,milk,lichen]),1.7,rot(u(-5,5)))
# Low bedstead with turned posts, two ironed pillows and a pieced quilt.
for x in (-299,-128):
    for y in (-246,-153):
        turned(x,y,81 if x==-299 else 62,4.3)
box(W,(-214,-199,29),(184,110,14),walnut,1.1)
box(W,(-299,-199,50),(7,102,48),pine,1.6)
box(C,(-214,-199,44),(179,102,21),milk,5.4)
for y in (-176,-221):
    box(C,(-276,y,59),(41,43,13),milk,4,rot(-4,"Y"))
for i in range(6):
    for k in range(5):
        x=-240+21*i
        c=milk if (i+k)%2 else (madder if i%2 else blue)
        box(C,(x,-241+21*k,55),(21,21,3),c,.45)
        if k==4:
            box(C,(x,-145.3,41),(20.97,3.6,30+u(-1,1)),c,.65)
# Shallow cupboard and a washstand under the peg rail on the far right.
bench(284,-8,63,154,79)
for z in (139,183):
    box(W,(309,-13,z),(29,166,4),Oak,.46)
    for y in (-76,52):
        beam(W,(320,y,z-24),(297,y,z),3,4,pine,.2)
for y in (-76,-45,-15,14,41):
    for z in (141,185):
        radius=u(7,11)
        lathe(china,(310,y,z),[(0,radius-.7),(2,radius),(16,radius),(18,radius-1.7),(20,radius-1.7)],
              shade(R.choice([milk,blue,lichen])),14)
        disc(W,(310,y,z+21),radius-1,2,walnut,14)
lathe(china,(284,13,79),[(0,13),(3,16),(10,21),(14,23),(15,22),(14,20),(5,15),(1,12)],milk,22,cap=False)
hoop(Fe,(284,13,93),22.3,.86,blue)
# The woodstove, coal scuttle, kettle and stovepipe.
box(M,(222,-193,4),(131,123,6),iron,.94)
for s in (-1,1):
    for k in (-1,1):
        rod(Fe,(222+s*27,-193+k*27,6),(222+s*20,-193+k*20,30),4,iron,7)
lathe(Fe,(222,-193,0),[(22,35),(27,36),(32,31),(72,31),(80,27),(82,36),(86,36)],iron,20)
for z in (28,33,72,80):
    hoop(Bz,(222,-193,z),32,1.2,mul(brass,.51))
disc(Fe,(222,-162,53),16,11,iron,16,Y,2)
rod(Bz,(220,-155,53),(238,-155,53),1.31,brass,8)
disc(Fe,(222,-193,203),10,238,iron,18)
for z in (89,153,217,281):
    disc(M,(222,-193,z),11,6,iron,16,e=.44)
lathe(Bz,(244,-190,86),[(0,8),(4,11),(14,10),(16,6),(18,6),(18,2),(21,2)],mul(brass,.66),12)
tube(Bz,[(250,-190,94),(256,-190,96),(261,-190,101),(264,-190,102)],2.7,brass,8)
hoop(Fe,(244,-190,101),9,1,iron,Y,18)
finish()

# Rail, bent coat hooks and the framed print over the shelf in the narrow
# space between the window and the door. No text or initials survive on it.
start("PikeFrame", home, room)
box(W,(35,266,123),(51,24,4),Oak,.4)
box(W,(35,271,145),(45,4,33),walnut,.32)
for s in (-1,1):
    beam(W,(35+18*s,274,108),(35+18*s,257,122),3,3,pine,.28)
    for d,rad,c,mat in [(0,3,pine,W),(1.2,1.2,brass,Bz),(2.25,1.1,walnut,W)]:
        box(mat,(35+s*(21-d),267.6,145),(rad,3,32),c,.23)
        box(mat,(35,267.6,145+s*(15-d)),(44,3,rad),c,.23)
    bolt((35+20.8*s,265.7,159),-Y,.62,.84,Bz)
    bolt((35+20.8*s,265.7,131),-Y,.62,.84,Bz)
box(W,(127,-268,158),(101,8,18),pine,.76)
for x in (89,114,139,164):
    tube(Bz, [(x,-264,157),(x,-259,154),(x,-254,154),(x,-252,159)],1.07,brass)
    disc(Bz,(x,-252,159),1.64,2.6,brass,9)
finish()
start("PikePrint",home+V((35,267.4,145)),room)
quad(K,[(18.52,0,-12.35),(18.52,0,12.35),(-18.52,0,12.35),(-18.52,0,-12.35)],
     Bone,uv=[(0,0),(0,1),(1,1),(1,0)])
finish()
