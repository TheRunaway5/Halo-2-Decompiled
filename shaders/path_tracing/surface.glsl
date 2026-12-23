#ifndef H2_PATH_TRACING_SURFACE_GLSL
#define H2_PATH_TRACING_SURFACE_GLSL
// Fixed source-qualified unlit material expressions. The CPU admits complete
// native control/vertex identities; these records contain data, not programs.
layout(set=0,binding=0) uniform sampler2D traceSurfaceTexture0;
layout(set=0,binding=1) uniform sampler2D traceSurfaceTexture1;
layout(set=0,binding=2) uniform sampler2D traceSurfaceTexture2;
layout(set=0,binding=3) uniform sampler2D traceSurfaceTexture3;
layout(set=0,binding=4,std140) uniform TraceSurfaceSource {
    layout(offset=0) uvec4 program[15];
    layout(offset=240) vec4 ambientBumpBase;
    layout(offset=256) vec4 ambientBumpDetail;
    // Material transforms[2] and flags (x: static lightmap pass, w: native
    // vertex kernel); forward diffuse colour (the texture pass's v0).
    layout(offset=272) vec4 bumpTransform;
    layout(offset=288) uvec4 sourceFlags;
    layout(offset=304) vec4 forwardTransforms[8];
    layout(offset=432) vec4 sourceDiffuseColor;
    // Dedicated PT descriptor copies borrow the native specular constant
    // lane. Native/sky/environment descriptors retain their source values.
    layout(offset=448) vec4 primaryAmbient;
} traceSurfaceSource;
const uint traceSurfaceFlag=64u,traceSurfaceMagic=0x53525448u,traceSurfaceWords=52u;
// ModelFinish in heretic_material.hpp. Faces share the skin lighting
// profile, with independent roughness from the base image.
const uint traceCinematicPbrFlag=1u<<29,traceHumanFace=7u;
bool traceFace(TraceMaterial material) {
    return (material.texture.w&traceCinematicPbrFlag)!=0u && material.glancingTint.w==float(traceHumanFace);
}
const uint traceSurfaceDynamicOneChangeColor=12u,traceSurfaceTextureHonorGuard=13u;
const uint traceSurfaceTextureAlphaTest=14u,traceSurfaceDynamicBumpCutout=15u,traceSurfaceDefaultBumpCutout=16u;
bool traceBumpGlossCutout(uint family) {
    return family==traceSurfaceDynamicBumpCutout || family==traceSurfaceDefaultBumpCutout;
}
bool traceSurfaceBumpCoverage(uint family) {
    return family==4u || family==5u || traceBumpGlossCutout(family);
}
bool traceSurfaceTerrain(uint family) {return family==1u || family==7u;}
// The two paint regions (primary and trim) share T3 with the color
// combiner. The remaining area is the flexible undersuit. No RGB keying.
float traceSubstrateBlend(TraceMaterial material,uint family,vec4 first,vec4 fourth) {
    if(traceSurfaceTerrain(family))return first.a;
    if(family==9u || family==10u)return clamp(1.0-fourth.r-fourth.g,0.0,1.0);
    // On a single-substrate head this spare channel carries raw facial
    // gloss. The combiner can zero its output alpha even on oily texels.
    if(family==11u && traceFace(material))return first.a;
    return 0.0;
}
float traceDiffuseRetention(TraceMaterial material,float terrainBlend,vec3 normal,vec3 incoming) {
    if(material.detail.z==0u)return 1.0;
    // The source terrain mask selects which substrate transports the light.
    // Each substrate retains its own normal-incidence and grazing response.
    vec4 endpoints=unpackUnorm4x8(material.detail.z);
    vec2 response=mix(endpoints.xy,endpoints.zw,clamp(terrainBlend,0.0,1.0));
    return mix(response.y,response.x,clamp(dot(normal,-incoming),0.0,1.0));
}
vec4 traceSurfaceColor(uint argb) {
    return vec4(float((argb>>16u)&255u),float((argb>>8u)&255u),float(argb&255u),float(argb>>24u))/255.0;
}
bool traceSurfaceRecord(TraceMaterial material,out uint record) {
    uint pointer=floatBitsToUint(material.base.w);record=pointer-1u;
    uint length=uint(tracePixels.length());
    return pointer!=0u && record<length && traceSurfaceWords<=length-record && tracePixels[record]==traceSurfaceMagic;
}
// Shared by color, the depth prepass and ray visibility. T0 alpha alone
// describes the surface gloss and cannot cut the gaps between teeth.
float traceTextureAlphaTest(float first,float second,float third,float fourth,float gain,float hole) {
    return max(third,0.0)*max(fourth,0.0)>=.5?
        clamp(max(first,0.0)*gain*max(second,0.0),0.0,1.0):hole;
}
float traceBumpGlossAlpha(uint family,float first,float second,float third,float gain,float hole) {
    float gloss=max(first,0.0);
    if(family==traceSurfaceDefaultBumpCutout)gloss=clamp(gloss*max(second,0.0),0.0,1.0);
    return third>=.5?clamp(gloss*gain,0.0,1.0):hole;
}
vec4 traceSurfaceEvaluate(uint family,vec4 first,vec4 second,vec4 third,vec4 fourth,
                           vec4 color13,vec4 color21,vec4 color43,vec4 color44) {
    if(family==traceSurfaceDynamicOneChangeColor)
        return vec4(clamp(first.rgb*mix(vec3(1),color13.rgb,clamp(second.rgb,0.0,1.0)),0.0,1.0),first.a);
    if(family==11u)return vec4(clamp(2.0*max(first.rgb,vec3(0))*max(second.rgb,vec3(0)),0.0,1.0),
        clamp(2.0*color13.a*max(first.a,0.0)*max(second.a,0.0),0.0,1.0));
    if(traceBumpGlossCutout(family))
        return vec4(clamp(2.0*max(first.rgb,vec3(0))*max(second.rgb,vec3(0)),0.0,1.0),
            traceBumpGlossAlpha(family,first.a,second.a,third.a,color13.a,color21.a));
    if(family==traceSurfaceTextureAlphaTest)
        return vec4(clamp(2.0*max(first.rgb,vec3(0))*max(second.rgb,vec3(0)),0.0,1.0),
            traceTextureAlphaTest(first.a,second.a,third.a,fourth.a,color13.a,color21.a));
    if(family==traceSurfaceTextureHonorGuard) {
        vec3 base=clamp(2.0*max(first.rgb,vec3(0))*max(second.rgb,vec3(0)),0.0,1.0);
        vec3 darkening=clamp(max(third.rgb,vec3(0))*clamp(max(fourth.rgb,vec3(0))*color13.a,0.0,1.0),0.0,1.0);
        return vec4(base*(1.0-darkening),clamp(max(first.a,0.0)*max(second.a,0.0),0.0,1.0));
    }
    if(family>=8u && family<=10u) {
        vec3 base=clamp(2.0*max(first.rgb,vec3(0))*max(second.rgb,vec3(0)),0.0,1.0);
        vec3 tint=color13.rgb;
        if(family>=9u) {
            vec4 mask=clamp(fourth,0.0,1.0);
            tint=mix(vec3(1),color13.rgb,mask.r)*mix(vec3(1),color21.rgb,mask.g);
            if(family==10u)tint*=mix(vec3(1),color43.rgb,mask.b)*mix(vec3(1),color44.rgb,mask.a);
        }
        return vec4(clamp(base*tint,0.0,1.0),clamp(max(first.a,0.0)*max(second.a,0.0),0.0,1.0));
    }
    if(traceSurfaceTerrain(family)) {
        float mask=clamp(first.a,0.0,1.0);
        vec3 blend=(1.0-mask)*max(second.rgb,vec3(0))+mask*max(third.rgb,vec3(0));
        vec3 base=clamp(2.0*max(first.rgb,vec3(0))*blend,0.0,1.0);
        vec3 detail=family==1u?clamp(2.0*base*max(fourth.rgb,vec3(0)),0.0,1.0):base;
        return vec4(clamp(detail*color43.rgb+color44.rgb,0.0,1.0),
                    clamp((1.0-mask)*max(second.a,0.0)+mask*max(third.a,0.0),0.0,1.0));
    }
    if(family==6u)return vec4(clamp(2.0*max(first.rgb,vec3(0))*max(second.rgb,vec3(0)),0.0,1.0),first.a);
    // Native no-bump foliage writes a binary alpha through its final mux.
    // Its source LESS comparison is applied to this output, never raw T0.a.
    float opaque=family==3u?color21.a:color13.a;
    float transparent=family==3u?color13.a:color21.a;
    return vec4(clamp(2.0*max(first.rgb,vec3(0))*max(second.rgb,vec3(0)),0.0,1.0),
                (traceSurfaceBumpCoverage(family)?third.a:first.a)>=.5?opaque:transparent);
}
bool traceSurfaceKill(uint record,uint stage,float alpha) {
    return (tracePixels[record+12u+stage*10u+9u]&4u)!=0u && alpha==0.0;
}
vec4 traceSurfaceSample(uint record,uint stage,vec2 rawUV);
#ifndef H2_PATH_TRACING_COMPUTE
vec4 tracePrimaryThird(TraceMaterial material,uint record,uint family,vec2 rawUV,vec2 coordinates) {
    // A dynamic Honor Guard binds its lighting pass's bump at T2. Fetch
    // the displaced darkening map from the same owner as secondary hits.
    if(family==traceSurfaceTextureHonorGuard && (material.texture.w&4096u)!=0u &&
       traceSurfaceSource.primaryAmbient.w>0.0)return traceSurfaceSample(record,2u,rawUV);
    return texture(traceSurfaceTexture2,coordinates);
}
vec2 tracePrimaryBaseUV(vec2 rawUV) {
    return rawUV*traceSurfaceSource.forwardTransforms[0].xy+traceSurfaceSource.forwardTransforms[0].zw;
}
#ifndef H2_PATH_TRACING_LIGHTING_WRITE
// The original 128/256 face atlases are strongly magnified in dialogue.
// Recover local luminance contrast on the base map before the independent
// fine detail pass. Fade out by one texel per pixel so distant heads keep
// the original mip filtering. Never sharpen coverage or the lighting.
vec3 traceFaceBase(vec2 uv,vec3 base) {
    vec2 size=vec2(textureSize(traceSurfaceTexture0,0));
    float footprint=max(length(dFdx(uv)*size),length(dFdy(uv)*size));
    float weight=1.0-smoothstep(.45,1.0,footprint);
    if(weight<=0.0)return base;
    vec2 du=vec2(1.25/size.x,0),dv=vec2(0,1.25/size.y);
    vec3 average=.25*(textureLod(traceSurfaceTexture0,uv-du,0).rgb+
                      textureLod(traceSurfaceTexture0,uv+du,0).rgb+
                      textureLod(traceSurfaceTexture0,uv-dv,0).rgb+
                      textureLod(traceSurfaceTexture0,uv+dv,0).rgb);
    const vec3 luma=vec3(.25,.5,.25);
    float luminance=dot(base,luma);
    // Bound both absolute and relative changes at high-contrast atlas
    // edges. A single scale keeps the original hue.
    float contrast=clamp(luminance-dot(average,luma),-.035,.035);
    float gain=clamp(contrast/max(luminance,.08),-.14,.14);
    return clamp(base*(1.0+weight*gain),0.0,1.0);
}
#endif
bool tracePrimarySurface(TraceMaterial material,vec2 rawUV,out vec4 sourceColor,out float terrainBlend) {
    terrainBlend=0.0;
    if((material.texture.w&traceSurfaceFlag)==0u) {
        sourceColor=texture(traceSurfaceTexture0,rawUV*material.transform.xy+material.transform.zw);return true;
    }
    uint record;if(!traceSurfaceRecord(material,record))return false;
    uint family=tracePixels[record+1u];if(family<1u || family>traceSurfaceDefaultBumpCutout)return false;
    vec2 base=tracePrimaryBaseUV(rawUV);
    vec4 first=texture(traceSurfaceTexture0,base);
    vec4 second=texture(traceSurfaceTexture1,base*traceSurfaceSource.forwardTransforms[1].xy+
                        traceSurfaceSource.forwardTransforms[1].zw);
#ifndef H2_PATH_TRACING_LIGHTING_WRITE
    if(traceFace(material))first.rgb=traceFaceBase(base,first.rgb);
#endif
    if(traceSurfaceKill(record,0u,first.a) || traceSurfaceKill(record,1u,second.a))return false;
    vec4 third=vec4(0),fourth=vec4(0);
    if(family==1u || family==7u || traceSurfaceBumpCoverage(family) ||
       family==traceSurfaceTextureHonorGuard || family==traceSurfaceTextureAlphaTest) {
        vec2 coordinates=base*traceSurfaceSource.forwardTransforms[2].xy;
        if(traceSurfaceBumpCoverage(family))coordinates+=traceSurfaceSource.forwardTransforms[2].zw;
        third=tracePrimaryThird(material,record,family,rawUV,coordinates);
        if(traceSurfaceKill(record,2u,third.a))return false;
    }
    if(family==1u || family==9u || family==10u ||
       family==traceSurfaceTextureHonorGuard || family==traceSurfaceTextureAlphaTest) {
        fourth=texture(traceSurfaceTexture3,base*traceSurfaceSource.forwardTransforms[2].zw);
        if(traceSurfaceKill(record,3u,fourth.a))return false;
    }
    terrainBlend=traceSubstrateBlend(material,family,first,fourth);
    // Literal dynamic source colors; families4/5 retain qualified coverage,
    // with the baked-light-dependent output alpha represented by its bounds.
    vec4 color0=traceSurfaceColor(traceSurfaceSource.program[3].y);
    vec4 color1=traceSurfaceColor(traceSurfaceSource.program[5].y);
    if(family==4u)color1=traceSurfaceColor(traceSurfaceSource.program[5].z);
    if(family==5u) {
        color0=traceSurfaceColor(traceSurfaceSource.program[3].w);
        color1=traceSurfaceColor(traceSurfaceSource.program[4].y);
    }
    if(family>=8u) {
        color0=traceSurfaceColor(family==11u?traceSurfaceSource.program[6].x:
            family==8u?traceSurfaceSource.program[10].w:traceSurfaceSource.program[2].w);
        // The completed material record has selected the live or default
        // tint word. Native descriptor copies omit the control words.
        if(family==traceSurfaceDynamicOneChangeColor || family==traceSurfaceTextureHonorGuard)
            color0=traceSurfaceColor(tracePixels[record+3u]);
        color1=traceSurfaceColor(traceSurfaceSource.program[3].x);
        if(family==traceSurfaceTextureAlphaTest || traceBumpGlossCutout(family)) {
            color0=traceSurfaceColor(tracePixels[record+3u]);
            color1=traceSurfaceColor(tracePixels[record+4u]);
        }
        sourceColor=traceSurfaceEvaluate(family,first,second,third,fourth,color0,color1,
            traceSurfaceColor(traceSurfaceSource.program[3].y),traceSurfaceColor(traceSurfaceSource.program[3].z));
        return true;
    }
    sourceColor=traceSurfaceEvaluate(family,first,second,third,fourth,color0,color1,
        traceSurfaceColor(traceSurfaceSource.program[10].w),traceSurfaceColor(traceSurfaceSource.program[11].x));
    return true;
}
#endif
int traceSurfaceAddress(int value,int extent,uint mode) {
    if(mode==3u)return clamp(value,0,extent-1);
    if(mode==4u)return value<0 || value>=extent?-1:value;
    if(mode==5u)return min(value<0?-value-1:value,extent-1);
    int period=extent*(mode==2u?2:1),at=value%period;if(at<0)at+=period;
    return mode==2u && at>=extent?period-at-1:at;
}
vec4 traceSurfaceTexel(uint record,uint stage,ivec2 pixel) {
    uint at=record+12u+stage*10u,state=tracePixels[at+3u];
    ivec2 extent=ivec2(tracePixels[at+1u],tracePixels[at+2u]);
    pixel.x=traceSurfaceAddress(pixel.x,extent.x,state&15u);
    pixel.y=traceSurfaceAddress(pixel.y,extent.y,(state>>4u)&15u);
    if(any(lessThan(pixel,ivec2(0))))return traceSurfaceColor(tracePixels[at+8u]);
    return unpackUnorm4x8(tracePixels[record+tracePixels[at]+uint(pixel.y)*uint(extent.x)+uint(pixel.x)]);
}
vec4 traceSurfaceSample(uint record,uint stage,vec2 rawUV) {
    vec2 base=rawUV*vec2(uintBitsToFloat(tracePixels[record+8u]),uintBitsToFloat(tracePixels[record+9u]))+
        vec2(uintBitsToFloat(tracePixels[record+10u]),uintBitsToFloat(tracePixels[record+11u]));
    uint at=record+12u+stage*10u;
    vec2 uv=base*vec2(uintBitsToFloat(tracePixels[at+4u]),uintBitsToFloat(tracePixels[at+5u]))+
        vec2(uintBitsToFloat(tracePixels[at+6u]),uintBitsToFloat(tracePixels[at+7u]));
    vec2 extent=vec2(tracePixels[at+1u],tracePixels[at+2u]);
    bool point=((tracePixels[at+3u]>>8u)&255u)==1u;
    vec2 coordinate=uv*extent-(point?vec2(0):vec2(.5)),weight=fract(coordinate);
    ivec2 pixel=ivec2(floor(coordinate));int taps=point?1:2;
    vec4 upper=vec4(0),lower=vec4(0);
    [[dont_unroll]] for(int row=0;row<taps;++row) {
        vec4 left=vec4(0),right=vec4(0);
        [[dont_unroll]] for(int column=0;column<taps;++column) {
            vec4 value=traceSurfaceTexel(record,stage,pixel+ivec2(column,row));
            if(column==0)left=value;else right=value;
        }
        vec4 value=point?left:mix(left,right,weight.x);
        if(row==0)upper=value;else lower=value;
    }
    return point?upper:mix(upper,lower,weight.y);
}
// Coverage has no material RGB or lighting evaluation. In particular a BVH
// candidate never needs the terrain's complete four-stage albedo expression.
float traceSurfaceAlphaTexel(uint record,uint stage,ivec2 pixel) {
    uint at=record+12u+stage*10u,state=tracePixels[at+3u];
    ivec2 extent=ivec2(tracePixels[at+1u],tracePixels[at+2u]);
    pixel.x=traceSurfaceAddress(pixel.x,extent.x,state&15u);
    pixel.y=traceSurfaceAddress(pixel.y,extent.y,(state>>4u)&15u);
    if(any(lessThan(pixel,ivec2(0))))return float(tracePixels[at+8u]>>24u)/255.0;
    return float(tracePixels[record+tracePixels[at]+uint(pixel.y)*uint(extent.x)+uint(pixel.x)]>>24u)/255.0;
}
float traceSurfaceAlphaSample(uint record,uint stage,vec2 rawUV) {
    vec2 base=rawUV*vec2(uintBitsToFloat(tracePixels[record+8u]),uintBitsToFloat(tracePixels[record+9u]))+
        vec2(uintBitsToFloat(tracePixels[record+10u]),uintBitsToFloat(tracePixels[record+11u]));
    uint at=record+12u+stage*10u;
    vec2 uv=base*vec2(uintBitsToFloat(tracePixels[at+4u]),uintBitsToFloat(tracePixels[at+5u]))+
        vec2(uintBitsToFloat(tracePixels[at+6u]),uintBitsToFloat(tracePixels[at+7u]));
    vec2 extent=vec2(tracePixels[at+1u],tracePixels[at+2u]);
    bool point=((tracePixels[at+3u]>>8u)&255u)==1u;
    vec2 coordinate=uv*extent-(point?vec2(0):vec2(.5)),weight=fract(coordinate);
    ivec2 pixel=ivec2(floor(coordinate));int taps=point?1:2;
    float upper=0.0,lower=0.0;
    [[dont_unroll]] for(int row=0;row<taps;++row) {
        float left=0.0,right=0.0;
        [[dont_unroll]] for(int column=0;column<taps;++column) {
            float value=traceSurfaceAlphaTexel(record,stage,pixel+ivec2(column,row));
            if(column==0)left=value;else right=value;
        }
        float value=point?left:mix(left,right,weight.x);
        if(row==0)upper=value;else lower=value;
    }
    return point?upper:mix(upper,lower,weight.y);
}
bool traceSurfaceStageKill(uint record,uint stage) {
    return (tracePixels[record+12u+stage*10u+9u]&4u)!=0u;
}
float traceSurfaceOutputAlpha(uint family,float first,float second,float third,float fourth,float color0,float color1) {
    if(traceBumpGlossCutout(family))return traceBumpGlossAlpha(family,first,second,third,color0,color1);
    if(family==traceSurfaceTextureAlphaTest)
        return traceTextureAlphaTest(first,second,third,fourth,color0,color1);
    if(family==traceSurfaceDynamicOneChangeColor)return first;
    if(family==11u)return clamp(2.0*color0*max(first,0.0)*max(second,0.0),0.0,1.0);
    if((family>=8u && family<=10u) || family==traceSurfaceTextureHonorGuard)
        return clamp(max(first,0.0)*max(second,0.0),0.0,1.0);
    if(family==1u || family==7u)return clamp((1.0-clamp(first,0.0,1.0))*max(second,0.0)+clamp(first,0.0,1.0)*max(third,0.0),0.0,1.0);
    if(family==6u)return first;
    float opaque=family==3u?color1:color0,transparent=family==3u?color0:color1;
    return (traceSurfaceBumpCoverage(family)?third:first)>=.5?opaque:transparent;
}
#ifndef H2_PATH_TRACING_COMPUTE
bool tracePrimaryCoverage(TraceMaterial material,vec2 rawUV,out float alpha) {
    if((material.texture.w&traceSurfaceFlag)==0u) {
        alpha=texture(traceSurfaceTexture0,rawUV*material.transform.xy+material.transform.zw).a;return true;
    }
    uint record;if(!traceSurfaceRecord(material,record))return false;
    uint family=tracePixels[record+1u];if(family<1u || family>traceSurfaceDefaultBumpCutout)return false;
    vec2 base=tracePrimaryBaseUV(rawUV);
    float first=1.0,second=1.0,third=1.0;
    if(family<4u || family>=6u || traceSurfaceStageKill(record,0u))first=texture(traceSurfaceTexture0,base).a;
    if(family==1u || (family>=7u && family!=traceSurfaceDynamicOneChangeColor && family!=traceSurfaceDynamicBumpCutout) ||
       traceSurfaceStageKill(record,1u))second=texture(traceSurfaceTexture1,
        base*traceSurfaceSource.forwardTransforms[1].xy+traceSurfaceSource.forwardTransforms[1].zw).a;
    bool needsThird=family==1u || family==7u || traceSurfaceBumpCoverage(family) || family==traceSurfaceTextureAlphaTest ||
        (family==traceSurfaceTextureHonorGuard && traceSurfaceStageKill(record,2u));
    if(needsThird) {
        vec2 coordinates=base*traceSurfaceSource.forwardTransforms[2].xy;
        if(traceSurfaceBumpCoverage(family))coordinates+=traceSurfaceSource.forwardTransforms[2].zw;
        third=tracePrimaryThird(material,record,family,rawUV,coordinates).a;
    }
    if(traceSurfaceKill(record,0u,first) || traceSurfaceKill(record,1u,second) ||
       (needsThird && traceSurfaceKill(record,2u,third)))return false;
    float fourth=1.0;
    if(family==traceSurfaceTextureAlphaTest ||
       ((family==1u || family==9u || family==10u || family==traceSurfaceTextureHonorGuard) &&
        traceSurfaceStageKill(record,3u))) {
        fourth=texture(traceSurfaceTexture3,base*traceSurfaceSource.forwardTransforms[2].zw).a;
        if(traceSurfaceKill(record,3u,fourth))return false;
    }
    float color0=float(traceSurfaceSource.program[3].y>>24u)/255.0;
    float color1=float(traceSurfaceSource.program[5].y>>24u)/255.0;
    if(family==11u)color0=float(traceSurfaceSource.program[6].x>>24u)/255.0;
    if(family==4u)color1=float(traceSurfaceSource.program[5].z>>24u)/255.0;
    if(family==5u) {
        color0=float(traceSurfaceSource.program[3].w>>24u)/255.0;
        color1=float(traceSurfaceSource.program[4].y>>24u)/255.0;
    }
    if(family==traceSurfaceTextureAlphaTest || traceBumpGlossCutout(family)) {
        color0=float(tracePixels[record+3u]>>24u)/255.0;
        color1=float(tracePixels[record+4u]>>24u)/255.0;
    }
    alpha=traceSurfaceOutputAlpha(family,first,second,third,fourth,color0,color1);return true;
}
#endif
bool traceAtlasCoverage(TraceMaterial material,vec2 rawUV,out float alpha) {
    if((material.texture.w&traceSurfaceFlag)==0u) {
        vec2 uv=rawUV*material.transform.xy+material.transform.zw;
        uv.x=(material.texture.w&2u)!=0u?clamp(uv.x,0.0,1.0):fract(uv.x);
        uv.y=(material.texture.w&4u)!=0u?clamp(uv.y,0.0,1.0):fract(uv.y);
        uvec2 extent=max(material.texture.yz,uvec2(1)),at=min(uvec2(uv*vec2(extent)),extent-1u);
        alpha=float(tracePixels[material.texture.x+at.y*extent.x+at.x]>>24u)/255.0;return true;
    }
    uint record;if(!traceSurfaceRecord(material,record))return false;
    uint family=tracePixels[record+1u];if(family<1u || family>traceSurfaceDefaultBumpCutout)return false;
    float first=1.0,second=1.0,third=1.0,fourth=1.0;
    [[dont_unroll]] for(uint stage=0u;stage<4u;++stage) {
        bool kill=traceSurfaceStageKill(record,stage);
        bool sourceAlpha=(((family>=8u && family<traceSurfaceDynamicOneChangeColor) ||
            family==traceSurfaceTextureHonorGuard || family==traceSurfaceDefaultBumpCutout) && stage<2u) ||
            ((family<4u || family==6u || family==traceSurfaceDynamicOneChangeColor || family==traceSurfaceDynamicBumpCutout) && stage==0u);
        bool needed=kill || family==traceSurfaceTextureAlphaTest || ((family==1u || family==7u) && stage<3u) || sourceAlpha ||
            (traceSurfaceBumpCoverage(family) && stage==2u);
        if(!needed)continue;
        float value=traceSurfaceAlphaSample(record,stage,rawUV);
        if(kill && value==0.0)return false;
        if(stage==0u)first=value;else if(stage==1u)second=value;else if(stage==2u)third=value;else fourth=value;
    }
    alpha=traceSurfaceOutputAlpha(family,first,second,third,fourth,float(tracePixels[record+3u]>>24u)/255.0,
        float(tracePixels[record+4u]>>24u)/255.0);return true;
}
bool traceAtlasSurface(TraceMaterial material,vec2 rawUV,out vec4 sourceColor,out float terrainBlend) {
    terrainBlend=0.0;
    if((material.texture.w&traceSurfaceFlag)==0u) {
        vec2 uv=rawUV*material.transform.xy+material.transform.zw;
        uv.x=(material.texture.w&2u)!=0u?clamp(uv.x,0.0,1.0):fract(uv.x);
        uv.y=(material.texture.w&4u)!=0u?clamp(uv.y,0.0,1.0):fract(uv.y);
        uvec2 extent=max(material.texture.yz,uvec2(1)),at=min(uvec2(uv*vec2(extent)),extent-1u);
        sourceColor=unpackUnorm4x8(tracePixels[material.texture.x+at.y*extent.x+at.x]);return true;
    }
    uint record;if(!traceSurfaceRecord(material,record))return false;
    uint family=tracePixels[record+1u];if(family<1u || family>traceSurfaceDefaultBumpCutout)return false;
    vec4 first=vec4(0),second=vec4(0),third=vec4(0),fourth=vec4(0);
    uint stages=tracePixels[record+7u];
    [[dont_unroll]] for(uint stage=0u;stage<4u;++stage) {
        if((stages&(1u<<stage))==0u)continue;
        vec4 value=traceSurfaceSample(record,stage,rawUV);
        if(traceSurfaceKill(record,stage,value.a))return false;
        if(stage==0u)first=value;else if(stage==1u)second=value;else if(stage==2u)third=value;else fourth=value;
    }
    terrainBlend=traceSubstrateBlend(material,family,first,fourth);
    sourceColor=traceSurfaceEvaluate(family,first,second,third,fourth,
        traceSurfaceColor(tracePixels[record+3u]),traceSurfaceColor(tracePixels[record+4u]),
        traceSurfaceColor(tracePixels[record+5u]),traceSurfaceColor(tracePixels[record+6u]));return true;
}
#endif
