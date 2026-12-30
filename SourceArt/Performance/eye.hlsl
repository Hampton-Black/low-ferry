// Unit zero is the original portrait. Keep the four eyelids in their own
// material coordinates, including the lashes, as the joints close the aperture.
float id = round(Surface.x * 8.);
float zone = fmod(id, 4.);
float3 aim = id < 4. ? AimR : AimL;
float3 centre = id < 4. ? OriginR : OriginL;
float2 p = Paint * 1254.;
float2 uv = Paint;
float iris = 0.;
float2 under = Paint;
float exposed = 0.;
float liftShade = .84;
float gleam = 0.;
float light = 1.;
float roughness = .57;
float lid = saturate(aim.z);
if (zone > .5 && zone < 1.5)
{
    // The curved ocular cap runs from one rim to the other. Undo its changing
    // aperture before calculating gaze so a closing lid never squashes the pupil.
    float2 limits = Bounds * 1254.;
    float h = max(1., limits.y - limits.x);
    float t = (p.y-limits.x)/h;
    p.y += lid * (.815-t) * Surface.y * h;
    float2 delta = aim.xy * centre.z;
    float2 q = (p-centre.xy-delta)/centre.z;
    q.x *= 1. + .14 * aim.x * aim.x;
    // Pull the iris within a stationary socket. Leave the corners and the
    // individual lash line in place while the eye moves underneath.
    float2 source = p - delta * (1.-smoothstep(1.02, 2.05,abs(q.x)));
    source.x += (q.x * .14 * aim.x * aim.x) * centre.z;
    float2 edges = limits + clamp(Slopes,-1.3,1.3) * (source.x-p.x);
    float movement = smoothstep(.01,.21,length(aim.xy));
    float lo = min(edges.x+4.,edges.y-2.);
    float hi = max(edges.x+4.,edges.y-2.);
    float2 bounded = float2(source.x,clamp(source.y,lo,hi));
    float edge = smoothstep(4.,14.,h);
    source.y = lerp(source.y,bounded.y,movement);
    // The fixed upper lashes must never follow a pupil downward. Use the
    // adjacent white of the same eye where that would uncover the rim.
    float flank = smoothstep(.88,1.14,length(q)) * (1.-smoothstep(1.32,1.88,abs(q.x)));
    float2 white = centre.xy + float2(sign(q.x)*clamp(abs(q.x),1.16,1.38),.08+.37*t)*centre.z;
    float fill = smoothstep(.0,8.,lo+6.-source.y);
    source = lerp(source,white,movement*flank*fill);
    uv = lerp(p,source,edge)/1254.;
    // The top of the original iris is occluded by lashes. Continue its radial
    // detail from just below the pupil when a glance reveals that region.
    float2 radial = float2(q.x,abs(q.y)*(1.-.22*smoothstep(.34,.92,abs(q.y))));
    under = (centre.xy+radial*centre.z)/1254.;
    exposed = movement*edge*smoothstep(.0,.23,-q.y)*(1.-smoothstep(.87,1.105,length(q)));
    float shadow = smoothstep(.02,.45,t);
    light = (.75+.25*shadow) * (1.-.79*smoothstep(.62,.96,lid)*smoothstep(.15,.78,Surface.y));
    iris = 1.-smoothstep(.91,1.025,length(q));
    float2 sparkle = q-float2(-.16+.18*aim.x,-.11+.15*aim.y);
    gleam = .085*exp(-dot(sparkle,sparkle)*105.) * (1.-smoothstep(.24,.75,lid)) * (.38+.62*shadow);
    roughness = lerp(.58,.45,iris);
}
else
{
    // An unfolding upper lid reveals skin. Keep the dark lashes close to
    // the moving edge instead of stretching them over the exposed lid.
    float above = max(0.,Bounds.x*1254.-p.y);
    float area = (1.-smoothstep(2.,28.,above))*Surface.y;
    uv.y -= above * (.81/1254.) * area * lid;
    light = 1.-.04*Surface.y*lid;
    // Uncover fine skin from beneath this same eye. Keep a narrow lash
    // line at the contact edge and darken the fold under the brow. Use the
    // second iris sample here too, without adding a third lookup.
    under = float2(Paint.x, (centre.y+2.32*centre.z+above*1.85)/1254.);
    exposed = .82 * smoothstep(1.2,5.8,above) * (1.-smoothstep(10.,16.,above))
        * smoothstep(.22,.95,lid) * smoothstep(.36,.94,Surface.y);
    liftShade = .68 - .31*smoothstep(6.,15.,above);
}
// Use the undisturbed gradients through a glance to avoid LOD seams at the margins.
float3 base = Texture2DSampleGrad(Portrait,PortraitSampler,uv,ddx(Paint),ddy(Paint)).rgb;
float3 underside = Texture2DSampleGrad(Portrait,PortraitSampler,under,ddx(Paint),ddy(Paint)).rgb;
base = lerp(base,underside*liftShade,exposed);
return float4(base * Tint * light + gleam, roughness);
