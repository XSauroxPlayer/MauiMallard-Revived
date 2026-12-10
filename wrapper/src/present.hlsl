// Shaders of present.c: the game's 320x200 frame scaled into the window. Compiled at build time with fxc.
// Filters (mode): 0 sharp, 1 nearest, 2 smooth, 3 xbr, 4 crt.

cbuffer C : register(b0)
{
    float2 src_size;    // 320, 200
    float2 scale;       // window pixels per game pixel, x and y
    int mode;
    int3 pad;
};
Texture2D tex : register(t0);
SamplerState pt : register(s0);
SamplerState ln : register(s1);

struct V { float4 pos : SV_Position; float2 uv : TEXCOORD0; };

V vs(uint id : SV_VertexID)
{
    V o;
    float2 t = float2((id << 1) & 2, id & 2);
    o.uv = t;
    o.pos = float4(t * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

float3 at(float2 texel) { return tex.SampleLevel(pt, texel / src_size, 0).rgb; }

// sharp: each game pixel is a flat block; only the last fraction of a window pixel at a block edge blends into the
// next block, so blocks of unequal size never show at any scale
float3 sharp(float2 texel, float2 k)
{
    float2 base = floor(texel);
    float2 d = texel - base - 0.5;
    float2 range = max(0.5 - 0.5 / k, 0);
    float2 g = (d - clamp(d, -range, range)) * k + 0.5;
    return tex.SampleLevel(ln, (base + g) / src_size, 0).rgb;
}

// ---- xbr: edge-directed scaling for pixel art (after Hyllian's xBR level 2 rules) ----
// Around the game pixel E, for each of its four corners, the edge rules decide whether a diagonal line (45 degrees,
// or 30 / 60 degrees for shallow and steep edges) cuts the corner, and with which neighbour's colour the cut part is
// filled. The line is antialiased over one window pixel.
//
//          A1 B1 C1
//       A0  A  B  C C4
//       D0  D  E  F F4
//       G0  G  H  I I4
//          G5 H5 I5
//
// The float4 values hold the four corners rotated: x = bottom right, y = top right, z = top left, w = bottom left.

float4 luma4(float3 a, float3 b, float3 c, float3 d)
{
    const float3 w = float3(0.299, 0.587, 0.114) * 255;
    return float4(dot(a, w), dot(b, w), dot(c, w), dot(d, w));
}

float4 df(float4 a, float4 b) { return abs(a - b); }
bool4 eq(float4 a, float4 b) { return df(a, b) < 1.0 / 32; }
bool4 neq(float4 a, float4 b) { return !eq(a, b); }

float4 wd(float4 a, float4 b, float4 c, float4 d, float4 e, float4 f, float4 g, float4 h)
{
    return df(a, b) + df(a, c) + df(d, e) + df(d, f) + 4.0 * df(g, h);
}

float3 xbr(float2 texel)
{
    float2 base = floor(texel) + 0.5;
    float2 fp = frac(texel);
    float3 A1 = at(base + float2(-1, -2)), B1 = at(base + float2(0, -2)), C1 = at(base + float2(1, -2));
    float3 A0 = at(base + float2(-2, -1)), A = at(base + float2(-1, -1)), B = at(base + float2(0, -1));
    float3 C = at(base + float2(1, -1)), C4 = at(base + float2(2, -1));
    float3 D0 = at(base + float2(-2, 0)), D = at(base + float2(-1, 0)), E = at(base);
    float3 F = at(base + float2(1, 0)), F4 = at(base + float2(2, 0));
    float3 G0 = at(base + float2(-2, 1)), G = at(base + float2(-1, 1)), H = at(base + float2(0, 1));
    float3 I = at(base + float2(1, 1)), I4 = at(base + float2(2, 1));
    float3 G5 = at(base + float2(-1, 2)), H5 = at(base + float2(0, 2)), I5 = at(base + float2(1, 2));

    float4 b = luma4(B, D, H, F), c = luma4(C, A, G, I), d = luma4(D, H, F, B), e = luma4(E, E, E, E);
    float4 f = luma4(F, B, D, H), g = luma4(G, I, C, A), h = luma4(H, F, B, D), i = luma4(I, C, A, G);
    float4 i4 = luma4(I4, C1, A0, G5), i5 = luma4(I5, C4, A1, G0);
    float4 h5 = luma4(H5, F4, B1, D0), f4 = luma4(F4, B1, D0, H5);

    // the lines in the pixel (fp in 0..1): 45, 30 (shallow) and 60 (steep) degrees, for each corner
    const float4 Ao = float4(1, -1, -1, 1), Bo = float4(1, 1, -1, -1), Co = float4(1.5, 0.5, -0.5, 0.5);
    const float4 Bx = float4(0.5, 2, -0.5, -2), Cx = float4(1, 1, -0.5, 0);
    const float4 By = float4(2, 0.5, -2, -0.5), Cy = float4(2, 0, -1, 0.5);
    float2 w = fwidth(texel);       // game pixels per window pixel: the antialiasing width
    float4 fx = Ao * fp.y + Bo * fp.x, fx_left = Ao * fp.y + Bx * fp.x, fx_up = Ao * fp.y + By * fp.x;
    float4 cov45 = saturate((fx - Co) / (abs(Ao) * w.y + abs(Bo) * w.x) + 0.5);
    float4 cov30 = saturate((fx_left - Cx) / (abs(Ao) * w.y + abs(Bx) * w.x) + 0.5);
    float4 cov60 = saturate((fx_up - Cy) / (abs(Ao) * w.y + abs(By) * w.x) + 0.5);

    bool4 ir_lv1 = neq(e, f) && neq(e, h);
    bool4 ir_lv2_left = neq(e, g) && neq(d, g);
    bool4 ir_lv2_up = neq(e, c) && neq(b, c);
    bool4 edr = (wd(e, c, g, i, h5, f4, h, f) < wd(h, d, i5, f, i4, b, e, i)) && ir_lv1;
    bool4 edr_left = (2.0 * df(f, g) <= df(h, c)) && ir_lv2_left && edr;
    bool4 edr_up = (df(f, g) >= 2.0 * df(h, c)) && ir_lv2_up && edr;
    float4 blend = max(max(edr ? cov45 : 0, edr_left ? cov30 : 0), edr_up ? cov60 : 0);
    bool4 px = df(e, f) <= df(e, h);   // fill from the nearer colour: right/left or below/above

    float3 res = E;
    float best = 0;
    float3 fill[4] = { px.x ? F : H, px.y ? B : F, px.z ? D : B, px.w ? H : D };
    [unroll] for (int k = 0; k < 4; k++)
        if (blend[k] > best) {
            best = blend[k];
            res = lerp(E, fill[k], blend[k]);
        }
    return res;
}

// ---- crt: a monitor of the time, approximately: beams along the game's lines, wider where brighter, and a
// faint aperture grille. Light is added in linear space and the picture brightened back. ----

float3 to_linear(float3 c) { return pow(max(c, 0), 2.2); }

float3 crt(float2 texel, float2 k, float4 pos)
{
    float y = texel.y - 0.5, y0 = floor(y), t = y - y0;
    // along a line: sharp, but softer than the sharp filter (half the edge steepness)
    float3 l0 = to_linear(sharp(float2(texel.x, y0 + 0.5), max(k * 0.5, 1)));
    float3 l1 = to_linear(sharp(float2(texel.x, y0 + 1.5), max(k * 0.5, 1)));
    float3 s0 = lerp(0.28, 0.42, l0), s1 = lerp(0.28, 0.42, l1);       // beam width, game lines
    float3 c = l0 * exp(-t * t / (2 * s0 * s0)) + l1 * exp(-(1 - t) * (1 - t) / (2 * s1 * s1));
    if (k.y >= 3) {                                                     // grille only when lines are tall enough
        uint m = (uint)pos.x % 3;
        float3 mask = m == 0 ? float3(1, 0.82, 0.82) : m == 1 ? float3(0.82, 1, 0.82) : float3(0.82, 0.82, 1);
        c *= mask;
    }
    c *= 1.45;                                                          // the beams and the grille darken
    return pow(saturate(c), 1 / 2.2);
}

float4 ps(V i) : SV_Target
{
    float2 texel = i.uv * src_size;
    float3 c;
    if (mode == 1) c = tex.Sample(pt, i.uv).rgb;
    else if (mode == 2) c = tex.Sample(ln, i.uv).rgb;
    else if (mode == 3) c = xbr(texel);
    else if (mode == 4) c = crt(texel, scale, i.pos);
    else c = sharp(texel, scale);
    return float4(c, 1);
}
