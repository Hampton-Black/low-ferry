"""A pump of light, sewing by the open sash, scraps cut from the same bolt."""

surface("Chimney", None, (1, .94, .76), glow=1.25, two=True, unlit=True)
lamp = home + V((-220, 242, 94))
start("PikeLamp", lamp, trade)
lathe(Bz, O, [(0,8.5),(.5,8.9),(1.6,8.86),(2,7.9),(2.4,6.5),(3.4,5.9),
              (4.5,4.7),(5.4,3.8),(6.7,3),(8,3),(8.5,4)],brass,28)
for z,r in ((1.2,8.83),(3.1,6.14),(6.5,3.41),(8.7,4.12),(17,5.2),(18.4,4.82),(21.8,5.14)):
    hoop(Bz,(0,0,z),r,.21,brass,n=28,w=5)
# Hand-painted enamel font. Stripes and a small wheel keep the rotation visible.
lathe(china,O,[(8.42,3.9),(9.5,6.6),(11.8,8.12),(14.8,8.12),(16.4,6.8),(17.4,5.15)],milk,28)
for z,r in ((10.2,7.13),(11.3,7.84),(15.2,7.85),(16.3,6.99)):
    hoop(china,(0,0,z),r,.145,sash,n=28,w=5)
for k in range(12):
    a=pi*k/6
    normal=V((cos(a),sin(a),0))
    disc(china,normal*8.12+Z*13.25,.86,.12,madder,8,normal)
    disc(Bz,normal*8.23+Z*13.25,.41,.13,brass,8,normal)
lathe(Bz,O,[(17.1,4.83),(18.3,4.75),(19.4,3.62),(21.1,3.62),(21.9,5.22),(23.15,5.26)],brass,24)
for k in range(20):
    a=k*pi/10
    box(Fe,(3.61*cos(a),3.61*sin(a),20.09),(.12,.41,1.4),.24,0,rot(k*18))
direction = V((.94,.341,0)).normalized()
wheel = direction*8.67 + Z*20.36
rod(Bz, Z*20.36, wheel, .45, brass, 10)
disc(Bz,wheel,1.87,.65,brass,24,direction,.19)
disc(M,wheel+direction*.38,1.14,.18,.4,14,direction)
for j in range(18):
    a=j*pi/9
    axis = Z*cos(a) + direction.cross(Z)*sin(a)
    p = wheel+axis*1.83
    rod(Bz,p-direction*.32,p+direction*.32,.18,brass,5)
disc(Bz, wheel+direction*.55,.57,.27,brass,7,direction)
for i in range(4):
    a = i*pi/2
    tube(Bz,[(r*cos(a),r*sin(a),z) for r,z in [(4.98,21.35),(5.42,23.9),(5.37,26.7)]],.31,brass,7)
box(Fe,(0,0,23.8),(3.5,1.1,2),.38,.21)
finish()
start("PikeChimney", lamp, trade)
profile = [(23,5),(25.5,5.1),(27,6.3),(29,7.25),(31,7.52),(33.5,7.09),
           (36,5.46),(38,4.35),(40,4.06),(49,3.95),(51,4.11),(52,4.42),(52.3,4.63)]
lathe("Chimney", O, profile, lambda p: (1,.73,.39) if p.z<36 else (.73,.75,.72),36,cap=False)
hoop(L, (0,0,52.35),4.55,.18,(.77,.64,.47),n=36,w=5)
for a in [.4,2.49,3.97,5.6]:
    tube(L, [(r*cos(a),r*sin(a),z) for z,r in profile[2:9]],.064,(.91,.65,.38),5)
    tube(L, [(r*cos(a),r*sin(a),z) for z,r in profile[9:]],.057,(.77,.61,.38),5)
finish()
start("PikeFlame", lamp+Z*24.56, trade)
lathe(F,O, [(0,.79),(1,1.78),(2.4,2.06),(4,1.64),(7.1,.8),(10.1,.13)],
      lambda p: (1,.64,.17) if p.z<6 else (1,.34,.048),14)
finish()


def spool(at,c,r=2.5,h=7):
    lathe(W,at,[(0,r),(.7,r),(.88,.51*r),(h-.8,.51*r),(h-.75,r),(h,r)],pine,12)
    disc(C,V(at)+Z*h*.5,r*.88,h-1.42,c,14,e=.3)
    for k in (1,2,4):
        hoop(C,V(at)+Z*(1+k*(h-2)/5),r*.87,.12,mul(c,.85),n=12,w=4)


start("PikeSewing",home,trade)
# Darned cuff and pleated cloth, draped over the edge nearest her skirt.
box(C,(-171,232,94.92),(47,30,1.9),blue,.88,rot(-4))
for i in range(5):
    box(C,(-183+7*i,233,95.94),(9,26,1.47),shade(blue,.63),.56,rot(-3+3*i))
box(C,(-165,230,96.91),(19,8.25,1.05),milk,.39,rot(-7))
for i in range(9):
    x=-173+i*1.8
    y=228-(x+165)*.123
    rod(C,(x,y,97.5),(x+1.1,y-.37,97.53),.13,madder,4)
# Needle case with lid ajar, reinforcing thread and a pincushion.
box(W,(-262,240,98),(25,22,8),walnut,.5)
box(W,(-262,240,102.35),(26,23,1.5),pine,.23)
box(Bz,(-262,251.4,100),(5,1.1,4.6),brass,.32)
for i,c in enumerate((lichen,madder,blue)):
    spool((-269+i*7,242,103.1),c)
spool((-199,249,94),milk,3.16,10)
spool((-191,255,94),madder,2.72,7)
lathe(C,(-145,252,94),[(0,4),(1,5.7),(3.1,5.75),(4,4.5),(4.7,3)],madder,14)
for i in range(7):
    end=V((-145+u(-4,4),252+u(-4,4),102+u(-1.2,.7)))
    rod(G,(-145,252,97),end,.07,1,4)
    disc(china,end,.41,.72,milk if i%2 else blue,7,e=.23)
for k in (-1,1):
    hoop(Bz,(-158,255+2.8*k,94.4),2.45,.5,brass,n=14,w=5,oval=.81)
    beam(G,(-159,255+2.8*k,94.45),(-173,255-k,94.38),1.1,.44,1,.12)
disc(Bz,(-168.3,255,94.53),.42,.73,1,7)
# Striped woven floor runner under the work table.
box(C,(-133,127,1.12),(315,123,1.08),madder,.38)
for k, co in ((49,milk),(53,blue),(55,milk),(45,blue),(43,plum)):
    for s in (-1,1):
        box(C,(-133,127+k*s,1.72),(314,1.92,.15),co)
for s in (-1,1):
    for i in range(26):
        x=-133+s*157
        rod(C,(x,69+4.5*i,1.2),(x+s*u(4,6),69+4.5*i+u(-1,1),1.1),.79,milk,5)

# A strip of pieced work on the wall repeats the colours in her sewing box.
# Keep the wall free of names, dates, mementos or an absent person's silhouette.
rod(W,(-313,-119,222),(-313,22,222),1.85,walnut,10)
for y in (-100,4):
    rod(Bz,(-322,y,227),(-313,y,222),1.03,brass,8)
box(C,(-312,-48,165),(2,122,114),blue,.34)
box(C,(-310.8,-48,165),(1,109,103),madder,.12)
for yy in (-81,-48,-15):
    for zz in (132,165,198):
        loc=V((-310,yy,zz))
        box(C,loc,(1,31,31),milk)
        for k in range(8):
            b=rot(k*45,"X")
            v=[loc+X*.61+b@V((0,a,c)) for a,c in [(0,0),(6,-2.5),(14,0),(6,2.5)]]
            part.add(v,[(0,1,2,3)],C,madder if k%2 else blue)
# A small spray of strawflowers in a crock, and an iron boot scraper away from the door.
for x,y,z,r in [(283,338,.9,21),(-283,232,94,6)]:
    lathe(china,(x,y,z),[(0,r*.61),(.3*r,.78*r),(r,r),(1.4*r,.72*r),(1.59*r,.76*r),
            (1.68*r,.8*r),(1.68*r,.66*r),(1.48*r,.64*r)],shade(madder),18,cap=False)
    disc(W,(x,y,z+r*1.47),.66*r,.3,walnut,12)
    for i in range(9):
        a=i*2.4
        side=V((cos(a),sin(a),0))
        root=V((x,y,z+1.42*r))+side*.35*r
        end=root+Z*u(1.21,2.09)*r+side*u(.22,.91)*r
        mid=root.lerp(end,.48)-side*.17*r
        tube(J,[root,mid,end],.023*r,sash,5)
        for sign in [-1,1]:
            tip=mid+side*sign*r*.57+Z*r*.36
            wide=Z.cross(side)*.108*r
            part.add([mid,mid.lerp(tip,.4)+wide,tip,mid.lerp(tip,.4)-wide],[(0,1,2,3)],C,shade(lichen))
        disc(K,end,.113*r,.134*r,shade((.95,.56,.11)),7,e=.44)
for x in (218,242):
    rod(Fe,(x,383,0),(x,383,12),1.39,iron,7)
box(Fe,(230,383,11),(24,1.63,5),iron,.3)
finish()
