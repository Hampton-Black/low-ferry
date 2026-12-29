"""Unbadged indigo work cap, pinched sides, bound peak and five pale hand repairs.
The same mesh travels from the deck to the window and into the second machine.
+X through the centre of the peak. Origin at the bottom of the sweatband.
"""

start("PikeCap", home+V((118,-255,163)), basting)
twill = (.145, .212, .318)
seam = (.074,.105,.169)
biscuit = (.96,.805,.52)
profile = [(0,10.58,9.16,-.74),(1,10.79,9.22,-.71),(3.7,10.83,9.37,-.49),
           (4.2,12.64,10.03,.17),(5.24,12.98,10.22,.59),(7.6,11.66,9.65,.54),
           (9.71,8.94,7.68,.21),(11.43,5.69,5.26,-.12),(12.19,1.44,1.67,-.29),(12.24,.38,.38,-.29)]


def crown(index,a):
    z,x,y,bias=profile[index]
    s=sin(a)
    c=cos(a)
    pinch = .23 * (sin(6*a+.2)+.45*sin(12*a)) if 3<=index<=6 else 0.
    return V((bias+c*(x+pinch),s*(y+pinch),z-.76*c-.17*s+pinch*.69))


n=36
vs=[crown(k,i*2*pi/n) for k in range(len(profile)) for i in range(n)]
fs=[]
for k in range(len(profile)-1):
    for i in range(n):
        a=k*n+i
        b=k*n+(i+1)%n
        fs.append((a,b,b+n,a+n))
part.add(vs,fs,C,lambda p:mul(twill,.79+.031*p.z+.042*sin(p.y)),smooth=True)
for k,r in ((0,.19),(2,.21)):
    tube(C,[crown(k,i*2*pi/n) for i in range(n)],r,seam,5,True)
for i in range(6):
    a=(i+.5)*pi/3
    tube(C,[crown(k,a) for k in range(3,len(profile))],.085,blue,5)
disc(C,(-.29,0,12.48),.92,.75,seam,12,e=.28)
# The curved visor slopes down at its tip and flares towards the temples.
def bill(t, edge):
    a=t*1.307
    x=cos(a)
    y=sin(a)
    return V((x*9.91-.45+edge*(.33+6.62*(1-t*t)),y*(8.96+edge*1.13),.41-1.22*t*t-edge*(1.32+.95*t*t)))


angles=[i/12 for i in range(-12,13)]
vs=[bill(t,side) for t in angles for side in (0,.54,1)]
fs=[(i,i+1,i+4,i+3) for i in range(71) if i%3!=2]
part.add(vs,fs,C,mul(twill,.88),smooth=True)
tube(C,[bill(t,1) for t in angles],.255,seam,7)
tube(C,[bill(t,.9) for t in angles],.067,blue,5)
for i in range(5):
    t=(i-2)*.064-.22
    tip=bill(t,1)
    base=bill(t+.027,.737)
    tube(china,[base+Z*.16,tip+Z*.35,tip+X*.29,tip-Z*.31,base-Z*.15],.143,biscuit,5)
for sign in (-1,1):
    disc(Bz,(1.5,sign*9.27,1.98),.85,.29,brass,10,Y,.13)
finish()
