// SPDX-License-Identifier: LicenseRef-MITNC-1.0
cbuffer State : register(b0) {
    float2 screen;
    float time, gain;
    float2 pointer;
    float2 velocity;
    float mode, prior, blendTime, photo;
    float2 center;
    float radius, focus;
};
Texture2D spiral : register(t0);
Texture2D plasma : register(t1);
Texture2D moon : register(t2);
Texture2D earth : register(t3);
Texture2D clouds : register(t4);
SamplerState repeatSampler : register(s0);
SamplerState clampSampler : register(s1);
static const float PI = 3.14159265;
static const float TAU = 6.2831853;
float2 spin(float2 p, float a) {
    float s, c;
    sincos(a, s, c);
    return float2(p.x * c - p.y * s, p.x * s + p.y * c);
}
float2 surfaceUV(float3 n) {
    return float2(atan2(n.x, n.z) / TAU + .5, asin(clamp(n.y, -1., 1.)) / PI + .5);
}
float hash(float u) {
    uint v = asuint(u);
    v ^= v >> 16;
    v *= 0x7feb352du;
    v ^= v >> 15;
    v *= 0x846ca68bu;
    v ^= v >> 16;
    return v * (1. / 4294967296.);
}
float gaussian(float2 p, float k) {
    return exp2(-dot(p, p) * k);
}
float max3(float3 c) {
    return max(c.x, max(c.y, c.z));
}
float4 layer(float3 c, float2 px, bool particle) {
    if (photo > .5) {
        return float4(saturate(c), saturate(max3(c)));
    }
    // Premultiplied color. Keep the reading column and text editor comparatively dim.
    float x = abs((px.x - center.x) / screen.x);
    float strength = lerp(.66, 1.15, smoothstep(.13, .36, x));
    strength *= 1. - .35 * smoothstep(.76, .975, px.y / screen.y);
    c = saturate(c) * gain * strength;
    // Compress only the highlights. Bright solar patches and the silver core
    // otherwise reduce the contrast of secondary text on a dark workspace.
    float peak = max3(c);
    [branch] if (peak < gain * (particle ? .139 : .398)) return float4(c, peak);
    float y = dot(c, float3(.2126, .7152, .0722)) / max(peak, .00001);
    float cap = gain * (.738 - .105 * y * y * y * y);
    if (particle) {
        cap *= lerp(.35, .92, smoothstep(.65, .96, length(px - center) / radius));
    }
    float knee = .63 * cap, span = cap - knee;
    if (peak > knee) {
        c *= (cap - span * exp2(-1.442695 * (peak - knee) / span)) / peak;
    }
    return float4(c, max3(c));
}
float4 plane(uint id : SV_VertexID) : SV_Position {
    return float4((id == 2) ? 3 : -1, (id == 1) ? 3 : -1, 0, 1);
}
// Coordinates grow downwards. Sample at +phase, place stars at -phase.
// The small differential motion is bounded so star clusters stay on their arms.
static const float orbitRate = .016;
static const float astraExtraRate = .5 * orbitRate;
float diskPhase(float r, float t) {
    return orbitRate * t + .012 * sin(t * .085 + r * 9.);
}
float3 galaxy(float2 p, float2 m, float t) {
    float2 disp = p - m;
    float grab = gaussian(disp, 27.) * focus;
    p += disp * grab * .32;
    float r = length(p);
    float2 uv = spin(p, diskPhase(r, t) + astraExtraRate * t);
    float3 c = spiral.SampleLevel(clampSampler, uv * .49 + .5, .33).rgb;
    float3 shimmer =
        spiral.SampleLevel(clampSampler, spin(uv, .021 * sin(.185 * t)) * .49 + .5, 1.15).rgb;
    c = c * .81 + shimmer * .31;
    c += gaussian(p, 13) * float3(.09, .075, .045);
    return (c + grab * .096 * float3(.4, .7, 1)) * (1. - smoothstep(.91, 1.04, r));
}
float3 sun(float2 p, float2 m, float t) {
    float r = length(p), d = r - 1, aa = 1.6 / radius;
    float ang = atan2(p.y, p.x + 1.e-7) / TAU;
    float touch = gaussian(m - p, 14) * focus;
    float4 fil = plasma.SampleLevel(repeatSampler, float2(ang * 4 + .01 * t, r * .3 - .025 * t), 1);
    float4 flame = plasma.SampleLevel(
        repeatSampler, float2(ang * 3 + .034 * fil.g - t * .006, d * .46 - t * .015), .3);
    float band = abs(d - .028 * fil.r - .014 * flame.g);
    float density = pow(saturate(flame.r * .72 + fil.b * .52), 3);
    float curl = .052 * (sin(ang * TAU * 9. + t * .35 + fil.b) + 1.) * (.16 + fil.r);
    float arc = exp2(-abs(d - curl) * 130) * pow(saturate(flame.g + .1), 3);
    float haze = exp2(-max(d, 0) * 9.0) * (.2 + .45 * density);
    float lick = exp2(-band * (26. - touch * 17.)) * (.2 + 1.65 * density);
    float3 rim =
        float3(1, .235, .024) * (lick + haze + arc * .95) + float3(1, .53, .09) * exp2(-abs(d) * 145);
    rim += touch * float3(1, .41, .08) * exp2(-abs(d) * 6);
    if (r >= 1. + aa) {
        return rim;
    }
    float3 n = float3(p, sqrt(saturate(1 - r * r)));
    float2 uv = surfaceUV(n);
    uv.x -= t * .0034;
    float4 g = plasma.SampleLevel(repeatSampler, uv * float2(3, 1.5) + t * .002, .1);
    float4 v = plasma.SampleLevel(repeatSampler, uv * float2(4, 2) + .025 * g.xz - t * .001, 0);
    float4 l = plasma.SampleLevel(repeatSampler,
                                  uv * float2(7, 3.5) + v.rg * .019 + float2(.003, -.002) * t, .4);
    float heat =
        saturate(.23 + .45 * g.r + .32 * v.g + .33 * (l.a - .5) + .22 * (v.a - .5) + .17 * pow(g.g, 4));
    float pits = smoothstep(.70, .94, g.r) * smoothstep(.63, .94, g.b) * smoothstep(.36, .64, l.r);
    float3 body = lerp(float3(.63, .068, .002), float3(1, .52, .048), heat);
    body += float3(.31, .44, .18) * smoothstep(.67, 1., heat);
    body *= .63 + .44 * pow(n.z, .38);
    body *= (1. - .68 * pits);
    body += float3(.68, .59, .28) * touch * (v.b + .3);
    return lerp(body + rim * .35, rim, smoothstep(1 - aa, 1 + aa, r));
}
float3 luna(float2 p, float2 m, float t) {
    float r = length(p), aa = 1.6 / radius;
    float3 light = normalize(float3(-.82 + .16 * m.x * focus, -.32, .55 + .32 * sin(t * .084)));
    float3 rim = float3(.44, .62, 1) * exp2(-abs(r - 1) * 34) * .113 * saturate(.4 + dot(p, light.xy));
    if (r > 1. + aa) {
        return rim;
    }
    float3 n = float3(p, sqrt(saturate(1. - r * r)));
    float2 uv = surfaceUV(float3(spin(n.xy, -.18), n.z));
    uv.x += .019 * sin(t * .021);
    float4 map = moon.SampleLevel(repeatSampler, uv, .08);
    float2 grad = spin(map.gb - .5, .18);
    float3 N = normalize(n + float3(-grad * .78, .0));
    float diff = dot(N, light);
    float lambert = smoothstep(-.045, .12, diff) * pow(saturate(diff), .54);
    float albedo = saturate(.70 + (map.x - .72) * 1.55 + (map.a - map.x) * .64);
    float3 body = albedo * (float3(.105, .131, .19) + float3(1.06, 1.02, .986) * lambert);
    body += float3(.20, .31, .47) * gaussian(p - m, 24) * focus * (.2 + albedo);
    return lerp(body, rim, smoothstep(1 - aa, 1 + aa, r));
}
float3 terra(float2 p, float2 m, float t) {
    float r = length(p), aa = 1.55 / radius;
    float3 light = normalize(float3(-.89, -.35, .24));
    float glow = saturate(.6 + dot(light.xy, p.xy));
    float3 air = float3(.09, .52, 1.25) * (.33 + .67 * glow);
    float3 rim = air * (.77 * exp2(-abs(r - 1) * 98) + .25 * exp2(-abs(r - 1) * 17));
    float touch = gaussian(m - p, 6.) * focus;
    if (r >= 1. + aa) {
        return rim;
    }
    float3 n = float3(p, sqrt(saturate(1. - r * r)));
    float2 uv = surfaceUV(float3(spin(n.xy, .29), n.z));
    uv.x += .228 + .0049 * t;
    float4 albedo = earth.SampleLevel(repeatSampler, uv, .18);
    float2 wind = uv + float2(.001 * t, .0);
    float cover = clouds.SampleLevel(repeatSampler, wind, .25).r;
    float shad = clouds.SampleLevel(repeatSampler, wind + light.xy * .002, .75).r;
    float ocean = smoothstep(.03, .16, albedo.b - albedo.r);
    float s = dot(n, light), day = smoothstep(-.16, .22, s);
    float3 base = lerp(albedo.rgb, albedo.rgb * float3(.35, .80, 1.18), ocean);
    float spec = pow(saturate(dot(n, normalize(light + float3(0, 0, 1)))), 35);
    float3 daycolor = base * (.9 - .29 * shad) + spec * ocean * float3(.96, .9, .82) * .63;
    daycolor = lerp(daycolor, float3(.97, .989, 1.), saturate(cover * .94));
    float3 nights = base * float3(.025, .049, .12) + cover * float3(.018, .031, .065);
    nights += pow(saturate(albedo.a), .78) * float3(1., .63, .22) * (1. - .43 * cover);
    float3 c = lerp(nights, daycolor * (.28 + .78 * sqrt(saturate(s))), day);
    float2 auroraUV = uv * float2(3., 1.) + float2(.026 * t, 0.);
    float gauze = plasma.SampleLevel(repeatSampler, auroraUV, 1.).b;
    float ribbon = exp2(-abs(p.y - m.y + (gauze - .5) * .28 + .045 * sin(p.x * 23 + t)) * 35.);
    c += float3(.16, 1., .66) * touch * (.16 + ribbon * .66) * (.18 + .85 * gauze);
    c += air * pow(saturate(1. - n.z), 3.7) * .83;
    return lerp(c, rim, smoothstep(1. - aa, 1. + aa, r));
}
float3 world(float idx, float2 p, float2 m, float t) {
    float3 value = float3(0., 0., 0.);
    [branch] if (idx < .5) value = galaxy(p, m, t);
    else if (idx < 1.5) value = sun(p / .81, m / .81, t);
    else if (idx < 2.5) value = luna(p / .81, m / .81, t);
    else value = terra(p / .81, m / .81, t);
    return value;
}
float4 space(float4 pos : SV_Position) : SV_Target {
    float2 p = (pos.xy - center) / radius;
    float2 m = (pointer - center) / radius;
    float r = length(p);
    if (r > 1.25) {
        return float4(0, 0, 0, photo);
    }
    float3 c = float3(0., 0., 0.);
    [branch] if (blendTime >= 1.) c = world(mode, p, m, time);
    else {
        float b = smoothstep(.0, 1., blendTime);
        float k = sin(PI * blendTime);
        // Rotate texture coordinates clockwise: the visible disk moves counter-clockwise.
        float2 q = spin(p, .24 * b * saturate(1. - r));
        float2 enter = spin(p, .24 * (b - 1.) * saturate(1. - r));
        float mask = plasma.SampleLevel(repeatSampler, q * .38 + .5, .1).r;
        float mix = smoothstep(mask - .24, mask + .24, b * 1.54 - .27);
        c = lerp(world(prior, q, m, time), world(mode, enter, m, time), mix);
        c *= 1. - .6 * k;
    }
    float4 result = layer(c * (1. - smoothstep(1.12, 1.25, r)), pos.xy, false);
    result.a = max(photo, result.a);
    return result;
}
struct Spark {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD;
    float3 rgb : COLOR;
};
float3 hue(float i) {
    return i < .5    ? float3(.65, .83, 1.)
           : i < 1.5 ? float3(1, .53, .16)
           : i < 2.5 ? float3(.78, .85, 1)
                     : float3(.2, .87, .98);
}
Spark dust(uint id : SV_VertexID, uint ix : SV_InstanceID) {
    Spark o;
    float seed = ix + 1;
    float a = hash(seed * 1.217), b = hash(seed * 5.325), d = hash(seed * 8.734);
    float z = .2 + .8 * hash(seed * 11.537);
    float2 uv =
        float2((id == 1 || id == 2 || id == 4) ? 1 : -1, (id == 2 || id == 4 || id == 5) ? 1 : -1);
    float2 xy;
    float flicker = .59 + .41 * sin(time * (.52 + 1.27 * b) + d * TAU);
    float weight = .14 + .60 * z * z;
    float3 c = lerp(hue(prior), hue(mode), smoothstep(0., 1., blendTime));
    float4 tint = float4(.77, .86, 1., 1.);
    float size = 1. + 1.55 * pow(z, 3.);
    if (ix < 4950) {
        xy = frac(float2(a, b) + float2(.0006, -.00029) * time * d) * screen;
        c = lerp(tint.rgb, float3(1., .88, .69), smoothstep(.65, .84, d));
        if (d > .994) {
            size *= 3.28;
            weight *= 1.29;
        }
    } else {
        float r = sqrt(a) * .93;
        float phase = diskPhase(r, time) + .046 * sin(time * .038 + z * TAU);
        float k = sin(PI * blendTime);
        float orbit = lerp(prior == 0 ? 1. : 0., mode == 0 ? 1. : 0., smoothstep(0., 1., blendTime));
        float ring = .814 + .39 * pow(a, 3.);
        float arm = 3.65 * log(1. + 6.3 * r) + 1.65 * r - .35 + (ix % 2) * PI + (d - .5) * .29;
        // Lock the path at fade start. Advance only the spiral to keep the planets at their original
        // speed.
        float elapsed = blendTime < 1. ? 1.35 * blendTime : 0.;
        arm -= astraExtraRate * (time - elapsed);
        phase += astraExtraRate * elapsed * orbit;
        float from = prior == 0 ? arm : d * TAU - .51 * prior;
        float to = mode == 0 ? arm : d * TAU - .51 * mode;
        float theta =
            blendTime >= 1.
                ? to - phase
                : from - phase - TAU * frac((from - to) / TAU) * smoothstep(0., 1., blendTime);
        float rr = lerp(ring, r, orbit);
        rr += (b - .48) * .095 + .39 * k * (z - .2);

        float2 arc = float2(cos(theta), sin(theta));
        xy = center + radius * (rr * arc);
        weight *= (.38 + .06 * b) * lerp(.26, 1., orbit) + k * .68;
        size *= .74 + .67 * k;
        float flare = lerp(prior == 1 ? 1. : 0., mode == 1 ? 1. : 0., smoothstep(0., 1., blendTime));
        xy += arc * frac(d + time * .051) * radius * .11 * flare;
        weight *= 1. + .76 * flare;
    }
    float2 delta = pointer - xy;
    float g = gaussian(delta, 1. / (122. * 122.)) * focus;
    xy += g * (delta * (mode == 0 ? .56 : .24) + velocity * .015);
    float2 spark = xy - center;
    float sr = length(spark) / radius;
    if (ix < 4950 && mode != 0) {
        weight *= smoothstep(.788, .83, sr);
    }
    if (ix < 4950 && mode == 0) {
        weight *= .45 + .55 * smoothstep(.42, .9, sr);
    }
    float2 px = xy + uv * size;
    o.pos = float4(px / float2(screen.x, -screen.y) * 2. + float2(-1., 1.), 0, 1);
    o.uv = uv;
    o.rgb = c * (.44 + .56 * flicker) * weight * (1. + 1.3 * g);
    return o;
}
float4 star(Spark s) : SV_Target {
    float h = dot(s.uv, s.uv);
    float star = .84 * exp2(-h * 9) + .15 * exp2(-h * 3);
    return layer(s.rgb * star, s.pos.xy, true);
}
