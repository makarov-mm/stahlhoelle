// The overlay: status bar, isometric map of the base, notices, the menu and the end of the level.
// Written without out-parameters and swizzles, so that the same text can be run on the CPU to check it.
#include "typeface.h"
// Sixteen by eight dots for each weapon, two rows to a component, the left-most dot in the top bit.
const uvec4 arms[8] = uvec4[](
    uvec4(0x001c003eu,0x007e00fcu,0x01c00380u,0x07000e00u), // axe
    uvec4(0x00000000u,0x7ffeffffu,0xf3c0e180u,0xc0000000u), // shotgun
    uvec4(0x00007ffeu,0xffff7ffeu,0xfffff3c0u,0xe180c000u), // super shotgun
    uvec4(0x000007feu,0x0e00ffffu,0xffff0e00u,0x07fe0c00u), // nailgun
    uvec4(0x0ffe0ffeu,0x1800ffffu,0xffff1800u,0x0ffe0ffeu), // super nailgun
    uvec4(0x00000ffcu,0x1ffefffdu,0xfffd1ffeu,0x0f3c0600u), // grenade launcher
    uvec4(0xc003ffffu,0xffffffffu,0xc1830180u,0x03800000u), // rocket launcher
    uvec4(0x003800e0u,0xfecfffe0u,0xffe0fecfu,0x00e00038u)  // thunderbolt
);
bool rect(vec2 p,vec2 origin,vec2 size) { vec2 q=p-origin;return q.x>=0.&&q.y>=0.&&q.x<size.x&&q.y<size.y; }
int rowLength(int row) { return int(hud.lengths[row/4][row%4]); }
// Whether dot `g` of text row `row` is inked. A character takes eight dots, the eighth being the gap.
bool inked(ivec2 g,int row) {
    if(g.x<0||g.y<0||g.y>6||g.x>=rowLength(row)*8||g.x%8>6)return false;
    int j=g.x/8;
    uint ch=hud.text[row*int(kTextRowWords)+j/4][j%4];
    if(ch<32u||ch>126u)return false;
    uvec2 bits=heavy[ch-32u];
    uint word=g.y<4?bits.x:bits.y;
    return ((word>>uint(24-8*(g.y%4)+7-g.x%8))&1u)!=0u;
}
// Text row `row` with its top left corner at `origin`, in dots of `scale` pixels. The letters are shaded from
// top to bottom, lit on their upper left edges, shaded on the lower right ones and outlined in black, like
// the numerals of a Doom status bar; `style` chooses the metal: 0 blood, 1 bronze, 2 steel, 3 verdigris,
// 4 dull bronze, 5 lead.
vec3 text(vec3 c,vec2 p,vec2 origin,int row,float scale,int style) {
    vec2 q=(p-origin)/scale;
    if(q.y<-1.||q.y>=8.||q.x<-1.||q.x>=float(rowLength(row))*8.+1.)return c;
    ivec2 g=ivec2(floor(q));
    if(inked(g,row)) {
        vec3 top=style==0?vec3(1.,.40,.22):style==1?vec3(1.,.80,.42):style==2?vec3(.88,.93,.93):style==3?vec3(.52,1.,.88):style==4?vec3(.56,.44,.27):vec3(.36,.36,.36);
        vec3 bottom=style==0?vec3(.46,.02,.01):style==1?vec3(.47,.23,.07):style==2?vec3(.36,.43,.47):style==3?vec3(.08,.46,.42):style==4?vec3(.24,.14,.06):vec3(.16,.16,.16);
        vec3 ink=mix(top,bottom,float(g.y)/6.);
        if(!inked(g+ivec2(0,-1),row)||!inked(g+ivec2(-1,0),row))ink=mix(ink,vec3(1.),.32);
        else if(!inked(g+ivec2(0,1),row)||!inked(g+ivec2(1,0),row))ink*=.6;
        return ink;
    }
    if(inked(g+ivec2(1,0),row)||inked(g+ivec2(-1,0),row)||inked(g+ivec2(0,1),row)||inked(g+ivec2(0,-1),row)||
       inked(g+ivec2(-1,-1),row))
        return mix(c,vec3(.016,.012,.01),.9);
    return c;
}
vec3 centred(vec3 c,vec2 p,float middle,float y,int row,float scale,int style) {
    return text(c,p,vec2(floor(middle-float(rowLength(row))*4.*scale),y),row,scale,style);
}
// A sunken panel with a bevelled rim.
vec3 panel(vec3 c,vec2 p,vec2 origin,vec2 size) {
    if(!rect(p,origin,size))return c;
    vec2 q=p-origin;
    vec3 fill=mix(c,vec3(.035,.03,.027),.88);
    if(q.y<1.||q.x<1.)return vec3(.30,.24,.17);
    if(q.y>=size.y-1.||q.x>=size.x-1.)return vec3(.012,.01,.009);
    return fill;
}
// ---- The weapons the player has, along the top: the key of each, its picture and its rounds ----
bool armDot(int weapon,ivec2 g) {
    if(g.x<0||g.y<0||g.x>15||g.y>7)return false;
    uint rows=arms[weapon][g.y/2];
    return ((rows>>uint((g.y%2==0?16:0)+15-g.x))&1u)!=0u;
}
const vec2 arsenalSlot=vec2(56.,36.);
vec3 arsenal(vec3 c,vec2 p,float middle) {
    const vec2 slot=arsenalSlot;
    vec2 origin=vec2(middle-slot.x*float(kWeapons)*.5,8.);
    if(!rect(p,origin,vec2(slot.x*float(kWeapons),slot.y)))return c;
    int i=int((p.x-origin.x)/slot.x);
    uint state=hud.arsenal[i/4][i%4];
    if(state==0u)return c;
    vec2 corner=origin+vec2(slot.x*float(i)+1.,0.);
    c=panel(c,p,corner,slot-vec2(2.,0.));
    vec2 q=p-corner;
    // The weapon in hand is framed in gold.
    if(state==3u&&(q.x<2.||q.y<2.||q.x>=slot.x-4.||q.y>=slot.y-2.))return vec3(1.,.74,.3);
    ivec2 g=ivec2(floor((q-vec2(17.,5.))/2.));
    if(armDot(i,g)) {
        vec3 metal=state==1u?vec3(.30):state==3u?vec3(1.,.80,.42):vec3(.78,.84,.86);
        metal*=1.-.45*float(g.y)/7.;
        if(!armDot(i,g+ivec2(0,-1)))metal=mix(metal,vec3(1.),.3);
        return metal;
    }
    if(armDot(i,g+ivec2(0,-1))||armDot(i,g+ivec2(-1,0))||armDot(i,g+ivec2(1,0))||armDot(i,g+ivec2(0,1)))return vec3(.016,.012,.01);
    c=text(c,p,corner+vec2(4.,4.),int(kKeyRow)+i,1.,state==1u?5:2);
    return text(c,p,corner+vec2(floor(slot.x*.5-1.)-float(rowLength(int(kRoundsRow)+i))*4.,25.),int(kRoundsRow)+i,1.,state==1u?5:state==3u?1:4);
}
float segDist(vec2 p,vec2 a,vec2 b){vec2 d=b-a;return length(p-a-d*clamp(dot(p-a,d)/max(.001,dot(d,d)),0.,1.));}

// ---- The map: the sectors as blocks seen from above the south-east, two dots across for one down ----
// Height at which the view ray through the map point `ground` (metres from the middle of the base, on the
// floor) enters the block from x0,z0 to x1,z1 that is `top` high, or -1; `face` is 0 for its top, 1 for its
// east side and 2 for its south side. The ray climbs towards +X +Z by `lean` metres per metre of height.
vec2 blockHit(vec2 ground,vec4 block,float top,float lean) {
    float east=(block.z-ground.x)/lean,south=(block.w-ground.y)/lean;
    float enter=min(top,min(east,south));
    float leave=max(0.,max((block.x-ground.x)/lean,(block.y-ground.y)/lean));
    if(enter<=leave)return vec2(-1.,0.);
    return vec2(enter,enter==top?0.:enter==east?1.:2.);
}
bool inRect(vec2 p,vec4 rect) {
    return all(greaterThanEqual(p,rect.xy)) && all(lessThanEqual(p,rect.zw));
}
bool inRoom(vec2 p,vec4 hall,vec4 bay) { return inRect(p,hall)||inRect(p,bay); }

vec3 isoMap(vec3 c,vec2 p,vec2 res) {
    bool overview=(frame.state.x&8u)!=0u;
    vec2 extent=overview?res*vec2(.45,.40):vec2(120.,76.);
    vec2 middle=overview?res*.5:vec2(extent.x+12.,res.y-extent.y-12.);
    c=mix(c,panel(c,p,middle-extent,extent*2.),overview?.89:.60);
    vec2 q=p-middle;
    if(abs(q.x)>extent.x-2.||abs(q.y)>extent.y-2.)return c;
    float across=hud.map.z*(overview?min(extent.x-12.,2.*(extent.y-14.)):1.);
    float down=across*.5,rise=across*.62; // pixels per metre: along the screen, down it, and up
    float lean=rise/(2.*down);
    q.y-=hud.map.w*rise;
    // The point of the floor that this pixel shows.
    vec2 ground=vec2(q.x/across+q.y/down,q.y/down-q.x/across)*.5;
    float nearest=-1.;
    vec3 ink=vec3(0.);
    float cover=0.;
    for(uint j=0u;j<hud.counts.x;j++) {
        vec4 block=hud.nodes[j]-vec4(hud.map.x,hud.map.y,hud.map.x,hud.map.y);
        float seen=hud.visits[j].x,top=hud.visits[j].y;
        vec2 hit=blockHit(ground,block,top,lean);
        bool compound=hud.visits[j].z>.5;
        vec4 bay=hud.bays[j]-hud.map.xyxy;
        if(compound) {
            vec2 second=blockHit(ground,bay,top,lean);
            if(second.x>hit.x)hit=second;
        }
        if(hit.x<=nearest)continue;
        vec2 at=ground+vec2(lean*hit.x);
        vec3 metal=seen>1.5?vec3(.98,.80,.42):seen>.5?vec3(.16,.62,.50):vec3(.36,.48,.54);
        float edge=min(min(at.x-block.x,block.z-at.x),min(at.y-block.y,block.w-at.y));
        float line=1.2/across;
        if(compound && hit.y<.5) {
            // A join is interior on both sides, so it contributes no line to the top face.
            vec2 dx=vec2(line,0.),dz=vec2(0.,line);
            bool inside=inRoom(at+dx,block,bay)&&inRoom(at-dx,block,bay)&&
                        inRoom(at+dz,block,bay)&&inRoom(at-dz,block,bay);
            edge=inside?2.*line:0.;
        }
        nearest=hit.x;
        if(hit.y<.5) {ink=edge<line?metal*1.25:metal*(seen>.5?.62:.4);cover=edge<line?.91:(seen>1.5?.46:seen>.5?.27:.16);}
        else {
            bool rim=hit.x>top-line*1.6||hit.x<line*1.6;
            ink=metal*(hit.y<1.5?.40:.26)*(rim?1.5:1.);cover=rim?.82:seen>.5?.35:.13;
        }
    }
    c=mix(c,ink,cover);
    for(uint i=0u;i<hud.counts.y;i++) {
        vec4 door=hud.links[i];
        vec2 o=door.xy-hud.map.xy;
        float height=floor(door.w*.5);
        vec2 mid=vec2((o.x-o.y)*across,(o.x+o.y)*down-height*rise);
        vec2 axis=normalize(vec2(mod(door.w,2.)>.5?1.:-1.,.5));
        float span=clamp(2.12*across,1.,4.);
        float distance=segDist(q,mid-axis*span,mid+axis*span);
        if(distance<1.4)c=vec3(.055,.065,.07);
        if(distance<.85)c=door.z>1.5?vec3(1.,.23,.12):door.z>.5?vec3(.48,1.,.75):vec3(1.,.68,.22);
    }
    for(int i=0;i<4;i++)if(hud.guards[i].w>0.){
        vec2 at=hud.guards[i].xy-hud.map.xy;
        vec2 d=abs(q-vec2((at.x-at.y)*across,(at.x+at.y)*down-hud.guards[i].z*rise));
        if(d.x+d.y<3.1)c=hud.guards[i].w>1.5?vec3(.14,1.,.85):vec3(.98,.26,.17);
    }
    // The player: a white pin over the sector he is in, with a tick along his heading.
    vec2 me=vec2(hud.navigation.x-hud.map.x,hud.navigation.y-hud.map.y);
    vec2 pin=vec2((me.x-me.y)*across,(me.x+me.y)*down-hud.map.w*rise);
    vec2 heading=vec2(hud.navigation.z-hud.navigation.w,(hud.navigation.z+hud.navigation.w)*.5);
    heading=heading/max(.0001,length(heading));
    if(length(q-pin)<2.6||segDist(q,pin,pin+heading*8.)<1.1)c=vec3(1.);
    else if(length(q-pin)<3.8||segDist(q,pin,pin+heading*8.)<2.1)c=vec3(.03);
    return c;
}

vec3 overlay(vec3 c,vec2 pixel,vec2 size) {
    vec2 centre=pixel/size-.5;
    float scale=min(max(1.,floor(size.y/500.))*max(.75,hud.uiScale),min(size.x/480.,size.y/320.));
    vec2 p=pixel/scale,res=size/scale;
    float middle=floor(res.x*.5);
    if((frame.state.x&2048u)!=0u){
        float luminance=dot(c,vec3(.3,.6,.1));
        c=mix(c,vec3(.12,.95,.56)*sqrt(max(luminance,0.)),.66);
        if((frame.state.x&4096u)!=0u)c+=vec3(.45,.02,.08)*smoothstep(.1,.55,length(centre));
    }
    float hurt=frame.effects.w;
    if(hurt>0. && (frame.state.x&128u)==0u) {
        vec2 hdir=vec2(hud.cameraFx.x,hud.cameraFx.y);
        float hlen=length(hdir);
        if(hlen>.1) {
            hdir/=hlen;
            vec2 edgeDir=centre/max(.001,length(centre));
            float align=clamp(dot(edgeDir,hdir)*.5+.5,0.,1.);
            float rim=min(1.,3.0*dot(centre,centre))*(.12+1.25*pow(align,3.));
            c=mix(c,vec3(.82,.03,.02),hurt*min(1.,rim));
            vec2 rel=p-floor(res*.5);
            float r=length(rel);
            if(r>54. && r<74.) {
                float ca=dot(rel/r,hdir);
                float arc=smoothstep(.80,.97,ca)*(1.-abs(r-62.)/8.);
                float tip=smoothstep(.965,.998,ca)*smoothstep(74.,62.,r)*step(60.,r);
                float mark=clamp(max(arc*.85,tip),0.,1.);
                if(mark>0.) {
                    c=mix(c,vec3(.02,.005,.005),hurt*mark*.45);
                    c=mix(c,vec3(1.,.18,.10),hurt*mark*.82);
                }
            }
        } else {
            c=mix(c,vec3(.75,.03,.02),hurt*min(1.,2.6*dot(centre,centre)+.12));
        }
    }
    float fade=hud.screen.x,mode=hud.screen.y;

    // ---- The menu, settings and the page about the game, over the darkened base ----
    if(mode>.5) {
        c=mix(c*(mode>3.5?.34:.42),vec3(.05,.012,.008),mode>3.5?.54:.42)*(1.-.9*dot(centre,centre));
        // Fit the whole page, including selection markers and the footer, in the viewport.
        int rows=int(hud.screen.w),chosen=int(hud.screen.z);
        bool settings=mode>3.5,selectable=mode<1.5||settings;
        float unit=min(1.,min(res.y/540.,res.x/760.));
        float titleScale=min(settings?5.:8.,floor(8.*unit));
        titleScale=max(min(1.,8.*unit),titleScale);
        float top=floor(res.y*(settings?.045:.075));
        c=centred(c,p,middle,top,int(kTitleRow),titleScale,1);
        float heading=top+8.*titleScale+7.*unit;
        float info=min(2.,2.*unit);
        c=centred(c,p,middle,heading,int(kSectorRow),info,2);
        float rule=heading+11.*info;
        if(rect(p,vec2(middle-170.*unit,rule),vec2(340.*unit,max(1.,2.*unit))))c=vec3(.47,.23,.07);
        float first=rule+(settings?9.:17.)*unit;
        float footer=res.y-25.*unit;
        if(hud.showPreview!=0u){
            vec2 box=vec2(224.,126.)*unit, origin=vec2(middle-box.x*.5,first);
            vec2 uv=(p-origin)/box;
            if(rect(p,origin-vec2(2.),box+vec2(4.)))c=vec3(.58,.29,.12);
            if(all(greaterThanEqual(uv,vec2(0.))) && all(lessThan(uv,vec2(1.)))){
                ivec2 texel=ivec2(uv*vec2(80.,45.));
                c=unpackUnorm4x8(hud.preview[texel.y*80+texel.x]).rgb;
            }
            first+=box.y+10.*unit;
        }
        float space=footer-first-10.*unit;
        float stepY=min((mode<1.5?45.:settings?23.:28.)*unit,space/max(float(rows),1.));
        float longest=1.;
        for(int i=0;i<rows;i++)longest=max(longest,float(rowLength(int(kMenuRow)+i)));
        float font=min(mode<1.5?4.:2.,min(stepY/10.,(res.x-64.*unit)/(8.*longest)));
        if(font>=1.)font=floor(font);
        first+=max(0.,space-stepY*float(rows))*.32+(stepY-7.*font)*.5;
        for(int i=0;i<rows;i++) {
            float y=floor(first+stepY*float(i));
            bool highlighted=selectable&&i==chosen;
            if(highlighted) {
                float reach=float(rowLength(int(kMenuRow)+i))*4.*font+6.*font;
                vec2 d=abs(vec2(abs(p.x-middle)-reach,p.y-y-3.5*font));
                if(d.x+d.y<2.1*font)c=d.x+d.y<1.45*font?vec3(1.,.40,.22):vec3(.016,.012,.01);
                if(settings&&rect(p,vec2(middle-284.*unit,y-font),vec2(568.*unit,9.*font)))
                    c=mix(c,vec3(.24,.09,.04),.52);
            }
            int style=highlighted?0:mode<1.5?4:(!selectable&&i==0)||(settings&&i>=rows-2)?1:2;
            c=centred(c,p,middle,y,int(kMenuRow)+i,font,style);
        }
        return centred(c,p,middle,footer,int(kPromptRow),min(1.5,min(unit*1.35,(res.x-16.)/(8.*max(1.,float(rowLength(int(kPromptRow))))))),4);
    }
    // ---- The end of the level, or of the player: the picture goes dark (red, if he has died) and the
    // result is written across it ----
    if(fade>0.) {
        bool dead=hud.counts.w!=0u;
        c=mix(c,dead?vec3(.09,0.,0.):vec3(0.),fade);
        if(fade>.6) {
            vec3 lit=centred(c,p,middle,floor(res.y*.32),int(kBannerRow),6.,dead?0:1);
            lit=centred(lit,p,middle,floor(res.y*.32)+78.,int(kSummaryRow),2.,2);
            lit=centred(lit,p,middle,floor(res.y*.32)+124.,int(kPromptRow),1.,4);
            c=mix(c,lit,(fade-.6)/.4);
        }
        return c;
    }
    if((frame.state.x&4u)!=0u)return c;
    if((frame.state.x&128u)!=0u) {
        c=text(c,p,vec2(14.,12.),int(kTitleRow),2.,1);
        c=text(c,p,vec2(15.,32.),int(kSectorRow),1.,3);
        c=text(c,p,vec2(res.x-14.-float(rowLength(int(kModeRow)))*8.,12.),int(kModeRow),1.,3);
        c=centred(c,p,middle,52.,int(kMessageRow),2.,1);
        c=centred(c,p,middle,res.y-30.,int(kHintRow),1.,2);
        c=centred(c,p,middle,res.y-16.,int(kPromptRow),1.,4);
        vec2 fd=abs(p-floor(res*.5));
        if((fd.x>=8.&&fd.x<=13.&&abs(fd.y-8.)<.6)||(fd.y>=8.&&fd.y<=13.&&abs(fd.x-8.)<.6))
            c=mix(c,vec3(1.,.80,.42),.65);
        return c;
    }

    c=isoMap(c,p,res);
    if(hud.guards[0].w>1.5) {
        vec2 delta=hud.guards[0].xy-hud.navigation.xy;
        vec2 facing=normalize(hud.navigation.zw);
        vec2 basis=vec2(dot(delta,vec2(-facing.y,facing.x)), -dot(delta,facing));
        vec2 dir=basis/max(.001,length(basis));
        vec2 q=p-res*.5;
        float along=dot(q,dir),side=abs(dot(q,vec2(dir.y,-dir.x)));
        if(side<7. && abs(along+side-49.)<2.) c=vec3(.14,1.,.85);
    }
    // Keep the title clear of the first inventory slot on narrow displays.
    float titleSpace=middle-arsenalSlot.x*float(kWeapons)*.5-14.;
    float titleWidth=8.*max(1.,float(rowLength(int(kTitleRow))));
    float gameTitleScale=min(3.,floor(titleSpace/titleWidth));
    if(gameTitleScale>=1.)
        c=text(c,p,vec2(14.,12.),int(kTitleRow),gameTitleScale,1);
    c=text(c,p,vec2(15.,42.),int(kSectorRow),1.,3);
    c=text(c,p,vec2(res.x-14.-float(rowLength(int(kModeRow)))*8.,12.),int(kModeRow),1.,3);
    c=text(c,p,vec2(res.x-14.-float(rowLength(int(kHintRow)))*8.,res.y-20.),int(kHintRow),1.,4);

    // ---- Status bar: health, armour, and the ammunition of the weapon in hand ----
    vec2 bar=vec2(middle-196.,res.y-58.);
    c=panel(c,p,bar,vec2(392.,48.));
    for(int i=0;i<3;i++) {
        vec2 field=bar+vec2(8.+128.*float(i),5.);
        if(i>0&&rect(p,field-vec2(5.,1.),vec2(1.,40.)))c=vec3(.30,.24,.17);
        c=text(c,p,field,int(kHealthLabel)+i,1.,4);
        c=text(c,p,field+vec2(0.,13.),int(kHealthRow)+i,3.,i==0?0:i==1?2:1);
    }
    c=centred(c,p,middle,bar.y-13.,int(kWeaponRow),1.,4);
    c=arsenal(c,p,middle);
    c=centred(c,p,middle,56.,int(kMessageRow),2.,1);
    if((frame.state.x&2u)!=0u) {
        vec2 o=vec2(14.,62.);
        c=panel(c,p,o-vec2(6.,6.),vec2(330.,float(kHelpRows)*13.+16.));
        for(int i=0;i<int(kHelpRows);i++)c=text(c,p,o+vec2(0.,13.*float(i)+(i>0?4.:0.)),int(kHelpRow)+i,1.,i==0?1:2);
    }
    // Crosshair: four ticks, a centre dot, or off.
    uint sight=frame.state.z;
    vec2 d=abs(p-floor(res*.5));
    if(sight==0u) {
        if((d.x<1.&&d.y>2.&&d.y<7.)||(d.y<1.&&d.x>2.&&d.x<7.))c=mix(c,vec3(.88,.91,.84),.85);
    } else if(sight==1u) {
        if(d.x<1.5&&d.y<1.5)c=mix(c,vec3(.92,.95,.88),.9);
        else if(d.x<2.5&&d.y<2.5)c=mix(c,vec3(.02),.65);
    }
    return c;
}
