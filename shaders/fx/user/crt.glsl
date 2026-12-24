// @name Curved tube
// @description Aperture-grille CRT with gentle curvature, scanlines and a soft glow.
// Duolume user shader: define vec4 effect(vec2 uv). uv (0,0) = bottom left. Available: scene(uv) reads the picture,
// uResolution (px), uTime (s), uFrame, luma(c), hash(p).
vec4 effect(vec2 uv){
  vec2 q=uv*2.0-1.0; q*=1.0+vec2(0.018,0.026)*q.yx*q.yx; vec2 t=q*0.5+0.5;
  float lines=clamp(uResolution.y/4.0,144.0,288.0); float y=t.y*lines, f=fract(y)-0.5; float ly=(floor(y)+0.5)/lines;
  vec2 px=vec2(1.0/uResolution.x,0.0)*max(1.0,uResolution.x/1100.0);
  vec3 a=scene(vec2(t.x,mix(ly,t.y,0.45))).rgb*0.5+scene(vec2(t.x,ly)-px).rgb*0.25+scene(vec2(t.x,ly)+px).rgb*0.25; a*=a;
  float w=mix(3.4,1.6,clamp(luma(a)*1.3,0.0,1.0)); vec3 c=a*exp(-f*f*w*2.2)*1.38;
  vec3 glow=vec3(0); for(int i=0;i<8;i++){ float r=float(i)*0.7854; vec3 g=scene(t+vec2(cos(r),sin(r))*6.0*px.x).rgb; glow+=g*g; } c+=glow*0.018;
  float mx=mod(gl_FragCoord.x/max(1.0,floor(uResolution.y/1080.0)),3.0); vec3 m=mx<1.0?vec3(1.12,0.86,0.86):mx<2.0?vec3(0.86,1.12,0.86):vec3(0.86,0.86,1.12); c*=m;
  vec2 e=smoothstep(vec2(1.0),vec2(0.985),abs(q)); vec2 v=t*(1.0-t); c*=e.x*e.y*mix(1.0,pow(16.0*v.x*v.y,0.16),0.55);
  return vec4(sqrt(max(c,0.0)),1.0);
}
