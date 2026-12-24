// @name Crisp
// @description Adaptive local contrast and vivid, clean colour without halos.
vec4 effect(vec2 uv){
  vec2 p=1.0/uResolution; vec3 c=scene(uv).rgb,a=scene(uv+vec2(0,p.y)).rgb,b=scene(uv-vec2(0,p.y)).rgb,d=scene(uv+vec2(p.x,0)).rgb,e=scene(uv-vec2(p.x,0)).rgb;
  vec3 mn=min(c,min(min(a,b),min(d,e))),mx=max(c,max(max(a,b),max(d,e))); vec3 k=sqrt(clamp(min(mn,1.0-mx)/max(mx,1e-3),0.0,1.0))*-0.15; vec3 s=clamp((c+(a+b+d+e)*k)/(1.0+4.0*k),0.0,1.0);
  vec3 blur=vec3(0); for(int i=0;i<8;i++){ float r=float(i)*0.7854; blur+=scene(uv+vec2(cos(r),sin(r))*p*uResolution.y*0.008).rgb; } blur*=0.125; s+=clamp(luma(s)-luma(blur),-0.1,0.1)*0.35;
  float l=luma(s); float sat=max(s.r,max(s.g,s.b))-min(s.r,min(s.g,s.b)); s=mix(vec3(l),s,1.0+0.18*(1.0-sat)); return vec4(clamp(s,0.0,1.0),1.0);
}
