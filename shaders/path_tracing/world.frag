#version 460
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_control_flow_attributes : require
#ifdef H2_PATH_TRACING_HARDWARE_RAYS
#extension GL_EXT_ray_query : require
#endif
layout(location=0) in vec3 traceWorld;
layout(location=1) in vec2 traceTexcoord;
layout(location=2) in vec3 traceWorldNormal;
layout(location=3) flat in uint traceMaterialIndex;
layout(location=4) in vec2 titleDepth;
layout(location=5) flat in uint stippleLevel;
layout(location=6) in vec3 traceTint;
layout(location=8) flat in uint sourceDepthRaw;
layout(location=9) in vec2 traceLightmapUV;
layout(location=10) flat in uint traceLightmapIndex;
layout(location=11) in vec3 traceVertexRadiance;
layout(location=15) in vec3 traceTangent;
layout(location=16) in vec3 traceBinormal;
layout(location=17) in vec3 traceIncident;
layout(set=1,binding=6,std430) restrict buffer TraceVisibility {
    uvec4 extent;
    uvec4 temporal;
    uint words[];
} traceVisibility;
layout(push_constant) uniform Camera {mat4 viewProjection;vec4 eyeForward;vec4 eyePosition;vec4 viewport;} camera;
#ifdef H2_PATH_TRACING_LIGHTING_WRITE
// The intermediate lighting role writes only its HDR storage records.
vec4 pixel;
#else
layout(location=0) out vec4 pixel;
#endif
#include "source_alpha_test.glsl"
#include "source_stipple.glsl"
#include "world_depth_fragment.glsl"
#ifdef H2_PATH_TRACING_SOURCE_DEPTH
#include "path_tracing/source_depth.glsl"
#endif
#include "path_tracing/scene.glsl"
#include "path_tracing/lighting_filter.glsl"
#include "path_tracing/source_detail.glsl"
#ifndef H2_PATH_TRACING_LIGHTING_WRITE
// The original texture combiner and UNORM target use display values.
// Convert live irradiance once, after integration and before modulation
// by the original diffuse texture. Keep zero light black and unit light
// neutral. Baked fields and authored reflection layers are already encoded.
vec3 traceDiffuseModulation(vec3 light) {
    if(!traceWindowGI())return light;
    light=max(light,vec3(0));
    return mix(1.055*pow(light,vec3(1.0/2.4))-.055,12.92*light,lessThanEqual(light,vec3(.0031308)));
}
vec3 traceDisplayColor(TraceMaterial material,vec3 radiance) {
    vec3 color=traceFiniteLighting(radiance);
    // Preserve detail in white cloth and in skin highlights without
    // changing the exposure of the room or clipping individual channels.
    uint finish=traceModelFinish(material);
    if((material.texture.w&traceCinematicLightingFlag)!=0u ||
       finish==traceDress || finish==traceHumanSkin || finish==traceCarapace) {
        float peak=max(color.r,max(color.g,color.b));
        float knee=finish==traceDress?.62:finish==traceHumanSkin?.54:finish==traceCarapace?.65:.8;
        float room=1.0-knee;
        if(peak>knee)color*=(knee+room*(peak-knee)/(room+peak-knee))/peak;
    }
    return min(color,vec3(1));
}
#endif
void main() {
    if(stippleLevel<16u && !sourceStipplePass(stippleLevel,31u,uvec2(gl_FragCoord.xy)))discard;
    // Source c3 already carries integer 24-bit W with the actual world/FP
    // distance scale. Its depth must agree with the retained fog/effect passes.
    gl_FragDepth=titleDepth.y!=0.0?worldD24Depth(clamp(sourceDepthRaw!=0u?
        titleDepth.x:titleDepth.x*16777215.0,0.0,16777215.0)):gl_FragCoord.z;
#ifdef H2_PATH_TRACING_SOURCE_DEPTH
    gl_FragDepth=traceSourceDepth();
#endif
    TraceMaterial material=traceMaterials[traceMaterialIndex];
    vec4 sourceColor;float terrainBlend;
    if(!tracePrimarySurface(material,traceTexcoord,sourceColor,terrainBlend))discard;
    if(!traceAlphaPass(material,sourceColor.a))discard;
    traceFinishAtTexel(material,sourceColor.a,terrainBlend);
    vec3 bumpLocal;bool bumped=false;
#ifdef H2_PATH_TRACING_LIGHTING_WRITE
    if(tracePbr(material))
        bumped=traceSampleBump(material,traceTexcoord,tracePrimaryObjectSurface(material,traceTexcoord),bumpLocal);
#else
    TraceObjectSurface objectSurface=tracePrimaryObjectSurface(material,traceTexcoord);
    // Authored detail map / texture-pass combiner and bump map, sampled
    // before the divergent visibility discard below.
    sourceColor.rgb=traceSourceAlbedo(material,traceTexcoord,sourceColor.rgb);
    bumped=traceSampleBump(material,traceTexcoord,objectSurface,bumpLocal);
#endif
    vec3 dx=dFdx(traceWorld),dy=dFdy(traceWorld);
    vec3 geometric=traceNormalize(cross(dx,dy),vec3(0,0,1));
    vec3 normal=traceNormalize(traceWorldNormal,geometric);
    vec3 paintGradient=vec3(0);
    if(traceCharacterPaint(material) || traceModelFinish(material)==traceCarapace)
        paintGradient=tracePaintGradient(traceTexcoord,terrainBlend,dx,dy,geometric);
    // Source W differs from hardware projection Z. Compare against the cheap
    // exact-W prepass instead of enabling incorrect hardware early-Z tests.
    // Keep implicit texture/normal derivatives above this divergent discard.
    if(camera.viewport.z!=0.0) {
        uvec2 at=uvec2(gl_FragCoord.xy);
        if(any(greaterThanEqual(at,traceVisibility.extent.xy)))discard;
        if(gl_FragDepth>uintBitsToFloat(traceVisibility.words[at.y*traceVisibility.extent.x+at.x]))discard;
    }
    vec3 incoming=traceNormalize(traceWorld-camera.eyePosition.xyz,-normal);
    // Orient the surface from its actual face. A smooth authored normal can
    // cross the view horizon at grazing angles without becoming a back face;
    // flipping it toward the eye sends its whole light hemisphere underground.
    if(dot(geometric,incoming)>0.0)geometric=-geometric;
    if(dot(normal,geometric)<0.0)normal=-normal;
    vec3 sourceTint=(material.texture.w&128u)!=0u?vec3(1):traceTint;
    vec4 colorGuide=tracePrimaryColorGuide(material,traceLightmapIndex,traceLightmapUV,traceVertexRadiance);
    vec3 albedo=traceDiffuseAlbedo(material,terrainBlend,sourceColor,sourceTint,normal,incoming,colorGuide.rgb);
    // The retail independent environment pass is masked by the preceding
    // texture pass's destination alpha. Apply it after reconstruction so its
    // full-resolution authored texture detail is never spatially blurred.
    // Legacy surfaces retain their additive reflection. PBR finishes
    // have already reserved the corresponding energy in traceDiffuseAlbedo.
    vec3 reflectionMask=vec3(traceSurfaceReflectionMask(material,sourceColor.a));
    if(traceModelFinish(material)==traceMedal) {
        // Derive the metal tint from the original badge. Retain a neutral
        // highlight on pale silver and avoid recoloring the ribbon fabric.
        vec3 metal=sourceColor.rgb/max(max(sourceColor.r,sourceColor.g),max(sourceColor.b,.01));
        reflectionMask*=mix(vec3(1),metal,.64*smoothstep(.045,.32,sourceColor.a));
    }
    uvec2 at=uvec2(gl_FragCoord.xy);uint phase=uint(camera.viewport.z);
    vec3 diffuseLight,specularLight;
    vec3 shading=bumped?traceBumpedNormal(bumpLocal,normal,traceTangent,traceBinormal):normal;
    if(traceModelFinish(material)==traceHumanSkin && !traceFace(material))
        shading=traceNormalize(mix(normal,shading,.62),normal);
    if(dot(paintGradient,paintGradient)>0.0) {
        // Layer the fine slopes onto the authored normal. Geometry, shadow
        // bias and the smooth normal used for history stay unchanged.
        shading=traceNormalize(shading-(paintGradient-shading*dot(shading,paintGradient)),shading);
        bumped=true;
    }
    vec3 highlightNormal=tracePbr(material)?shading:normal;
    if(traceCharacterVisor(material))
        highlightNormal=traceVisorNormal(normal,shading);
#ifndef H2_PATH_TRACING_LIGHTING_WRITE
    bool primaryCachedStatic=tracePrimarySourceAvailable(material,colorGuide);
    vec3 sourceBaseline=traceWindowGI()?vec3(0):
        (primaryCachedStatic?traceSourceIndirect(colorGuide):vec3(0))+objectSurface.ambient;
    vec3 cinematicSpecular=vec3(0);
    traceCinematicLights(material,traceWorld,shading,highlightNormal,incoming,sourceBaseline,cinematicSpecular);
    // Resolve: upsample the denoised grid. Only a pixel with no surface cell
    // anywhere in its 5x5 neighbourhood (an isolated sliver) traces its own
    // path below instead.
    vec3 tracedIncident,sunDiffuse,sunSpecular=vec3(0);
    uint finish=traceModelFinish(material);
    bool dress=finish==traceDress,filterSun=dress || finish==traceHumanSkin;
    float pixelFootprint=max(length(dx),length(dy));
    if(phase==3u && traceLightingFilter(at,traceWorld,normal,traceMaterialIndex,material.response.x,
                                      pixelFootprint,diffuseLight,specularLight,tracedIncident) &&
       (!filterSun || traceSurfaceSun(at,traceWorld,normal,traceMaterialIndex,pixelFootprint,dress,sunDiffuse))) {
        // The grid already supplied indirect lighting here. A qualified
        // surface can spend one bounded ray on its local reflection.
        vec3 authoredEnvironment=traceAuthoredEnvironment(material,traceWorld,shading,normal,geometric,incoming,
            sourceColor.a,colorGuide.rgb,true);
        // Bumps answer to the bake's dominant light direction where Halo 2
        // stored one (lightmapped world geometry; a model's vertex stream may
        // hold other data in that slot), otherwise to the direction the
        // traced light arrived from (its length is how directional it is).
        vec3 lightIncident=!traceWindowGI() && traceLightmapIndex!=0u && dot(traceIncident,traceIncident)>1.e-8?traceIncident:
            bumped?traceFilteredIncident(at,traceWorld,normal,pixelFootprint):vec3(0);
        float relief=bumped?traceIndirectRelief(normal,shading,lightIncident):1.0;
        // Filtered surfaces already included solar specular on the grid.
        // Without a matching cell, trace both terms in the fallback below.
        if(!filterSun)
            traceResolveDistantLights(traceWorld,shading,highlightNormal,geometric,incoming,material,traceMaterialIndex,colorGuide,primaryCachedStatic,
                                      sunDiffuse,sunSpecular);
        else if((dress || traceFace(material)) && traceScene.transport.z!=0u) {
            // Apply the authored normal at full resolution to the soft
            // visibility from the grid, without another shadow query.
            vec3 sun=traceLights[traceScene.transport.z-1u].position_radius.xyz;
            sunDiffuse*=traceDirectDiffuse(material,dot(shading,sun));
        }
        // Calibration x scales sun and y scales denoised grid diffuse.
        diffuseLight=diffuseLight*(traceScene.calibration.y*relief)+sunDiffuse*traceScene.calibration.x;
#ifdef H2_PATH_TRACING_HARDWARE_RAYS
        // Polished surfaces without an authored environment reflect along
        // their own bump-mapped direction at every pixel instead of the
        // grid's half-resolution average.
        float sharpness=material.detail.y==0u?traceMirrorSharpness(material):0.0;
        if(sharpness>0.0)
            specularLight=mix(specularLight,traceMirrorReflection(traceWorld,shading,geometric,incoming,material),sharpness);
#endif
        specularLight+=sunSpecular*traceScene.calibration.x;
        vec3 radiance=albedo*traceDiffuseModulation(sourceBaseline+diffuseLight)+
            (specularLight+cinematicSpecular)*reflectionMask+authoredEnvironment;
        if((material.texture.w&32u)!=0u)radiance+=traceEmission(material,traceTexcoord,sourceTint);
        pixel=vec4(traceDisplayColor(material,radiance),sourceColor.a);return;
    }
#endif
#ifdef H2_PATH_TRACING_LIGHTING_WRITE
    // The lighting pass only publishes the visible surface of each grid cell.
    // trace.comp traces it with full SIMD occupancy and stores its history.
    if(phase!=2u || !traceLightingRepresentative(at))discard;
    uint record=traceLightingRecord(at/max(traceVisibility.extent.w,1u));
    if(!traceLightingClaim(record,traceMaterialIndex))discard;
    if(tracePbr(material)) {
        traceVisibility.words[record+12u]=packSnorm4x8(vec4(highlightNormal,0));
        traceVisibility.words[record+13u]=packHalf2x16(material.response.yz);
    }
    traceLightingRequest(record,at,traceWorld,normal,geometric,colorGuide,traceMaterialIndex,material.response.x,
        max(length(dx),length(dy)),max(material.response.y,material.response.z)>0.0);
#else
    uint frameSeed=phase>=2u?traceHash(traceVisibility.temporal.x+0x93d765ddu):0u;
    uint state=traceHash(uint(gl_FragCoord.x)+uint(gl_FragCoord.y)*65537u+traceMaterialIndex*8191u+frameSeed);
    diffuseLight=vec3(0);specularLight=vec3(0);vec3 currentDirect=vec3(0),currentDirectSpecular=vec3(0);
    const uint samples=uint(clamp(camera.viewport.x,1.0,2.0));
    [[dont_unroll]] for(uint sampleIndex=0u;sampleIndex<samples;++sampleIndex) {
        vec3 diffuseSample,specularSample,directSample,directSpecularSample,incidentSample;
        traceLighting(traceWorld,normal,geometric,incoming,highlightNormal,material,traceMaterialIndex,albedo,colorGuide,primaryCachedStatic,state,diffuseSample,specularSample,directSample,directSpecularSample,incidentSample);
        diffuseLight+=diffuseSample;specularLight+=specularSample;
        currentDirect+=directSample;
        currentDirectSpecular+=directSpecularSample;
    }
    diffuseLight/=float(samples);specularLight/=float(samples);currentDirect/=float(samples);
    currentDirectSpecular/=float(samples);
    // Thin silhouettes with no compatible grid sample retain a bounded trace.
    vec3 authoredEnvironment=traceAuthoredEnvironment(material,traceWorld,shading,normal,geometric,incoming,
        sourceColor.a,colorGuide.rgb,false);
    vec3 radiance=albedo*traceDiffuseModulation(sourceBaseline+diffuseLight*traceScene.calibration.y+currentDirect*traceScene.calibration.x)+
        (specularLight+currentDirectSpecular*traceScene.calibration.x+cinematicSpecular)*reflectionMask+authoredEnvironment;
    if((material.texture.w&32u)!=0u)radiance+=traceEmission(material,traceTexcoord,sourceTint);
    pixel=vec4(traceDisplayColor(material,radiance),sourceColor.a);
#endif
}
