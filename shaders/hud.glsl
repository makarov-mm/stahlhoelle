// The overlay: plan of the base, a few lines of text from the game and the crosshair.
#include "lettering.h"
bool rect(vec2 p,vec2 origin,vec2 size) { vec2 q=p-origin;return all(greaterThanEqual(q,vec2(0)))&&all(lessThan(q,size)); }
// Coverage of row `row` of the HUD text at `q`, in dots of `scale` pixels from the top left of the row.
float lettering(vec2 q,int row,float scale) {
    ivec2 g=ivec2(floor(q/scale));
    if(g.x<0||g.y<0||g.y>6||g.x>=int(kTextRowWords)*24||g.x%6>=5)return 0.;
    int j=g.x/6;
    uint ch=hud.text[row*int(kTextRowWords)+j/4][j%4];
    if(ch<32u||ch>=32u+uint(glyphs.length()))return 0.;
    uvec2 bits=glyphs[ch-32u];
    return float((bits[g.y/4]>>uint((g.y%4)*5+4-g.x%6))&1u);
}
// One row of text with a drop shadow.
void text(inout vec3 c,vec2 p,vec2 origin,int row,float scale,vec3 ink){
    c=mix(c,vec3(.025,.037,.035),lettering(p-origin-vec2(0,1),row,scale)*.85);
    c=mix(c,ink,lettering(p-origin,row,scale));
}
float segDist(vec2 p,vec2 a,vec2 b){vec2 d=b-a;return length(p-a-d*clamp(dot(p-a,d)/max(.001,dot(d,d)),0.,1.));}
// North is up. Sectors that have not been entered yet are drawn as outlines only.
void localMap(inout vec3 c,vec2 p,vec2 res){
    vec2 q=p-vec2(116,res.y-77.);
    if(abs(q.x)>100.||abs(q.y)>61.)return;
    c=mix(c,vec3(.015,.044,.054),.85);
    for(uint j=0u;j<hud.counts.x;j++){
        vec4 node=hud.nodes[j];
        vec2 d=abs(q-node.xy)-node.zw;
        float edge=max(d.x,d.y),seen=hud.visits[j].x;
        if(edge>0.)continue;
        vec3 ink=seen>1.5?vec3(.98,.81,.46):seen>.5?vec3(.22,.85,.66):vec3(.29,.43,.49);
        if(edge>-1.)c=ink;
        else if(seen>.5)c=mix(c,ink,.32);
    }
    for(uint i=0u;i<hud.counts.y;i++){
        vec4 door=hud.links[i];vec2 d=abs(q-door.xy);
        if(max(d.x,d.y)<2.)c=door.z>.5?vec3(.56,1.,.83):vec3(1.,.64,.27);
    }
    vec2 m=hud.navigation.xy,h=normalize(hud.navigation.zw+vec2(.00001));
    if(length(q-m)<2.2||segDist(q,m,m+h*6.)<1.)c=vec3(1.);
}
vec3 overlay(vec3 c,vec2 pixel,vec2 size) {
    // A hit reddens the edges of the picture.
    vec2 centred=pixel/size-.5;
    c=mix(c,vec3(.75,.03,.02),frame.effects.w*min(1.,2.6*dot(centred,centred)+.12));
    if((frame.state.x&4u)!=0u)return c;
    float scale=max(1.,floor(size.y/650.));
    vec2 p=pixel/scale,res=size/scale;
    const vec3 paper=vec3(.88,.91,.84),aqua=vec3(.38,.91,.82);
    localMap(c,p,res);
    text(c,p,vec2(22,19),0,2.,paper);       // title
    text(c,p,vec2(22,40),1,1.,aqua);        // sector
    text(c,p,vec2(res.x-83.,22),2,1.,aqua); // renderer
    text(c,p,res-vec2(91,22),3,1.,paper);   // hint
    text(c,p,vec2(floor(res.x*.5)-204.,res.y-34.),int(kStatusRow),2.,paper);
    // The notice and the banner are centred on their length.
    float notice=float(hud.counts.w&255u),banner=float((hud.counts.w>>8)&255u);
    text(c,p,vec2(floor(res.x*.5-notice*3.),64),int(kMessageRow),1.,vec3(1.,.82,.45));
    text(c,p,vec2(floor(res.x*.5-banner*9.),floor(res.y*.36)),int(kBannerRow),3.,paper);
    if((frame.state.x&2u)!=0u) {
        vec2 o=vec2(22,75);
        if(rect(p,o-vec2(8,8),vec2(244,149)))c=mix(c,vec3(.04,.065,.065),.93);
        text(c,p,o,4,1.,aqua);
        for(int i=1;i<8;i++)text(c,p,o+vec2(0,3+17*i),4+i,1.,paper);
    }
    // Crosshair: four ticks around a clear centre.
    vec2 d=abs(p-floor(res*.5));
    if((d.x<1.&&d.y>2.&&d.y<7.)||(d.y<1.&&d.x>2.&&d.x<7.))c=mix(c,paper,.85);
    return c;
}
