#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float pulse;
    float rot;
    float side;
    vec3 shock;
    vec4 cyan, violet, magenta;
    vec4 b0, b1, b2, b3, b4, b5, b6, b7;
    vec4 w0, w1, w2, w3, w4, w5, w6, w7;
} u;

const float TAU = 6.2831853;

float pick(vec4 v, float j) {
    return j < 0.5 ? v.x : j < 1.5 ? v.y : j < 2.5 ? v.z : v.w;
}
float band(float i) {
    vec4 v = i < 4.0 ? u.b0 : i < 8.0 ? u.b1 : i < 12.0 ? u.b2 : i < 16.0 ? u.b3
           : i < 20.0 ? u.b4 : i < 24.0 ? u.b5 : i < 28.0 ? u.b6 : u.b7;
    return pick(v, mod(i, 4.0));
}
float wave(float i) {
    vec4 v = i < 4.0 ? u.w0 : i < 8.0 ? u.w1 : i < 12.0 ? u.w2 : i < 16.0 ? u.w3
           : i < 20.0 ? u.w4 : i < 24.0 ? u.w5 : i < 28.0 ? u.w6 : u.w7;
    return pick(v, mod(i, 4.0));
}
vec3 tone(float t) {
    return t < 0.5 ? mix(u.cyan.rgb, u.violet.rgb, t * 2.0)
                   : mix(u.violet.rgb, u.magenta.rgb, t * 2.0 - 1.0);
}
float mirror(float x) {
    x = fract(x);
    return x < 0.5 ? x * 2.0 : (1.0 - x) * 2.0;
}

void main() {
    vec2 p = (qt_TexCoord0 - 0.5) * 2.02;
    float r2 = dot(p, p);
    if (r2 > 1.0) { fragColor = vec4(0.0); return; }   // fuera del círculo: nada

    float r = sqrt(r2);
    float px = 2.4 / max(u.side, 1.0);
    float turn = atan(p.x, -p.y + 0.00001) / TAU;
    float q = 1.0 - r2;
    vec3 col = u.violet.rgb * q * q * q * (0.08 + 0.22 * u.pulse);

    // pétalos
    float r1 = 0.33 * (1.0 + 0.07 * u.pulse);
    if (r > r1 && r < 0.94) {
        float t = fract(turn - u.rot / TAU) * 32.0;
        float k = floor(t + 0.5);
        float m = mirror(k / 32.0);
        float v = band(floor(m * 31.0 + 0.5));
        float s = (r - r1) / (0.06 + 0.52 * v);
        if (s < 1.0) {
            float aa = px * 32.0 / (TAU * r);
            float d = 0.92 * sqrt(s * (1.0 - s)) - abs(t - k);
            float fill = smoothstep(-aa, aa, d);
            float edge = fill * (1.0 - smoothstep(aa, aa * 3.0, d));
            col += tone(m) * (fill * (0.18 + 0.30 * v) + edge * (0.30 + 0.50 * v));
        }
    }

    // rayos: la banda solo se consulta en los píxeles que tocan una línea
    if (r > 0.17) {
        float tr = fract(turn + u.rot * 1.5 / TAU) * 72.0;
        float j = floor(tr + 0.5);
        float d = abs(tr - j) * r * TAU / 72.0;
        if (d < px * 1.5) {
            float m = mirror(j / 72.0);
            float v = band(floor(m * 31.0 + 0.5));
            if (r < 0.3 + 0.68 * v)
                col += tone(m) * (1.0 - d / (px * 1.5)) * (0.06 + 0.30 * v);
        }
    }

    // anillo de onda
    float rw = 0.255 * (1.0 + 0.10 * u.pulse);
    if (abs(r - rw) < 0.12) {
        float tw = fract(turn) * 32.0;
        float i = floor(tw);
        float dw = abs(r - rw - 0.07 * mix(wave(i), wave(mod(i + 1.0, 32.0)), tw - i));
        float g = max(0.0, 1.0 - dw * 25.0);
        col += u.cyan.rgb * ((1.0 - smoothstep(px * 0.5, px * 2.0, dw)) * 0.9 + g * g * 0.2);
    }

    // ondas de choque (solo si hay alguna activa)
    if (min(u.shock.x, min(u.shock.y, u.shock.z)) < 1.0) {
        vec3 e = 1.0 - u.shock;
        vec3 g = max(vec3(0.0), 1.0 - abs(vec3(r) - (0.99 - 0.82 * e * e)) * 30.0);
        vec3 sw = g * g * e * e * 0.6;
        col += tone(u.shock.x) * sw.x + tone(u.shock.y) * sw.y + tone(u.shock.z) * sw.z;
    }

    // núcleo y aro
    if (r < 0.28) {
        float core = 1.0 - smoothstep(0.0, 0.195 * (1.0 + 0.35 * u.pulse), r);
        col = mix(col, mix(u.cyan.rgb, vec3(1.0), core), smoothstep(0.0, 0.8, core));
        float dr = abs(r - 0.205 * (1.0 + 0.25 * u.pulse));
        col += u.magenta.rgb * (1.0 - smoothstep(px * 0.5, px * 2.0, dr)) * (0.45 + 0.45 * u.pulse);
    }

    // alfa 0 = la luz se suma sobre el fondo
    fragColor = vec4(min(col, 1.0), 0.0) * u.qt_Opacity;
}
