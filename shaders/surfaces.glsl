// Procedural surface finishes use world-space metres throughout.
uint hash3(ivec3 i) {
    uvec3 q=uvec3(i)*uvec3(1597334677u,3812015801u,2798796415u);
    return pcgHash(q.x^q.y^q.z);
}
float finishGrain(vec2 uv, float footprint, uint material) {
    const float frequency=48.;
    float gain=1.-smoothstep(.35,1.,footprint*frequency);
    if(gain==0.) return .5;
    vec2 cell=uv*frequency, f=fract(cell);
    f=f*f*(3.-2.*f);
    ivec3 i=ivec3(ivec2(floor(cell)),int(material));
    vec4 corners=vec4(hash3(i)>>8u,hash3(i+ivec3(1,0,0))>>8u,
                      hash3(i+ivec3(0,1,0))>>8u,hash3(i+ivec3(1,1,0))>>8u)/16777216.;
    float grain=mix(mix(corners.x,corners.y,f.x),mix(corners.z,corners.w,f.x),f.y);
    return .5+.48*gain*(grain-.5);
}
float noise3(vec3 p) {
    ivec3 i=ivec3(floor(p)); vec3 f=fract(p); f=f*f*(3.-2.*f);
    vec4 a,b;
    for(int j=0;j<4;j++){
        ivec3 v=i+ivec3(j&1,j>>1,0);
        a[j]=float(hash3(v)>>8u)/16777216.;
        b[j]=float(hash3(v+ivec3(0,0,1))>>8u)/16777216.;
    }
    vec4 c=mix(a,b,f.z); return mix(mix(c.x,c.y,f.x),mix(c.z,c.w,f.x),f.y);
}
float seam(float f,float width) {
    return 1.-smoothstep(width,width+.009,min(fract(f),1.-fract(f)));
}
float waveHeight(ivec2 i) {
    i=clamp(i,ivec2(0),ivec2(kWaveX,kWaveZ)-1);
    uint idx=(frame.counters.z&1u)*kWaveX*kWaveZ+uint(i.y)*kWaveX+uint(i.x);
    return cells[idx].x;
}
vec2 simSlope(vec2 world) {
    vec2 g=(world/vec2(kPoolHalfX,kPoolHalfZ)*.5+.5)*vec2(kWaveX,kWaveZ)-.5;
    ivec2 i=ivec2(floor(g)); vec2 f=fract(g);
    // Interpolate shared vertex gradients. Differentiating each bilinear cell
    // separately used to leave visible normal discontinuities along the grid.
    vec2 slope[4];
    for(int j=0;j<4;++j) {
        ivec2 q=i+ivec2(j&1,j>>1);
        slope[j]=vec2(waveHeight(q+ivec2(1,0))-waveHeight(q-ivec2(1,0)),
                      waveHeight(q+ivec2(0,1))-waveHeight(q-ivec2(0,1)));
    }
    return mix(mix(slope[0],slope[1],f.x),mix(slope[2],slope[3],f.x),f.y)*
           vec2(kWaveX,kWaveZ)/(4.*vec2(kPoolHalfX,kPoolHalfZ));
}
vec3 liquidNormal(vec2 p) {
    if(p.x>10.){float t=frame.effects.x;vec2 kick=vec2(0);
        for(int j=0;j<8;j++){vec4 w=deck.ripples[j];if(w.w<=0.||w.z>2.8)continue;
            vec2 delta=p-w.xy;float r=max(.02,length(delta)),q=r-2.6*w.z;
            kick+=delta/r*w.w*cos(10.*q)*exp(-2.6*q*q-1.3*w.z);}
        vec2 slope=kick+.055*cos(p*.97+vec2(t,-t*.83))+.033*cos(p.yx*2.7+t*1.2);return normalize(vec3(-slope.x,1.,-slope.y));}
    float t=frame.effects.x;
    vec2 grad=simSlope(p);
    grad+=vec2(.055,.037)*cos(dot(p,vec2(2.3,1.55))+t*1.74+sin(p.y*.92));
    grad+=vec2(-.027,.066)*cos(dot(p,vec2(-2.1,5.2))-t*2.13+.8*sin(p.x*1.82));
    grad+=vec2(.041,.029)*cos(dot(p,vec2(9.7,6.9))+t*2.9+sin(p.y*2.6));
    return normalize(vec3(-grad.x,1.,-grad.y));
}
vec3 portView(vec3 p,vec3 d) {
    vec2 uv=p.xy-vec2(61.,5.)+2.4*d.xy/max(abs(d.z),.2);
    vec3 sky=vec3(.009,.017,.038);
    float clouds=noise3(vec3(uv*.65,2.9));
    sky+=vec3(.04,.033,.082)*clouds*clouds;
    vec2 cell=uv*34.;
    float star=float(hash3(ivec3(floor(cell),11))>>8u)/16777216.;
    sky+=vec3(.63,.83,1.)*smoothstep(.987,1.,star)*exp(-dot(fract(cell)-.5,fract(cell)-.5)*19.);
    vec2 q=(uv-vec2(2.1,-1.95))/3.25;
    float r=length(q);
    vec2 orbit=mat2(.954,.299,-.299,.954)*q;
    float ring=length(vec2(orbit.x,orbit.y*4.9));
    float belt=smoothstep(1.16,1.22,ring)*(1.-smoothstep(1.74,1.80,ring));
    vec3 dust=vec3(.57,.47,.35)*(.70+.30*sin(ring*108.));
    sky=mix(sky,dust,belt*.76);
    if(r<1.) {
        vec3 n=vec3(q,sqrt(max(0.,1.-r*r)));
        float bands=.5+.5*sin(19.*q.y+1.7*noise3(n*5.)+q.x*2.4);
        sky=mix(vec3(.13,.24,.36),vec3(.63,.44,.27),bands)*(.06+1.2*max(0.,dot(n,normalize(vec3(-.72,.48,.36)))));
        sky+=vec3(.16,.53,.84)*pow(1.-n.z,4.);
        if(orbit.y<0.)sky=mix(sky,dust,belt*.83);
    } else sky+=vec3(.06,.25,.53)*exp(-(r-1.)*102.);
    return sky;
}
// A view through the dock port. The distant curtains and nearer limb use different parallax.
vec3 dawnPort(vec3 p,vec3 d) {
    float time=frame.effects.x;
    vec2 uv=(p.xy-vec2(p.x>120.?348.4:111.6,5.35))*.128+.16*d.xy/max(.3,abs(d.z));
    float depart=(frame.state.x&8u)!=0u?smoothstep(0.,4.2,frame.effects.w):0.;
    uv.y+=.09*depart;
    float horizon=uv.y+.26+.19*uv.x*uv.x;
    vec3 sky=mix(vec3(.008,.014,.048),vec3(.12,.19,.40),exp(-max(0.,horizon)*4.8));
    vec2 cell=uv*210.;
    float seed=float(hash3(ivec3(floor(cell),37))>>8u)/16777216.;
    sky+=vec3(.65,.84,1.)*smoothstep(.980,1.,seed)*exp(-24.*dot(fract(cell)-.5,fract(cell)-.5));
    for(int i=0;i<3;i++){
        float layer=float(i),u=uv.x+layer*.39+time*.034;
        float hem=.025+.11*sin(4.*u+sin(3.1*u))+.043*sin(12.*u)+.052*layer;
        float h=uv.y-hem;
        float folds=.35+.65*pow(.5+.5*sin(47.*u+4.*sin(9.*u)),2.);
        float veil=smoothstep(-.025,.015,h)*exp(-max(h,0.)*(10.+layer))*folds;
        sky+=mix(vec3(.038,.82,.58),vec3(.56,.13,.75),clamp(h*4.+.14*layer,0.,1.))*veil*.65;
    }
    vec2 solar=uv-vec2(-.49,-.22+.06*depart);
    float rad=length(solar);
    sky+=vec3(5.5,2.2,.51)*(1.-smoothstep(.052,.060,rad))+vec3(1.,.37,.13)*exp(-rad*10.);
    float cloud=noise3(vec3(uv*vec2(7,29),2.1))+.45*noise3(vec3(uv*vec2(15,68),8.3));
    vec3 earth=mix(vec3(.006,.018,.04),vec3(.096,.18,.25),smoothstep(.47,1.1,cloud));
    sky=mix(earth,sky,smoothstep(-.012,.008,horizon));
    return sky+vec3(.30,.76,1.20)*exp(-abs(horizon)*100.)+vec3(.32,.17,.13)*exp(-abs(horizon)*26.);
}
vec3 flightTile(vec3 p) {
    vec2 grid=vec2((p.x-107.4)/3.25,(-p.z-3.)/3.25);
    ivec2 tile=clamp(ivec2(round(grid)),ivec2(0),ivec2(2));
    int id=tile.x+3*tile.y;
    const int route[5]=int[](0,3,4,7,8);
    bool lit=false;
    for(int i=0;i<5;i++)if(i<int(frame.state.w&7u) && route[i]==id)lit=true;
    vec2 q=(grid-vec2(tile))*3.25;
    float r=length(q),edge=max(abs(q.x),abs(q.y));
    float star=max(exp(-11.*r),exp(-19.*min(abs(q.x),abs(q.y)))*exp(-5.*r));
    float ink=max(star,1.-smoothstep(.015,.036,abs(r-.46)));
    ink=max(ink,(1.-smoothstep(.018,.037,abs(edge-.925)))*.60);
    vec3 tint=lit?vec3(.16,3.1,1.65):id==0?vec3(2.7,1.24,.15):vec3(.23,.61,1.02);
    return vec3(.045,.078,.105)+ink*tint;
}
float flicker(float t,float seed){float p=fract(t*.39+sin(seed)*4.);return p>.77&&p<.89?.14+.65*pow(sin(t*32.),2.):1.;}
vec3 spectrumColour(){
    uint mask=deck.telemetry.z;
    return vec3(float(mask&1u),float((mask>>1)&1u),float((mask>>2)&1u));
}
bool circuitRestored(uint index){return ((deck.telemetry.w>>index)&1u)!=0u;}
vec3 lampPosition(Lamp lamp){return lamp.energy.w==kShaftSpot ? deck.shaftSpot.xyz : lamp.position.xyz;}
vec3 lampEnergy(Lamp lamp){
    if(lamp.energy.w==kShaftSpot)return lamp.energy.rgb*deck.shaftSpot.w;
    if(lamp.energy.w<0.)return lamp.energy.rgb*spectrumColour();
    return lamp.energy.rgb*(lamp.energy.w>0. && !circuitRestored(uint(max(0.,lamp.energy.w-1.)))?flicker(frame.effects.x,lamp.position.x):1.);
}
vec3 emission(HitPayload h,vec3 p,vec3 d) {
    uint m=h.material,s=frame.state.y;
    if(m==kInterlock){int id=int(h.albedo.x+.5);return ((deck.route[id/32]>>uint(id%32))&1u)!=0u?vec3(.08,3.8,.62):vec3(4.,.09,.02);}
    if(m==kSpectrum)return vec3(.045)+3.2*spectrumColour();
    if(m==kViewport){
        vec2 sky=d.xy/max(.3,abs(d.z));sky+=p.xy*.013;
        float f=noise3(vec3(sky*3.6,1.9))+.42*noise3(vec3(sky*7.7,6.4));
        vec2 cells=sky*154.;float stars=float(hash3(ivec3(floor(cells),41))>>8u)/16777216.;
        float arc=length((sky-vec2(-.14,-.83))*vec2(.83,1.));
        return vec3(.013,.028,.08)+vec3(.105,.28,.39)*pow(clamp(f,0.,1.),4.)
             +vec3(.17,.85,1.6)*exp(-37.*abs(arc-.54))+vec3(.78,.92,1.4)*smoothstep(.97,1.,stars)*exp(-20.*dot(fract(cells)-.5,fract(cells)-.5));
    }
    if(m==kPulseLamp){int code=int(h.albedo.x+.5);const uint seq[4]=uint[](2u,0u,1u,3u);
        return seq[deck.telemetry.x]==uint(code)?vec3(.35,4.4,2.5):vec3(.075,.16,.15);}
    if(m==kCargoLamp){
        int sensor=clamp(int(h.albedo.x+.5),0,3);
        uint value=deck.cargo[sensor];
        uint target=sensor==2?4u:sensor==3?2u:1u;
        return value==target?vec3(.15,3.2,1.1):value>0u?vec3(2.5,.23,.04):vec3(.58,.36,.12);
    }
    if(m==kDeckPlate)return deck.telemetry.y==uint(h.albedo.x+.5)+1u?vec3(.18,3.2,.54):vec3(.61,.46,.16);
    if(m==kFilament)return vec3(3.6,1.55,.52)*(circuitRestored(uint(h.albedo.x+.5))?1.:flicker(frame.effects.x,p.x));
    if(m==kCircuitLamp)return circuitRestored(uint(h.albedo.x+.5))?vec3(.15,3.1,1.25):vec3(.65,.14,.035);
    if(m==kBeatLamp)return uint(h.albedo.x+.5)==deck.telemetry.x?vec3(1.2,2.4,2.9):vec3(.09,.14,.19);
    if(m==kWingGate || m==kWingSensor || m==kWingTrim){
        int k=clamp(int(floor((p.x-120.4)/24.)),0,9);
        if(m==kWingTrim){
            const vec3 palette[10]=vec3[](vec3(3.2,.91,.19),vec3(.12,2.5,3.),vec3(3.4,.35,1.8),vec3(.30,2.7,1.0),vec3(3.2,1.7,.19),vec3(.12,1.8,3.4),vec3(3.6,.69,.16),vec3(.43,1.32,3.1),vec3(2.5,.40,3.2),vec3(.16,3.2,2.4));
            return palette[k];
        }
        int gate=clamp(int(round((p.x-120.4)/24.)),0,9);
        bool open=m==kWingSensor?((frame.state.w>>(3+k))&1u)!=0u:gate==0?(s&(1u<<31))!=0u:((frame.state.w>>(2+gate))&1u)!=0u;
        return open?vec3(.13,3.4,.65):m==kWingSensor?vec3(2.7,1.2,.18):vec3(3.4,.08,.03);
    }
    if(m==kEmitter)return h.albedo;
    if(m==kSkyWindow)return portView(p,d);
    if(m==kDawn)return dawnPort(p,d);
    if(m==kDockPlate)return flightTile(p);
    if(m==kCoolant){
        float wave=.5+.5*sin(p.y*15.+2.*sin(p.x*3.+frame.effects.x)+sin(p.z*5.));
        return vec3(.055,.80,1.08)*(.68+.40*wave)+vec3(.13,.62,.41)*pow(wave,5.);
    }
    if(m==kResonator){
        int ring=clamp(int(round((p.x-89.45)/4.55)),0,2);
        vec2 q=p.xy-vec2(89.45+4.55*ring,4.76);
        float a=fract(atan(q.y,q.x)/6.2831853+1.);
        int locked=int((s>>28)&3u);
        if(ring<locked)return vec3(.09,2.7,1.15);
        if(ring>locked)return vec3(.10,.08,.18);
        float tail=fract(frame.splash.w-a+1.);
        float lead=abs(fract(a-frame.splash.w+.5)-.5);
        bool aligned=abs(frame.splash.w-.25)<=.09;
        return vec3(.16,.056,.27)+exp(-tail*15.)*vec3(.74,.18,1.8)
               +exp(-lead*43.)*(aligned?vec3(1.,3.8,1.5):vec3(3.4,1.1,3.3));
    }
    if(m>=kOuterGate && m<kOuterGate+3u){
        const uint bits[3]=uint[](17u,27u,30u);
        return (s&(1u<<bits[m-kOuterGate]))!=0u?vec3(.12,3.9,.52):vec3(3.4,.072,.026);
    }
    if(m>=kGateLamp && m<kGateLamp+4u) {
        const uint bits[4]=uint[](2u,7u,10u,14u);
        return (s&(1u<<bits[m-kGateLamp]))!=0u?vec3(.12,3.9,.52):vec3(3.4,.072,.026);
    }
    if(m>=kCoilLamp && m<kCoilLamp+3u)
        return (s&(1u<<(11u+m-kCoilLamp)))!=0u?vec3(.38,1.13,4.6):vec3(.10,.049,.032);
    if(m==kReceiver)return (s&kReceiverLit)!=0u?vec3(.12,3.8,.45):vec3(1.8,.18,.045);
    if(m>=kPressureLamp && m<kPressureLamp+4u)
        return ((s>>3)&15u)>m-kPressureLamp?vec3(.10,3.,2.):vec3(.08,.12,.12);
    if(m>=kRadioLamp && m<kRadioLamp+4u)
        return ((s>>15)&3u)==m-kRadioLamp?vec3(.43,2.9,3.):vec3(.045,.10,.12);
    uint bit=m==kRelayA?1u:m==kRelayB?2u:4u;
    return (s&bit)!=0u?vec3(.15,3.7,2.):vec3(3.3,.62,.09);
}
bool emissive(uint m){return m==kCargoLamp || m==kCircuitLamp || m==kBeatLamp || m==kSpectrum || m==kDeckPlate || m==kPulseLamp || m==kViewport || m==kFilament || m==kInterlock || m==kEmitter || (m>=kRelayA && m<=kCore) || (m>=kGateLamp && m<=kWingSensor);}
vec3 finish(HitPayload h,vec3 p) {
    vec3 n=abs(h.normal);
    vec2 uv=n.y>.68?p.xz:(n.x>n.z?p.zy:p.xy);
    float stains=noise3(p*1.43)+.46*noise3(p*4.6);
    // Filter subpixel grains, especially on walls seen at a grazing angle.
    vec3 toEye=frame.eye.xyz-p;
    float distance=max(length(toEye),.001);
    float footprint=2.*length(frame.up.xyz)*distance /
                    (float(gl_LaunchSizeEXT.y)*max(.12,abs(dot(toEye/distance,h.normal))));
    float grain=finishGrain(uv,footprint,h.material);
    vec3 base=h.albedo;
    if(h.material==kWoven){
        vec2 weave=sin(uv*195.);base*=.79+.18*(1.-smoothstep(.002,.019,footprint))*weave.x*weave.y;
    }else if(h.material==kLabPanel){
        vec2 p=uv/vec2(2.4,1.45);base=mix(vec3(.73,.80,.79),vec3(.25,.32,.33),.49*max(seam(p.x,.003),seam(p.y,.003)));
    }else if(h.material==kConcrete) {
        vec2 panel=(uv+vec2(floor(uv.y/1.7)*1.43,0))/vec2(3.66,1.7);
        float joint=max(seam(panel.x,.003),seam(panel.y,.005));
        float run=noise3(vec3(uv.x*3.5,uv.y*.22,8.));
        base*= (.52+.42*stains+.16*grain)*mix(1.,.4,joint)*(.70+.42*run);
        vec2 anchor=abs(fract(panel)-.5)-vec2(.45,.402);
        base*=mix(.5,1.,smoothstep(.012,.025,length(anchor*vec2(1.9,1))));
    } else if(h.material==kDeck || h.material==kSteel || h.material==kOxide) {
        float joint=0.;
        if(h.material==kDeck && n.y>.65) {
            vec2 plate=uv/vec2(1.7,2.4);
            joint=max(seam(plate.x,.005),seam(plate.y,.006));
            vec2 d=fract(vec2(uv.x+uv.y,uv.x-uv.y)*6.5)-.5;
            base*=.86+.19*smoothstep(.23,.43,abs(d.x)-abs(d.y)*.48);
            vec2 bolt=abs(fract(plate)-.5)-vec2(.456,.467);
            base*=mix(.36,1.,smoothstep(.011,.025,length(bolt)));
        }
        base=mix(base,vec3(.30,.128,.044),smoothstep(.88,1.17,stains)*.62);
        base*=(.65+.39*stains+.11*grain)*(1.-.71*joint);
    } else if(h.material==kHazard) {
        base=mix(vec3(.046,.052,.047),base,step(.50,fract((uv.x+uv.y)*1.75)));
        base*=.62+.25*stains+.15*grain;
    } else if(h.material==kCeramic || h.material==kBasinTile) {
        vec2 tile=uv*2.0;
        base*=.63+.26*stains+.11*grain;
        base*=1.-.65*max(seam(tile.x,.018),seam(tile.y,.018));
    }
    return base;
}
float caustics(vec2 p) {
    float t=frame.effects.x*.62;
    p+=p.x<10.?simSlope(p)*.50:liquidNormal(p).xz*.42;
    vec2 q=p*2.3+.62*vec2(sin(p.y*1.7+t),sin(p.x*2.17-t));
    float a=sin(q.x+sin(q.y-t)),b=cos(q.y+sin(q.x+t));
    return pow(max(0.,1.-abs(a-b)*1.38),7.);
}
