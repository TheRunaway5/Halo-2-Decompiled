// HSC key and fill are a model's own lighting field. They have no source
// emitter position, radius or world shadow volume. Evaluate the field only
// at hits on the selected actor, independently of the BSP sun and its bake.
const uint traceCinematicLightingFlag=1u<<30;
// Approximate shallow scattering at the terminator. Red travels farther
// into shadow. Normalize each channel to preserve the Lambert integral.
vec3 traceDirectDiffuse(TraceMaterial material,float cosine) {
    if(traceModelFinish(material)!=traceHumanSkin)return vec3(max(cosine,0.0));
    const vec3 wrap=vec3(.22,.15,.12);
    return max(cosine+wrap,vec3(0))/((1.0+wrap)*(1.0+wrap));
}
void traceCinematicLights(TraceMaterial material,vec3 position,vec3 normal,vec3 specularNormal,vec3 incoming,
                          inout vec3 diffuse,inout vec3 specular) {
    // These actor-only directions have no occlusion or emitter geometry.
    // Adding them to live window transport would light a sealed room.
    if(traceWindowGI() || (material.texture.w&traceCinematicLightingFlag)==0u)return;
    uint record;
    if(!traceSurfaceRecord(material,record) || uint(tracePixels.length())-record<80u)return;
    // Inside a vertical shaft let the traced overhead fixture carry the
    // key. Keep the actor's unshadowed upward studio light as a weak fill.
    // Outside the footprint the scripted lighting is unchanged.
    float overhead=0.0;
    for(uint i=traceScene.counts.z-traceScene.transport.y;i<traceScene.counts.z;++i) {
        vec4 lamp=traceLights[i].position_radius;
        vec3 delta=lamp.xyz-position;
        float distance=length(delta);
        if(delta.z>0.0 && distance<lamp.w)
            overhead=max(overhead,smoothstep(.60,.97,delta.z/distance)*
                (1.0-smoothstep(.56,.95,distance/lamp.w)));
    }
    // Material alias words 68..79 contain two (toward-light direction, RGB) pairs.
    for(uint n=0u;n<2u;++n) {
        uint at=record+68u+6u*n;
        vec3 color=uintBitsToFloat(uvec3(tracePixels[at+3u],tracePixels[at+4u],tracePixels[at+5u]));
        if(!any(greaterThan(color,vec3(0))))continue;
        vec3 direction=uintBitsToFloat(uvec3(tracePixels[at],tracePixels[at+1u],tracePixels[at+2u]));
        color*=1.0-.78*overhead*max(-direction.z,0.0);
        float nl=dot(normal,direction);
        diffuse+=color*traceDirectDiffuse(material,nl);
        specular+=color*max(dot(specularNormal,direction),0.0)*
            traceDirectSpecular(material,specularNormal,incoming,direction);
    }
}
