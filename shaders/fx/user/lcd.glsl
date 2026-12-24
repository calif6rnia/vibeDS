// @name Handheld LCD
// @description Subpixel grid of a handheld screen at the original 192 lines.
vec4 effect(vec2 uv){
  float rows=192.0; vec2 cells=vec2(floor(rows*uResolution.x/uResolution.y+0.5),rows); vec2 g=uv*cells,f=fract(g); vec2 c=(floor(g)+0.5)/cells;
  vec3 s=vec3(0); for(int i=0;i<4;i++)s+=scene(c+(vec2(float(i&1),float(i>>1))-0.5)*0.5/cells).rgb; s*=0.25; s*=s;
  float aa=cells.y/uResolution.y; vec2 edge=smoothstep(0.0,0.10+aa,f)*smoothstep(0.0,0.10+aa,1.0-f); float grid=mix(0.62,1.0,edge.x*edge.y);
  vec3 d=abs(vec3(f.x)-vec3(0.2,0.5,0.8)); vec3 sub=mix(vec3(0.80),vec3(1.32),smoothstep(0.30,0.08,d)); 
  return vec4(sqrt(s*grid*sub*1.10),1.0);
}
