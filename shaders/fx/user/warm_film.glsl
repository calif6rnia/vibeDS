// @name Warm film
// @description Filmic curve, warm highlights, cool shadows, halation and fine grain.
vec4 effect(vec2 uv){
  vec3 c=scene(uv).rgb; vec3 h=vec3(0); float r=uResolution.y*0.006; for(int i=0;i<12;i++){ float a=float(i)*2.39996,k=sqrt((float(i)+0.5)/12.0); vec3 s=scene(uv+vec2(cos(a),sin(a))*k*r/uResolution).rgb; h+=max(s-0.62,0.0); } c+=h/12.0*vec3(0.55,0.26,0.12);
  float l=luma(c); c=mix(vec3(l),c,0.94); c=c*c*(3.0-2.0*clamp(c,0.0,1.0))*0.35+c*0.65; c=1.0-exp(-c*1.75); c*=1.0/(1.0-exp(-1.75));
  c*=mix(vec3(0.95,0.99,1.07),vec3(1.05,1.0,0.90),smoothstep(0.1,0.8,l)); c=c*0.965+0.018;
  float g=hash(gl_FragCoord.xy+float(uFrame%60)*17.3)+hash(gl_FragCoord.xy*1.3+float(uFrame%60)*7.1)-1.0; c+=g*0.022*(1.0-abs(l*2.0-1.0)*0.6);
  vec2 v=uv-0.5; c*=1.0-dot(v,v)*0.38; return vec4(clamp(c,0.0,1.0),1.0);
}
