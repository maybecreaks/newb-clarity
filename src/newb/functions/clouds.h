#ifndef CLOUDS_H
#define CLOUDS_H

#include "detection.h"
#include "noise.h"
#include "sky.h"

// simple clouds 2D noise
float cloudNoise2D(vec2 p, highp float t, float rain) {
  t *= NL_CLOUD1_SPEED;
  p += t;
  p.y += 3.0*sin(0.3*p.x + 0.1*t);

  vec2 p0 = floor(p);
  vec2 u = p-p0;
  u *= u*(3.0-2.0*u);
  vec2 v = 1.0-u;

  float n = mix(
    mix(rand(p0),rand(p0+vec2(1.0,0.0)), u.x),
    mix(rand(p0+vec2(0.0,1.0)),rand(p0+vec2(1.0,1.0)), u.x),
    u.y
  );
  n *= 0.5 + 0.5*sin(p.x*0.6 - 0.5*t)*sin(p.y*0.6 + 0.8*t);
  n = min(n*(1.0+rain), 1.0);
  return n*n;
}

vec3 nlCloudCol(float dayFactor) {
  float nightFactor = step(dayFactor, 0.0);
  float dawnFactor = 1.0-dayFactor*dayFactor;
  dawnFactor *= dawnFactor*dawnFactor;
  dawnFactor *= mix(1.0, dawnFactor*dawnFactor, nightFactor);
  vec3 col = mix(NL_CLOUD_DAY_COL, NL_CLOUD_NIGHT_COL, nightFactor);
  return mix(col, NL_CLOUD_DAWN_COL, dawnFactor);
}

// simple clouds
vec4 renderCloudsSimple(vec3 cloudCol, vec3 pos, highp float t, float rain) {
  pos.xz *= NL_CLOUD1_SCALE;
  float d = cloudNoise2D(pos.xz, t, rain);
  vec4 col = vec4(cloudCol, smoothstep(0.1,0.6,d));
  col.rgb += 1.5*dot(col.rgb, vec3(0.3,0.4,0.3))*smoothstep(0.6,0.2,d)*col.a;
  col.rgb *= 1.0 - 0.8*rain;
  return col;
}

// rounded clouds
// rounded clouds 3D density map
float cloudDf(vec3 pos, float rain, vec2 boxiness) {
  boxiness *= 0.999;
  vec2 p0 = floor(pos.xz);
  vec2 u = max((pos.xz-p0-boxiness.x)/(1.0-boxiness.x), 0.0);
  u *= u*(3.0 - 2.0*u);

  vec4 r = vec4(rand(p0), rand(p0+vec2(1.0,0.0)), rand(p0+vec2(1.0,1.0)), rand(p0+vec2(0.0,1.0)));
  r = smoothstep(0.1001+0.2*rain, 0.1+0.2*rain*rain, r); // rain transition

  float n = mix(mix(r.x,r.y,u.x), mix(r.w,r.z,u.x), u.y);

  // round y
  n *= 1.0 - 1.5*smoothstep(boxiness.y, 2.0 - boxiness.y, 2.0*abs(pos.y-0.5));


  n = max(1.25*(n-0.2), 0.0); // smoothstep(0.2, 1.0, n)
  n *= n*(3.0 - 2.0*n);
  return n;
}

vec4 renderCloudsRounded(
    vec3 vDir, vec3 vPos, float rain, float time, vec3 horizonCol, vec3 zenithCol,
    const int steps, const float thickness, const float thickness_rain, const float speed,
    const vec2 scale, const float density, const vec2 boxiness
) {
  float height = 7.0*mix(thickness, thickness_rain, rain);
  float stepsf = float(steps);

  // scaled ray offset
  vec3 deltaP;
  deltaP.y = 1.0;
  deltaP.xz = height*scale*vDir.xz/(0.02+0.98*abs(vDir.y));

  // local cloud pos
  vec3 pos;
  pos.y = 0.0;
  pos.xz = scale*(vPos.xz + vec2(1.0,0.5)*(time*speed));
  pos += deltaP;

  deltaP /= -stepsf;

  // alpha, gradient
  vec2 d = vec2(0.0,1.0);
  for (int i=1; i<=steps; i++) {
    float m = cloudDf(pos, rain, boxiness);
    d.x += m;
    d.y = mix(d.y, pos.y, m);
    pos += deltaP;
  }
  d.x *= smoothstep(0.03, 0.1, d.x);
  d.x /= (stepsf/density) + d.x;

  if (vPos.y < 0.0) { // view from top
    d.y = 1.0 - d.y;
  }

  vec4 col = vec4(zenithCol + horizonCol, d.x);
  col.rgb += dot(col.rgb, vec3(0.3,0.4,0.3))*d.y*d.y;
  col.rgb *= 1.0 - 0.8*rain;
  return col;
}

float cloudsNoiseVr(vec2 p, float t) {
  float n = fastVoronoi2(p + t, 1.8);
  n *= fastVoronoi2(3.0*p + t, 1.5);
  n *= fastVoronoi2(9.0*p + t, 0.4);
  n *= fastVoronoi2(27.0*p + t, 0.1);
  //n *= fastVoronoi2(82.0*pos + t, 0.02); // more quality
  return n*n;
}

vec4 renderClouds(vec2 p, float t, float rain, vec3 horizonCol, vec3 zenithCol, const vec2 scale, const float velocity, const float shadow) {
  p *= scale;
  t *= velocity;

  // layer 1
  float a = cloudsNoiseVr(p, t);
  float b = cloudsNoiseVr(p + NL_CLOUD3_SHADOW_OFFSET*scale, t);

  // layer 2
  p = 1.4 * p.yx + vec2(7.8, 9.2);
  t *= 0.5;
  float c = cloudsNoiseVr(p, t);
  float d = cloudsNoiseVr(p + NL_CLOUD3_SHADOW_OFFSET*scale, t);

  // higher = less clouds thickness
  // lower separation betwen x & y = sharper
  vec2 tr = vec2(0.6, 0.7) - 0.12*rain;
  a = smoothstep(tr.x, tr.y, a);
  c = smoothstep(tr.x, tr.y, c);

  // shadow
  b *= smoothstep(0.2, 0.8, b);
  d *= smoothstep(0.2, 0.8, d);

  vec4 col;
  col.a = a + c*(1.0-a);
  col.rgb = horizonCol + horizonCol.ggg;
  col.rgb = mix(col.rgb, 0.5*(zenithCol + zenithCol.ggg), shadow*mix(b, d, c));
  col.rgb *= 1.0-0.7*rain;

  return col;
}

float cloudTri(vec2 p) {
  vec2 s = p + (p.x+p.y)*0.3660254;
  vec2 i = floor(s);
  vec2 f = s-i;
  float a = rand(i);
  float d = rand(i+vec2(1.0,1.0));
  float side = step(f.y, f.x);
  float b = mix(rand(i+vec2(0.0,1.0)), rand(i+vec2(1.0,0.0)), side);
  float wb = mix(f.y-f.x, f.x-f.y, side);
  float wa = 1.0-mix(f.y, f.x, side);
  float wd = mix(f.x, f.y, side);
  return a*wa + b*wb + d*wd;
}

vec4 renderCloudsVibrant(vec2 p, float t, float rain, vec3 cloudCol, const vec2 scale, const float speed, const float density) {
  p = p*scale + vec2(1.0,0.35)*(t*speed);
  float n = 0.62*cloudTri(p) + 0.38*cloudTri(2.7*p + vec2(5.2,1.3));
  float thr = 0.78 - 0.42*density - 0.1*rain;
  float edge = smoothstep(thr, thr+0.02, n);
  float core = smoothstep(thr+0.02, thr+0.16, n);
  float rim = edge*(1.0-core);
  vec4 col;
  col.a = edge;
  col.rgb = cloudCol*(0.82 + 0.18*core + 0.5*rim);
  col.rgb *= 1.0-0.7*rain;
  return col;
}

#if NL_CLOUD_TYPE == 5
float nlCloudOpacity(float dayFactor) {
  float nightFactor = step(dayFactor, 0.0);
  float dawnFactor = 1.0-dayFactor*dayFactor;
  dawnFactor *= dawnFactor*dawnFactor;
  dawnFactor *= mix(1.0, dawnFactor*dawnFactor, nightFactor);
  float o = mix(1.0, NL_CLOUD_NIGHT_OPACITY, nightFactor);
  return mix(o, NL_CLOUD_DAWN_OPACITY, dawnFactor);
}

float cloudHashVV(highp vec2 c) {
  highp vec3 h = fract(vec3(c.xyx)*0.1031);
  h += dot(h, h.yzx + 33.33);
  return fract((h.x + h.y)*h.z);
}

vec4 renderCloudsVV(vec3 dir, highp vec2 camOffset, highp float t, float rain, vec3 cloudCol, float opacityScale) {
  if (dir.y < 0.04) {
    return vec4_splat(0.0);
  }
  float ay = max(dir.y, 0.02);
  highp vec2 base = dir.xz/ay*NL_CLOUD5_SCALE + camOffset + vec2(t*NL_CLOUD5_SPEED, t*NL_CLOUD5_SPEED);
  float thr = NL_CLOUD5_THRESHOLD - 0.12*rain;

  float density = 0.0;
  float opacity = 0.0;
  for (int i = 0; i < NL_CLOUD5_LAYERS; i++) {
    highp vec2 dp = base*(1.0 + float(i)*0.012);
    float count = 0.0;
    for (int dx = -2; dx <= 0; dx++) {
      for (int dy = -2; dy <= 0; dy++) {
        count += step(thr, cloudHashVV(floor(dp + vec2(float(dx), float(dy)))));
      }
    }
    float d1 = clamp((count - 2.5)*0.4, 0.0, 1.0);
    density += d1;
    opacity = mix(opacity, 0.7, d1*0.6);
  }

  float cd = clamp(density*(2.0/float(NL_CLOUD5_LAYERS)), 0.0, 1.0);
  float fade = mix(NL_CLOUD5_OPACITY, 0.0, smoothstep(0.0, 1.0, length(dir.xz/(ay*16.0))));
  float a = fade*cd;
  float b = fade*opacity;

  vec3 shadowCol = cloudCol*vec3(0.55, 0.5, 0.48);
  float alpha = 1.0 - (1.0-a)*(1.0-b);
  vec3 col = (cloudCol*(a*(1.0-b)) + shadowCol*b)/max(alpha, 0.0001);
  col *= 1.0 - 0.6*rain;

  return vec4(col, alpha*opacityScale);
}
#endif

// aurora is rendered on clouds layer
#ifdef NL_AURORA
vec4 renderAurora(vec3 p, float t, float rain, float dayFactor) {
  if (dayFactor >= 0.0) {
    return vec4_splat(0.0);
  }

  t *= NL_AURORA_VELOCITY;
  p.xz *= NL_AURORA_SCALE;
  p.xz += 0.05*sin(p.x*4.0 + 20.0*t);

  float d0 = sin(p.x*0.1 + t + sin(p.z*0.2));
  float d1 = sin(p.z*0.1 - t + sin(p.x*0.2));
  float d2 = sin(p.z*0.1 + 1.0*sin(d0 + d1*2.0) + d1*2.0 + d0*1.0);
  d0 *= d0; d1 *= d1; d2 *= d2;
  d2 = d0/(1.0 + d2/NL_AURORA_WIDTH);

  float mask = max(-dayFactor, 0.0);
  mask *= mask*(1.0-0.8*rain);
  return vec4(NL_AURORA*mix(NL_AURORA_COL1,NL_AURORA_COL2,d1),1.0)*d2*mask;
}
#endif

vec4 nlCloudAuroraReflection(nl_skycolor skycol, nl_environment env, vec3 viewDir, vec3 wPos, vec3 CAMERA_POS, highp float t) {
  vec2 cloudPos = wPos.xz;
  cloudPos += (187.0-(wPos.y+CAMERA_POS.y))*viewDir.xz/viewDir.y;
  float fade = clamp(2.0 - 0.005*length(cloudPos), 0.0, 1.0);
  cloudPos += CAMERA_POS.xz;

  vec4 refl = vec4_splat(0.0);

  #ifdef NL_AURORA
    vec4 aurora = renderAurora(cloudPos.xyy, t, env.rainFactor, smoothstep(0.2, -0.2, env.dayFactor));
    aurora.a *= fade;
    refl = vec4(2.0*aurora.rgb*aurora.a, aurora.a);
  #endif

  #if NL_CLOUD_TYPE == 1
    vec4 clouds = renderCloudsSimple(nlCloudCol(env.dayFactor), cloudPos.xyy, t, env.rainFactor);
    clouds.a *= fade;
    refl = vec4(mix(refl.rgb, clouds.rgb, clouds.a), min(refl.a + clouds.a, 1.0));
  #endif

  return refl;
}

#endif