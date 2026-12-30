// Rest-space masks. The offsets are in world centimetres. Pin the actual
// lash line, the hat and the back of the head. Match the overlay at the brow.
float2 r = (P.xz - ArcR.xy)*ArcScale.xy;
float2 l = (P.xz - ArcL.xy)*ArcScale.xy;
r.y += r.x*.29;
l.y -= l.x*.29;
float a = (1. - smoothstep(.07,1.,dot(r,r))) * smoothstep(ArcR.z,ArcR.y,P.z);
float b = (1. - smoothstep(.07,1.,dot(l,l))) * smoothstep(ArcL.z,ArcL.y,P.z);
float skin = smoothstep(ArcScale.z,ArcScale.z+1.85,P.y) * (1.-smoothstep(14.5,15.6,P.y));
return (RaiseR*a + RaiseL*b)*skin;
